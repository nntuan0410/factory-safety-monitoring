/*


  Thu vien can cai:
  - Adafruit SHT31 Library
  - Adafruit BusIO

  Serial Monitor:
  - Baud: 9600

  CC2530 UART2:
  - ESP32 GPIO17 (TX2) -> CC2530 RXD
  - ESP32 GPIO16 (RX2) <- CC2530 TXD
  - GND ESP32          -> GND CC2530
*/

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_SHT31.h>

// ==========================================================
// APP CONFIG
// ==========================================================
namespace AppConfig {
  // SHT31
  constexpr uint8_t SHT31_SDA_PIN = 21;
  constexpr uint8_t SHT31_SCL_PIN = 22;

  // MQ2
  constexpr uint8_t MQ2_ANALOG_PIN = 34;

  // CC2530 UART
  constexpr uint8_t ZIGBEE_RX_PIN = 16;
  constexpr uint8_t ZIGBEE_TX_PIN = 17;
  constexpr uint32_t ZIGBEE_BAUD = 9600;
  constexpr size_t ZIGBEE_MAX_COMMAND_LENGTH = 80;

  // Ngo ra
  constexpr uint8_t LED_ALERT_PIN = 12;
  constexpr uint8_t LED_GAS_PIN = 26;
  constexpr uint8_t LED_TEMP_PIN = 27;
  constexpr uint8_t BUZZER_PIN = 13;

  constexpr uint16_t BUZZER_FREQUENCY_HZ = 2000;
  constexpr uint8_t BUZZER_RESOLUTION_BITS = 8;
  constexpr uint8_t BUZZER_OFF_DUTY = 255;
  constexpr uint8_t RELAY_FAN_PIN = 23;

  // Neu relay kich muc LOW, doi:
  // RELAY_ON = LOW va RELAY_OFF = HIGH.
  constexpr uint8_t OUTPUT_ON = HIGH;
  constexpr uint8_t OUTPUT_OFF = LOW;
  constexpr uint8_t RELAY_ON = HIGH;
  constexpr uint8_t RELAY_OFF = LOW;

  // Nguong nhiet do
  constexpr float TEMP_WARNING_THRESHOLD_C = 40.0f;
  constexpr float TEMP_CRITICAL_THRESHOLD_C = 45.0f;

  // Nguong MQ2
  constexpr int MQ2_WARNING_THRESHOLD_ADC = 1800;
  constexpr int MQ2_CRITICAL_THRESHOLD_ADC = 2500;

  // Chu ky doc va gui du lieu
  constexpr unsigned long SENSOR_READ_INTERVAL_MS = 3000UL;
}

// ==========================================================
// DEBUG LOG
// ==========================================================
#define DEBUG_ENABLED 1

#if DEBUG_ENABLED
  #define DEBUG_BEGIN(baud) Serial.begin(baud)
  #define DEBUG_PRINT(text) Serial.print(text)
  #define DEBUG_PRINTLN(text) Serial.println(text)
  #define DEBUG_PRINTF(...) Serial.printf(__VA_ARGS__)
#else
  #define DEBUG_BEGIN(baud)
  #define DEBUG_PRINT(text)
  #define DEBUG_PRINTLN(text)
  #define DEBUG_PRINTF(...)
#endif

// ==========================================================

// SHT31 SENSOR
// ==========================================================
class SHT31Sensor {
  private:
    Adafruit_SHT31 sensor;
    uint8_t address;
    float temperature;
    float humidity;

  public:
    explicit SHT31Sensor(uint8_t addr = 0x44);

    bool begin(int sdaPin = 21, int sclPin = 22);
    bool readData();

    float getTemperature() const;
    float getHumidity() const;
};

SHT31Sensor::SHT31Sensor(uint8_t addr)
  : address(addr),
    temperature(0.0f),
    humidity(0.0f) {
}

bool SHT31Sensor::begin(int sdaPin, int sclPin) {
  Wire.begin(sdaPin, sclPin);
  Wire.setClock(100000);

  delay(100);

  return sensor.begin(address);
}

bool SHT31Sensor::readData() {
  float newTemperature = sensor.readTemperature();
  float newHumidity = sensor.readHumidity();

  if (isnan(newTemperature) || isnan(newHumidity)) {
    return false;
  }


  temperature = newTemperature;
  humidity = newHumidity;
  return true;
}

