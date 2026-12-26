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

// power_sensors.cpp
//
// Power, energy and battery measurements for Apple Home. Read-only.

#include <esp_matter.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <app/clusters/power-source-server/power-source-server.h>
#include <app/clusters/power-topology-server/power-topology-server.h>
#include <app/clusters/electrical-energy-measurement-server/CodegenIntegration.h>
#include <app/reporting/reporting.h>
#include <platform/CHIPDeviceLayer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "battery_tile.h"
#include "gx_io.h"
#include "gx_readings.h"
#include "power_measurement_delegate.h"
#include "matter_bridge.h"
#include "power_controls.h"
#include "power_sensors.h"

using namespace chip;
using namespace chip::app::Clusters;
namespace EPM = chip::app::Clusters::ElectricalPowerMeasurement;
namespace PT = chip::app::Clusters::PowerTopology;
namespace EEM = chip::app::Clusters::ElectricalEnergyMeasurement;
namespace DM = chip::app::DataModel;
namespace SM = esp_matter;

static const char *TAG = "sensors";

// Required by the cluster. Tree topology has no endpoint list.
class Topology : public PT::Delegate {
public:
    EndpointId id = kInvalidEndpointId;

    CHIP_ERROR GetAvailableEndpointAtIndex(size_t index, EndpointId &out) override
    {
        (void)index;
        (void)out;
        return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
    }

    CHIP_ERROR GetActiveEndpointAtIndex(size_t index, EndpointId &out) override
    {
        return GetAvailableEndpointAtIndex(index, out);
    }
};

// The battery is DC, but known working setups in Apple Home's Energy section
// report AC. DC is untested.
static constexpr bool kReportAsAc = true;

class BatteryPower : public EPM::PowerMeasurementDelegate {
public:
    EPM::PowerModeEnum GetPowerMode() override
    {
        return kReportAsAc ? EPM::PowerModeEnum::kAc : EPM::PowerModeEnum::kDc;
    }

    uint8_t GetNumberOfMeasurementTypes() override { return 2; }

    DM::Nullable<int64_t> GetVoltage() override
    {
        int64_t mv;
        return read_gx_voltage_mv(&mv) ? DM::MakeNullable<int64_t>(mv) : DM::Nullable<int64_t>();
    }

    DM::Nullable<int64_t> GetActivePower() override
    {
        int64_t mw;
        return read_gx_power_mw(&mw) ? DM::MakeNullable<int64_t>(mw) : DM::Nullable<int64_t>();
    }

    CHIP_ERROR StartAccuracyRead() override { return CHIP_NO_ERROR; }

    CHIP_ERROR EndAccuracyRead() override { return CHIP_NO_ERROR; }

    CHIP_ERROR GetAccuracyByIndex(uint8_t index, EPM::Structs::MeasurementAccuracyStruct::Type &out) override;
};

static constexpr int64_t kMaxPowerMw = int64_t{gx::kMaxAbsWatts} * 1000;
static constexpr int64_t kMaxVoltageMv = int64_t{gx::kMaxVolts} * 1000;
// BMV-712 datasheet: 0.3% voltage, 0.4% current. Power and energy use the sum.
// Units are 0.01%.
static constexpr Percent100ths kVoltageError = 30;
static constexpr Percent100ths kPowerError = 70;

CHIP_ERROR BatteryPower::GetAccuracyByIndex(uint8_t index, EPM::Structs::MeasurementAccuracyStruct::Type &out)
{
    using Range = EPM::Structs::MeasurementAccuracyRangeStruct::Type;
    static const Range power_range[] = {[] {
        Range r{};
        r.rangeMin = -kMaxPowerMw;
        r.rangeMax = kMaxPowerMw;
        r.percentMax = MakeOptional(kPowerError);
        return r;
    }()};
    static const Range voltage_range[] = {[] {
        Range r{};
        r.rangeMin = 0;
        r.rangeMax = kMaxVoltageMv;
        r.percentMax = MakeOptional(kVoltageError);
        return r;
    }()};
    if (index > 1) {
        return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
    }
    const bool is_power = index == 0;
    out = {};
    out.measurementType =
        is_power ? decltype(out.measurementType)::kActivePower : decltype(out.measurementType)::kVoltage;
    out.measured = false;
    out.minMeasuredValue = is_power ? -kMaxPowerMw : 0;
    out.maxMeasuredValue = is_power ? kMaxPowerMw : kMaxVoltageMv;
    out.accuracyRanges = DM::List<const Range>(is_power ? power_range : voltage_range, 1);
    return CHIP_NO_ERROR;
}

