#pragma once

#include <cstdint>

namespace twatch::utils {

constexpr bool is_leap_year(uint16_t year) {
  return (year % 4U == 0U && year % 100U != 0U) || (year % 400U == 0U);
}

constexpr uint8_t days_in_month(uint16_t year, uint8_t month) {
  switch (month) {
    case 1:
    case 3:
    case 5:
    case 7:
    case 8:
    case 10:
    case 12:
      return 31U;
    case 4:
    case 6:
    case 9:
    case 11:
      return 30U;
    case 2:
      return is_leap_year(year) ? 29U : 28U;
    default:
      return 0U;
  }
}

constexpr bool is_valid_date(uint16_t year, uint8_t month, uint8_t day) {
  if (year < 1900U || month == 0U || month > 12U) {
    return false;
  }
  const uint8_t max_day = days_in_month(year, month);
  return max_day != 0U && day >= 1U && day <= max_day;
}

constexpr uint8_t weekday_from_date(uint16_t year, uint8_t month, uint8_t day) {
  constexpr uint8_t offsets[] = {0U, 3U, 2U, 5U, 0U, 3U, 5U, 1U, 4U, 6U, 2U, 4U};
  uint16_t adjusted_year = year;
  if (month < 3U) {
    --adjusted_year;
  }
  return static_cast<uint8_t>((adjusted_year + adjusted_year / 4U - adjusted_year / 100U +
                               adjusted_year / 400U + offsets[month - 1U] + day) %
                              7U);
}

}  // namespace twatch::utils