float SHT31Sensor::getTemperature() const {
  return temperature;
}

float SHT31Sensor::getHumidity() const {
  return humidity;
}

// ==========================================================
// MQ2 SENSOR
// ==========================================================
class MQ2Sensor {
  private:
    int analogPin;
    int smokeThreshold;
    int adcValue;
    float voltage;

  public:
    MQ2Sensor(int pin, int threshold = 1800);

    void begin();
    void readData();

    int getADC() const;
    float getVoltage() const;
    bool isSmokeDetected() const;
    void setThreshold(int threshold);
};

MQ2Sensor::MQ2Sensor(int pin, int threshold)
  : analogPin(pin),
    smokeThreshold(threshold),
    adcValue(0),
    voltage(0.0f) {
}


void MQ2Sensor::begin() {
  pinMode(analogPin, INPUT);
}

void MQ2Sensor::readData() {
  adcValue = analogRead(analogPin);
  voltage = adcValue * 3.3f / 4095.0f;
}

int MQ2Sensor::getADC() const {
  return adcValue;
}

float MQ2Sensor::getVoltage() const {
  return voltage;
}

bool MQ2Sensor::isSmokeDetected() const {
  return adcValue >= smokeThreshold;
}

void MQ2Sensor::setThreshold(int threshold) {
  smokeThreshold = threshold;
}

// ==========================================================
// SENSOR MANAGER
// ==========================================================
struct SensorData {
  float temperature;
  float humidity;
  int gasADC;
  float gasVoltage;
  bool smokeDetected;
  bool sht31Valid;
};

class SensorManager {
  private:
    SHT31Sensor sht31;
    MQ2Sensor mq2;
    SensorData currentData;

    bool sht31Available;

  public:
    SensorManager();

    bool begin();
    void read();
    const SensorData& getData() const;
    void printDebug() const;
};

SensorManager::SensorManager()
  : sht31(0x44),
    mq2(
      AppConfig::MQ2_ANALOG_PIN,
      AppConfig::MQ2_WARNING_THRESHOLD_ADC
    ),
    currentData(),
    sht31Available(false) {
  currentData.temperature = 0.0f;
  currentData.humidity = 0.0f;
  currentData.gasADC = 0;
  currentData.gasVoltage = 0.0f;
  currentData.smokeDetected = false;
  currentData.sht31Valid = false;
}

bool SensorManager::begin() {
  sht31Available = sht31.begin(
    AppConfig::SHT31_SDA_PIN,
    AppConfig::SHT31_SCL_PIN
  );

  mq2.begin();

  if (sht31Available) {
    DEBUG_PRINTLN("[SENSOR] SHT31 initialized");
  }
  else {
    DEBUG_PRINTLN("[SENSOR] ERROR: SHT31 not found");
  }


  DEBUG_PRINTLN("[SENSOR] MQ2 initialized");
  return sht31Available;
}

void SensorManager::read() {
  currentData.sht31Valid = false;

  // Neu SHT31 chua duoc nhan, thu khoi tao lai.
  if (!sht31Available) {
    DEBUG_PRINTLN("[SENSOR] Retrying SHT31...");

    sht31Available = sht31.begin(
      AppConfig::SHT31_SDA_PIN,
      AppConfig::SHT31_SCL_PIN
    );

    if (sht31Available) {
      DEBUG_PRINTLN("[SENSOR] SHT31 connected again");
    }
    else {
      DEBUG_PRINTLN("[SENSOR] SHT31 still not found");
    }
  }

  if (sht31Available) {
    if (sht31.readData()) {
      currentData.temperature =
        sht31.getTemperature();

      currentData.humidity =
        sht31.getHumidity();

      currentData.sht31Valid = true;
    }
    else {
      DEBUG_PRINTLN(
        "[SENSOR] ERROR: Cannot read SHT31"
      );

      // Cho phep chu ky sau khoi tao lai cam bien.
      sht31Available = false;
    }

  }

  mq2.readData();

  currentData.gasADC = mq2.getADC();
  currentData.gasVoltage = mq2.getVoltage();
  currentData.smokeDetected =
    mq2.isSmokeDetected();
}

const SensorData& SensorManager::getData() const {
  return currentData;
}

