#pragma once
#include "wled.h"

class UsermodDiorama : public Usermod {
private:
  // --- PIN ---
  const uint8_t pinFanA = 18;
  const uint8_t pinFanB = 5;
  const uint8_t pinStandby = 19;

  // --- PWM ---
  const uint8_t pwmChA = 0;
  const uint8_t pwmChB = 1;
  const uint32_t pwmFreq = 25000;
  const uint8_t pwmRes = 8;

  // --- Stato ---
  uint8_t speedA = 0; // 0–255
  uint8_t speedB = 0;

  bool initialized = false;

  void applyPWM() {
    uint8_t a = constrain(speedA, 0, 255);
    uint8_t b = constrain(speedB, 0, 255);

    // soglia minima per evitare stallo
    if (a > 0 && a < 50) a = 50;
    if (b > 0 && b < 50) b = 50;

    ledcWrite(pwmChA, a);
    ledcWrite(pwmChB, b);
  }

public:
  void setup() override {
    pinMode(pinStandby, OUTPUT);
    digitalWrite(pinStandby, HIGH);

    ledcSetup(pwmChA, pwmFreq, pwmRes);
    ledcSetup(pwmChB, pwmFreq, pwmRes);
    ledcAttachPin(pinFanA, pwmChA);
    ledcAttachPin(pinFanB, pwmChB);

    applyPWM();
    initialized = true;

    DEBUG_PRINTLN("Usermod Diorama: PWM inizializzato");
  }

  void loop() override {
    if (!initialized) return;
    applyPWM();
  }

  uint16_t getId() override {
    return USERMOD_ID_UNSPECIFIED;
  }
};

static UsermodDiorama usermod_diorama;
REGISTER_USERMOD(usermod_diorama);