// Matter counts production as negative. Positive here, so Home reads "Solar 135
// W". Home's total follows Total use, so solar is not added as a load.
static constexpr int kSolarSign = 1;
static constexpr int64_t kMaxSolarMw = int64_t{gx::kMaxSolarWatts} * 1000;
static constexpr Percent100ths kSolarError = 200;  // Estimate, no MPPT figure found.
static constexpr int64_t kMaxAcMw = int64_t{gx::kMaxAcWatts} * 1000;
static constexpr Percent100ths kAcError = 500;  // Estimate, no MultiPlus figure found.

// Power only, from one GX reading.
class SinglePower : public BatteryPower {
public:
    SinglePower(bool (*read)(int64_t *), int sign, int64_t max_mw, Percent100ths error)
        : read_(read), sign_(sign), max_mw_(max_mw)
    {
        range_[0].rangeMin = -max_mw;
        range_[0].rangeMax = max_mw;
        range_[0].percentMax = MakeOptional(error);
    }

    uint8_t GetNumberOfMeasurementTypes() override { return 1; }

    DM::Nullable<int64_t> GetVoltage() override { return DM::Nullable<int64_t>(); }

    DM::Nullable<int64_t> GetActivePower() override
    {
        int64_t mw;
        return read_(&mw) ? DM::MakeNullable<int64_t>(sign_ * mw) : DM::Nullable<int64_t>();
    }

    CHIP_ERROR GetAccuracyByIndex(uint8_t index, EPM::Structs::MeasurementAccuracyStruct::Type &out) override
    {
        if (index != 0) {
            return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
        }
        out = {};
        out.measurementType = decltype(out.measurementType)::kActivePower;
        out.measured = false;
        out.minMeasuredValue = -max_mw_;
        out.maxMeasuredValue = max_mw_;
        out.accuracyRanges = DM::List<const EPM::Structs::MeasurementAccuracyRangeStruct::Type>(range_, 1);
        return CHIP_NO_ERROR;
    }

private:
    bool (*read_)(int64_t *);
    int sign_;
    int64_t max_mw_;
    EPM::Structs::MeasurementAccuracyRangeStruct::Type range_[1] = {};
};

static constexpr int64_t kMaxTotalMw = int64_t{gx::kMaxTotalWatts} * 1000;

static bool read_total_use_mw(int64_t *out)
{
    int64_t solar_mw = 0, shore_mw = 0, battery_mw = 0;
    if (!read_gx_power_mw(&battery_mw) ||
        !gx::value_or_absent(read_gx_solar_mw(&solar_mw), gx_device_absent(gx::Source::kSolar), &solar_mw) ||
        !gx::value_or_absent(read_gx_shore_mw(&shore_mw), gx_device_absent(gx::Source::kVebus), &shore_mw)) {
        return false;
    }
    *out = gx::total_use_mw(solar_mw, shore_mw, battery_mw);
    return true;
}

static Topology topology, solar_topology, inverter_topology, shore_topology, total_topology;
static BatteryPower power;
static SinglePower solar(read_gx_solar_mw, kSolarSign, kMaxSolarMw, kSolarError);
static SinglePower inverter(read_gx_ac_out_mw, 1, kMaxAcMw, kAcError);
static SinglePower shore(read_gx_shore_mw, 1, kMaxAcMw, kAcError);
static SinglePower total_use(read_total_use_mw, 1, kMaxTotalMw, kAcError);

