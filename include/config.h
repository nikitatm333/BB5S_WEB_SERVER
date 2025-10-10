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

void configBegin();                     
bool loadConfig(ACHTConfig &out);      
bool saveConfig(const ACHTConfig &cfg); 
void markConfigDirty();                 
void configLoop();                      
ACHTConfig &getRuntimeConfig();         
