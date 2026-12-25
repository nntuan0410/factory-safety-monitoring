/*
  Factory Safety - node cam bien ESP32

  Thu vien: Adafruit SHT31 Library, Adafruit BusIO
  Board:    esp32 by Espressif, phien ban 3.x
  Serial Monitor: 115200 baud

  Noi CC2530: GPIO17 (TX2) -> RXD, GPIO16 (RX2) <- TXD, chung GND
*/
#include <Adafruit_SHT31.h>
#include <Arduino.h>
#include <Wire.h>

#include "Config.h"
#include "LineReader.h"
#include "SafetyLogic.h"
#include "Telemetry.h"

#if ESP_ARDUINO_VERSION_MAJOR < 3
#error "Can ESP32 Arduino core 3.x (ledcAttach). Cap nhat trong Boards Manager."
#endif

#define DEBUG_ENABLED 1
#if DEBUG_ENABLED
#define LOG(...) Serial.printf(__VA_ARGS__)
#else
#define LOG(...) do {} while (0)
#endif

static Adafruit_SHT31 sht31;
static bool sht31Ready = false;
static SensorData sensorData;
static SafetyLogic safety;
static LineReader<Config::MAX_COMMAND_LENGTH> commandLine;
static HardwareSerial& zigbee = Serial2;
static uint32_t lastRead = 0;

// ---------------------------------------------------------------- Cam bien
static void readSensors() {
  if (!sht31Ready) {
    sht31Ready = sht31.begin(Config::SHT31_ADDRESS);
    if (!sht31Ready) LOG("[SENSOR] Khong tim thay SHT31, se thu lai\n");
  }

  sensorData.climateValid = false;
  if (sht31Ready) {
    float t = NAN, h = NAN;
    // readBoth() do mot lan, thay cho hai lan do rieng.
    if (sht31.readBoth(&t, &h) && !isnan(t) && !isnan(h)) {
      sensorData.temperature = t;
      sensorData.humidity = h;
      sensorData.climateValid = true;
    } else {
      LOG("[SENSOR] Loi doc SHT31\n");
      sht31Ready = false;  // Khoi tao lai o chu ky sau
    }
  }

  uint32_t sum = 0;
  for (uint8_t i = 0; i < Config::MQ2_SAMPLES; ++i) sum += analogRead(Config::MQ2_PIN);
  sensorData.gasAdc = sum / Config::MQ2_SAMPLES;
  sensorData.gasVoltage = sensorData.gasAdc * 3.3f / 4095.0f;
}

// ----------------------------------------------------------------- Ngo ra
static void setFan(bool on) {
  digitalWrite(Config::FAN_RELAY_PIN, on == Config::FAN_RELAY_ACTIVE_HIGH ? HIGH : LOW);
}

static void setBuzzer(bool on) {
  static bool running = false;
  if (on == running) return;

  if (on) {
    if (!ledcAttach(Config::BUZZER_PIN, Config::BUZZER_FREQUENCY_HZ,
                    Config::BUZZER_RESOLUTION_BITS)) {
      LOG("[BUZZER] Khong gan duoc PWM, se thu lai\n");
      return;
    }
    ledcWriteTone(Config::BUZZER_PIN, Config::BUZZER_FREQUENCY_HZ);
  } else {
    ledcDetach(Config::BUZZER_PIN);
    pinMode(Config::BUZZER_PIN, OUTPUT);
    digitalWrite(Config::BUZZER_PIN, HIGH);
  }
  running = on;
}

static void applyOutputs() {
  const OutputState& o = safety.outputs();
  digitalWrite(Config::LED_ALERT_PIN, o.alertLed);
  digitalWrite(Config::LED_GAS_PIN, o.gasLed);
  digitalWrite(Config::LED_TEMP_PIN, o.tempLed);
  setBuzzer(o.buzzer);
  setFan(o.fan);
}

static void beginOutputs() {
  for (uint8_t pin : {Config::LED_ALERT_PIN, Config::LED_GAS_PIN, Config::LED_TEMP_PIN,
                      Config::BUZZER_PIN, Config::FAN_RELAY_PIN}) {
    pinMode(pin, OUTPUT);
  }
  digitalWrite(Config::BUZZER_PIN, HIGH);  // Tat buzzer kich muc LOW
  applyOutputs();
}

// ----------------------------------------------------------------- Zigbee
static void sendTelemetry() {
  char json[320];
  if (buildTelemetry(json, sizeof(json), sensorData, safety, millis()) == 0) {
    LOG("[ZIGBEE] Khung JSON qua dai\n");
    return;
  }
  zigbee.println(json);
  LOG("[ZIGBEE TX] %s\n", json);
}

static void pollCommands() {
  bool changed = false;
  while (zigbee.available() > 0) {
    if (!commandLine.push(static_cast<char>(zigbee.read()))) continue;

    const char* cmd = commandLine.command();
    if (*cmd == '\0') continue;

    const bool ok = safety.command(cmd);
    LOG("[ZIGBEE RX] %s -> %s\n", cmd, ok ? "OK" : "khong hop le");
    zigbee.printf("%s:%s\n", ok ? "ACK" : "ERR", cmd);
    changed |= ok;
  }
  if (changed) {
    applyOutputs();
    // Bao trang thai moi ngay de dashboard khong phai cho het chu ky 3 giay.
    if (lastRead != 0) sendTelemetry();
  }
}

// ------------------------------------------------------------------- Main
void setup() {
#if DEBUG_ENABLED
  Serial.begin(Config::DEBUG_BAUD);
#endif
  beginOutputs();

  Wire.begin(Config::SHT31_SDA_PIN, Config::SHT31_SCL_PIN);
  Wire.setClock(100000);
  pinMode(Config::MQ2_PIN, INPUT);

  zigbee.setTxBufferSize(Config::ZIGBEE_TX_BUFFER);
  zigbee.begin(Config::ZIGBEE_BAUD, SERIAL_8N1, Config::ZIGBEE_RX_PIN,
               Config::ZIGBEE_TX_PIN);
  zigbee.println("ESP32_ZIGBEE_READY");
  LOG("\nFactory Safety - Zigbee node san sang\n");
}

void loop() {
  pollCommands();

  const uint32_t now = millis();
  if (now - lastRead >= Config::SENSOR_INTERVAL_MS) {
    lastRead = now;
    readSensors();
    safety.update(sensorData);
    applyOutputs();
    sendTelemetry();
  }
}