// Adds the Electrical Sensor device type and its measurements to an endpoint.
static esp_err_t attach_sensor(SM::endpoint_t *endpoint, Topology &topology, BatteryPower &power,
                               bool has_voltage, bool has_energy)
{
    SM::endpoint::electrical_sensor::config_t config;
    config.power_topology.feature_flags = SM::cluster::power_topology::feature::tree_topology::get_id();
    config.power_topology.delegate = &topology;
    auto &epm = config.with_electrical_power_measurement();
    epm.feature_flags =
        kReportAsAc ? SM::cluster::electrical_power_measurement::feature::alternating_current::get_id()
                    : SM::cluster::electrical_power_measurement::feature::direct_current::get_id();
    epm.delegate = &power;
    if (has_energy) {
        auto &eem = config.with_electrical_energy_measurement();
        eem.feature_flags = SM::cluster::electrical_energy_measurement::feature::imported_energy::get_id() |
                            SM::cluster::electrical_energy_measurement::feature::exported_energy::get_id() |
                            SM::cluster::electrical_energy_measurement::feature::cumulative_energy::get_id();
    }
    if (!endpoint || SM::endpoint::electrical_sensor::add(endpoint, &config) != ESP_OK) {
        return ESP_FAIL;
    }
    topology.id = SM::endpoint::get_id(endpoint);
    if (!SM::cluster::get(endpoint, PT::Id) || (has_energy && !SM::cluster::get(endpoint, EEM::Id))) {
        return ESP_FAIL;
    }
    auto *cluster = SM::cluster::get(endpoint, EPM::Id);
    if (!cluster) {
        return ESP_FAIL;
    }
    if (has_voltage &&
        !SM::cluster::electrical_power_measurement::attribute::create_voltage(cluster, nullable<int64_t>())) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

// Solar and Battery are Electrical Sensors. Total use is also an Electrical
// Meter, which Home uses for "All Home". No tile, no button.
static esp_err_t create_sensor(SM::node_t *node, const char *name, const char *product, gx::Source source,
                               bool whole_system, Topology &topology, BatteryPower &power, bool has_voltage)
{
    auto *endpoint = SM::endpoint::create(node, SM::ENDPOINT_FLAG_BRIDGE, nullptr);
    if (!endpoint) {
        return ESP_FAIL;
    }
    SM::cluster::descriptor::config_t descriptor;
    if (!SM::cluster::descriptor::create(endpoint, &descriptor, SM::CLUSTER_FLAG_SERVER)) {
        return ESP_FAIL;
    }
    // Listed before Electrical Sensor, as in homebridge-span-matter.
    if (whole_system &&
        SM::endpoint::add_device_type(endpoint, SM::endpoint::electrical_meter::get_device_type_id(),
                                      SM::endpoint::electrical_meter::get_device_type_version()) != ESP_OK) {
        return ESP_FAIL;
    }
    if (attach_sensor(endpoint, topology, power, has_voltage, true) != ESP_OK) {
        return ESP_FAIL;
    }
    return make_bridged(endpoint, name, product, source);
}

esp_err_t create_power_sensors(SM::node_t *node)
{
    if (create_sensor(node, "Solar", "Solar charger", gx::Source::kSolar, false, solar_topology, solar,
                      false) != ESP_OK) {
        return ESP_FAIL;
    }
    if (create_sensor(node, "Battery", "Battery monitor", gx::Source::kBattery, false, topology, power,
                      true) != ESP_OK) {
        return ESP_FAIL;
    }
    if (create_sensor(node, "Total use", "Calculated total", gx::Source::kNone, true, total_topology, total_use,
                      false) != ESP_OK) {
        return ESP_FAIL;
    }
    return create_battery_tile(node);
}

esp_err_t create_inverter_sensor(SM::endpoint_t *endpoint)
{
    return attach_sensor(endpoint, inverter_topology, inverter, false, false);
}

esp_err_t create_shore_sensor(SM::endpoint_t *endpoint)
{
    return attach_sensor(endpoint, shore_topology, shore, false, false);
}

// The battery as a Matter Power Source. On the Inverter outlet, because Home
// shows a sensor with a battery level as "Not Supported".
static EndpointId battery_endpoint = kInvalidEndpointId;

esp_err_t create_battery_source(SM::endpoint_t *endpoint)
{
    namespace PS = SM::cluster::power_source;
    if (!endpoint) {
        return ESP_FAIL;
    }
    battery_endpoint = SM::endpoint::get_id(endpoint);
    SM::endpoint::power_source::config_t config;
    config.power_source.status = static_cast<uint8_t>(PowerSource::PowerSourceStatusEnum::kActive);
    strlcpy(config.power_source.description, "Battery", sizeof(config.power_source.description));
    config.power_source.feature_flags = PS::feature::battery::get_id();
    config.power_source.features.battery.bat_replaceability =
        static_cast<uint8_t>(PowerSource::BatReplaceabilityEnum::kNotReplaceable);
    if (SM::endpoint::power_source::add(endpoint, &config) != ESP_OK) {
        return ESP_FAIL;
    }
    auto *cluster = SM::cluster::get(endpoint, PowerSource::Id);
    if (!cluster) {
        return ESP_FAIL;
    }
    if (!PS::attribute::create_bat_percent_remaining(cluster, nullable<uint8_t>(), 0, 200)) {
        return ESP_FAIL;
    }
    if (!PS::attribute::create_bat_voltage(cluster, nullable<uint32_t>(), 0,
                                           static_cast<uint32_t>(kMaxVoltageMv))) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

static CHIP_ERROR set_energy_accuracy(EndpointId endpoint, Percent100ths error)
{
    // The cluster copies the range.
    const EEM::Structs::MeasurementAccuracyRangeStruct::Type range[] = {[error] {
        EEM::Structs::MeasurementAccuracyRangeStruct::Type r{};
        r.rangeMin = 0;
        r.rangeMax = int64_t{gx::kMaxKwh} * 1000000;
        r.percentMax = MakeOptional(error);
        return r;
    }()};
    EEM::Structs::MeasurementAccuracyStruct::Type accuracy{};
    accuracy.measurementType = decltype(accuracy.measurementType)::kElectricalEnergy;
    accuracy.measured = true;
    accuracy.minMeasuredValue = range[0].rangeMin;
    accuracy.maxMeasuredValue = range[0].rangeMax;
    accuracy.accuracyRanges = DM::List<const EEM::Structs::MeasurementAccuracyRangeStruct::Type>(range, 1);
    return EEM::SetMeasurementAccuracy(endpoint, accuracy);
}

static DM::Nullable<EEM::Structs::EnergyMeasurementStruct::Type>
energy_total(const DM::Nullable<int64_t> &mwh)
{
    DM::Nullable<EEM::Structs::EnergyMeasurementStruct::Type> out;
    if (mwh.IsNull()) {
        return out;
    }
    EEM::Structs::EnergyMeasurementStruct::Type e{};
    e.energy = mwh.Value();
    e.endSystime = MakeOptional(static_cast<uint64_t>(System::SystemClock().GetMonotonicTimestamp().count()));
    out.SetNonNull(e);
    return out;
}

// Lifetime counters of the battery monitor: charged is imported, discharged is
// exported. The last totals stay valid when the GX goes quiet.
static void report_energy()
{
    static bool accuracy_set = false;
    static DM::Nullable<int64_t> charged, discharged;
    if (!accuracy_set) {
        const CHIP_ERROR err = set_energy_accuracy(topology.id, kPowerError);
        if (err != CHIP_NO_ERROR) {
            ESP_LOGE(TAG, "Accuracy setup failed: %" CHIP_ERROR_FORMAT, err.Format());
        }
        accuracy_set = true;
    }
    const auto old_charged = charged, old_discharged = discharged;
    int64_t mwh = 0;
    if (read_gx_charged_mwh(&mwh)) {
        charged.SetNonNull(mwh);
    }
    if (read_gx_discharged_mwh(&mwh)) {
        discharged.SetNonNull(mwh);
    }
    if (charged == old_charged && discharged == old_discharged) {
        return;
    }
    if (!EEM::NotifyCumulativeEnergyMeasured(topology.id, energy_total(charged), energy_total(discharged))) {
        ESP_LOGE(TAG, "Energy update failed");
    } else {
        ESP_LOGI(TAG, "Battery totals sent to Matter");
    }
}

// Lifetime solar yield, as exported energy.
static void report_solar_energy()
{
    static bool accuracy_set = false;
    static DM::Nullable<int64_t> produced;
    if (!accuracy_set) {
        const CHIP_ERROR err = set_energy_accuracy(solar_topology.id, kSolarError);
        if (err != CHIP_NO_ERROR) {
            ESP_LOGE(TAG, "Accuracy setup failed: %" CHIP_ERROR_FORMAT, err.Format());
        }
        accuracy_set = true;
    }
    int64_t mwh = 0;
    if (!read_gx_solar_yield_mwh(&mwh) || (!produced.IsNull() && produced.Value() == mwh)) {
        return;
    }
    produced.SetNonNull(mwh);
    if (!EEM::NotifyCumulativeEnergyMeasured(solar_topology.id, energy_total(DM::MakeNullable<int64_t>(0)),
                                             energy_total(produced))) {
        ESP_LOGE(TAG, "Energy update failed");
    } else {
        ESP_LOGI(TAG, "Solar total sent to Matter");
    }
}

// The GX has no counter for total use, so it is integrated here once a second.
// Only saved totals are reported: a power cut loses up to 5 minutes, but the
// total never goes backwards.
static void report_total_energy()
{
    constexpr unsigned kSaveEvery = 300;
    // NVS namespace kept from earlier builds, so the saved total stays.
    static const char *const kNamespace = "van_power", *const kKey = "used_mwh";
    static gx::EnergyMeter meter;
    static int64_t reported = -1;
    static unsigned ticks = 0;
    nvs_handle_t nvs;
    if (ticks == 0) {
        uint64_t saved = 0;
        if (nvs_open(kNamespace, NVS_READONLY, &nvs) == ESP_OK) {
            if (nvs_get_u64(nvs, kKey, &saved) != ESP_OK) {
                saved = 0;
            }
            nvs_close(nvs);
        }
        meter.restore(static_cast<int64_t>(saved));
        const CHIP_ERROR err = set_energy_accuracy(total_topology.id, kAcError);
        if (err != CHIP_NO_ERROR) {
            ESP_LOGE(TAG, "Accuracy setup failed: %" CHIP_ERROR_FORMAT, err.Format());
        }
    }
    int64_t mw = 0;
    const bool known = read_total_use_mw(&mw);
    meter.add(known, mw, esp_timer_get_time());
    if (ticks++ % kSaveEvery != 0 || meter.mwh() == reported) {
        return;
    }
    const int64_t total = meter.mwh();
    if (reported >= 0) {
        esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &nvs);
        if (err == ESP_OK) {
            err = nvs_set_u64(nvs, kKey, static_cast<uint64_t>(total));
            if (err == ESP_OK) {
                err = nvs_commit(nvs);
            }
            nvs_close(nvs);
        }
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Saving the total failed: %d", err);
            return;
        }
    }
    reported = total;
    if (!EEM::NotifyCumulativeEnergyMeasured(total_topology.id, energy_total(DM::MakeNullable<int64_t>(total)),
                                             energy_total(DM::MakeNullable<int64_t>(0)))) {
        ESP_LOGE(TAG, "Energy update failed");
    } else {
        ESP_LOGI(TAG, "Total use %.3f kWh, using %.1f W", total / 1e6, known ? mw / 1e3 : 0.0);
    }
}