void SensorManager::printDebug() const {
  DEBUG_PRINTLN("");
  DEBUG_PRINTLN("========== SENSOR DATA ==========");

  if (currentData.sht31Valid) {
    DEBUG_PRINTF(
      "Temperature : %.2f C\n",
      currentData.temperature
    );
    DEBUG_PRINTF(
      "Humidity    : %.2f %%\n",
      currentData.humidity
    );
  }
  else {
    DEBUG_PRINTLN("Temperature : N/A");
    DEBUG_PRINTLN("Humidity    : N/A");
  }

  DEBUG_PRINTF("MQ2 ADC     : %d\n", currentData.gasADC);
  DEBUG_PRINTF("MQ2 voltage : %.3f V\n", currentData.gasVoltage);
  DEBUG_PRINTF(
    "Smoke       : %s\n",
    currentData.smokeDetected ? "DETECTED" : "NORMAL"
  );
}

// ==========================================================

// OUTPUT CONTROLLER
// ==========================================================
class OutputController {
  private:
    bool tempWarning;
    bool tempCritical;
    bool gasWarning;
    bool gasCritical;

    bool forceAlertLed;
    bool forceGasLed;
    bool forceTempLed;

    bool manualBuzzerState;
    bool buzzerMuted;
    bool manualFanState;
    bool buzzerPwmReady;
    bool buzzerToneRunning;

    bool alertLedState;
    bool gasLedState;
    bool tempLedState;
    bool buzzerState;
    bool fanState;

    void applyOutputs();
    void printDebug() const;

  public:
    OutputController();

    void begin();
    void updateFromSensors(const SensorData& data);
    void handleCommand(const String& command);

    bool isAlertLedOn() const;
    bool isGasLedOn() const;
    bool isTempLedOn() const;
    bool isBuzzerOn() const;
    bool isFanOn() const;
};


OutputController::OutputController()
  : tempWarning(false),
    tempCritical(false),
    gasWarning(false),
    gasCritical(false),
    forceAlertLed(false),
    forceGasLed(false),
    forceTempLed(false),
    manualBuzzerState(false),
    buzzerMuted(false),
    manualFanState(false),
    buzzerPwmReady(false),
    buzzerToneRunning(false),
    alertLedState(false),
    gasLedState(false),
    tempLedState(false),
    buzzerState(false),
    fanState(false) {
}

void OutputController::begin() {
  pinMode(AppConfig::LED_ALERT_PIN, OUTPUT);
  pinMode(AppConfig::LED_GAS_PIN, OUTPUT);
  pinMode(AppConfig::LED_TEMP_PIN, OUTPUT);
  pinMode(AppConfig::BUZZER_PIN, OUTPUT);
  pinMode(AppConfig::RELAY_FAN_PIN, OUTPUT);

  // Buzzer low-trigger: HIGH la tat.
  // Chi attach LEDC khi can bat buzzer.
  digitalWrite(AppConfig::BUZZER_PIN, HIGH);
  buzzerPwmReady = false;
  buzzerToneRunning = false;
  DEBUG_PRINTLN("[OUTPUT] Buzzer initialized in OFF state");

  digitalWrite(
    AppConfig::LED_ALERT_PIN,
    AppConfig::OUTPUT_OFF
  );
  digitalWrite(
    AppConfig::LED_GAS_PIN,
    AppConfig::OUTPUT_OFF
  );

  digitalWrite(
    AppConfig::LED_TEMP_PIN,
    AppConfig::OUTPUT_OFF
  );
  digitalWrite(
    AppConfig::RELAY_FAN_PIN,
    AppConfig::RELAY_OFF
  );

  DEBUG_PRINTLN("[OUTPUT] Outputs initialized");
}

void OutputController::updateFromSensors(
  const SensorData& data
) {
  tempWarning =
    data.sht31Valid &&
    data.temperature >=
      AppConfig::TEMP_WARNING_THRESHOLD_C;

  tempCritical =
    data.sht31Valid &&
    data.temperature >
      AppConfig::TEMP_CRITICAL_THRESHOLD_C;

  gasWarning =
    data.gasADC >=
      AppConfig::MQ2_WARNING_THRESHOLD_ADC;

  gasCritical =
    data.gasADC >
      AppConfig::MQ2_CRITICAL_THRESHOLD_ADC;

  applyOutputs();
}

