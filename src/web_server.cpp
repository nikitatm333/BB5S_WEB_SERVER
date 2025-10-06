#include "web_server.h"
#include "globals.h"
#include "index.h"
#include "log.h"
#include "log_page.h"
#include "graph_page.h"

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <EEPROM.h>
#include <Arduino.h>

static ESP8266WebServer *srv = nullptr;

#define EEPROM_SIZE 512
#define EEPROM_MAGIC_ADDR 0
#define EEPROM_MAGIC 0xA5
#define EEPROM_SSID_ADDR 1
#define EEPROM_SSID_LEN 32
#define EEPROM_PASS_ADDR (EEPROM_SSID_ADDR + EEPROM_SSID_LEN)
#define EEPROM_PASS_LEN 64

static String escapeJson(const String &s) {
  String out;
  for (unsigned int i=0;i<s.length();++i) {
    char c = s.charAt(i);
    if (c == '\\' || c == '"' ) { out += '\\'; out += c; }
    else out += c;
  }
  return out;
}

static void readStringFromEEPROM(int addr, int len, String &out) {
  char buf[129];
  if (len > (int)sizeof(buf)-1) len = sizeof(buf)-1;
  for (int i = 0; i < len; ++i) {
    buf[i] = (char)EEPROM.read(addr + i);
    if (buf[i] == 0) { buf[i] = 0; break; }
  }
  buf[len] = 0;
  out = String(buf);
}

static bool saveAPConfigToEEPROM(const String &ssid, const String &pass) {
  if (ssid.length() >= EEPROM_SSID_LEN) return false; // too long
  if (pass.length() >= EEPROM_PASS_LEN) return false;

  EEPROM.begin(EEPROM_SIZE);
  EEPROM.write(EEPROM_MAGIC_ADDR, EEPROM_MAGIC);

  // write ssid fixed length, zero-terminated
  for (int i = 0; i < EEPROM_SSID_LEN; ++i) {
    char ch = (i < (int)ssid.length()) ? ssid.charAt(i) : 0;
    EEPROM.write(EEPROM_SSID_ADDR + i, (uint8_t)ch);
  }

  // write pass
  for (int i = 0; i < EEPROM_PASS_LEN; ++i) {
    char ch = (i < (int)pass.length()) ? pass.charAt(i) : 0;
    EEPROM.write(EEPROM_PASS_ADDR + i, (uint8_t)ch);
  }

  bool ok = EEPROM.commit();
  return ok;
}

static void loadAPConfigFromEEPROM(String &ssid, String &pass) {
  EEPROM.begin(EEPROM_SIZE);
  uint8_t magic = EEPROM.read(EEPROM_MAGIC_ADDR);
  if (magic == EEPROM_MAGIC) {
    readStringFromEEPROM(EEPROM_SSID_ADDR, EEPROM_SSID_LEN, ssid);
    readStringFromEEPROM(EEPROM_PASS_ADDR, EEPROM_PASS_LEN, pass);
  } else {
    ssid = String();
    pass = String();
  }
}

void handleRoot() {
  srv->send_P(200, "text/html; charset=utf-8", INDEX_PAGE);
}

void handleGetMac() {
  String mac = WiFi.softAPmacAddress();
  if (mac.length() == 0) mac = WiFi.macAddress();
  String j = String("{\"mac\":\"") + escapeJson(mac) + "\"}";
  srv->send(200, "application/json", j);
}

void handleGetSetpoint() {
  String j = String("{");
  j += "\"setpoint\":" + String(currentSetpoint, 1) + ",";
  j += "\"lastCmd\":\"" + escapeJson(lastCommand) + "\",";
  j += "\"lastSource\":\"" + escapeJson(lastSource) + "\"";
  j += "}";
  srv->send(200, "application/json", j);
}


void handleGetTemp() {
  String j = String("{\"temp\":") + String(currentCentralTemp, 2) + String("}");
  srv->send(200, "application/json", j);
}

extern HardwareSerial Serial; // from Arduino

extern HardwareSerial Serial; // уже было
// убедись, что globals.h подключён и содержит lastSource

void handleSetTemp() {
  if (srv->method() != HTTP_POST) {
    srv->send(405, "text/plain", "Method Not Allowed");
    return;
  }
  if (!srv->hasArg("temp")) {
    srv->send(400, "text/plain", "Bad Request");
    return;
  }
  String t = srv->arg("temp");
  t.trim();
  float val = t.toFloat();
  if (isnan(val)) {
    srv->send(400, "text/plain", "Bad Request");
    return;
  }
  // Формируем команду без лишних символов
  char buf[32];
  snprintf(buf, sizeof(buf), "T=%.1f\n", val);
  Serial.print(buf); // отправляем STM32

  // Обновляем runtime-переменные
  currentSetpoint = val;

  // lastCommand — читаемую форму, без CR/LF
  char shortBuf[16];
  snprintf(shortBuf, sizeof(shortBuf), "T=%.1f", val);
  lastCommand = String("ESP: ") + String(shortBuf);

  // NEW: явный маркер источника
  lastSource = String("WEB");

  srv->send(200, "text/plain", "OK");
}


// --- New: get current AP config (from EEPROM) ---
void handleGetConfig() {
  String ssid, pass;
  loadAPConfigFromEEPROM(ssid, pass);
  String s = "{";
  s += "\"ssid\":\"" + escapeJson(ssid) + "\",";
  s += "\"pass\":\"" + escapeJson(pass) + "\"";
  s += "}";
  srv->send(200, "application/json", s);
}

