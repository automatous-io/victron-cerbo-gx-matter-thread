//
// Copyright 2026 AUTOMATOUS.IO
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//

// gx_link.cpp
//
// The Cerbo is on IPv4 and the board on Thread, so all traffic goes through
// NAT64 on the border router. Finds the route, checks the broker, runs MQTT
// sessions.

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "openthread/netdata.h"
#include "openthread/thread.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "gx_link.h"
#include "gx_mqtt.h"
#include "gx_setup.h"

static const char *TAG = "gx_link";

// NAT64 prefix announced by the border router.
static bool get_nat64_prefix(otIp6Prefix &prefix)
{
    otInstance *instance = esp_openthread_get_instance();
    if (!instance || !esp_openthread_lock_acquire(pdMS_TO_TICKS(1000))) {
        return false;
    }
    bool found = false;
    otNetworkDataIterator iterator = OT_NETWORK_DATA_ITERATOR_INIT;
    otExternalRouteConfig route{};
    otDeviceRole role = otThreadGetDeviceRole(instance);
    if (role == OT_DEVICE_ROLE_CHILD || role == OT_DEVICE_ROLE_ROUTER || role == OT_DEVICE_ROLE_LEADER) {
        while (otNetDataGetNextRoute(instance, &iterator, &route) == OT_ERROR_NONE) {
            if (route.mNat64 && route.mPrefix.mLength == 96) {
                prefix = route.mPrefix;
                found = true;
                break;
            }
        }
    }
    esp_openthread_lock_release();
    return found;
}

// TCP connect test to the GX broker. Returns 0 or errno.
static int tcp_probe(const sockaddr_in6 &target)
{
    int fd = socket(AF_INET6, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) {
        return errno;
    }
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        int err = errno;
        close(fd);
        return err;
    }
    int rc = connect(fd, reinterpret_cast<const sockaddr *>(&target), sizeof(target));
    int err = rc == 0 ? 0 : errno;
    if (err == EINPROGRESS) {
        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(fd, &writable);
        timeval timeout{5, 0};
        int ready = select(fd + 1, nullptr, &writable, nullptr, &timeout);
        if (ready == 0) {
            err = ETIMEDOUT;
        } else if (ready < 0) {
            err = errno;
        } else {
            socklen_t len = sizeof(err);
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) < 0) {
                err = errno;
            }
        }
    }
    close(fd);
    return err;
}

// Delay that ends early on new settings. True if there are any.
static bool wait_or_new_settings(uint32_t version, int ms)
{
    for (; ms > 0 && !gx_settings_changed(version); ms -= 250) {
        vTaskDelay(pdMS_TO_TICKS(250));
    }
    return gx_settings_changed(version);
}

// Runs forever. The border router can appear late or drop out at any time.
static void gx_supervisor(void *)
{
    constexpr int kRoutePollMs = 5000;
    constexpr int kRouteLogEvery = 12;  // Once a minute.
    constexpr int kMinBackoffMs = 5000;
    constexpr int kMaxBackoffMs = 60000;
    constexpr TickType_t kHealthySession = pdMS_TO_TICKS(60000);

    int backoff_ms = kMinBackoffMs;
    for (;;) {
        gx::Settings settings;
        const uint32_t version = get_gx_settings(&settings);
        in_addr v4{};
        if (!settings.complete() || inet_pton(AF_INET, settings.host, &v4) != 1) {
            ESP_LOGW(TAG,
                     "Not set up yet: open setup.html in Chrome to enter the Cerbo's address and VRM ID");
            wait_or_new_settings(version, 60000);
            continue;
        }
        otIp6Prefix prefix{};
        for (int polls = 0; !gx_settings_changed(version) && !get_nat64_prefix(prefix); ++polls) {
            if (polls % kRouteLogEvery == 0) {
                ESP_LOGW(TAG, "Waiting for a Thread border router with a NAT64 /96 route");
            }
            wait_or_new_settings(version, kRoutePollMs);
        }
        if (gx_settings_changed(version)) {
            backoff_ms = kMinBackoffMs;
            continue;
        }
        sockaddr_in6 target{};
        target.sin6_family = AF_INET6;
        target.sin6_port = htons(1883);
        memcpy(target.sin6_addr.s6_addr, prefix.mPrefix.mFields.m8, 12);
        memcpy(target.sin6_addr.s6_addr + 12, &v4, 4);
        target.sin6_len = sizeof(target);

        const int err = tcp_probe(target);
        if (err == 0) {
            ESP_LOGI(TAG, "GX broker reachable; starting MQTT session");
            const TickType_t started = xTaskGetTickCount();
            run_gx_session(target.sin6_addr, settings, version);
            if (xTaskGetTickCount() - started >= kHealthySession) {
                backoff_ms = kMinBackoffMs;
            }
        } else {
            ESP_LOGW(
                TAG,
                "No answer from the Cerbo at %s (%d). Check the address, and that MQTT is on in its settings",
                settings.host, err);
        }
        if (gx_settings_changed(version)) {
            backoff_ms = kMinBackoffMs;
            continue;
        }
        ESP_LOGI(TAG, "Retrying in %d s", backoff_ms / 1000);
        if (wait_or_new_settings(version, backoff_ms)) {
            backoff_ms = kMinBackoffMs;
            continue;
        }
        backoff_ms = backoff_ms * 2 > kMaxBackoffMs ? kMaxBackoffMs : backoff_ms * 2;
    }
}

// Logs the signal strength of each Thread neighbor.
static void radio_log(void *)
{
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(30000));
        ESP_LOGI(TAG, "Free memory %lu bytes, lowest %lu",
                 static_cast<unsigned long>(esp_get_free_heap_size()),
                 static_cast<unsigned long>(esp_get_minimum_free_heap_size()));
        otInstance *instance = esp_openthread_get_instance();
        if (!instance || !esp_openthread_lock_acquire(pdMS_TO_TICKS(1000))) {
            continue;
        }
        otNeighborInfo neighbours[8];
        int count = 0;
        const otDeviceRole role = otThreadGetDeviceRole(instance);
        otNeighborInfoIterator iterator = OT_NEIGHBOR_INFO_ITERATOR_INIT;
        while (count < 8 &&
               otThreadGetNextNeighborInfo(instance, &iterator, &neighbours[count]) == OT_ERROR_NONE) {
            ++count;
        }
        esp_openthread_lock_release();
        ESP_LOGI(TAG, "Thread role=%s, neighbours=%d", otThreadDeviceRoleToString(role), count);
        for (int i = 0; i < count; ++i) {
            ESP_LOGI(TAG, "  neighbour 0x%04x: average %d dBm, last %d dBm, link quality %u/3",
                     neighbours[i].mRloc16, neighbours[i].mAverageRssi, neighbours[i].mLastRssi,
                     static_cast<unsigned>(neighbours[i].mLinkQualityIn));
        }
    }
}

void start_gx_link()
{
    if (xTaskCreate(radio_log, "radio_log", 4096, nullptr, 2, nullptr) != pdPASS) {
        ESP_LOGE(TAG, "Failed to start radio log");
    }
    if (xTaskCreate(gx_supervisor, "gx_supervisor", 8192, nullptr, 4, nullptr) != pdPASS) {
        ESP_LOGE(TAG, "Failed to start GX supervisor");
    }
}
