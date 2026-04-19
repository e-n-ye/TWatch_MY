#pragma once

#include <cstddef>
#include <cstdint>

namespace twatch::bsp {

enum class I2cOperation : uint8_t {
  Read,
  Write,
  WriteRead,
};

enum class I2cStatus : uint8_t {
  Ok,
  NotReady,
  InvalidArgument,
  InvalidCaller,
  Timeout,
  DriverError,
};

struct I2cRequest {
  uint8_t device_address;
  I2cOperation operation;
  const uint8_t* tx_data;
  size_t tx_size;
  uint8_t* rx_data;
  size_t rx_size;
  uint32_t timeout_ms;
};

void bus_i2c_init();
I2cStatus bus_i2c_submit(const I2cRequest& request);

}  // namespace twatch::bsp
