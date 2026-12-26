/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

// power_measurement_delegate.cpp

#include "esp_log.h"

#include "power_measurement_delegate.h"

namespace chip {
namespace app {
namespace Clusters {
namespace ElectricalPowerMeasurement {

PowerModeEnum PowerMeasurementDelegate::GetPowerMode()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return PowerModeEnum::kUnknown;
}

uint8_t PowerMeasurementDelegate::GetNumberOfMeasurementTypes()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return 0;
}

CHIP_ERROR PowerMeasurementDelegate::StartAccuracyRead()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_NO_ERROR;
}

CHIP_ERROR PowerMeasurementDelegate::GetAccuracyByIndex(uint8_t index, Structs::MeasurementAccuracyStruct::Type  &accuracy)
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
}

CHIP_ERROR PowerMeasurementDelegate::EndAccuracyRead()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_NO_ERROR;
}

CHIP_ERROR PowerMeasurementDelegate::StartRangesRead()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_NO_ERROR;
}

CHIP_ERROR PowerMeasurementDelegate::GetRangeByIndex(uint8_t index, Structs::MeasurementRangeStruct::Type  &range)
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
}

CHIP_ERROR PowerMeasurementDelegate::EndRangesRead()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_NO_ERROR;
}

CHIP_ERROR PowerMeasurementDelegate::StartHarmonicCurrentsRead()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_NO_ERROR;
}

CHIP_ERROR PowerMeasurementDelegate::GetHarmonicCurrentsByIndex(uint8_t index, Structs::HarmonicMeasurementStruct::Type  &harmonic)
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
}

CHIP_ERROR PowerMeasurementDelegate::EndHarmonicCurrentsRead()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_NO_ERROR;
}

CHIP_ERROR PowerMeasurementDelegate::StartHarmonicPhasesRead()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_NO_ERROR;
}

CHIP_ERROR PowerMeasurementDelegate::GetHarmonicPhasesByIndex(uint8_t index, Structs::HarmonicMeasurementStruct::Type  &harmonic)
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
}

CHIP_ERROR PowerMeasurementDelegate::EndHarmonicPhasesRead()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return CHIP_NO_ERROR;
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetVoltage()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetActiveCurrent()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetReactiveCurrent()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetApparentCurrent()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetActivePower()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetReactivePower()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetApparentPower()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetRMSVoltage()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetRMSCurrent()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetRMSPower()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetFrequency()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetPowerFactor()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

DataModel::Nullable<int64_t> PowerMeasurementDelegate::GetNeutralCurrent()
{
    ESP_LOGE(LOG_TAG, "%s is not implemented", __func__);
    return DataModel::Nullable<int64_t>();
}

} // namespace ElectricalPowerMeasurement
} // namespace Clusters
} // namespace app
} // namespace chip
