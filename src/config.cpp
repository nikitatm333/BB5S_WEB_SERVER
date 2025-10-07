#include "config.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <EEPROM.h>

// путь к файлу
static const char *CFG_PATH = "/config.json";

// runtime copy
static ACHTConfig runtimeCfg;

// debounce logic
static unsigned long cfgSaveAt = 0;
static const unsigned long CFG_SAVE_DELAY_MS = 3000; // 3s after last mark

void configBegin() {
  if (!LittleFS.begin()) {
    Serial.println("[CFG] LittleFS.begin FAILED");
    // можно попытаться форматировать, но осторожно:
    // LittleFS.format();
    // LittleFS.begin();
  }

  // Try migration from EEPROM if FS config does not exist
  if (!LittleFS.exists(CFG_PATH)) {
    // try read EEPROM old format (as in original code)
    const int EEPROM_SIZE = 512;
    const int EEPROM_MAGIC_ADDR = 0;
    const uint8_t EEPROM_MAGIC = 0xA5;
    const int EEPROM_SSID_ADDR = 1;
    const int EEPROM_SSID_LEN = 32;
    const int EEPROM_PASS_ADDR = EEPROM_SSID_ADDR + EEPROM_SSID_LEN;
    const int EEPROM_PASS_LEN = 64;

    EEPROM.begin(EEPROM_SIZE);
    uint8_t magic = EEPROM.read(EEPROM_MAGIC_ADDR);
    if (magic == EEPROM_MAGIC) {
      char bufS[EEPROM_SSID_LEN+1]; memset(bufS,0,sizeof(bufS));
      char bufP[EEPROM_PASS_LEN+1]; memset(bufP,0,sizeof(bufP));
      for (int i=0;i<EEPROM_SSID_LEN;i++) bufS[i] = (char)EEPROM.read(EEPROM_SSID_ADDR+i);
      for (int i=0;i<EEPROM_PASS_LEN;i++) bufP[i] = (char)EEPROM.read(EEPROM_PASS_ADDR+i);

      runtimeCfg.ap_ssid = String(bufS);
      runtimeCfg.ap_pass = String(bufP);
      Serial.println("[CFG] Migrated AP config from EEPROM to LittleFS (will save).");
      saveConfig(runtimeCfg); // persist migrated config
    } else {
      // no EEPROM config - leave runtimeCfg defaults (will be generated later)
      Serial.println("[CFG] No EEPROM config found; use defaults.");
    }
  } else {
    // load existing FS config
    if (!loadConfig(runtimeCfg)) {
      Serial.println("[CFG] Failed to parse config.json, will use defaults.");
    } else {
      Serial.println("[CFG] Loaded config.json");
    }
  }
}

bool loadConfig(ACHTConfig &out) {
  if (!LittleFS.exists(CFG_PATH)) return false;
  File f = LittleFS.open(CFG_PATH, "r");
  if (!f) return false;
  // allocate doc size: small JSON -> 512 should be enough
  DynamicJsonDocument doc(768);
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) {
    Serial.printf("[CFG] deserializeJson failed: %s\n", err.c_str());
    return false;
  }
  out.version = doc["version"] | 1;
  out.ap_ssid = String((const char*)(doc["ap"]["ssid"] | ""));
  out.ap_pass = String((const char*)(doc["ap"]["pass"] | ""));
  out.setpoint = doc.containsKey("setpoint") ? (float)doc["setpoint"] : NAN;
  out.lastCommand = String((const char*)(doc["lastCommand"] | ""));
  out.lastSource = String((const char*)(doc["lastSource"] | "?"));
  return true;
}

bool saveConfig(const ACHTConfig &cfg) {
  // write to temporary file and rename (atomic-ish)
  File f = LittleFS.open(String(CFG_PATH) + ".tmp", "w");
  if (!f) {
    Serial.println("[CFG] open tmp for write failed");
    return false;
  }
  DynamicJsonDocument doc(768);
  doc["version"] = cfg.version;
  JsonObject ap = doc.createNestedObject("ap");
  ap["ssid"] = cfg.ap_ssid;
  ap["pass"] = cfg.ap_pass;
  if (!isnan(cfg.setpoint)) doc["setpoint"] = cfg.setpoint;
  doc["lastCommand"] = cfg.lastCommand;
  doc["lastSource"] = cfg.lastSource;

  if (serializeJson(doc, f) == 0) {
    Serial.println("[CFG] serializeJson wrote 0 bytes");
    f.close();
    LittleFS.remove(String(CFG_PATH) + ".tmp");
    return false;
  }
  f.flush();
  f.close();

  // remove old and rename tmp
  LittleFS.remove(CFG_PATH);
  bool ok = LittleFS.rename(String(CFG_PATH) + ".tmp", CFG_PATH);
  if (!ok) Serial.println("[CFG] rename tmp -> config.json failed");
  else Serial.println("[CFG] config.json saved");
  return ok;
}

void markConfigDirty() {
  cfgSaveAt = millis() + CFG_SAVE_DELAY_MS;
}

void configLoop() {
  if (cfgSaveAt != 0 && millis() > cfgSaveAt) {
    saveConfig(runtimeCfg);
    cfgSaveAt = 0;
  }
}

ACHTConfig &getRuntimeConfig() {
  return runtimeCfg;
}