void OutputController::handleCommand(
  const String& inputCommand
) {
  String command = inputCommand;
  command.trim();
  command.toUpperCase();


  DEBUG_PRINTF(
    "[CONTROL] Command: %s\n",
    command.c_str()
  );

  if (command == "LED_GAS_ON") {
    forceGasLed = true;
  }
  else if (command == "LED_GAS_OFF") {
    forceGasLed = false;
  }
  else if (command == "LED_TEMP_ON") {
    forceTempLed = true;
  }
  else if (command == "LED_TEMP_OFF") {
    forceTempLed = false;
  }
  else if (command == "ALERT_ON") {
    forceAlertLed = true;

    // Moi lan bat Alert, buzzer duoc phep keu theo.
    buzzerMuted = false;
  }
  else if (command == "ALERT_OFF") {
    forceAlertLed = false;
  }
  else if (command == "BUZZER_ON") {
    // Bat thu cong va huy che do mute.
    manualBuzzerState = true;
    buzzerMuted = false;
  }
  else if (command == "BUZZER_OFF") {
    // Tat hoan toan, ke ca khi he thong dang DANGER.
    manualBuzzerState = false;
    buzzerMuted = true;
  }
  else if (command == "BUZZER_AUTO") {
    // Tro lai che do tu dong: chi keu khi DANGER.
    manualBuzzerState = false;
    buzzerMuted = false;
  }

  else if (command == "FAN_ON") {
    manualFanState = true;
  }
  else if (command == "FAN_OFF") {
    manualFanState = false;
  }
  else {
    DEBUG_PRINTLN("[CONTROL] Unknown command");
  }

  applyOutputs();
}

void OutputController::applyOutputs() {
  bool criticalAlarm =
    tempCritical ||
    gasCritical ||
    forceAlertLed;

  alertLedState = criticalAlarm;

  if (alertLedState) {
    tempLedState = false;
    gasLedState = false;
  }
  else {
    tempLedState =
      (tempWarning && !tempCritical) ||
      forceTempLed;

    gasLedState =
      (gasWarning && !gasCritical) ||
      forceGasLed;
  }

  // Khi LED Alert bat, buzzer se keu theo.
  // BUZZER_OFF van co the mute buzzer trong khi LED Alert van sang.
  buzzerState =
    !buzzerMuted &&
    (
      manualBuzzerState ||
      alertLedState

    );

  // Quat tu dong bat tu 40 C tro len,
  // hoac bat bang lenh FAN_ON.
  fanState =
    tempWarning ||
    manualFanState;

  digitalWrite(
    AppConfig::LED_ALERT_PIN,
    alertLedState
      ? AppConfig::OUTPUT_ON
      : AppConfig::OUTPUT_OFF
  );

  digitalWrite(
    AppConfig::LED_TEMP_PIN,
    tempLedState
      ? AppConfig::OUTPUT_ON
      : AppConfig::OUTPUT_OFF
  );

  digitalWrite(
    AppConfig::LED_GAS_PIN,
    gasLedState
      ? AppConfig::OUTPUT_ON
      : AppConfig::OUTPUT_OFF
  );

  if (buzzerState) {
    if (!buzzerToneRunning) {
      buzzerPwmReady = ledcAttach(
        AppConfig::BUZZER_PIN,
        AppConfig::BUZZER_FREQUENCY_HZ,
        AppConfig::BUZZER_RESOLUTION_BITS
      );

      if (buzzerPwmReady) {
        ledcWriteTone(
          AppConfig::BUZZER_PIN,
          AppConfig::BUZZER_FREQUENCY_HZ
        );


        buzzerToneRunning = true;
        DEBUG_PRINTLN("[BUZZER] PWM ON");
      }
      else {
        DEBUG_PRINTLN("[BUZZER] ERROR: Cannot attach PWM");
      }
    }
  }
  else {
    if (buzzerToneRunning || buzzerPwmReady) {
      ledcWriteTone(AppConfig::BUZZER_PIN, 0);
      ledcDetach(AppConfig::BUZZER_PIN);

      buzzerToneRunning = false;
      buzzerPwmReady = false;
    }

    // Sau khi detach PWM, ep chan IN len HIGH de tat chac chan.
    pinMode(AppConfig::BUZZER_PIN, OUTPUT);
    digitalWrite(AppConfig::BUZZER_PIN, HIGH);

    DEBUG_PRINTLN("[BUZZER] PWM OFF");
  }

  digitalWrite(
    AppConfig::RELAY_FAN_PIN,
    fanState
      ? AppConfig::RELAY_ON
      : AppConfig::RELAY_OFF
  );

  printDebug();
}