// --- New: set AP config (save to EEPROM, notify STM, then switch SoftAP) ---
void handleSetConfig() {
  String ssid, pass;
  if (srv->method() == HTTP_POST) {
    if (srv->hasArg("ssid")) ssid = srv->arg("ssid");
    if (srv->hasArg("pass")) pass = srv->arg("pass");
  } else {
    if (srv->hasArg("ssid")) ssid = srv->arg("ssid");
    if (srv->hasArg("pass")) pass = srv->arg("pass");
  }
  ssid.trim();
  pass.trim();
  if (ssid.length() == 0) {
    srv->send(400, "text/plain", "missing ssid");
    return;
  }
  // Send response immediately before switching AP (so client sees OK)
  srv->send(200, "text/plain", "OK");

  // Save to EEPROM
  bool saved = saveAPConfigToEEPROM(ssid, pass);
  if (!saved) {
    // try to notify via UART anyway
    Serial.printf("[CFG] EEPROM save failed for SSID=%s\n", ssid.c_str());
  } else {
    Serial.printf("[CFG] Saved AP config: SSID=%s\n", ssid.c_str());
  }

  // Send a device-visible notification via UART to STM32 (ensure STM displays it)
  String notice = String("NOTICE: Точка доступа переименована в '") + ssid + String("'. Подключитесь к новой сети и откройте панель управления.\n");
  Serial.print(notice);

  // Now safely switch SoftAP to new settings
  WiFi.softAPdisconnect(true);
  WiFi.softAP(ssid.c_str(), pass.c_str());
  IPAddress ip = WiFi.softAPIP();
  Serial.printf("[CFG] SoftAP changed to %s -> %s\n", ssid.c_str(), ip.toString().c_str());
}


// вызвать из web_server.cpp (в том же файле, где есть saveAPConfigToEEPROM)
void resetAPConfigToDefault(void)
{
  // build default SSID from MAC
  String mac = WiFi.macAddress(); // XX:XX:XX:YY:YY:YY
  String macShort = mac;
  macShort.replace(":", "");
  if (macShort.length() >= 6) macShort = macShort.substring(macShort.length()-6);
  String ssid = "ACHT_" + macShort;
  String pass = String(""); // empty -> open AP

  // Save to EEPROM
  bool saved = saveAPConfigToEEPROM(ssid, pass);
  if (!saved) {
    pushLogLine("[CFG] EEPROM save FAILED on RESET");
    Serial.printf("[CFG] EEPROM save FAILED for SSID=%s\n", ssid.c_str());
  } else {
    pushLogLine(String("[CFG] AP config reset to ") + ssid);
    Serial.printf("[CFG] AP config saved: SSID=%s\n", ssid.c_str());
  }

  // Notify device/STM (so user sees message on STM UI/log)
  String notice = String("NOTICE: Точка доступа сброшена на '") + ssid + String("'. Подключитесь к новой сети.\n");
  Serial.print(notice);

  // Switch SoftAP to new settings (no HTTP response pending — safe to change)
  WiFi.softAPdisconnect(true);
  WiFi.softAP(ssid.c_str(), pass.c_str());
  IPAddress ip = WiFi.softAPIP();
  pushLogLine(String("[CFG] SoftAP changed to ") + ssid + " -> " + ip.toString());
  Serial.printf("[CFG] SoftAP changed to %s -> %s\n", ssid.c_str(), ip.toString().c_str());
}



// --- ЖУРНАЛ UART ---
void handleLogPage() {
  srv->send_P(200, "text/html; charset=utf-8", LOG_PAGE);
}

void handleUart() {
  // возвращаем как text/plain
  String txt = buildLogText();
  srv->send(200, "text/plain; charset=utf-8", txt);
}

void handleUartClear() {
  clearLog();
  srv->send(200, "text/plain", "OK");
}

void handleLogDownload() {
  String txt = buildLogText();
  // Заголовок заставит браузер скачать файл
  srv->sendHeader("Content-Disposition", "attachment; filename=uart_log.txt");
  srv->send(200, "text/plain; charset=utf-8", txt);
}


void handleGraphPage() {
  srv->send_P(200, "text/html; charset=utf-8", GRAPH_PAGE);
}


void webServerBegin(ESP8266WebServer &server) {
  srv = &server;
  srv->on("/", handleRoot);
  srv->on("/get_mac", handleGetMac);
  srv->on("/get_setpoint", handleGetSetpoint);
  srv->on("/get_temp", handleGetTemp);
  srv->on("/set_temp", handleSetTemp);

  srv->on("/log", HTTP_GET, handleLogPage);        // <-- журнал
  srv->on("/uart", HTTP_GET, handleUart);          // <-- возвращает plain text
  srv->on("/uart_clear", HTTP_POST, handleUartClear); // <-- очистить
  srv->on("/log_download", HTTP_GET, handleLogDownload); // <-- скачать файл

  srv->on("/graph", HTTP_GET, handleGraphPage);



  srv->on("/get_config", HTTP_GET, handleGetConfig);
  srv->on("/set_config", HTTP_POST, handleSetConfig);

  srv->onNotFound([]() {
    srv->send(404, "text/plain", "Not found");
  });

  srv->begin();
}

void webServerHandleClient(ESP8266WebServer &server) {
  server.handleClient();
}


