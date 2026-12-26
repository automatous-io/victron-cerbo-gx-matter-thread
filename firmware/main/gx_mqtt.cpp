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

// gx_mqtt.cpp
//
// One MQTT session with the GX: device discovery, then readings. Publishes:
// - send_keepalive(): keeps the GX publishing, changes nothing.
// - send_pending_writes(): switch commands from Home. Only with
//   CONFIG_GX_CONTROLS_LIVE.

#include <atomic>
#include <cstdio>
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "mqtt_client.h"
#include "gx_readings.h"
#include "gx_control.h"
#include "gx_details.h"
#include "gx_discovery.h"
#include "gx_io.h"
#include "gx_keepalive.h"
#include "gx_mqtt.h"
#include "gx_setup.h"

static const char *TAG = "gx_mqtt";

using gx::Source;

struct Reading {
    // The device number is looked up every session, except for the GX.
    Source source;
    const char *path;
    const char *name;
    const char *unit;
    double log_divisor;
    const gx::Rule &rule;
    gx::Sample sample;
    char topic[88];  // Empty: device not found.
};

enum {
    kPower,
    kVoltage,
    kSoc,
    kCharged,
    kDischarged,
    kSolarPower,
    kSolarYield,
    kSolarStage,
    kAcOut,
    kShore,
    kVebusStage,
    kMode,
    kModeAdjustable,
    kRelay1,
    kRelay2,
    kRelay1Function,
    kRelay2Function,
    kReadingCount
};

static portMUX_TYPE sample_lock = portMUX_INITIALIZER_UNLOCKED;
static Reading readings[kReadingCount] = {
    {Source::kBattery, "Dc/0/Power", "Battery power", "W", 1000.0, gx::kPowerRule, {}, {}},
    {Source::kBattery, "Dc/0/Voltage", "Battery voltage", "V", 1000.0, gx::kVoltageRule, {}, {}},
    {Source::kBattery, "Soc", "Battery level", "%", 2.0, gx::kSocRule, {}, {}},
    {Source::kBattery, "History/ChargedEnergy", "Battery charged", "kWh", 1e6, gx::kEnergyRule, {}, {}},
    {Source::kBattery, "History/DischargedEnergy", "Battery discharged", "kWh", 1e6, gx::kEnergyRule, {}, {}},
    {Source::kSolar, "Yield/Power", "Solar power", "W", 1000.0, gx::kSolarRule, {}, {}},
    {Source::kSolar, "Yield/User", "Solar yield", "kWh", 1e6, gx::kEnergyRule, {}, {}},
    {Source::kSolar, "State", "Solar charger stage", "", 1.0, gx::kStageRule, {}, {}},
    {Source::kVebus, "Ac/Out/L1/P", "AC output power", "W", 1000.0, gx::kAcRule, {}, {}},
    {Source::kVebus, "Ac/ActiveIn/L1/P", "Shore power", "W", 1000.0, gx::kAcRule, {}, {}},
    {Source::kVebus, "State", "Inverter/charger stage", "", 1.0, gx::kStageRule, {}, {}},
    {Source::kVebus, "Mode", "Inverter/charger mode", "", 1.0, gx::kModeRule, {}, {}},
    {Source::kVebus, "ModeIsAdjustable", "Mode adjustable", "", 1.0, gx::kFlagRule, {}, {}},
    {Source::kGx, "system/0/Relay/0/State", "Relay 1", "", 1.0, gx::kFlagRule, {}, {}},
    {Source::kGx, "system/0/Relay/1/State", "Relay 2", "", 1.0, gx::kFlagRule, {}, {}},
    {Source::kGx, "settings/0/Settings/Relay/Function", "Relay 1 function", "", 1.0, gx::kRelayFunctionRule, {}, {}},
    {Source::kGx, "settings/0/Settings/Relay/1/Function", "Relay 2 function", "", 1.0, gx::kRelayFunctionRule, {}, {}},
};

static void invalidate_all()
{
    portENTER_CRITICAL(&sample_lock);
    for (auto &r : readings) {
        r.sample.clear();
    }
    portEXIT_CRITICAL(&sample_lock);
}

static bool read_reading(int index, int64_t *out)
{
    portENTER_CRITICAL(&sample_lock);
    const bool ok = readings[index].sample.read(esp_timer_get_time(), readings[index].rule.ttl_us, out);
    portEXIT_CRITICAL(&sample_lock);
    return ok;
}

bool read_gx_power_mw(int64_t *out)
{
    return read_reading(kPower, out);
}

bool read_gx_voltage_mv(int64_t *out)
{
    return read_reading(kVoltage, out);
}