// Runs on the Matter work queue. Reports changes, including expiry to null.
static void report_battery()
{
    static DM::Nullable<int64_t> last_voltage, last_soc;
    static bool first = true;
    const auto voltage = power.GetVoltage();
    if (first) {
        // Needs a running server. The battery supplies the Inverter endpoint.
        EndpointId covers[] = {battery_endpoint};
        const CHIP_ERROR err =
            PowerSourceServer::Instance().SetEndpointList(battery_endpoint, Span<EndpointId>(covers));
        if (err != CHIP_NO_ERROR) {
            ESP_LOGE(TAG, "Endpoint list failed: %" CHIP_ERROR_FORMAT, err.Format());
        }
    }
    int64_t half_percent = 0;
    const bool soc_known = read_gx_soc_half_percent(&half_percent);
    const auto soc = soc_known ? DM::MakeNullable<int64_t>(half_percent) : DM::Nullable<int64_t>();
    if (first || voltage != last_voltage) {
        last_voltage = voltage;
        MatterReportingAttributeChangeCallback(topology.id, EPM::Id, EPM::Attributes::Voltage::Id);
        auto value = esp_matter_nullable_uint32(
            voltage.IsNull() ? nullable<uint32_t>()
                             : nullable<uint32_t>(static_cast<uint32_t>(voltage.Value())));
        if (SM::attribute::update(battery_endpoint, PowerSource::Id, PowerSource::Attributes::BatVoltage::Id,
                                  &value) != ESP_OK) {
            ESP_LOGE(TAG, "Voltage update failed");
        }
    }
    if (first || soc != last_soc) {
        last_soc = soc;
        auto value = esp_matter_nullable_uint8(
            soc_known ? nullable<uint8_t>(static_cast<uint8_t>(half_percent)) : nullable<uint8_t>());
        if (SM::attribute::update(battery_endpoint, PowerSource::Id,
                                  PowerSource::Attributes::BatPercentRemaining::Id, &value) != ESP_OK) {
            ESP_LOGE(TAG, "Level update failed");
        }
        auto level = esp_matter_enum8(gx::charge_level(soc_known, half_percent));
        if (SM::attribute::update(battery_endpoint, PowerSource::Id,
                                  PowerSource::Attributes::BatChargeLevel::Id, &level) != ESP_OK) {
            ESP_LOGE(TAG, "Charge level update failed");
        }
    }
    first = false;
}

