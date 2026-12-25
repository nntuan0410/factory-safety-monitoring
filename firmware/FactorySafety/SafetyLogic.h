// Luat canh bao. Khong phu thuoc Arduino nen kiem thu duoc tren may tinh.
#pragma once

#include <string.h>

#include "Config.h"

struct SensorData {
  float temperature = 0.0f;
  float humidity = 0.0f;
  int gasAdc = 0;
  float gasVoltage = 0.0f;
  bool climateValid = false;  // SHT31 vua doc thanh cong
};

struct OutputState {
  bool alertLed = false;
  bool gasLed = false;
  bool tempLed = false;
  bool buzzer = false;
  bool fan = false;
};

class SafetyLogic {
 public:
  void update(const SensorData& data) {
    const bool wasTempCritical = tempCritical_;
    const bool wasGasCritical = gasCritical_;

    // SHT31 loi: giu trang thai nhiet do gan nhat thay vi coi nhu an toan.
    if (data.climateValid) {
      tempWarning_ = data.temperature >= Config::TEMP_WARNING_C;
      tempCritical_ = data.temperature > Config::TEMP_CRITICAL_C;
    }
    gasWarning_ = data.gasAdc >= Config::GAS_WARNING_ADC;
    gasCritical_ = data.gasAdc > Config::GAS_CRITICAL_ADC;

    // Nguy hiem moi xuat hien thi coi phai keu lai du truoc do da tat tieng.
    if ((tempCritical_ && !wasTempCritical) || (gasCritical_ && !wasGasCritical)) {
      buzzerMuted_ = false;
    }
    recompute();
  }

  // Tra ve false neu khong nhan ra lenh.
  bool command(const char* cmd) {
    if (is(cmd, "LED_GAS_ON")) forceGasLed_ = true;
    else if (is(cmd, "LED_GAS_OFF")) forceGasLed_ = false;
    else if (is(cmd, "LED_TEMP_ON")) forceTempLed_ = true;
    else if (is(cmd, "LED_TEMP_OFF")) forceTempLed_ = false;
    else if (is(cmd, "FAN_ON")) forceFan_ = true;
    else if (is(cmd, "FAN_OFF")) forceFan_ = false;
    else if (is(cmd, "ALERT_ON")) { forceAlert_ = true; buzzerMuted_ = false; }
    else if (is(cmd, "ALERT_OFF")) forceAlert_ = false;
    else if (is(cmd, "BUZZER_ON")) { forceBuzzer_ = true; buzzerMuted_ = false; }
    else if (is(cmd, "BUZZER_OFF")) { forceBuzzer_ = false; buzzerMuted_ = true; }
    else if (is(cmd, "BUZZER_AUTO")) { forceBuzzer_ = false; buzzerMuted_ = false; }
    else return false;
    recompute();
    return true;
  }

  const OutputState& outputs() const { return out_; }
  bool smokeDetected() const { return gasCritical_; }

  const char* status() const {
    if (tempCritical_ || gasCritical_) return "DANGER";
    if (tempWarning_ || gasWarning_) return "WARNING";
    return "NORMAL";
  }

 private:
  static bool is(const char* a, const char* b) { return strcmp(a, b) == 0; }

  void recompute() {
    const bool alarm = tempCritical_ || gasCritical_ || forceAlert_;

    // BUZZER_OFF chi tat tieng trong lan bao dong hien tai.
    if (!alarm) buzzerMuted_ = false;

    out_.alertLed = alarm;
    out_.tempLed = !alarm && (tempWarning_ || forceTempLed_);
    out_.gasLed = !alarm && (gasWarning_ || forceGasLed_);
    out_.buzzer = !buzzerMuted_ && (forceBuzzer_ || alarm);
    out_.fan = tempWarning_ || forceFan_;
  }

  bool tempWarning_ = false, tempCritical_ = false;
  bool gasWarning_ = false, gasCritical_ = false;
  bool forceAlert_ = false, forceGasLed_ = false, forceTempLed_ = false;
  bool forceBuzzer_ = false, forceFan_ = false;
  bool buzzerMuted_ = false;
  OutputState out_;
};
