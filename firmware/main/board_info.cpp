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

// board_info.cpp

#include "board_info.h"
#include <cstdio>
#include <esp_mac.h>
#include <esp_matter_providers.h>
#include <platform/ConfigurationManager.h>
#include <platform/ESP32/ESP32Config.h>
#include <platform/internal/GenericDeviceInstanceInfoProvider.ipp>

using namespace chip;
namespace SM = esp_matter;

static_assert(sizeof(kBoardMaker) <= 33 && sizeof(kBoardModel) <= 33 && sizeof(kBoardHardware) <= 65);

const char *board_serial()
{
    static char serial[16] = {};
    uint8_t mac[8] = {};
    if (!serial[0] && esp_read_mac(mac, ESP_MAC_BASE) == ESP_OK) {
        std::snprintf(serial, sizeof(serial), "CGX-%02X%02X%02X", mac[3], mac[4], mac[5]);
    }
    return serial;
}

// Everything not overridden here comes from the SDK provider, including the
// vendor and product ID. Both must match the test certificate. The product ID
// is set in sdkconfig.defaults.

using Base = DeviceLayer::Internal::GenericDeviceInstanceInfoProvider<DeviceLayer::Internal::ESP32Config>;

class BoardInfo : public Base {
public:
    BoardInfo() : Base(DeviceLayer::ConfigurationManagerImpl::GetDefaultInstance()) {}

    CHIP_ERROR GetVendorName(char *buf, size_t size) override { return copy(kBoardMaker, buf, size); }

    CHIP_ERROR GetProductName(char *buf, size_t size) override { return copy(kBoardModel, buf, size); }

    CHIP_ERROR GetProductLabel(char *buf, size_t size) override { return copy(kBoardModel, buf, size); }

    CHIP_ERROR GetSerialNumber(char *buf, size_t size) override { return copy(board_serial(), buf, size); }

    CHIP_ERROR GetHardwareVersion(uint16_t &version) override
    {
        version = 1;
        return CHIP_NO_ERROR;
    }

    CHIP_ERROR GetHardwareVersionString(char *buf, size_t size) override
    {
        return copy(kBoardHardware, buf, size);
    }

private:
    static CHIP_ERROR copy(const char *text, char *buf, size_t size)
    {
        return strlcpy(buf, text, size) < size ? CHIP_NO_ERROR : CHIP_ERROR_BUFFER_TOO_SMALL;
    }
};

esp_err_t set_board_info(SM::node_t *node)
{
    static BoardInfo info;
    SM::set_custom_device_instance_info_provider(&info);
    // Optional attributes, not created by default.
    auto *root = SM::endpoint::get(node, 0);
    auto *cluster = root ? SM::cluster::get(root, app::Clusters::BasicInformation::Id) : nullptr;
    if (!cluster || !board_serial()[0]) {
        return ESP_FAIL;
    }
    namespace Attribute = SM::cluster::basic_information::attribute;
    return Attribute::create_serial_number(cluster, nullptr, 0) &&
                   Attribute::create_product_label(cluster, nullptr, 0)
               ? ESP_OK
               : ESP_FAIL;
}
