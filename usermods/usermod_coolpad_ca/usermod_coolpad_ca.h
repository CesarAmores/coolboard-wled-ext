#pragma once
#include "wled.h"
#include <OneWire.h>
#include <DallasTemperature.h>

/*
 * Usermod Coolpad CA
 * - Controllo PWM per 2 ventole su ESP32
 * - Lettura di 3 sensori DS18B20
 * - Integrazione MQTT per stato e comandi
 */

class UsermodCoolpadCa : public Usermod {
private:

#ifdef ARDUINO_ARCH_ESP32
  // ---------------- CONFIGURAZIONE PIN ----------------
  static constexpr uint8_t pinFanA     = 18;  // Pin PWM Ventola A
  static constexpr uint8_t pinFanB     = 5;   // Pin PWM Ventola B
  static constexpr uint8_t pinStandby  = 19;  // Pin di attivazione sistema
  static constexpr uint8_t pinOneWire  = 4;   // Bus dati sensori temperatura

  // ---------------- CONFIGURAZIONE PWM ----------------
  static constexpr uint8_t pwmChA  = 12;   // Canale LEDC 12
  static constexpr uint8_t pwmChB  = 13;   // Canale LEDC 13
  static constexpr uint32_t pwmFreq = 25000; // Frequenza 25kHz per ventole silenziose
  static constexpr uint8_t pwmRes   = 8;     // Risoluzione 8-bit (0-255)

  // ---------------- ISTANZE SENSORI ----------------
  OneWire oneWire{pinOneWire};
  DallasTemperature sensors{&oneWire};
  DeviceAddress sensorAddr[3];
#endif

  // ---------------- STATO INTERNO ----------------
  uint8_t speedA = 0;
  uint8_t speedB = 0;
  float temps[3] = { NAN, NAN, NAN };

  bool initialized = false;
  unsigned long lastTempRead = 0;
  unsigned long lastMqttPub  = 0;

  // ---------------- APPLICAZIONE PWM ----------------
  void applyPWM() {
#ifdef ARDUINO_ARCH_ESP32
    uint8_t a = constrain(speedA, 0, 255);
    uint8_t b = constrain(speedB, 0, 255);

    // Protezione: se la velocità è bassa ma non zero, forza un minimo per far girare la ventola
    if (a > 0 && a < 50) a = 50;
    if (b > 0 && b < 50) b = 50;

    ledcWrite(pwmChA, a);
    ledcWrite(pwmChB, b);
#endif
  }

  // ---------------- PUBBLICAZIONE MQTT ----------------
  void publishState() {
    if (!WLED_MQTT_CONNECTED || !mqtt) return; // Verifica connessione e istanza
    if (millis() - lastMqttPub < 2000) return; 

    lastMqttPub = millis();

    StaticJsonDocument<256> doc;
    doc["speedA"] = speedA;
    doc["speedB"] = speedB;

    JsonArray t = doc.createNestedArray("temps");
    for (uint8_t i = 0; i < 3; i++)
      t.add(isnan(temps[i]) ? -127.0 : (roundf(temps[i] * 10.0f) / 10.0f)); 

    char payload[256];
    size_t len = serializeJson(doc, payload);

    String topic = String(mqttDeviceTopic) + F("/coolpad/state");
    mqtt->publish(topic.c_str(), 0, false, payload, len);
  }

public:

  void setup() override {
#ifdef ARDUINO_ARCH_ESP32
    pinMode(pinStandby, OUTPUT);
    digitalWrite(pinStandby, HIGH); // Attiva il modulo

    ledcSetup(pwmChA, pwmFreq, pwmRes);
    ledcSetup(pwmChB, pwmFreq, pwmRes);
    ledcAttachPin(pinFanA, pwmChA);
    ledcAttachPin(pinFanB, pwmChB);

    sensors.begin();
    for (uint8_t i = 0; i < 3; i++) {
      if (!sensors.getAddress(sensorAddr[i], i)) {
        DEBUG_PRINTF("Coolpad: sensore %u non trovato\n", i);
      }
    }

    applyPWM();
    initialized = true;
    DEBUG_PRINTLN(F("Usermod Coolpad CA inizializzato"));
#endif
  }

  void loop() override {
    if (!initialized) return; // Rimosso WLED_CONNECTED (non esistente)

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

  void onMqttConnect(bool sessionPresent) override {
    if (!mqtt) return;
    String topic = String(mqttDeviceTopic) + F("/coolpad/set");
    mqtt->subscribe(topic.c_str(), 0);
    publishState();
  }

  bool onMqttMessage(char* topic, char* payload, AsyncMqttClientMessageProperties properties, size_t len, size_t index, size_t total) override {
    String expected = String(mqttDeviceTopic) + F("/coolpad/set");
    if (String(topic) != expected) return false;

    // Fix: Copia del payload per garantire la terminazione null (\0)
    char buf[len + 1];
    memcpy(buf, payload, len);
    buf[len] = '\0';

    StaticJsonDocument<256> doc;
    if (deserializeJson(doc, buf) != DeserializationError::Ok) return false;

    bool changed = false;
    if (doc.containsKey("speedA")) {
      speedA = constrain(doc["speedA"], 0, 255);
      changed = true;
    }
    if (doc.containsKey("speedB")) {
      speedB = constrain(doc["speedB"], 0, 255);
      changed = true;
    }

    if (changed) {
      applyPWM();
      publishState();
    }
    return true;
  }

  void addToJsonInfo(JsonObject& root) override {
    // Inserimento corretto nell'oggetto "u" (usermod) per la UI
    JsonObject user = root["u"];
    if (user.isNull()) user = root.createNestedObject("u");
    
    JsonObject coolpad = user.createNestedObject(F("Coolpad"));
    coolpad[F("Ventola A")] = speedA;
    coolpad[F("Ventola B")] = speedB;
    
    JsonArray t = coolpad.createNestedArray(F("Temperature"));
    for (uint8_t i = 0; i < 3; i++)
      t.add(isnan(temps[i]) ? -127.0 : (roundf(temps[i] * 10.0f) / 10.0f));
  }

  void addToConfig(JsonObject& root) override {
    JsonObject cfg = root.createNestedObject(F("coolpad"));
    cfg["speedA"] = speedA;
    cfg["speedB"] = speedB;
  }

  bool readFromConfig(JsonObject& root) override {
    JsonObject cfg = root[F("coolpad")];
    if (cfg.isNull()) return false;
    speedA = cfg["speedA"] | 0;
    speedB = cfg["speedB"] | 0;
    return true;
  }

  uint16_t getId() override { return 0xCA01; }
};

static UsermodCoolpadCa usermod_coolpadca;
REGISTER_USERMOD(usermod_coolpadca);