void OutputController::printDebug() const {
  DEBUG_PRINTLN("========== OUTPUT STATE =========");
  DEBUG_PRINTF(
    "Temp warning : %s\n",
    tempWarning ? "YES" : "NO"
  );
  DEBUG_PRINTF(

    "Temp critical: %s\n",
    tempCritical ? "YES" : "NO"
  );
  DEBUG_PRINTF(
    "Gas warning  : %s\n",
    gasWarning ? "YES" : "NO"
  );
  DEBUG_PRINTF(
    "Gas critical : %s\n",
    gasCritical ? "YES" : "NO"
  );
  DEBUG_PRINTF(
    "Alert LED    : %s\n",
    alertLedState ? "ON" : "OFF"
  );
  DEBUG_PRINTF(
    "Temp LED     : %s\n",
    tempLedState ? "ON" : "OFF"
  );
  DEBUG_PRINTF(
    "Gas LED      : %s\n",
    gasLedState ? "ON" : "OFF"
  );
  DEBUG_PRINTF(
    "Buzzer       : %s\n",
    buzzerState ? "ON" : "OFF"
  );
  DEBUG_PRINTF(
    "Fan relay    : %s\n",
    fanState ? "ON" : "OFF"
  );
}

bool OutputController::isAlertLedOn() const {
  return alertLedState;
}

bool OutputController::isGasLedOn() const {
  return gasLedState;
}

bool OutputController::isTempLedOn() const {

  return tempLedState;
}

bool OutputController::isBuzzerOn() const {
  return buzzerState;
}

bool OutputController::isFanOn() const {
  return fanState;
}

// ==========================================================
// ZIGBEE MANAGER
// ==========================================================
class ZigbeeManager {
  private:
    HardwareSerial& zigbeeSerial;
    OutputController* outputController;
    String receiveBuffer;

    void processReceivedLine(String line);
    String buildStatusText(const SensorData& data) const;

  public:
    explicit ZigbeeManager(HardwareSerial& serialPort);

    void begin(OutputController& outputs);
    void loop();

    void sendSensorData(
      const SensorData& data,
      const OutputController& outputs
    );

    void sendText(const String& text);
};

ZigbeeManager::ZigbeeManager(
  HardwareSerial& serialPort
)
  : zigbeeSerial(serialPort),
    outputController(nullptr),

    receiveBuffer() {
}

void ZigbeeManager::begin(
  OutputController& outputs
) {
  outputController = &outputs;

  receiveBuffer.reserve(
    AppConfig::ZIGBEE_MAX_COMMAND_LENGTH
  );

  zigbeeSerial.begin(
    AppConfig::ZIGBEE_BAUD,
    SERIAL_8N1,
    AppConfig::ZIGBEE_RX_PIN,
    AppConfig::ZIGBEE_TX_PIN
  );

  DEBUG_PRINTF(
    "[ZIGBEE] UART started: %lu baud | RX=%u | TX=%u\n",
    static_cast<unsigned long>(AppConfig::ZIGBEE_BAUD),
    AppConfig::ZIGBEE_RX_PIN,
    AppConfig::ZIGBEE_TX_PIN
  );

  sendText("ESP32_ZIGBEE_READY");
}

void ZigbeeManager::loop() {
  while (zigbeeSerial.available() > 0) {
    char receivedChar =
      static_cast<char>(zigbeeSerial.read());

    if (receivedChar == '\r') {
      continue;
    }

    if (receivedChar == '\n') {
      if (receiveBuffer.length() > 0) {
        processReceivedLine(receiveBuffer);
        receiveBuffer = "";

      }

      continue;
    }

    if (
      receiveBuffer.length() <
      AppConfig::ZIGBEE_MAX_COMMAND_LENGTH
    ) {
      receiveBuffer += receivedChar;
    }
    else {
      DEBUG_PRINTLN(
        "[ZIGBEE] Receive buffer overflow"
      );
      receiveBuffer = "";
    }
  }
}

void ZigbeeManager::processReceivedLine(
  String line
) {
  line.trim();

  if (line.length() == 0) {
    return;
  }

  DEBUG_PRINTF(
    "[ZIGBEE RX] %s\n",
    line.c_str()
  );

  if (line.startsWith("CMD:")) {
    line.remove(0, 4);
    line.trim();
  }

  if (outputController != nullptr) {
    outputController->handleCommand(line);
    sendText("ACK:" + line);

  }
}

