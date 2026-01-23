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


static constexpr uint8_t pinFanA    = 25;  // PWM Fan A
static constexpr uint8_t pinFanB    = 26;  // PWM Fan B
static constexpr uint8_t pinStandby = 33;  // STBY driver
static constexpr uint8_t pinOneWire = 4;   // DS18B20

  // ---------------- CONFIGURAZIONE PWM ----------------
static constexpr uint8_t pwmChA  = 0;
static constexpr uint8_t pwmChB  = 1;
static constexpr uint32_t pwmFreq = 25000;
static constexpr uint8_t pwmRes   = 8;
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

  void applyPWM();
  void publishState();

public:
  void setup() override;
  void loop() override;
  void onMqttConnect(bool sessionPresent) override;
  bool onMqttMessage(char* topic, char* payload, size_t len);
  void addToJsonInfo(JsonObject& root) override;
  void addToConfig(JsonObject& root) override;
  bool readFromConfig(JsonObject& root) override;
  uint16_t getId() override { return 0xCA01; }
};