bool read_gx_soc_half_percent(int64_t *out)
{
    return read_reading(kSoc, out);
}

bool read_gx_charged_mwh(int64_t *out)
{
    return read_reading(kCharged, out);
}

bool read_gx_discharged_mwh(int64_t *out)
{
    return read_reading(kDischarged, out);
}

bool read_gx_solar_mw(int64_t *out)
{
    return read_reading(kSolarPower, out);
}

bool read_gx_solar_yield_mwh(int64_t *out)
{
    return read_reading(kSolarYield, out);
}

bool read_gx_ac_out_mw(int64_t *out)
{
    return read_reading(kAcOut, out);
}

bool read_gx_shore_mw(int64_t *out)
{
    return read_reading(kShore, out);
}

bool read_gx_solar_stage(int64_t *out)
{
    return read_reading(kSolarStage, out);
}

bool read_gx_vebus_stage(int64_t *out)
{
    return read_reading(kVebusStage, out);
}

bool read_gx_mode(int64_t *out)
{
    return read_reading(kMode, out);
}

bool read_gx_mode_adjustable(int64_t *out)
{
    return read_reading(kModeAdjustable, out);
}

bool read_gx_relay(int relay, int64_t *out)
{
    return read_reading(relay == 0 ? kRelay1 : kRelay2, out);
}

bool read_gx_relay_function(int relay, int64_t *out)
{
    return read_reading(relay == 0 ? kRelay1Function : kRelay2Function, out);
}

// Written by the MQTT task, read by follow(). Reset before each session.
static std::atomic<bool> connected{false};
static std::atomic<int> granted_id{-1};        // Last acknowledged subscription.
static std::atomic<bool> topics_ready{false};  // Reading topics no longer change.
static gx::Finder finder;                      // Guarded by sample_lock.
static char portal[sizeof(gx::Settings::portal)] = {};

// Model, serial number and firmware version of each device. Copied to `details`
// in one go, once the GX has sent all values.
static char detail_topics[gx::kDetailCount][88] = {};
// `collecting`: MQTT task only, cleared before each session. `details`: guarded
// by sample_lock.
static gx::Details collecting[gx::kSourceCount];
static gx::Details details[gx::kSourceCount];

bool read_gx_details(Source source, gx::Details *out)
{
    portENTER_CRITICAL(&sample_lock);
    *out = details[static_cast<int>(source)];
    portEXIT_CRITICAL(&sample_lock);
    return out->model[0] != '\0';
}

bool gx_device_absent(Source source)
{
    if (!topics_ready) {
        return false;  // No session, or still looking.
    }
    portENTER_CRITICAL(&sample_lock);
    const bool absent = source == Source::kSolar   ? finder.no_solar()
                        : source == Source::kVebus ? finder.no_vebus()
                                                   : false;
    portEXIT_CRITICAL(&sample_lock);
    return absent;
}

// Builds "<kind>/<VRM ID>/<device>/<path>". kind: N to read, W to write. False
// if the device was not found.
static bool make_topic(char kind, Source source, const char *path, const gx::Devices &devices, char *out,
                       size_t size)
{
    int n = 0;
    if (source == Source::kGx) {
        n = std::snprintf(out, size, "%c/%s/%s", kind, portal, path);
    } else {
        const int number = source == Source::kBattery ? devices.battery
                           : source == Source::kSolar ? devices.solar
                                                      : devices.vebus;
        const char *type = source == Source::kBattery ? "battery"
                           : source == Source::kSolar ? "solarcharger"
                                                      : "vebus";
        if (number >= 0) {
            n = std::snprintf(out, size, "%c/%s/%s/%d/%s", kind, portal, type, number, path);
        }
    }
    if (n > 0 && n < static_cast<int>(size)) {
        return true;
    }
    out[0] = '\0';
    return false;
}

// One slot per writable value. A newer request replaces an unsent one.
struct PendingWrite {
    Source source;
    const char *path;
    int value;
    int64_t at_us;
    bool waiting;
};

static PendingWrite writes[kGxWritableCount] = {
    {Source::kVebus, "Mode", 0, 0, false},
    {Source::kGx, "system/0/Relay/0/State", 0, 0, false},
    {Source::kGx, "system/0/Relay/1/State", 0, 0, false},
};

void queue_gx_write(GxWritable what, int value)
{
    portENTER_CRITICAL(&sample_lock);
    writes[what].value = value;
    writes[what].at_us = esp_timer_get_time();
    writes[what].waiting = true;
    portEXIT_CRITICAL(&sample_lock);
}

