// Tao khung JSON gui qua CC2530. Giu nguyen ten truong cua giao thuc cu.
#pragma once

#include <math.h>
#include <stdio.h>

#include "SafetyLogic.h"

// Tra ve do dai chuoi, hoac 0 neu bo dem khong du.
inline size_t buildTelemetry(char* buffer, size_t size, const SensorData& d,
                             const SafetyLogic& logic, unsigned long uptimeMs) {
  char temperature[12] = "null";
  char humidity[12] = "null";
  if (d.climateValid) {
    snprintf(temperature, sizeof(temperature), "%.2f", d.temperature);
    snprintf(humidity, sizeof(humidity), "%.2f", d.humidity);
  }

  const OutputState& o = logic.outputs();
  const auto b = [](bool v) { return v ? "true" : "false"; };
  const int n = snprintf(
      buffer, size,
      "{\"temperature\":%s,\"humidity\":%s,\"gas_adc\":%d,\"gas_voltage\":%.3f,"
      "\"smoke\":\"%s\",\"status\":\"%s\",\"alert\":%s,\"led_temp\":%s,"
      "\"led_gas\":%s,\"buzzer\":%s,\"fan\":%s,\"uptime_ms\":%lu}",
      temperature, humidity, d.gasAdc, d.gasVoltage,
      logic.smokeDetected() ? "SMOKE_DETECTED" : "NORMAL", logic.status(),
      b(o.alertLed), b(o.tempLed), b(o.gasLed), b(o.buzzer), b(o.fan), uptimeMs);
  return (n > 0 && static_cast<size_t>(n) < size) ? static_cast<size_t>(n) : 0;
}
