#include "usermod_coolpad_ca.h"

// ---------- METODI PRIVATI ----------

void UsermodCoolpadCa::applyPWM() {
#ifdef ARDUINO_ARCH_ESP32
  uint8_t a = constrain(speedA, 0, 255);
  uint8_t b = constrain(speedB, 0, 255);

  if (a > 0 && a < 50) a = 50;
  if (b > 0 && b < 50) b = 50;

  ledcWrite(pwmChA, a);
  ledcWrite(pwmChB, b);
#endif
}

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
}

// ---------- CICLO VITA ----------

void UsermodCoolpadCa::setup() {
#ifdef ARDUINO_ARCH_ESP32
  pinMode(pinStandby, OUTPUT);
  digitalWrite(pinStandby, HIGH);

  ledcSetup(pwmChA, pwmFreq, pwmRes);
  ledcSetup(pwmChB, pwmFreq, pwmRes);
  ledcAttachPin(pinFanA, pwmChA);
  ledcAttachPin(pinFanB, pwmChB);

  sensors.begin();
  for (uint8_t i = 0; i < 3; i++)
    sensors.getAddress(sensorAddr[i], i);

  applyPWM();
  initialized = true;
  DEBUG_PRINTLN(F("Usermod Coolpad CA inizializzato"));
#endif
}

void UsermodCoolpadCa::loop() {
  if (!initialized) return;

  if (millis() - lastTempRead > 2000) {
    lastTempRead = millis();
#ifdef ARDUINO_ARCH_ESP32
    sensors.requestTemperatures();
    for (uint8_t i = 0; i < 3; i++)
      temps[i] = sensors.getTempC(sensorAddr[i]);
#endif
    publishState();
  }
}

void UsermodCoolpadCa::onMqttConnect(bool) {
  if (!mqtt) return;
  String topic = String(mqttDeviceTopic) + F("/coolpad/set");
  mqtt->subscribe(topic.c_str(), 0);
  publishState();
}

bool UsermodCoolpadCa::onMqttMessage(char* topic, char* payload, size_t len){
  String expected = String(mqttDeviceTopic) + F("/coolpad/set");
  if (String(topic) != expected) return false;

  char buf[len + 1];
  memcpy(buf, payload, len);
  buf[len] = '\0';

  StaticJsonDocument<256> doc;
  if (deserializeJson(doc, buf)) return false;

  bool changed = false;
  if (doc.containsKey("speedA")) { speedA = constrain(doc["speedA"], 0, 255); changed = true; }
  if (doc.containsKey("speedB")) { speedB = constrain(doc["speedB"], 0, 255); changed = true; }

  if (changed) {
    applyPWM();
    publishState();
  }
  return true;
}

void UsermodCoolpadCa::addToJsonInfo(JsonObject& root) {
  JsonObject user = root["u"];
  if (user.isNull()) user = root.createNestedObject("u");

  JsonObject coolpad = user.createNestedObject(F("Coolpad"));
  coolpad[F("Ventola A")] = speedA;
  coolpad[F("Ventola B")] = speedB;

  JsonArray t = coolpad.createNestedArray(F("Temperature"));
  for (uint8_t i = 0; i < 3; i++)
    t.add(isnan(temps[i]) ? -127.0 : roundf(temps[i] * 10.0f) / 10.0f);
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
  return true;
}

// ---------- REGISTRAZIONE USERMOD ----------

static UsermodCoolpadCa usermod_coolpadca;
REGISTER_USERMOD(usermod_coolpadca);
