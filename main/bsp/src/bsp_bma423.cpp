#include "bsp_bma423.h"

#include <cstddef>
#include <cstdio>
#include <cstring>

#include <driver/gpio.h>
#include <esp_log.h>
#include <esp_rom_sys.h>

#include "bsp_board.h"
#include "bsp_bus_i2c.h"

extern "C" {
#include "bma4.h"
#include "bma423.h"
extern const uint8_t bma423_config_file[];
}

namespace twatch::bsp {
void bma423_log_debug_dump(const char* reason);
}

namespace {

constexpr char kLogTag[] = "bsp_bma423";

constexpr uint8_t kDeviceAddress = 0x19U;
constexpr uint8_t kRegStatus = 0x03U;
constexpr uint8_t kRegIntStatus0 = 0x1CU;
constexpr uint8_t kRegStepCountOut0 = 0x1EU;
constexpr uint8_t kRegInt1IoCtrl = 0x53U;
constexpr uint8_t kRegInterruptLatch = 0x55U;
constexpr uint8_t kRegIntMap1 = 0x56U;
constexpr uint8_t kRegIntMap2 = 0x57U;
constexpr uint8_t kRegIntMapData = 0x58U;
constexpr uint8_t kRegInitCtrl = 0x59U;
constexpr uint8_t kRegFeatureAddrLsb = 0x5BU;
constexpr uint8_t kRegFeatureAddrMsb = 0x5CU;
constexpr uint8_t kRegFeatureConfig = 0x5EU;
constexpr uint8_t kRegAccelConfig = 0x40U;
constexpr uint8_t kRegInternalStat = 0x2AU;
constexpr uint8_t kRegPowerConf = 0x7CU;
constexpr uint8_t kRegPowerCtrl = 0x7DU;

constexpr uint8_t kChipIdBma423 = 0x11U;
constexpr uint8_t kChipIdBma425Compat = 0x13U;
constexpr uint8_t kStatusAccelDataReadyBit = 0x80U;
constexpr uint8_t kInternalStatAsicInitialized = 0x01U;
constexpr uint32_t kConfigUploadChunkSize = 32U;
constexpr uint32_t kConfigApplyDelayUs = 150000U;
// Feature IRQ validation needs a much higher sampling rate than the low-noise
// data-ready debug path. Keep range at 4g and raise ODR to 200 Hz so the
// feature engine can capture short double-tap transients reliably.
constexpr uint8_t kAccelConfig200Hz4g = 0xA9U;
constexpr uint8_t kAccelRange4g = 0x01U;
constexpr uint8_t kAccelEnableMask = 0x04U;

// T-Watch S3 boards ship a 0x13 sensor that TTGO drives with a 64-byte feature
// page layout and 0x36/0x38/0x3A feature offsets.
constexpr uint32_t kFeatureConfigLen = 64U;
constexpr uint8_t kAnyNoMotionSelectOffset = 1U;
constexpr uint8_t kAnyNoMotionAxesOffset = 3U;
constexpr uint8_t kAnyNoMotionSelectMask = 0x08U;
constexpr uint8_t kAnyNoMotionAxesMask = 0xE0U;
constexpr uint8_t kStepCounterFeatureOffset = 0x36U;
constexpr uint8_t kStepCounterControlOffset = 0x37U;
constexpr uint8_t kStepCounterEnableMask = 0x10U;
constexpr uint8_t kStepDetectorEnableMask = 0x08U;
constexpr uint8_t kActivityEnableMask = 0x20U;
constexpr uint8_t kDoubleTapFeatureOffset = 0x38U;
constexpr uint8_t kWristWearFeatureOffset = 0x3AU;
constexpr uint8_t kConfigIdOffset = 0x3CU;
constexpr uint8_t kAxesRemapOffset = 0x3EU;
constexpr uint8_t kDoubleTapEnableMask = 0x01U;
constexpr uint8_t kWristWearEnableMask = 0x01U;
constexpr uint16_t kStepCounterWatermarkMask = 0x03FFU;
constexpr uint16_t kStepCounterWatermarkOne = 1U;
constexpr uint8_t kTwatchS3FeatureRemapByte0 = 0x81U;
constexpr uint8_t kTwatchS3FeatureRemapByte1 = 0x00U;

constexpr uint16_t kStepCounterStatusMask = BMA423_STEP_CNTR_INT;
constexpr uint16_t kActivityStatusMask = BMA423_ACTIVITY_INT;
constexpr uint16_t kTiltStatusMask = BMA423_WRIST_WEAR_INT;
constexpr uint16_t kDoubleTapStatusMask = BMA423_DOUBLE_TAP_INT;
constexpr uint16_t kAnyMotionStatusMask =
    static_cast<uint16_t>(BMA423_ANY_MOT_INT | BMA423_NO_MOT_INT);
constexpr uint16_t kFeatureErrorStatusMask = BMA423_ERROR_INT;
constexpr uint16_t kStepCounterFeatureMapMask = BMA423_STEP_CNTR_INT;
constexpr uint16_t kActivityFeatureMapMask = BMA423_ACTIVITY_INT;
constexpr uint16_t kTiltFeatureMapMask = BMA423_WRIST_WEAR_INT;
constexpr uint16_t kDoubleTapFeatureMapMask = BMA423_DOUBLE_TAP_INT;
constexpr uint16_t kAnyMotionFeatureMapMask = BMA423_ANY_MOT_INT;
constexpr uint16_t kAccelDataReadyFeatureMapMask =
    static_cast<uint16_t>(BMA4_ACCEL_DATA_RDY_INT);
constexpr uint16_t kValidationFeatureMapMask =
    static_cast<uint16_t>(kStepCounterFeatureMapMask | kActivityFeatureMapMask |
                          kTiltFeatureMapMask | kDoubleTapFeatureMapMask |
                          kAnyMotionFeatureMapMask);
constexpr uint8_t kTtgoFeatureStepCounter = 0x01U;
constexpr uint8_t kTtgoFeatureAnyMotion = 0x02U;
constexpr uint8_t kTtgoFeatureNoMotion = 0x04U;
constexpr uint8_t kTtgoFeatureActivity = 0x08U;
constexpr uint8_t kTtgoFeatureTilt = 0x10U;
constexpr uint8_t kTtgoFeatureDoubleTap = 0x20U;
constexpr uint8_t kTtgoValidationFeatureMask =
    static_cast<uint8_t>(kTtgoFeatureStepCounter | kTtgoFeatureAnyMotion |
                         kTtgoFeatureNoMotion | kTtgoFeatureActivity |
                         kTtgoFeatureTilt | kTtgoFeatureDoubleTap);

constexpr uint32_t kRange4gScaleMg = 4000U;
constexpr uint32_t kFullScaleRaw = 32768U;
constexpr uint32_t kTimeoutMs = 100U;
constexpr uint32_t kBoschReadWriteLen = 32U;
constexpr uint8_t kAnyMotionAllAxes = BMA423_EN_ALL_AXIS;

constexpr twatch::bsp::Bma423AnyMotionConfig kDefaultAnyMotionConfig {
    1U,       // 1 * 20 ms = 20 ms, deliberately aggressive for board validation
    0x0020U,  // lower threshold for bring-up so watch motion can trigger visibly
    kAnyMotionAllAxes,
};

struct AxisRemap {
  uint8_t x_source;
  bool x_inverted;
  uint8_t y_source;
  bool y_inverted;
  uint8_t z_source;
  bool z_inverted;
};

// Matches the TTGO T-Watch S3 reference selection:
// REMAP_BOTTOM_LAYER_TOP_RIGHT_CORNER -> feature bytes [0x81, 0x00].
constexpr AxisRemap kTwatchS3Remap {
    1U, false,
    0U, false,
    2U, false,
};

bool g_ready = false;
bool g_accel_data_ready_interrupt_enabled = false;
bool g_any_motion_interrupt_enabled = false;
bool g_double_tap_interrupt_enabled = false;
bool g_step_counter_interrupt_enabled = false;
uint8_t g_chip_id = 0U;
twatch::bsp::Bma423AnyMotionConfig g_any_motion_config = kDefaultAnyMotionConfig;
struct bma4_dev g_device {};
uint8_t g_bosch_context = 0U;

void log_driver_error(const char* action, int8_t rslt);
bool set_advance_power_save_enabled(bool enabled, const char* reason);

bool read_registers(uint8_t start_reg, uint8_t* data, size_t size) {
  if (data == nullptr || size == 0U) {
    return false;
  }

  const twatch::bsp::I2cRequest request {
      .device_address = kDeviceAddress,
      .operation = twatch::bsp::I2cOperation::WriteRead,
      .tx_data = &start_reg,
      .tx_size = 1,
      .rx_data = data,
      .rx_size = size,
      .timeout_ms = kTimeoutMs,
  };
  return twatch::bsp::bus_i2c_submit(request) == twatch::bsp::I2cStatus::Ok;
}

bool write_registers(uint8_t start_reg, const uint8_t* data, size_t size) {
  if (data == nullptr || size == 0U) {
    return false;
  }

  uint8_t payload[65] = {};
  if ((size + 1U) > sizeof(payload)) {
    return false;
  }

  payload[0] = start_reg;
  for (size_t i = 0; i < size; ++i) {
    payload[i + 1U] = data[i];
  }

  const twatch::bsp::I2cRequest request {
      .device_address = kDeviceAddress,
      .operation = twatch::bsp::I2cOperation::Write,
      .tx_data = payload,
      .tx_size = size + 1U,
      .rx_data = nullptr,
      .rx_size = 0,
      .timeout_ms = kTimeoutMs,
  };
  return twatch::bsp::bus_i2c_submit(request) == twatch::bsp::I2cStatus::Ok;
}

bool read_status_raw(uint8_t* status) {
  if (status == nullptr) {
    return false;
  }

  return read_registers(kRegStatus, status, 1U);
}

bool read_internal_stat_raw(uint8_t* internal_stat) {
  if (internal_stat == nullptr) {
    return false;
  }

  return read_registers(kRegInternalStat, internal_stat, 1U);
}

bool read_irq_status_raw(uint16_t* raw_status) {
  if (raw_status == nullptr) {
    return false;
  }

  uint8_t data[2] = {};
  if (!read_registers(kRegIntStatus0, data, sizeof(data))) {
    return false;
  }

  *raw_status = static_cast<uint16_t>(data[0]) | static_cast<uint16_t>(data[1] << 8U);
  return true;
}

void populate_irq_status(uint16_t raw_status,
                         uint8_t status_raw,
                         twatch::bsp::Bma423IrqStatus* status) {
  if (status == nullptr) {
    return;
  }

  status->raw = raw_status;
  status->status_raw = status_raw;
  status->accel_data_ready =
      (raw_status & static_cast<uint16_t>(BMA4_ACCEL_DATA_RDY_INT | BMA4_DATA_RDY_INT)) != 0U;
  status->status_data_ready = (status_raw & kStatusAccelDataReadyBit) != 0U;
  status->step_counter = (raw_status & kStepCounterStatusMask) != 0U;
  status->any_motion = (raw_status & kAnyMotionStatusMask) != 0U;
  status->tilt = (raw_status & kTiltStatusMask) != 0U;
  status->double_tap = (raw_status & kDoubleTapStatusMask) != 0U;
  status->error = (raw_status & kFeatureErrorStatusMask) != 0U;
}

bool read_feature_config_window(uint8_t* data, size_t size) {
  if (data == nullptr || size == 0U) {
    return false;
  }

  const uint8_t zero = 0U;
  if (!write_registers(kRegFeatureAddrLsb, &zero, 1U) ||
      !write_registers(kRegFeatureAddrMsb, &zero, 1U)) {
    ESP_LOGW(kLogTag, "failed to reset feature window before read");
    return false;
  }

  return read_registers(kRegFeatureConfig, data, size);
}

bool write_feature_config_window(const uint8_t* data, size_t size) {
  if (data == nullptr || size == 0U) {
    return false;
  }

  uint8_t advance_power_save = 0U;
  const int8_t aps_rslt = bma4_get_advance_power_save(&advance_power_save, &g_device);
  if (aps_rslt != BMA4_OK) {
    log_driver_error("get_advance_power_save", aps_rslt);
    return false;
  }

  if (advance_power_save == BMA4_ENABLE &&
      !set_advance_power_save_enabled(false, "disable_advance_power_save_for_feature_write")) {
    return false;
  }

  const uint8_t zero = 0U;
  const bool window_ok = write_registers(kRegFeatureAddrLsb, &zero, 1U) &&
                         write_registers(kRegFeatureAddrMsb, &zero, 1U);
  const bool write_ok = window_ok && write_registers(kRegFeatureConfig, data, size);

  if (advance_power_save == BMA4_ENABLE &&
      !set_advance_power_save_enabled(true, "restore_advance_power_save_after_feature_write")) {
    return false;
  }

  if (!window_ok) {
    ESP_LOGW(kLogTag, "failed to reset feature window before write");
    return false;
  }

  return write_ok;
}

bool is_supported_chip_id(uint8_t chip_id) {
  return chip_id == kChipIdBma423 || chip_id == kChipIdBma425Compat;
}

void log_driver_error(const char* action, int8_t rslt) {
  ESP_LOGW(kLogTag,
           "%s failed: rslt=%d",
           action != nullptr ? action : "bma423_op",
           static_cast<int>(rslt));
}

BMA4_INTF_RET_TYPE bosch_i2c_read(uint8_t reg_addr,
                                  uint8_t* read_data,
                                  uint32_t len,
                                  void* /* intf_ptr */) {
  return read_registers(reg_addr, read_data, len) ? BMA4_INTF_RET_SUCCESS : BMA4_E_COM_FAIL;
}

BMA4_INTF_RET_TYPE bosch_i2c_write(uint8_t reg_addr,
                                   const uint8_t* write_data,
                                   uint32_t len,
                                   void* /* intf_ptr */) {
  return write_registers(reg_addr, write_data, len) ? BMA4_INTF_RET_SUCCESS : BMA4_E_COM_FAIL;
}

void bosch_delay_us(uint32_t period_us, void* /* intf_ptr */) {
  esp_rom_delay_us(period_us);
}

int16_t apply_sign(int16_t value, bool inverted) {
  return inverted ? static_cast<int16_t>(-value) : value;
}

void apply_board_remap(int16_t* x, int16_t* y, int16_t* z) {
  if (x == nullptr || y == nullptr || z == nullptr) {
    return;
  }

  const int16_t source[3] = {*x, *y, *z};
  *x = apply_sign(source[kTwatchS3Remap.x_source], kTwatchS3Remap.x_inverted);
  *y = apply_sign(source[kTwatchS3Remap.y_source], kTwatchS3Remap.y_inverted);
  *z = apply_sign(source[kTwatchS3Remap.z_source], kTwatchS3Remap.z_inverted);
}

int16_t raw_to_mg(int16_t raw) {
  const int32_t scaled = static_cast<int32_t>(raw) * static_cast<int32_t>(kRange4gScaleMg);
  return static_cast<int16_t>(scaled / static_cast<int32_t>(kFullScaleRaw));
}

bool apply_any_motion_config(const twatch::bsp::Bma423AnyMotionConfig& config) {
  const struct bma423_any_no_mot_config bosch_config {
      .duration = config.duration,
      .threshold = config.threshold,
      .axes_en = config.axes_en,
  };
  const int8_t rslt = bma423_set_any_mot_config(&bosch_config, &g_device);
  if (rslt != BMA4_OK) {
    log_driver_error("set_any_motion_config", rslt);
    return false;
  }

  return true;
}

bool set_advance_power_save_enabled(bool enabled, const char* reason) {
  const int8_t rslt = bma4_set_advance_power_save(enabled ? BMA4_ENABLE : BMA4_DISABLE, &g_device);
  if (rslt != BMA4_OK) {
    log_driver_error(reason != nullptr ? reason : "set_advance_power_save", rslt);
    return false;
  }

  bosch_delay_us(450U, nullptr);
  return true;
}

bool configure_accel_ttgo_style() {
  const uint8_t accel_config = kAccelConfig200Hz4g;
  const uint8_t accel_range = kAccelRange4g;
  if (!write_registers(kRegAccelConfig, &accel_config, 1U)) {
    ESP_LOGW(kLogTag, "failed to write accel config register");
    return false;
  }

  bosch_delay_us(2000U, nullptr);
  if (!write_registers(static_cast<uint8_t>(kRegAccelConfig + 1U), &accel_range, 1U)) {
    ESP_LOGW(kLogTag, "failed to write accel range register");
    return false;
  }

  return true;
}

bool enable_accel_ttgo_style() {
  uint8_t power_ctrl = 0U;
  if (!read_registers(kRegPowerCtrl, &power_ctrl, 1U)) {
    ESP_LOGW(kLogTag, "failed to read power ctrl register");
    return false;
  }

  power_ctrl = static_cast<uint8_t>(power_ctrl | kAccelEnableMask);
  if (!write_registers(kRegPowerCtrl, &power_ctrl, 1U)) {
    ESP_LOGW(kLogTag, "failed to enable accel via power ctrl register");
    return false;
  }

  return true;
}

bool configure_interrupt_pin_ttgo_style() {
  const bma4_int_pin_config int1_config {
      .edge_ctrl = BMA4_EDGE_TRIGGER,
      .lvl = BMA4_ACTIVE_HIGH,
      .od = BMA4_PUSH_PULL,
      .output_en = BMA4_OUTPUT_ENABLE,
      .input_en = BMA4_INPUT_DISABLE,
  };
  const int8_t pin_rslt = bma4_set_int_pin_config(&int1_config, BMA4_INTR1_MAP, &g_device);
  if (pin_rslt != BMA4_OK) {
    log_driver_error("set_int1_pin_config", pin_rslt);
    return false;
  }

  const int8_t latch_rslt = bma4_set_interrupt_mode(BMA4_LATCH_MODE, &g_device);
  if (latch_rslt != BMA4_OK) {
    log_driver_error("set_interrupt_mode_latch", latch_rslt);
    return false;
  }

  return true;
}

bool map_interrupt_ttgo_style(uint16_t int_map, bool enabled) {
  uint8_t data[3] = {};
  if (!read_registers(kRegIntMap1, data, sizeof(data))) {
    ESP_LOGW(kLogTag, "failed to read interrupt map registers");
    return false;
  }

  if (enabled) {
    data[0] = static_cast<uint8_t>(data[0] | static_cast<uint8_t>(int_map & 0x00FFU));
    data[2] = static_cast<uint8_t>(data[2] | static_cast<uint8_t>((int_map & 0xFF00U) >> 8U));
  } else {
    data[0] = static_cast<uint8_t>(data[0] & ~static_cast<uint8_t>(int_map & 0x00FFU));
    data[2] = static_cast<uint8_t>(data[2] & ~static_cast<uint8_t>((int_map & 0xFF00U) >> 8U));
  }

  return write_registers(kRegIntMap1, &data[0], 1U) &&
         write_registers(kRegIntMapData, &data[2], 1U);
}

bool write_config_chunk_window(uint16_t byte_offset, const uint8_t* data, size_t size) {
  if (data == nullptr || size == 0U) {
    return false;
  }

  const uint16_t feature_word_offset = static_cast<uint16_t>(byte_offset / 2U);
  const uint8_t lsb = static_cast<uint8_t>(feature_word_offset & 0x0FU);
  const uint8_t msb = static_cast<uint8_t>((feature_word_offset >> 4U) & 0xFFU);
  return write_registers(kRegFeatureAddrLsb, &lsb, 1U) &&
         write_registers(kRegFeatureAddrMsb, &msb, 1U) &&
         write_registers(kRegFeatureConfig, data, size);
}

bool configure_feature_engine_ttgo_style() {
  uint8_t internal_stat = 0U;
  if (!read_internal_stat_raw(&internal_stat)) {
    ESP_LOGW(kLogTag, "failed to read internal status before blob upload");
    return false;
  }

  ESP_LOGI(kLogTag,
           "feature engine upload in TTGO order: internal=0x%02x",
           static_cast<unsigned>(internal_stat));

  if (!set_advance_power_save_enabled(false, "disable_power_save_for_configure")) {
    return false;
  }

  const uint8_t config_disable = 0U;
  if (!write_registers(kRegInitCtrl, &config_disable, 1U)) {
    ESP_LOGW(kLogTag, "failed to disable config loading before blob upload");
    return false;
  }

  for (uint32_t index = 0; index < g_device.config_size; index += kConfigUploadChunkSize) {
    const size_t remaining = static_cast<size_t>(g_device.config_size - index);
    const size_t chunk_size =
        remaining < kConfigUploadChunkSize ? remaining : static_cast<size_t>(kConfigUploadChunkSize);
    if (!write_config_chunk_window(static_cast<uint16_t>(index), bma423_config_file + index, chunk_size)) {
      ESP_LOGW(kLogTag,
               "config blob upload failed: offset=%u size=%u",
               static_cast<unsigned>(index),
               static_cast<unsigned>(chunk_size));
      return false;
    }
  }

  const uint8_t config_enable = 1U;
  if (!write_registers(kRegInitCtrl, &config_enable, 1U)) {
    ESP_LOGW(kLogTag, "failed to enable config loading after blob upload");
    return false;
  }

  bosch_delay_us(kConfigApplyDelayUs, nullptr);

  uint8_t internal_stat_after_upload = 0U;
  if (!read_internal_stat_raw(&internal_stat_after_upload)) {
    ESP_LOGW(kLogTag, "failed to read internal status after blob upload");
    return false;
  }

  if ((internal_stat_after_upload & BMA4_CONFIG_STREAM_MESSAGE_MSK) != kInternalStatAsicInitialized) {
    ESP_LOGW(kLogTag,
             "config blob upload did not initialize ASIC: internal=0x%02x",
             static_cast<unsigned>(internal_stat_after_upload));
    return false;
  }

  return true;
}

bool reset_sensor_to_known_state() {
  const int8_t rslt = bma4_soft_reset(&g_device);
  if (rslt != BMA4_OK) {
    log_driver_error("soft_reset", rslt);
    return false;
  }

  bosch_delay_us(20000U, nullptr);
  return true;
}

bool read_feature_config(uint8_t* data) {
  return read_feature_config_window(data, kFeatureConfigLen);
}

bool write_feature_config(const uint8_t* data) {
  return write_feature_config_window(data, kFeatureConfigLen);
}

bool ttgo_set_pedometer_enabled(bool enabled) {
  uint8_t feature_bytes[kFeatureConfigLen] = {};
  if (!read_feature_config(feature_bytes)) {
    ESP_LOGW(kLogTag, "failed to read feature config while updating pedometer state");
    return false;
  }

  uint8_t& control = feature_bytes[kStepCounterControlOffset];
  control = static_cast<uint8_t>((control & ~kStepDetectorEnableMask) |
                                 (enabled ? kStepDetectorEnableMask : 0U));

  if (!write_feature_config(feature_bytes)) {
    ESP_LOGW(kLogTag, "failed to write feature config while updating pedometer state");
    return false;
  }

  return true;
}

uint8_t to_any_motion_feature_axes_mask(uint8_t axes_en) {
  uint8_t mask = 0U;
  if ((axes_en & 0x01U) != 0U) {
    mask |= 0x20U;
  }
  if ((axes_en & 0x02U) != 0U) {
    mask |= 0x40U;
  }
  if ((axes_en & 0x04U) != 0U) {
    mask |= 0x80U;
  }

  return mask;
}

bool ttgo_set_any_motion_axes_enabled(uint8_t axes_en) {
  uint8_t feature_bytes[4] = {};
  if (!read_feature_config_window(feature_bytes, sizeof(feature_bytes))) {
    ESP_LOGW(kLogTag, "failed to read feature config while updating any-motion axes");
    return false;
  }

  feature_bytes[kAnyNoMotionAxesOffset] = static_cast<uint8_t>(
      (feature_bytes[kAnyNoMotionAxesOffset] & ~kAnyNoMotionAxesMask) |
      to_any_motion_feature_axes_mask(axes_en));
  if (!write_feature_config_window(feature_bytes, sizeof(feature_bytes))) {
    ESP_LOGW(kLogTag, "failed to write feature config while updating any-motion axes");
    return false;
  }

  return true;
}

uint8_t ttgo_feature_write_length(uint8_t feature_mask, bool enabled) {
  if (feature_mask == kTtgoFeatureAnyMotion || feature_mask == kTtgoFeatureNoMotion) {
    return enabled ? 2U : 4U;
  }

  return kFeatureConfigLen;
}

bool ttgo_set_feature_mask_enabled(uint8_t feature_mask, bool enabled) {
  const uint8_t feature_len = ttgo_feature_write_length(feature_mask, enabled);
  uint8_t feature_bytes[kFeatureConfigLen] = {};
  if (!read_feature_config_window(feature_bytes, feature_len)) {
    ESP_LOGW(kLogTag, "failed to read feature config while updating TTGO feature mask");
    return false;
  }

  uint8_t& step_control = feature_bytes[kStepCounterControlOffset];
  if ((feature_mask & kTtgoFeatureStepCounter) != 0U) {
    step_control = static_cast<uint8_t>((step_control & ~kStepCounterEnableMask) |
                                        (enabled ? kStepCounterEnableMask : 0U));
  }

  if ((feature_mask & kTtgoFeatureActivity) != 0U) {
    step_control = static_cast<uint8_t>((step_control & ~kActivityEnableMask) |
                                        (enabled ? kActivityEnableMask : 0U));
  }

  if ((feature_mask & kTtgoFeatureTilt) != 0U) {
    feature_bytes[kWristWearFeatureOffset] = static_cast<uint8_t>(
        (feature_bytes[kWristWearFeatureOffset] & ~kWristWearEnableMask) |
        (enabled ? kWristWearEnableMask : 0U));
  }

  if ((feature_mask & kTtgoFeatureDoubleTap) != 0U) {
    feature_bytes[kDoubleTapFeatureOffset] = static_cast<uint8_t>(
        (feature_bytes[kDoubleTapFeatureOffset] & ~kDoubleTapEnableMask) |
        (enabled ? kDoubleTapEnableMask : 0U));
  }

  if ((feature_mask & (kTtgoFeatureAnyMotion | kTtgoFeatureNoMotion)) != 0U) {
    if ((feature_mask & kTtgoFeatureAnyMotion) != 0U) {
      feature_bytes[kAnyNoMotionSelectOffset] = static_cast<uint8_t>(
          feature_bytes[kAnyNoMotionSelectOffset] & ~kAnyNoMotionSelectMask);
    } else {
      feature_bytes[kAnyNoMotionSelectOffset] = static_cast<uint8_t>(
          feature_bytes[kAnyNoMotionSelectOffset] | kAnyNoMotionSelectMask);
    }

    if (!enabled) {
      feature_bytes[kAnyNoMotionAxesOffset] = static_cast<uint8_t>(
          feature_bytes[kAnyNoMotionAxesOffset] & ~kAnyNoMotionAxesMask);
    }
  }

  if (!write_feature_config_window(feature_bytes, feature_len)) {
    ESP_LOGW(kLogTag, "failed to write feature config while updating TTGO feature mask");
    return false;
  }

  return true;
}

bool set_step_counter_watermark(uint16_t watermark) {
  uint8_t feature_bytes[kFeatureConfigLen] = {};
  if (!read_feature_config(feature_bytes)) {
    ESP_LOGW(kLogTag, "failed to read feature config while updating step watermark");
    return false;
  }

  uint16_t data = static_cast<uint16_t>(feature_bytes[kStepCounterFeatureOffset]) |
                  static_cast<uint16_t>(feature_bytes[kStepCounterControlOffset] << 8U);
  data = static_cast<uint16_t>((data & ~kStepCounterWatermarkMask) |
                               (watermark & kStepCounterWatermarkMask));
  feature_bytes[kStepCounterFeatureOffset] = static_cast<uint8_t>(data & 0x00FFU);
  feature_bytes[kStepCounterControlOffset] = static_cast<uint8_t>((data >> 8U) & 0x00FFU);

  if (!write_feature_config(feature_bytes)) {
    ESP_LOGW(kLogTag, "failed to write feature config while updating step watermark");
    return false;
  }

  return true;
}

bool set_sensor_feature_remap_to_twatch_s3() {
  uint8_t feature_bytes[kFeatureConfigLen] = {};
  if (!read_feature_config(feature_bytes)) {
    ESP_LOGW(kLogTag, "failed to read feature config while updating sensor remap");
    return false;
  }

  feature_bytes[kAxesRemapOffset] = kTwatchS3FeatureRemapByte0;
  feature_bytes[kAxesRemapOffset + 1U] = kTwatchS3FeatureRemapByte1;

  if (!write_feature_config(feature_bytes)) {
    ESP_LOGW(kLogTag, "failed to write feature config while updating sensor remap");
    return false;
  }

  return true;
}

bool apply_ttgo_runtime_defaults() {
  if (!set_sensor_feature_remap_to_twatch_s3()) {
    return false;
  }

  if (!set_step_counter_watermark(kStepCounterWatermarkOne)) {
    return false;
  }

  return true;
}

bool set_step_counter_feature_enabled(bool enabled) {
  if (!ttgo_set_pedometer_enabled(enabled)) {
    return false;
  }

  if (!ttgo_set_feature_mask_enabled(kTtgoValidationFeatureMask, enabled)) {
    return false;
  }

  return true;
}

void log_validation_feature_debug(const char* reason) {
  uint8_t feature_bytes[kFeatureConfigLen] = {};
  if (!read_feature_config(feature_bytes)) {
    ESP_LOGW(kLogTag,
             "failed to read validation feature config: reason=%s",
             reason != nullptr ? reason : "none");
    return;
  }

  ESP_LOGI(kLogTag,
           "feature debug: reason=%s any=[0x%02x 0x%02x 0x%02x 0x%02x] any_sel=%u axes=0x%02x step=[0x%02x 0x%02x] step_en=%u step_det=%u activity_en=%u double_tap=0x%02x dt_en=%u wrist=0x%02x wrist_en=%u remap=[0x%02x 0x%02x]",
           reason != nullptr ? reason : "none",
           static_cast<unsigned>(feature_bytes[0]),
           static_cast<unsigned>(feature_bytes[1]),
           static_cast<unsigned>(feature_bytes[2]),
           static_cast<unsigned>(feature_bytes[3]),
           static_cast<unsigned>((feature_bytes[kAnyNoMotionSelectOffset] & kAnyNoMotionSelectMask) == 0U),
           static_cast<unsigned>(feature_bytes[kAnyNoMotionAxesOffset] & kAnyNoMotionAxesMask),
           static_cast<unsigned>(feature_bytes[kStepCounterFeatureOffset]),
           static_cast<unsigned>(feature_bytes[kStepCounterControlOffset]),
           static_cast<unsigned>((feature_bytes[kStepCounterControlOffset] & kStepCounterEnableMask) != 0U),
           static_cast<unsigned>((feature_bytes[kStepCounterControlOffset] & kStepDetectorEnableMask) != 0U),
           static_cast<unsigned>((feature_bytes[kStepCounterControlOffset] & kActivityEnableMask) != 0U),
           static_cast<unsigned>(feature_bytes[kDoubleTapFeatureOffset]),
           static_cast<unsigned>((feature_bytes[kDoubleTapFeatureOffset] & kDoubleTapEnableMask) != 0U),
           static_cast<unsigned>(feature_bytes[kWristWearFeatureOffset]),
           static_cast<unsigned>((feature_bytes[kWristWearFeatureOffset] & kWristWearEnableMask) != 0U),
           static_cast<unsigned>(feature_bytes[kAxesRemapOffset]),
           static_cast<unsigned>(feature_bytes[kAxesRemapOffset + 1U]));
}

bool set_any_motion_interrupt_enabled_impl(bool enabled) {
  twatch::bsp::Bma423AnyMotionConfig applied = g_any_motion_config;
  if (!enabled) {
    applied.axes_en = BMA423_DIS_ALL_AXIS;
  }

  if (!apply_any_motion_config(applied)) {
    return false;
  }

  if (!ttgo_set_feature_mask_enabled(kTtgoFeatureAnyMotion, enabled)) {
    return false;
  }

  if (!ttgo_set_any_motion_axes_enabled(enabled ? g_any_motion_config.axes_en : BMA423_DIS_ALL_AXIS)) {
    return false;
  }

  if (!map_interrupt_ttgo_style(kAnyMotionFeatureMapMask, enabled)) {
    ESP_LOGW(kLogTag, "failed to %s validation irq map", enabled ? "enable" : "disable");
    return false;
  }

  g_any_motion_interrupt_enabled = enabled;
  return true;
}

bool set_accel_data_ready_interrupt_enabled_impl(bool enabled) {
  if (!map_interrupt_ttgo_style(kAccelDataReadyFeatureMapMask, enabled)) {
    ESP_LOGW(kLogTag,
             "failed to %s accel-data-ready irq map",
             enabled ? "enable" : "disable");
    return false;
  }

  g_accel_data_ready_interrupt_enabled = enabled;
  return true;
}

bool set_double_tap_interrupt_enabled_impl(bool enabled) {
  if (!ttgo_set_feature_mask_enabled(kTtgoFeatureDoubleTap, enabled)) {
    return false;
  }

  if (!map_interrupt_ttgo_style(kDoubleTapFeatureMapMask, enabled)) {
    ESP_LOGW(kLogTag,
             "failed to %s double-tap irq map",
             enabled ? "enable" : "disable");
    return false;
  }

  g_double_tap_interrupt_enabled = enabled;
  return true;
}

bool set_step_counter_interrupt_enabled_impl(bool enabled) {
  if (!set_step_counter_feature_enabled(enabled)) {
    return false;
  }

  if (!map_interrupt_ttgo_style(kStepCounterFeatureMapMask, enabled)) {
    ESP_LOGW(kLogTag,
             "failed to %s step-counter irq map",
             enabled ? "enable" : "disable");
    return false;
  }

  g_step_counter_interrupt_enabled = enabled;
  return true;
}

void log_interrupt_debug(const char* reason) {
  uint8_t status = 0U;
  uint8_t int1_ctrl = 0U;
  uint8_t int_latch = 0U;
  uint8_t int_maps[3] = {};
  uint8_t internal_stat = 0U;
  uint16_t irq_status = 0U;

  const bool status_ok = read_status_raw(&status);
  const bool int1_ok = read_registers(kRegInt1IoCtrl, &int1_ctrl, 1U);
  const bool latch_ok = read_registers(kRegInterruptLatch, &int_latch, 1U);
  const bool map_ok = read_registers(kRegIntMap1, int_maps, sizeof(int_maps));
  const bool internal_stat_ok = read_registers(kRegInternalStat, &internal_stat, 1U);
  const bool irq_ok = read_irq_status_raw(&irq_status);
  const int pin_level =
      gpio_get_level(static_cast<gpio_num_t>(twatch::bsp::board_config().bma423_int));

  ESP_LOGI(kLogTag,
           "irq debug: reason=%s status_ok=%u status=0x%02x accel_rdy=%u int1_ok=%u int1=0x%02x latch_ok=%u latch=0x%02x map_ok=%u map=[0x%02x 0x%02x 0x%02x] internal_ok=%u internal=0x%02x irq_ok=%u irq=0x%04x step=%u any_motion=%u tilt=%u double_tap=%u pin=%d",
           reason != nullptr ? reason : "none",
           static_cast<unsigned>(status_ok),
           static_cast<unsigned>(status),
           static_cast<unsigned>((status & kStatusAccelDataReadyBit) != 0U),
           static_cast<unsigned>(int1_ok),
           static_cast<unsigned>(int1_ctrl),
           static_cast<unsigned>(latch_ok),
           static_cast<unsigned>(int_latch),
           static_cast<unsigned>(map_ok),
           static_cast<unsigned>(int_maps[0]),
           static_cast<unsigned>(int_maps[1]),
           static_cast<unsigned>(int_maps[2]),
           static_cast<unsigned>(internal_stat_ok),
           static_cast<unsigned>(internal_stat),
           static_cast<unsigned>(irq_ok),
           static_cast<unsigned>(irq_status),
           static_cast<unsigned>((irq_status & kStepCounterStatusMask) != 0U),
           static_cast<unsigned>((irq_status & kAnyMotionStatusMask) != 0U),
           static_cast<unsigned>((irq_status & kTiltStatusMask) != 0U),
           static_cast<unsigned>((irq_status & kDoubleTapStatusMask) != 0U),
           pin_level);
}

void log_register_dump_window(const char* reason, uint8_t start_reg, size_t size) {
  uint8_t buffer[16] = {};
  if (size == 0U || size > sizeof(buffer)) {
    return;
  }

  if (!read_registers(start_reg, buffer, size)) {
    ESP_LOGW(kLogTag,
             "register dump failed: reason=%s reg=0x%02x size=%u",
             reason != nullptr ? reason : "none",
             static_cast<unsigned>(start_reg),
             static_cast<unsigned>(size));
    return;
  }

  char payload[80] = {};
  int written = 0;
  for (size_t i = 0; i < size && written < static_cast<int>(sizeof(payload)); ++i) {
    written += std::snprintf(payload + written,
                             sizeof(payload) - static_cast<size_t>(written),
                             "%s0x%02x",
                             (i == 0U) ? "" : " ",
                             static_cast<unsigned>(buffer[i]));
  }

  ESP_LOGI(kLogTag,
           "register dump: reason=%s reg=0x%02x size=%u data=[%s]",
           reason != nullptr ? reason : "none",
           static_cast<unsigned>(start_reg),
           static_cast<unsigned>(size),
           payload);
}

void log_feature_config_dump(const char* reason) {
  uint8_t feature_bytes[kFeatureConfigLen] = {};
  if (!read_feature_config(feature_bytes)) {
    ESP_LOGW(kLogTag,
             "feature page dump failed: reason=%s",
             reason != nullptr ? reason : "none");
    return;
  }

  for (size_t offset = 0; offset < kFeatureConfigLen; offset += 16U) {
    ESP_LOGI(kLogTag,
             "feature dump: reason=%s offset=0x%02x data=[0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x]",
             reason != nullptr ? reason : "none",
             static_cast<unsigned>(offset),
             static_cast<unsigned>(feature_bytes[offset + 0U]),
             static_cast<unsigned>(feature_bytes[offset + 1U]),
             static_cast<unsigned>(feature_bytes[offset + 2U]),
             static_cast<unsigned>(feature_bytes[offset + 3U]),
             static_cast<unsigned>(feature_bytes[offset + 4U]),
             static_cast<unsigned>(feature_bytes[offset + 5U]),
             static_cast<unsigned>(feature_bytes[offset + 6U]),
             static_cast<unsigned>(feature_bytes[offset + 7U]),
             static_cast<unsigned>(feature_bytes[offset + 8U]),
             static_cast<unsigned>(feature_bytes[offset + 9U]),
             static_cast<unsigned>(feature_bytes[offset + 10U]),
             static_cast<unsigned>(feature_bytes[offset + 11U]),
             static_cast<unsigned>(feature_bytes[offset + 12U]),
             static_cast<unsigned>(feature_bytes[offset + 13U]),
             static_cast<unsigned>(feature_bytes[offset + 14U]),
             static_cast<unsigned>(feature_bytes[offset + 15U]));
  }
}

}  // namespace

