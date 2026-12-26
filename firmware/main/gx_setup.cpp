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

// gx_setup.cpp
//
// Receives the Cerbo's address and VRM ID over USB and stores them in NVS.
// setup.html parses the SETUP, SAVED, UNPAIR and ERROR messages. Keep both in
// sync.

#include "gx_setup.h"
#include <atomic>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/usb_serial_jtag_ll.h"
#include "nvs.h"
#include "matter_bridge.h"

static const char *TAG = "gx_setup";
static const char *const kNamespace = "gx_setup", *const kHostKey = "host", *const kIdKey = "vrm_id";
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static gx::Settings current;
static std::atomic<uint32_t> version{1};

uint32_t get_gx_settings(gx::Settings *out)
{
    portENTER_CRITICAL(&lock);
    *out = current;
    const uint32_t copied = version;
    portEXIT_CRITICAL(&lock);
    return copied;
}

bool gx_settings_changed(uint32_t seen)
{
    return version != seen;
}

static void load()
{
    nvs_handle_t nvs;
    if (nvs_open(kNamespace, NVS_READONLY, &nvs) != ESP_OK) {
        return;  // Nothing saved yet.
    }
    char host[sizeof(current.host)] = {}, id[sizeof(current.portal)] = {};
    size_t host_size = sizeof(host), id_size = sizeof(id);
    gx::Settings saved;
    if (nvs_get_str(nvs, kHostKey, host, &host_size) == ESP_OK &&
        nvs_get_str(nvs, kIdKey, id, &id_size) == ESP_OK && gx::parse_host(host, saved.host) &&
        gx::parse_portal(id, saved.portal)) {
        current = saved;
    } else {
        ESP_LOGE(TAG, "The saved settings cannot be read. Please set up again");
    }
    nvs_close(nvs);
}

static bool save(const gx::Settings &settings)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_str(nvs, kHostKey, settings.host);
        if (err == ESP_OK) {
            err = nvs_set_str(nvs, kIdKey, settings.portal);
        }
        if (err == ESP_OK) {
            err = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ERROR saving failed (%d)", err);
        return false;
    }
    portENTER_CRITICAL(&lock);
    current = settings;
    ++version;
    portEXIT_CRITICAL(&lock);
    return true;
}

// Logs get shared, so only the last 4 characters of the VRM ID are printed.
static void show(const char *what, const gx::Settings &settings)
{
    if (settings.complete()) {
        ESP_LOGI(TAG, "%s host=%s id=********%s", what, settings.host, settings.portal + 8);
    } else {
        ESP_LOGW(TAG, "%s none. Open setup.html in Chrome to enter the Cerbo's address and VRM ID", what);
    }
}

static void handle(const char *line)
{
    gx::Settings settings;
    get_gx_settings(&settings);
    switch (gx::parse_setup_line(line, &settings)) {
    case gx::SetupLine::kNotForUs:
        break;
    case gx::SetupLine::kShow:
        show("SETUP", settings);
        break;
    case gx::SetupLine::kSet:
        if (save(settings)) {
            show("SAVED", settings);
        }
        break;  // Also when unchanged, to retry the connection.
    case gx::SetupLine::kUnpair:
        if (reset_pairing() == ESP_OK) {
            ESP_LOGW(TAG,
                     "UNPAIR done. Restarting, ready to be added in Apple Home. The Cerbo setup is kept");
        } else {
            ESP_LOGE(TAG, "ERROR the pairing could not be reset. Wait a few seconds and try again");
        }
        break;
    case gx::SetupLine::kBadHost:
        ESP_LOGE(TAG, "ERROR the address must look like 192.168.1.20");
        break;
    case gx::SetupLine::kBadId:
        ESP_LOGE(TAG, "ERROR the VRM Portal ID must be 12 characters, 0-9 and a-f");
        break;
    case gx::SetupLine::kIncomplete:
        ESP_LOGE(TAG, "ERROR both the address and the VRM Portal ID are needed the first time");
        break;
    case gx::SetupLine::kUnknownWord:
        ESP_LOGE(TAG, "ERROR use: gx-setup host=192.168.1.20 id=0123456789ab");
        break;
    }
}

// USB is the secondary console, output only in ESP-IDF, so nothing else reads
// its input. The host waits while the 64-byte FIFO is full.
static void listen(void *)
{
    gx::LineReader reader;
    for (;;) {
        uint8_t c = 0;
        while (usb_serial_jtag_ll_read_rxfifo(&c, 1) == 1) {
            if (reader.feed(static_cast<char>(c))) {
                handle(reader.line());
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void start_gx_setup()
{
    load();
    show("SETUP", current);
    if (xTaskCreate(listen, "gx_setup", 4096, nullptr, 2, nullptr) != pdPASS) {
        ESP_LOGE(TAG, "Failed to start");
    }
}