static void send_pending_writes(esp_mqtt_client_handle_t client, const gx::Devices &devices)
{
    constexpr int64_t kMaxAgeUs = 3'000'000;  // Drop stale commands.
    for (auto &w : writes) {
        portENTER_CRITICAL(&sample_lock);
        const PendingWrite now = w;
        w.waiting = false;
        portEXIT_CRITICAL(&sample_lock);
        if (!now.waiting) {
            continue;
        }
        char topic[88], payload[24];
        std::snprintf(payload, sizeof(payload), "{\"value\":%d}", now.value);
        if (esp_timer_get_time() - now.at_us > kMaxAgeUs) {
            ESP_LOGW(TAG, "Dropped a stale command: %s %d", now.path, now.value);
            continue;
        }
        if (!make_topic('W', now.source, now.path, devices, topic, sizeof(topic))) {
            ESP_LOGW(TAG, "No device for the command: %s %d", now.path, now.value);
            continue;
        }
#if CONFIG_GX_CONTROLS_LIVE
        // QoS 0 and not retained: a lost command must not arrive later.
        // Victron: never retain a write.
        const int id = esp_mqtt_client_publish(client, topic, payload, 0, 0, 0);
        if (id < 0) {
            ESP_LOGE(TAG, "Command failed: %s %d", now.path, now.value);
        } else {
            ESP_LOGW(TAG, "Sent to the GX: %s %d", now.path, now.value);
        }
#else
        (void)client;
        ESP_LOGW(TAG, "TEST BUILD, nothing sent. Would send %s %d", now.path, now.value);
#endif
    }
}

// Payload format: Victron dbus-flashmq docs.
static void send_keepalive(esp_mqtt_client_handle_t client, gx::KeepAlive &keepalive)
{
    const auto due = keepalive.due(esp_timer_get_time());
    if (due == gx::KeepAlive::Due::kNothing) {
        return;
    }
    const bool full = due == gx::KeepAlive::Due::kFull;
    char topic[32];
    std::snprintf(topic, sizeof(topic), "R/%s/keepalive", portal);
    const bool ok =
        esp_mqtt_client_publish(client, topic, full ? "" : "{\"keepalive-options\":[\"suppress-republish\"]}",
                                0, 0, 0) >= 0;
    keepalive.sent(ok, esp_timer_get_time());
    if (!ok) {
        ESP_LOGW(TAG, "Keepalive failed, trying again shortly");
    } else {
        ESP_LOGI(TAG, "Keepalive sent%s", full ? ", asking for every reading" : "");
    }
}

static void capture(esp_mqtt_event_handle_t e)
{
    const gx::Frame frame = {e->topic,          e->topic_len,           e->data,       e->data_len,
                             e->total_data_len, e->current_data_offset, e->retain != 0};
    const gx::Finding finding = gx::parse_finding(frame, portal);
    if (finding.kind != gx::Finding::kNotDiscovery) {
        portENTER_CRITICAL(&sample_lock);
        finder.apply(finding);
        if (finding.kind == gx::Finding::kComplete) {
            for (int i = 0; i < gx::kSourceCount; ++i) {
                if (collecting[i].model[0]) {
                    details[i] = collecting[i];
                }
            }
        }
        portEXIT_CRITICAL(&sample_lock);
        return;
    }
    if (topics_ready) {
        for (auto &r : readings) {
            if (!r.topic[0] || !gx::topic_is(frame, r.topic)) {
                continue;
            }
            int64_t value = 0;
            const bool ok = gx::parse_value(frame, r.rule, &value);
            portENTER_CRITICAL(&sample_lock);
            if (ok) {
                r.sample.set(value, esp_timer_get_time());
            } else {
                r.sample.clear();
            }
            portEXIT_CRITICAL(&sample_lock);
            if (ok) {
                ESP_LOGI(TAG, "%s %.3f %s", r.name, value / r.log_divisor, r.unit);
            } else {
                ESP_LOGW(TAG, "Rejected %s: len=%d/%d offset=%d retain=%d payload=%.*s; now unavailable",
                         r.name, e->data_len, e->total_data_len, e->current_data_offset, e->retain,
                         e->data && e->data_len > 0
                             ? (e->data_len < gx::kMaxPayload ? e->data_len : gx::kMaxPayload)
                             : 0,
                         e->data ? e->data : "");
            }
            return;
        }
    }
    if (topics_ready) {
        for (int i = 0; i < gx::kDetailCount; ++i) {
            if (!detail_topics[i][0] || !gx::topic_is(frame, detail_topics[i])) {
                continue;
            }
            gx::parse_detail(frame, gx::kDetailPaths[i],
                             &collecting[static_cast<int>(gx::kDetailPaths[i].source)]);
            return;
        }
    }
    // Fragments have no topic, so any reading could be affected.
    invalidate_all();
    ESP_LOGW(TAG, "Unexpected message: len=%d/%d offset=%d; all readings now unavailable", e->data_len,
             e->total_data_len, e->current_data_offset);
}