namespace twatch::bsp {

Bma423InitStatus bma423_init() {
  if (g_ready) {
    return Bma423InitStatus::Ok;
  }

  g_device = {};
  g_device.intf = BMA4_I2C_INTF;
  // Bosch driver rejects a null intf_ptr even if callbacks do not use it.
  g_device.intf_ptr = &g_bosch_context;
  g_device.variant = BMA42X_VARIANT;
  g_device.bus_read = bosch_i2c_read;
  g_device.bus_write = bosch_i2c_write;
  g_device.delay_us = bosch_delay_us;
  g_device.read_write_len = kBoschReadWriteLen;

  int8_t rslt = bma423_init(&g_device);
  if (rslt != BMA4_OK) {
    log_driver_error("probe", rslt);
    return rslt == BMA4_E_DEV_NOT_FOUND ? Bma423InitStatus::NotFound
                                        : Bma423InitStatus::TransportError;
  }

  if (!is_supported_chip_id(g_device.chip_id)) {
    ESP_LOGE(kLogTag, "unexpected chip id: 0x%02x", static_cast<unsigned>(g_device.chip_id));
    return Bma423InitStatus::NotFound;
  }

  if (!reset_sensor_to_known_state()) {
    return Bma423InitStatus::TransportError;
  }

  rslt = bma423_init(&g_device);
  if (rslt != BMA4_OK) {
    log_driver_error("probe_after_soft_reset", rslt);
    return rslt == BMA4_E_DEV_NOT_FOUND ? Bma423InitStatus::NotFound
                                        : Bma423InitStatus::TransportError;
  }

  if (!is_supported_chip_id(g_device.chip_id)) {
    ESP_LOGE(kLogTag,
             "unexpected chip id after reset: 0x%02x",
             static_cast<unsigned>(g_device.chip_id));
    return Bma423InitStatus::NotFound;
  }

  if (!configure_feature_engine_ttgo_style()) {
    ESP_LOGE(kLogTag, "failed to upload TTGO feature-engine blob");
    return Bma423InitStatus::TransportError;
  }

  if (!apply_ttgo_runtime_defaults()) {
    ESP_LOGE(kLogTag, "failed to apply TTGO runtime defaults");
    return Bma423InitStatus::TransportError;
  }

  if (!configure_accel_ttgo_style()) {
    return Bma423InitStatus::TransportError;
  }

  if (!enable_accel_ttgo_style()) {
    return Bma423InitStatus::TransportError;
  }

  if (!set_advance_power_save_enabled(false, "keep_power_save_disabled_after_accel_enable")) {
    return Bma423InitStatus::TransportError;
  }

  if (!configure_interrupt_pin_ttgo_style()) {
    return Bma423InitStatus::TransportError;
  }

  g_chip_id = g_device.chip_id;
  g_ready = true;
  ESP_LOGI(kLogTag,
           "bma ready: chip=0x%02x irq=%d odr=200hz range=4g int1=active_high edge_triggered remap=bottom_top_right feature_layout=ttgo_0x13 step_irq=direct_feature_page",
           static_cast<unsigned>(g_chip_id),
           board_config().bma423_int);
  return Bma423InitStatus::Ok;
}

bool bma423_is_ready() {
  return g_ready;
}

bool bma423_set_any_motion_config(const Bma423AnyMotionConfig* config) {
  if (config == nullptr) {
    return false;
  }

  g_any_motion_config = *config;
  if (!g_ready) {
    return true;
  }

  Bma423AnyMotionConfig applied = g_any_motion_config;
  if (!g_any_motion_interrupt_enabled) {
    applied.axes_en = BMA423_DIS_ALL_AXIS;
  }

  if (!apply_any_motion_config(applied)) {
    return false;
  }

  log_interrupt_debug("config_any_motion");
  log_validation_feature_debug("config_any_motion");
  return true;
}

bool bma423_set_any_motion_interrupt_enabled(bool enabled) {
  if (!g_ready) {
    return false;
  }

  if (enabled) {
    if (!set_accel_data_ready_interrupt_enabled_impl(false) ||
        !set_double_tap_interrupt_enabled_impl(false) ||
        !set_step_counter_interrupt_enabled_impl(false)) {
      ESP_LOGW(kLogTag, "failed to disable other motion sources before any-motion validation");
      return false;
    }

    uint8_t status = 0U;
    uint16_t stale_irq_status = 0U;
    const bool status_ok = read_status_raw(&status);
    const bool irq_ok = read_irq_status_raw(&stale_irq_status);
    if (status_ok || irq_ok) {
      ESP_LOGI(kLogTag,
               "cleared stale validation state before motion validation: status_ok=%u status=0x%02x irq_ok=%u raw=0x%04x",
               static_cast<unsigned>(status_ok),
               static_cast<unsigned>(status),
               static_cast<unsigned>(irq_ok),
               static_cast<unsigned>(stale_irq_status));
    }
  }

  if (!set_any_motion_interrupt_enabled_impl(enabled)) {
    ESP_LOGW(kLogTag, "failed to %s motion validation interrupt", enabled ? "enable" : "disable");
    return false;
  }

  log_interrupt_debug(enabled ? "enable_validation_irq" : "disable_validation_irq");
  log_validation_feature_debug(enabled ? "enable_validation_irq" : "disable_validation_irq");
  ESP_LOGI(kLogTag,
           "motion validation interrupt %s on int1",
           g_any_motion_interrupt_enabled ? "enabled" : "disabled");
  return true;
}

bool bma423_set_accel_data_ready_interrupt_enabled(bool enabled) {
  if (!g_ready) {
    return false;
  }

  if (enabled) {
    uint8_t status = 0U;
    uint16_t stale_irq_status = 0U;
    const bool status_ok = read_status_raw(&status);
    const bool irq_ok = read_irq_status_raw(&stale_irq_status);
    if (status_ok || irq_ok) {
      ESP_LOGI(kLogTag,
               "cleared stale accel-data-ready state before debug: status_ok=%u status=0x%02x irq_ok=%u raw=0x%04x",
               static_cast<unsigned>(status_ok),
               static_cast<unsigned>(status),
               static_cast<unsigned>(irq_ok),
               static_cast<unsigned>(stale_irq_status));
    }

    if (!set_any_motion_interrupt_enabled_impl(false) ||
        !set_double_tap_interrupt_enabled_impl(false) ||
        !set_step_counter_interrupt_enabled_impl(false)) {
      ESP_LOGW(kLogTag, "failed to disable feature interrupts before accel-data-ready debug");
      return false;
    }
  }

  if (!set_accel_data_ready_interrupt_enabled_impl(enabled)) {
    ESP_LOGW(kLogTag,
             "failed to %s accel-data-ready debug interrupt",
             enabled ? "enable" : "disable");
    return false;
  }

  log_interrupt_debug(enabled ? "enable_accel_data_ready_irq" : "disable_accel_data_ready_irq");
  log_validation_feature_debug(enabled ? "enable_accel_data_ready_irq" : "disable_accel_data_ready_irq");
  bma423_log_debug_dump(enabled ? "enable_accel_data_ready_irq" : "disable_accel_data_ready_irq");
  ESP_LOGI(kLogTag,
           "accel-data-ready debug interrupt %s on int1",
           g_accel_data_ready_interrupt_enabled ? "enabled" : "disabled");
  return true;
}

bool bma423_set_double_tap_interrupt_enabled(bool enabled) {
  if (!g_ready) {
    return false;
  }

  if (enabled) {
    if (!set_accel_data_ready_interrupt_enabled_impl(false) ||
        !set_any_motion_interrupt_enabled_impl(false) ||
        !set_step_counter_interrupt_enabled_impl(false)) {
      ESP_LOGW(kLogTag, "failed to disable other motion sources before double-tap validation");
      return false;
    }

    uint16_t stale_irq_status = 0U;
    const bool irq_ok = read_irq_status_raw(&stale_irq_status);
    if (irq_ok) {
      ESP_LOGI(kLogTag,
               "cleared stale double-tap state before validation: irq_ok=%u raw=0x%04x",
               static_cast<unsigned>(irq_ok),
               static_cast<unsigned>(stale_irq_status));
    }
  }

  if (!set_double_tap_interrupt_enabled_impl(enabled)) {
    ESP_LOGW(kLogTag,
             "failed to %s double-tap validation interrupt",
             enabled ? "enable" : "disable");
    return false;
  }

  log_interrupt_debug(enabled ? "enable_double_tap_irq" : "disable_double_tap_irq");
  log_validation_feature_debug(enabled ? "enable_double_tap_irq" : "disable_double_tap_irq");
  bma423_log_debug_dump(enabled ? "enable_double_tap_irq" : "disable_double_tap_irq");
  ESP_LOGI(kLogTag,
           "double-tap validation interrupt %s on int1",
           g_double_tap_interrupt_enabled ? "enabled" : "disabled");
  return true;
}

bool bma423_set_step_counter_interrupt_enabled(bool enabled) {
  if (!g_ready) {
    return false;
  }

  if (enabled) {
    uint16_t stale_irq_status = 0U;
    const bool irq_ok = read_irq_status_raw(&stale_irq_status);
    if (irq_ok) {
      ESP_LOGI(kLogTag,
               "cleared stale step-counter state before validation: irq_ok=%u raw=0x%04x",
               static_cast<unsigned>(irq_ok),
               static_cast<unsigned>(stale_irq_status));
    }
  }

  if (!set_step_counter_interrupt_enabled_impl(enabled)) {
    ESP_LOGW(kLogTag,
             "failed to %s step-counter validation interrupt",
             enabled ? "enable" : "disable");
    return false;
  }

  log_interrupt_debug(enabled ? "enable_step_counter_irq" : "disable_step_counter_irq");
  log_validation_feature_debug(enabled ? "enable_step_counter_irq" : "disable_step_counter_irq");
  bma423_log_debug_dump(enabled ? "enable_step_counter_irq" : "disable_step_counter_irq");
  ESP_LOGI(kLogTag,
           "step-counter validation interrupt %s on int1",
           g_step_counter_interrupt_enabled ? "enabled" : "disabled");
  return true;
}

bool bma423_read_irq_status(Bma423IrqStatus* status) {
  if (!g_ready || status == nullptr) {
    return false;
  }

  uint16_t raw_status = 0U;
  if (!read_irq_status_raw(&raw_status)) {
    ESP_LOGW(kLogTag, "failed to read irq status");
    return false;
  }

  uint8_t status_raw = 0U;
  if (!read_status_raw(&status_raw)) {
    ESP_LOGW(kLogTag, "failed to read bma423 status register");
    return false;
  }

  populate_irq_status(raw_status, status_raw, status);
  return true;
}

bool bma423_read_accel(Bma423AccelSample* sample) {
  if (!g_ready || sample == nullptr) {
    return false;
  }

  struct bma4_accel raw_accel {};
  const int8_t rslt = bma4_read_accel_xyz(&raw_accel, &g_device);
  if (rslt != BMA4_OK) {
    log_driver_error("read_accel", rslt);
    return false;
  }

  int16_t raw_x = raw_accel.x;
  int16_t raw_y = raw_accel.y;
  int16_t raw_z = raw_accel.z;
  apply_board_remap(&raw_x, &raw_y, &raw_z);

  sample->x_mg = raw_to_mg(raw_x);
  sample->y_mg = raw_to_mg(raw_y);
  sample->z_mg = raw_to_mg(raw_z);
  return true;
}

bool bma423_read_step_count(uint32_t* step_count) {
  if (!g_ready || step_count == nullptr) {
    return false;
  }

  uint8_t buffer[4] = {};
  if (!read_registers(kRegStepCountOut0, buffer, sizeof(buffer))) {
    ESP_LOGW(kLogTag, "failed to read step counter output registers");
    return false;
  }

  *step_count = static_cast<uint32_t>(buffer[0]) |
                (static_cast<uint32_t>(buffer[1]) << 8U) |
                (static_cast<uint32_t>(buffer[2]) << 16U) |
                (static_cast<uint32_t>(buffer[3]) << 24U);
  return true;
}

void bma423_log_debug_dump(const char* reason) {
  if (!g_ready && (reason == nullptr || std::strcmp(reason, "pre_config_blob") != 0)) {
    ESP_LOGW(kLogTag,
             "skip debug dump while sensor not ready: reason=%s",
             reason != nullptr ? reason : "none");
    return;
  }

  log_register_dump_window(reason, kRegStatus, 1U);
  log_register_dump_window(reason, kRegIntStatus0, 2U);
  log_register_dump_window(reason, kRegStepCountOut0, 4U);
  log_register_dump_window(reason, kRegInternalStat, 1U);
  log_register_dump_window(reason, kRegAccelConfig, 2U);
  log_register_dump_window(reason, kRegInt1IoCtrl, 6U);
  log_register_dump_window(reason, kRegInitCtrl, 1U);
  log_register_dump_window(reason, kRegPowerConf, 2U);
  log_register_dump_window(reason, kRegFeatureAddrLsb, 2U);
  if (g_ready || (reason != nullptr && std::strcmp(reason, "pre_config_blob") == 0)) {
    log_feature_config_dump(reason);
  }
}

}  // namespace twatch::bsp
