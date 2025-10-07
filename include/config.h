#pragma once
#include <Arduino.h>

struct ACHTConfig {
  uint8_t version = 1;
  String ap_ssid;
  String ap_pass;
  float setpoint = NAN;
  String lastCommand = "";
  String lastSource = "?";
};

void configBegin();                     // вызвать в setup() — инициализация LittleFS + миграция EEPROM->FS
bool loadConfig(ACHTConfig &out);      // загружает /config.json
bool saveConfig(const ACHTConfig &cfg); // сохраняет /config.json (atomic)
void markConfigDirty();                 // пометить, что нужно сохранить (debounced)
void configLoop();                      // вызывать из loop() — выполнит отложенную запись
ACHTConfig &getRuntimeConfig();         // доступ к текущей runtime-конфигурации