// Runs on the MQTT task. `arg` is the supervisor task, notified when the
// session ends.
static void on_event(void *arg, esp_event_base_t, int32_t id, void *data)
{
    auto *e = static_cast<esp_mqtt_event_handle_t>(data);
    auto supervisor = static_cast<TaskHandle_t>(arg);
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        connected = true;
        break;
    case MQTT_EVENT_SUBSCRIBED: {
        bool granted = e->data && e->data_len > 0;
        for (int i = 0; granted && i < e->data_len; ++i) {
            granted = static_cast<unsigned char>(e->data[i]) <= 2;
        }
        if (granted) {
            granted_id = e->msg_id;
        } else {
            ESP_LOGW(TAG, "Subscription refused");
            xTaskNotifyGive(supervisor);
        }
        break;
    }
    case MQTT_EVENT_DATA:
        capture(e);
        break;
    case MQTT_EVENT_ERROR:
        invalidate_all();
        ESP_LOGW(TAG, "MQTT error");
        break;
    case MQTT_EVENT_DISCONNECTED:
        invalidate_all();
        ESP_LOGW(TAG, "MQTT disconnected");
        xTaskNotifyGive(supervisor);
        break;
    default:
        break;
    }
}

static int subscribe_to_devices(esp_mqtt_client_handle_t client)
{
    constexpr int kCount = sizeof(gx::kDiscoveryPaths) / sizeof(gx::kDiscoveryPaths[0]);
    char filters[kCount][64];
    esp_mqtt_topic_t topics[kCount];
    for (int i = 0; i < kCount; ++i) {
        std::snprintf(filters[i], sizeof(filters[i]), "N/%s/%s", portal, gx::kDiscoveryPaths[i]);
        topics[i] = {filters[i], 0};
    }
    return esp_mqtt_client_subscribe_multiple(client, topics, kCount);
}

static int subscribe_to_readings(esp_mqtt_client_handle_t client, const gx::Devices &devices)
{
    esp_mqtt_topic_t topics[kReadingCount + gx::kDetailCount];
    int count = 0;
    for (auto &r : readings) {
        if (make_topic('N', r.source, r.path, devices, r.topic, sizeof(r.topic))) {
            topics[count++] = {r.topic, 0};
        }
    }
    const int count_readings = count;
    for (int i = 0; i < gx::kDetailCount; ++i) {
        if (make_topic('N', gx::kDetailPaths[i].source, gx::kDetailPaths[i].path, devices, detail_topics[i],
                       sizeof(detail_topics[i]))) {
            topics[count++] = {detail_topics[i], 0};
        }
    }
    topics_ready = true;
    const int id = esp_mqtt_client_subscribe_multiple(client, topics, count);
    ESP_LOGI(TAG, "Following %d readings and %d device details; subscribe id=%d", count_readings,
             count - count_readings, id);
    return id;
}

static gx::Finder found_so_far()
{
    portENTER_CRITICAL(&sample_lock);
    const gx::Finder copy = finder;
    portEXIT_CRITICAL(&sample_lock);
    return copy;
}

// setup.html parses the "Found:" line. Keep both in sync.
static void log_devices(const gx::Finder &found, const gx::Devices &devices)
{
    char numbers[3][16];
    const int values[3] = {devices.battery, devices.solar, devices.vebus};
    for (int i = 0; i < 3; ++i) {
        std::snprintf(numbers[i], sizeof(numbers[i]), values[i] < 0 ? "none" : "%d", values[i]);
    }
    ESP_LOGI(TAG, "Found: battery monitor %s, solar charger %s, MultiPlus %s", numbers[0], numbers[1],
             numbers[2]);
    if (devices.battery < 0 && found.batteries() > 1) {
        ESP_LOGW(TAG, "%d battery monitors and none selected. Choose one on the Cerbo under System setup",
                 found.batteries());
    }
    if (devices.vebus < 0 && found.vebuses() > 1) {
        ESP_LOGW(
            TAG,
            "%d MultiPlus systems and none selected, so the Inverter and Charger switches stay off limits",
            found.vebuses());
    }
    if (found.solars() > 1) {
        ESP_LOGW(TAG, "%d solar chargers, but only number %d is shown, so Solar and Total use read too low",
                 found.solars(), devices.solar);
    }
}

