// Cau hinh phan cung va nguong an toan. Chi can sua file nay khi doi mach.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace Config {
// SHT31 (I2C)
constexpr uint8_t SHT31_ADDRESS = 0x44;
constexpr uint8_t SHT31_SDA_PIN = 21;
constexpr uint8_t SHT31_SCL_PIN = 22;

// MQ-2 (ADC1)
constexpr uint8_t MQ2_PIN = 34;
constexpr uint8_t MQ2_SAMPLES = 16;  // Lay trung binh de giam nhieu ADC

// CC2530 qua UART2
constexpr uint8_t ZIGBEE_RX_PIN = 16;
constexpr uint8_t ZIGBEE_TX_PIN = 17;
constexpr uint32_t ZIGBEE_BAUD = 9600;
constexpr size_t ZIGBEE_TX_BUFFER = 512;  // Du cho 1 khung JSON, khong chan loop()
constexpr size_t MAX_COMMAND_LENGTH = 80;

// Ngo ra. GPIO12 la chan strapping: khong gan dien tro keo len.
constexpr uint8_t LED_ALERT_PIN = 12;
constexpr uint8_t LED_GAS_PIN = 26;
constexpr uint8_t LED_TEMP_PIN = 27;
constexpr uint8_t BUZZER_PIN = 13;  // Buzzer kich muc LOW: HIGH la tat
constexpr uint8_t FAN_RELAY_PIN = 23;
constexpr bool FAN_RELAY_ACTIVE_HIGH = true;  // false neu relay kich muc LOW

constexpr uint32_t BUZZER_FREQUENCY_HZ = 2000;
constexpr uint8_t BUZZER_RESOLUTION_BITS = 8;

// Nguong: WARNING khi >= warning, DANGER khi > critical
constexpr float TEMP_WARNING_C = 40.0f;
constexpr float TEMP_CRITICAL_C = 45.0f;
constexpr int GAS_WARNING_ADC = 1800;
constexpr int GAS_CRITICAL_ADC = 2500;

constexpr uint32_t SENSOR_INTERVAL_MS = 3000;
constexpr uint32_t DEBUG_BAUD = 115200;
}  // namespace Config
