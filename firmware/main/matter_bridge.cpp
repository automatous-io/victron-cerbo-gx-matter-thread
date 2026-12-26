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

// matter_bridge.cpp

#include "matter_bridge.h"
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <esp_app_desc.h>
#include <esp_matter_data_model_provider.h>
#include <esp_log.h>
#include <esp_random.h>
#include "board_info.h"
#include "gx_io.h"
#include "nvs.h"

using namespace chip::app::Clusters;
namespace SM = esp_matter;

static const char *TAG = "bridge";
static SM::endpoint_t *aggregator = nullptr;
static char id_base[25] = {};  // 12 random bytes in hex.
// NVS namespace kept from earlier builds: renaming it would lose the saved IDs.
static const char *const kNamespace = "van_power", *const kIdKey = "id_base";

struct Bridged {
    uint16_t endpoint;
    gx::Source source;
    const char *product;
};

static Bridged bridged[8] = {};
static int bridged_count = 0;
static gx::Details known[gx::kSourceCount];  // Last reported to Home, saved in NVS.
static const char *const kDetailsKey = "details";

// Base for the unique ID of each bridged device. Must survive a restart. Erased
// on a pairing reset, so a new pairing starts with new devices.
static esp_err_t load_id_base()
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    size_t size = sizeof(id_base);
    err = nvs_get_str(nvs, kIdKey, id_base, &size);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        uint8_t random[12];
        esp_fill_random(random, sizeof(random));
        for (size_t i = 0; i < sizeof(random); ++i) {
            std::snprintf(id_base + 2 * i, 3, "%02x", random[i]);
        }
        err = nvs_set_str(nvs, kIdKey, id_base);
        if (err == ESP_OK) {
            err = nvs_commit(nvs);
        }
    }
    nvs_close(nvs);
    return err == ESP_OK && std::strlen(id_base) == sizeof(id_base) - 1 ? ESP_OK : ESP_FAIL;
}

static void load_details()
{
    nvs_handle_t nvs;
    if (nvs_open(kNamespace, NVS_READONLY, &nvs) != ESP_OK) {
        return;
    }
    size_t size = sizeof(known);
    if (nvs_get_blob(nvs, kDetailsKey, known, &size) != ESP_OK || size != sizeof(known)) {
        for (auto &d : known) {
            d = {};
        }
    }
    nvs_close(nvs);
    for (auto &d : known) {
        d.model[sizeof(d.model) - 1] = d.serial[sizeof(d.serial) - 1] = d.firmware[sizeof(d.firmware) - 1] =
            '\0';
    }
}

static void save_details()
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_blob(nvs, kDetailsKey, known, sizeof(known));
        if (err == ESP_OK) {
            err = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Saving the device details failed: %d", err);
    }
}

// Strings for one bridged device, with fallbacks for what the GX did not send.
struct Texts {
    char model[33];
    char serial[33];
    char firmware[33];
};

static Texts texts_for(const Bridged &b)
{
    Texts t = {};
    const gx::Details d = b.source == gx::Source::kNone ? gx::Details{} : known[static_cast<int>(b.source)];
    strlcpy(t.model, d.model[0] ? d.model : b.product, sizeof(t.model));
    if (d.serial[0]) {
        strlcpy(t.serial, d.serial, sizeof(t.serial));
    } else {
        std::snprintf(t.serial, sizeof(t.serial), "%s-%u", board_serial(),
                      static_cast<unsigned>(b.endpoint));  // Bridge serial and endpoint.
    }
    strlcpy(t.firmware,
            b.source == gx::Source::kNone ? esp_app_get_description()->version
            : d.firmware[0]               ? d.firmware
                                          : "Unknown",
            sizeof(t.firmware));
    return t;
}

// Not attribute::update(): it prints the string, and serial numbers stay out of
// the log.
static void set_text(uint16_t endpoint, uint32_t attribute, char *text)
{
    auto value = esp_matter_char_str(text, std::strlen(text));
    const esp_err_t err =
        SM::attribute::set_val(endpoint, BridgedDeviceBasicInformation::Id, attribute, &value, false);
    // Also raises the data version. Otherwise Home may keep the old string.
    if (err == ESP_OK) {
        SM::data_model::provider::get_instance().ReportAttributeChanged(
            chip::app::AttributePathParams(endpoint, BridgedDeviceBasicInformation::Id, attribute));
    } else if (err != ESP_ERR_NOT_FINISHED) {
        ESP_LOGE(TAG, "Device %u: detail %lu failed: %d", static_cast<unsigned>(endpoint),
                 static_cast<unsigned long>(attribute), err);  // NOT_FINISHED: no change.
    }
}