static void report_work(intptr_t)
{
    // Tiles every second. Energy sensors every 5 s, to spare the home hub.
    struct Source {
        Topology &topology;
        BatteryPower &power;
        unsigned every;
        DM::Nullable<int64_t> last;
    };

    static Source sources[] = {{inverter_topology, inverter, 1, {}},
                               {shore_topology, shore, 1, {}},
                               {solar_topology, solar, 5, {}},
                               {topology, power, 5, {}},
                               {total_topology, total_use, 5, {}}};
    static unsigned ticks = 0;
    for (auto &source : sources) {
        if (ticks % source.every != 0) {
            continue;
        }
        const auto now = source.power.GetActivePower();
        if (source.last == now) {
            continue;
        }
        source.last = now;
        MatterReportingAttributeChangeCallback(source.topology.id, EPM::Id, EPM::Attributes::ActivePower::Id);
    }
    sync_power_controls();
    sync_battery_tile();
    sync_bridge_details();
    report_total_energy();
    // Every 10 s, to keep Thread traffic low.
    if (ticks++ % 10 == 0) {
        report_battery();
        report_energy();
        report_solar_energy();
    }
}

static void report_task(void *)
{
    for (;;) {
        if (chip::DeviceLayer::PlatformMgr().ScheduleWork(report_work, 0) != CHIP_NO_ERROR) {
            ESP_LOGE(TAG, "ScheduleWork failed");
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

esp_err_t start_power_reporting()
{
    if (total_topology.id == kInvalidEndpointId) {
        return ESP_FAIL;
    }
    return xTaskCreate(report_task, "energy_report", 3072, nullptr, 4, nullptr) == pdPASS ? ESP_OK : ESP_FAIL;
}