String ZigbeeManager::buildStatusText(
  const SensorData& data
) const {
  bool danger =
    (
      data.sht31Valid &&
      data.temperature >
        AppConfig::TEMP_CRITICAL_THRESHOLD_C
    ) ||
    data.gasADC >
      AppConfig::MQ2_CRITICAL_THRESHOLD_ADC;

  bool warning =
    (
      data.sht31Valid &&
      data.temperature >=
        AppConfig::TEMP_WARNING_THRESHOLD_C
    ) ||
    data.gasADC >=
      AppConfig::MQ2_WARNING_THRESHOLD_ADC;

  if (danger) {
    return "DANGER";
  }

  if (warning) {
    return "WARNING";
  }

  return "NORMAL";
}

void ZigbeeManager::sendSensorData(
  const SensorData& data,
  const OutputController& outputs
) {
  String payload;
  payload.reserve(280);


  payload += "{";

  payload += "\"temperature\":";
  if (data.sht31Valid) {
    payload += String(data.temperature, 2);
  }
  else {
    payload += "null";
  }

  payload += ",\"humidity\":";
  if (data.sht31Valid) {
    payload += String(data.humidity, 2);
  }
  else {
    payload += "null";
  }

  payload += ",\"gas_adc\":";
  payload += String(data.gasADC);

  payload += ",\"gas_voltage\":";
  payload += String(data.gasVoltage, 3);

  payload += ",\"smoke\":\"";
  payload += (
    data.gasADC >
      AppConfig::MQ2_CRITICAL_THRESHOLD_ADC
      ? "SMOKE_DETECTED"
      : "NORMAL"
  );
  payload += "\"";

  payload += ",\"status\":\"";
  payload += buildStatusText(data);
  payload += "\"";

  payload += ",\"alert\":";
  payload +=
    outputs.isAlertLedOn() ? "true" : "false";

  payload += ",\"led_temp\":";

  payload +=
    outputs.isTempLedOn() ? "true" : "false";

  payload += ",\"led_gas\":";
  payload +=
    outputs.isGasLedOn() ? "true" : "false";

  payload += ",\"buzzer\":";
  payload +=
    outputs.isBuzzerOn() ? "true" : "false";

  payload += ",\"fan\":";
  payload +=
    outputs.isFanOn() ? "true" : "false";

  payload += ",\"uptime_ms\":";
  payload += String(millis());

  payload += "}";

  zigbeeSerial.println(payload);

  DEBUG_PRINTF(
    "System       : %s\n",
    buildStatusText(data).c_str()
  );
  DEBUG_PRINTF(
    "Uptime       : %lu ms\n",
    millis()
  );
  DEBUG_PRINTF(
    "[ZIGBEE TX] %s\n",
    payload.c_str()
  );
  DEBUG_PRINTLN("=================================");
}

void ZigbeeManager::sendText(
  const String& text
) {
  zigbeeSerial.println(text);


  DEBUG_PRINTF(
    "[ZIGBEE TX] %s\n",
    text.c_str()
  );
}

// ==========================================================
// MAIN PROGRAM
// ==========================================================
SensorManager sensors;
OutputController outputs;
ZigbeeManager zigbee(Serial2);

unsigned long lastSensorRead = 0;

void setup() {
  DEBUG_BEGIN(9600);
  delay(500);

  DEBUG_PRINTLN("");
  DEBUG_PRINTLN("==================================");
  DEBUG_PRINTLN(" FACTORY SAFETY - ZIGBEE VERSION ");
  DEBUG_PRINTLN("==================================");

  outputs.begin();
  sensors.begin();
  zigbee.begin(outputs);
}

void loop() {
  // Luon kiem tra lenh dieu khien tu Raspberry Pi.
  zigbee.loop();

  unsigned long now = millis();

  if (
    now - lastSensorRead >=
    AppConfig::SENSOR_READ_INTERVAL_MS
  ) {
    lastSensorRead = now;

    sensors.read();

    sensors.printDebug();

    const SensorData& data =
      sensors.getData();

    outputs.updateFromSensors(data);
    zigbee.sendSensorData(data, outputs);
  }
}