void sync_bridge_details()
{
    bool changed = false;
    for (int s = 0; s < gx::kSourceCount; ++s) {
        gx::Details now;
        if (!read_gx_details(static_cast<gx::Source>(s), &now) || now == known[s]) {
            continue;
        }
        known[s] = now;
        changed = true;
        ESP_LOGI(TAG, "Read from the Cerbo: %s, firmware %s, serial number %s", now.model,
                 now.firmware[0] ? now.firmware : "unknown", now.serial[0] ? "known" : "unknown");
        for (int i = 0; i < bridged_count; ++i) {
            if (bridged[i].source != static_cast<gx::Source>(s)) {
                continue;
            }
            Texts t = texts_for(bridged[i]);
            set_text(bridged[i].endpoint, BridgedDeviceBasicInformation::Attributes::ProductName::Id,
                     t.model);
            set_text(bridged[i].endpoint, BridgedDeviceBasicInformation::Attributes::SerialNumber::Id,
                     t.serial);
            set_text(bridged[i].endpoint,
                     BridgedDeviceBasicInformation::Attributes::SoftwareVersionString::Id, t.firmware);
        }
    }
    if (changed) {
        save_details();
    }
}

esp_err_t create_bridge(SM::node_t *node)
{
    if (load_id_base() != ESP_OK) {
        ESP_LOGE(TAG, "No device identity");
        return ESP_FAIL;
    }
    load_details();
    SM::endpoint::aggregator::config_t config;
    aggregator = SM::endpoint::aggregator::create(node, &config, SM::ENDPOINT_FLAG_NONE, nullptr);
    return aggregator ? ESP_OK : ESP_FAIL;
}

esp_err_t make_bridged(SM::endpoint_t *endpoint, const char *name, const char *product, gx::Source source)
{
    namespace Info = SM::cluster::bridged_device_basic_information;
    if (!endpoint || !aggregator || bridged_count == sizeof(bridged) / sizeof(bridged[0])) {
        return ESP_FAIL;
    }
    const uint16_t id = SM::endpoint::get_id(endpoint);
    SM::endpoint::bridged_node::config_t config;
    config.bridged_device_basic_information.reachable = true;
    std::snprintf(config.bridged_device_basic_information.unique_id,
                  sizeof(config.bridged_device_basic_information.unique_id), "%s%02u", id_base,
                  static_cast<unsigned>(id));
    if (SM::endpoint::bridged_node::add(endpoint, &config) != ESP_OK) {
        return ESP_FAIL;
    }
    auto *cluster = SM::cluster::get(endpoint, BridgedDeviceBasicInformation::Id);
    if (!cluster) {
        return ESP_FAIL;
    }
    bridged[bridged_count] = {id, source, product};
    Texts t = texts_for(bridged[bridged_count++]);
    char label[33] = {}, vendor[33] = {};
    strlcpy(label, name, sizeof(label));
    strlcpy(vendor, source == gx::Source::kNone ? kBoardMaker : "Victron Energy", sizeof(vendor));
    if (!Info::attribute::create_node_label(cluster, label, std::strlen(label))) {
        return ESP_FAIL;
    }
    if (!Info::attribute::create_product_name(cluster, t.model, std::strlen(t.model))) {
        return ESP_FAIL;
    }
    if (!Info::attribute::create_vendor_name(cluster, vendor, std::strlen(vendor))) {
        return ESP_FAIL;
    }
    if (!Info::attribute::create_serial_number(cluster, t.serial, std::strlen(t.serial))) {
        return ESP_FAIL;
    }
    if (!Info::attribute::create_software_version_string(cluster, t.firmware, std::strlen(t.firmware))) {
        return ESP_FAIL;
    }
    if (SM::endpoint::set_parent_endpoint(endpoint, aggregator) != ESP_OK) {
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "%s is bridged device %u", name, static_cast<unsigned>(id));
    return ESP_OK;
}

esp_err_t reset_pairing()
{
    if (!SM::is_started()) {
        return ESP_ERR_INVALID_STATE;
    }
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &nvs);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_erase_key(nvs, kIdKey);  // See load_id_base().
    if (err == ESP_OK) {
        err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    return err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND
               ? SM::factory_reset()
               : err;  // Clears Matter and Thread data only.
}
