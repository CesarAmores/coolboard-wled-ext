#include "usermod_coolpad_ca.h"

// ================== CONFIG ==================

static constexpr uint8_t pinFanA     = 25;   // PWM fan A
static constexpr uint8_t pinFanB     = 26;   // PWM fan B
static constexpr uint8_t pinStandby  = 33;   // STBY TB6612 / EN
static constexpr uint8_t pinOneWire  = 4;    // DS18B20

static constexpr uint8_t pwmChA  = 0;
static constexpr uint8_t pwmChB  = 1;
static constexpr uint32_t pwmFreq = 25000;   // 25 kHz (silenzioso)
static constexpr uint8_t pwmRes   = 8;       // 0–255

// ================== VARIABILI ==================

uint8_t speedA = 0;
uint8_t speedB = 0;

float temps[3] = {NAN, NAN, NAN};
unsigned long lastTempRead = 0;
unsigned long lastMqttPub  = 0;

bool initialized = false;

// ================== SENSORI ==================

OneWire oneWire(pinOneWire);
DallasTemperature sensors(&oneWire);
DeviceAddress sensorAddr[3];

// ================== PWM ==================

void UsermodCoolpadCa::applyPWM() {
#ifdef ARDUINO_ARCH_ESP32
  uint8_t a = constrain(speedA, 0, 255);
  uint8_t b = constrain(speedB, 0, 255);

  if (a > 0 && a < 50) a = 50;
  if (b > 0 && b < 50) b = 50;

  Serial.printf(
    "[PWM] speedA=%d -> dutyA=%d | speedB=%d -> dutyB=%d\n",
    speedA, a, speedB, b
  );

  ledcWrite(pwmChA, a);
  ledcWrite(pwmChB, b);
#endif
}

// ================== MQTT ==================

void UsermodCoolpadCa::publishState() {
  if (!WLED_MQTT_CONNECTED || !mqtt) return;
  if (millis() - lastMqttPub < 2000) return;

  lastMqttPub = millis();

  StaticJsonDocument<256> doc;
  doc["speedA"] = speedA;
  doc["speedB"] = speedB;

  JsonArray t = doc.createNestedArray("temps");
  for (uint8_t i = 0; i < 3; i++)
    t.add(isnan(temps[i]) ? -127.0 : roundf(temps[i] * 10.0f) / 10.0f);

  char payload[256];
  size_t len = serializeJson(doc, payload);

  String topic = String(mqttDeviceTopic) + F("/coolpad/state");
  mqtt->publish(topic.c_str(), 0, false, payload, len);

  Serial.print("[MQTT] TX: ");
  Serial.println(payload);
}

bool UsermodCoolpadCa::onMqttMessage(char* topic, char* payload, size_t len) {
  String expected = String(mqttDeviceTopic) + F("/coolpad/set");
  if (String(topic) != expected) return false;

  char buf[len + 1];
  memcpy(buf, payload, len);
  buf[len] = '\0';

  Serial.print("[MQTT] RX: ");
  Serial.println(buf);

  StaticJsonDocument<256> doc;
  if (deserializeJson(doc, buf)) {
    Serial.println("[MQTT] JSON ERROR");
    return false;
  }

  bool changed = false;

  if (doc.containsKey("speedA")) {
    uint8_t old = speedA;
    speedA = constrain(doc["speedA"], 0, 255);
    Serial.printf("[MQTT] speedA %d -> %d\n", old, speedA);
    changed = true;
  }

  if (doc.containsKey("speedB")) {
    uint8_t old = speedB;
    speedB = constrain(doc["speedB"], 0, 255);
    Serial.printf("[MQTT] speedB %d -> %d\n", old, speedB);
    changed = true;
  }

  if (changed) {
    applyPWM();
    publishState();
  }

  return true;
}

void UsermodCoolpadCa::onMqttConnect(bool) {
  if (!mqtt) return;
  String topic = String(mqttDeviceTopic) + F("/coolpad/set");
  mqtt->subscribe(topic.c_str(), 0);
  Serial.println("[MQTT] subscribed to /coolpad/set");
  publishState();
}

// ================== LIFECYCLE ==================

void UsermodCoolpadCa::setup() {
#ifdef ARDUINO_ARCH_ESP32
  Serial.println("[Coolpad] setup()");

  pinMode(pinStandby, OUTPUT);
  digitalWrite(pinStandby, HIGH);
  Serial.printf("[Coolpad] STBY pin %d = HIGH\n", pinStandby);

  ledcSetup(pwmChA, pwmFreq, pwmRes);
  ledcSetup(pwmChB, pwmFreq, pwmRes);
  ledcAttachPin(pinFanA, pwmChA);
  ledcAttachPin(pinFanB, pwmChB);

  Serial.printf(
    "[Coolpad] PWM A pin=%d ch=%d | PWM B pin=%d ch=%d | %d Hz\n",
    pinFanA, pwmChA, pinFanB, pwmChB, pwmFreq
  );

  sensors.begin();
  for (uint8_t i = 0; i < 3; i++) {
    if (!sensors.getAddress(sensorAddr[i], i))
      Serial.printf("[TEMP] sensore %d NON trovato\n", i);
    else
      Serial.printf("[TEMP] sensore %d OK\n", i);
  }

  applyPWM();
  initialized = true;

  Serial.println("[Coolpad] READY");
#endif
}

void UsermodCoolpadCa::loop() {
  if (!initialized) return;

  if (millis() - lastTempRead > 2000) {
    lastTempRead = millis();

    sensors.requestTemperatures();
    for (uint8_t i = 0; i < 3; i++)
      temps[i] = sensors.getTempC(sensorAddr[i]);

    Serial.printf(
      "[TEMP] %.1f %.1f %.1f\n",
      temps[0], temps[1], temps[2]
    );

    publishState();
  }
}

// ================== UI WLED ==================

void UsermodCoolpadCa::addToJsonInfo(JsonObject& root) {
  JsonObject user = root["u"];
  if (user.isNull()) user = root.createNestedObject("u");

  JsonObject coolpad = user.createNestedObject(F("Coolpad"));
  coolpad[F("Fan A")] = speedA;
  coolpad[F("Fan B")] = speedB;

  JsonArray t = coolpad.createNestedArray(F("Temps"));
  for (uint8_t i = 0; i < 3; i++)
    t.add(isnan(temps[i]) ? -127.0 : temps[i]);
}

void UsermodCoolpadCa::addToConfig(JsonObject& root) {
  JsonObject cfg = root.createNestedObject(F("coolpad"));
  cfg["speedA"] = speedA;
  cfg["speedB"] = speedB;
}

bool UsermodCoolpadCa::readFromConfig(JsonObject& root) {
  JsonObject cfg = root[F("coolpad")];
  if (cfg.isNull()) return false;

  speedA = cfg["speedA"] | 0;
  speedB = cfg["speedB"] | 0;

  applyPWM(); // <--- AGGIUNGI QUESTO! Altrimenti i pin non lo sanno.
  return true;
}

// ================== REGISTRAZIONE ==================

static UsermodCoolpadCa usermod_coolpadca;
REGISTER_USERMOD(usermod_coolpadca);
