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

// antenna.cpp

#include "antenna.h"

#include <driver/gpio.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char *TAG = "antenna";

// GPIO3 powers the RF switch when driven LOW.
#define RF_SWITCH_ENABLE_GPIO  GPIO_NUM_3

// GPIO14 selects which antenna the RF switch routes to:
//   LOW  - built-in ceramic antenna
//   HIGH - external U.FL antenna. Only with one attached.
#define ANTENNA_SELECT_GPIO    GPIO_NUM_14

// Settle delay between enabling the switch and selecting the antenna.
// Matches the 100 ms delay in the Seeed Arduino example.
#define ANTENNA_SETTLE_MS      100

esp_err_t antenna_init()
{
    gpio_config_t io = {};
    io.pin_bit_mask = (1ULL << RF_SWITCH_ENABLE_GPIO) | (1ULL << ANTENNA_SELECT_GPIO);
    io.mode = GPIO_MODE_OUTPUT;

    esp_err_t err = gpio_config(&io);
    if (err == ESP_OK) {
        err = gpio_set_level(RF_SWITCH_ENABLE_GPIO, 0);
    }
    if (err == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(ANTENNA_SETTLE_MS));
        err = gpio_set_level(ANTENNA_SELECT_GPIO, 0);
    }

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "RF switch on, onboard antenna selected");
    } else {
        ESP_LOGE(TAG, "RF switch setup failed: %d", err);
    }
    return err;
}