// Runs until the session ends.
static void follow(esp_mqtt_client_handle_t client, uint32_t settings_version)
{
    constexpr int64_t kGrantUs = 15'000'000, kFindUs = 10'000'000;

    enum { kConnecting, kAskingForDevices, kFinding, kAskingForReadings, kRunning } stage = kConnecting;

    gx::KeepAlive keepalive;
    gx::Devices devices;
    int subscription = -1;
    int64_t since = esp_timer_get_time();
    while (!ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100))) {
        if (gx_settings_changed(settings_version)) {
            ESP_LOGI(TAG, "New setup, starting over");
            return;
        }
        const int64_t now = esp_timer_get_time();
        const bool granted = subscription >= 0 && granted_id == subscription;  // Negative: not sent.
        if ((stage == kAskingForDevices || stage == kAskingForReadings) && !granted) {
            if (subscription >= 0 && now - since < kGrantUs) {
                continue;
            }
            ESP_LOGW(TAG, "The GX did not accept the subscription");
            return;
        }
        switch (stage) {
        case kConnecting:  // Failure arrives as MQTT_EVENT_DISCONNECTED.
            if (!connected) {
                break;
            }
            ESP_LOGI(TAG, "Connected; looking for devices");
            subscription = subscribe_to_devices(client);
            stage = kAskingForDevices;
            since = now;
            break;
        case kAskingForDevices:
            stage = kFinding;
            since = now;
            [[fallthrough]];
        case kFinding: {
            send_keepalive(client, keepalive);
            const gx::Finder found = found_so_far();
            if (!found.complete() && now - since < kFindUs) {
                break;
            }
            if (!found.heard()) {
                ESP_LOGE(
                    TAG,
                    "The Cerbo is there, but does not answer to this VRM ID. Check the ID in setup.html");
                return;
            }
            devices = found.devices();
            log_devices(found, devices);
            subscription = subscribe_to_readings(client, devices);
            stage = kAskingForReadings;
            since = now;
            break;
        }
        case kAskingForReadings:
            keepalive = {};  // Full request again, for the new subscriptions.
            stage = kRunning;
            [[fallthrough]];
        case kRunning:
            send_pending_writes(client, devices);
            send_keepalive(client, keepalive);
            // Device appeared late, or another battery monitor was selected.
            if (found_so_far().devices() != devices) {
                ESP_LOGW(TAG, "The devices on the Cerbo changed, starting over");
                return;
            }
            break;
        }
    }
}

void run_gx_session(const in6_addr &addr, const gx::Settings &settings, uint32_t settings_version)
{
    char host[INET6_ADDRSTRLEN] = {};
    if (!inet_ntop(AF_INET6, &addr, host, sizeof(host))) {
        ESP_LOGE(TAG, "IPv6 conversion failed");
        return;
    }
    char client_id[24] = {};
    std::snprintf(client_id, sizeof(client_id), "sdc6-%08lx", static_cast<unsigned long>(esp_random()));
    esp_mqtt_client_config_t cfg = {};
    cfg.credentials.client_id = client_id;
    cfg.broker.address.hostname = host;
    cfg.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
    cfg.broker.address.port = 1883;
    // MQTT ping, detects a dead link. Not the GX keepalive, see
    // send_keepalive().
    cfg.session.keepalive = 60;
    // The supervisor reconnects, because the NAT64 prefix may have changed.
    cfg.network.disable_auto_reconnect = true;
    cfg.network.timeout_ms = 5000;
    cfg.buffer.out_size = 3072;  // Fits all topics in one subscribe message.
    connected = false;
    granted_id = -1;
    topics_ready = false;
    finder = {};
    for (auto &d : collecting) {
        d = {};
    }
    std::snprintf(portal, sizeof(portal), "%s", settings.portal);
    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&cfg);
    if (!client) {
        ESP_LOGE(TAG, "MQTT init failed");
        return;
    }
    ulTaskNotifyTake(pdTRUE, 0);
    if (esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, on_event, xTaskGetCurrentTaskHandle()) !=
        ESP_OK) {
        ESP_LOGE(TAG, "Event registration failed");
    } else if (esp_mqtt_client_start(client) != ESP_OK) {
        ESP_LOGE(TAG, "MQTT start failed");
    } else {
#if CONFIG_GX_CONTROLS_LIVE
        ESP_LOGI(TAG, "GX controls are LIVE");
#else
        ESP_LOGW(TAG, "GX controls are in test mode: no commands are sent to the GX");
#endif
        follow(client, settings_version);
        esp_mqtt_client_stop(client);
    }
    esp_mqtt_client_destroy(client);
    topics_ready = false;
    invalidate_all();
}
