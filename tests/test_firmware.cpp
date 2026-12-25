// Chay: g++ -std=c++17 -Wall -Wextra -o /tmp/t tests/test_firmware.cpp && /tmp/t
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../firmware/FactorySafety/LineReader.h"
#include "../firmware/FactorySafety/Telemetry.h"

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { printf("FAIL dong %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static SensorData at(float t, int gas, bool ok = true) {
  SensorData d; d.temperature = t; d.humidity = 60; d.gasAdc = gas; d.climateValid = ok; return d;
}
static std::string st(const SafetyLogic& s) { return s.status(); }

int main() {
  { SafetyLogic s;  // Nguong theo bang kiem thu trong bao cao
    s.update(at(39.99f, 1799)); CHECK(st(s) == "NORMAL" && !s.outputs().fan);
    s.update(at(40, 0)); CHECK(st(s) == "WARNING" && s.outputs().fan && s.outputs().tempLed && !s.outputs().alertLed);
    s.update(at(45, 0)); CHECK(st(s) == "WARNING" && !s.outputs().buzzer);
    s.update(at(45.01f, 0)); CHECK(st(s) == "DANGER" && s.outputs().alertLed && s.outputs().buzzer && s.outputs().fan && !s.outputs().tempLed);
    s.update(at(30, 1800)); CHECK(st(s) == "WARNING" && s.outputs().gasLed && !s.outputs().fan);
    s.update(at(30, 2500)); CHECK(st(s) == "WARNING" && !s.smokeDetected());
    s.update(at(30, 2501)); CHECK(st(s) == "DANGER" && s.smokeDetected() && s.outputs().buzzer);
    s.update(at(30, 500)); CHECK(st(s) == "NORMAL" && !s.outputs().alertLed && !s.outputs().buzzer);
  }
  { SafetyLogic s;  // Tat tieng chi co hieu luc trong lan bao dong do
    s.update(at(30, 3000)); CHECK(s.command("BUZZER_OFF"));
    s.update(at(30, 3000)); CHECK(!s.outputs().buzzer && s.outputs().alertLed);
    s.update(at(50, 3000)); CHECK(s.outputs().buzzer);  // them nguy hiem moi
    s.command("BUZZER_OFF"); s.update(at(30, 500)); s.update(at(30, 3000)); CHECK(s.outputs().buzzer);
  }
  { SafetyLogic s;  // Tat coi luc binh thuong khong lam cam lan bao dong sau
    s.command("BUZZER_ON"); CHECK(s.outputs().buzzer);
    s.command("BUZZER_OFF"); CHECK(!s.outputs().buzzer);
    s.update(at(30, 3000)); CHECK(s.outputs().buzzer);
  }
  { SafetyLogic s;  // SHT31 hong giua luc qua nhiet: giu bao dong
    s.update(at(50, 0)); s.update(at(0, 0, false)); CHECK(st(s) == "DANGER" && s.outputs().fan);
    s.update(at(30, 0)); CHECK(st(s) == "NORMAL" && !s.outputs().fan);
  }
  { SafetyLogic s;  // Lenh tay
    s.command("FAN_ON"); s.update(at(30, 0)); CHECK(s.outputs().fan);
    s.command("FAN_OFF"); CHECK(!s.outputs().fan);
    s.command("ALERT_ON"); CHECK(s.outputs().alertLed && s.outputs().buzzer);
    s.command("ALERT_OFF"); CHECK(!s.outputs().alertLed && !s.outputs().buzzer);
    s.command("LED_GAS_ON"); s.command("LED_TEMP_ON"); CHECK(s.outputs().gasLed && s.outputs().tempLed);
    CHECK(!s.command("FAN_ONN") && !s.command(""));
  }
  { LineReader<20> r; std::string got;  // Tach dong, dong qua dai
    for (char c : std::string("  cmd: x\r\nCMD: fan_on \r\n\n12345678901234567890FAN_OFF\nFAN_OFF\n"))
      if (r.push(c)) got += std::string(r.command()) + "|";
    CHECK(got == "CMD: X|FAN_ON|FAN_OFF|");
  }
  { SafetyLogic s; char j[320]; SensorData d = at(-12.345f, 4095); d.humidity = 100; d.gasVoltage = 3.3f; s.update(d);
    size_t n = buildTelemetry(j, sizeof j, d, s, 4294967295UL); CHECK(n > 0 && n < sizeof j);
    printf("%s\n", j);
    d.climateValid = false; buildTelemetry(j, sizeof j, d, s, 1); CHECK(std::string(j).find("\"temperature\":null") != std::string::npos);
    CHECK(buildTelemetry(j, 50, d, s, 1) == 0);
  }
  printf("OK: %d kiem tra\n", checks);
}
