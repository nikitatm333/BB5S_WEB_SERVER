//web_server.cpp
#include "web_server.h"
#include "globals.h"
#include "index.h"
#include "log.h"
#include "log_page.h"
#include "graph_page.h"
#include "config.h"

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Arduino.h>

static ESP8266WebServer *srv = nullptr;


static String escapeJson(const String &s) {
  String out;
  for (unsigned int i=0;i<s.length();++i) {
    char c = s.charAt(i);
    if (c == '\\' || c == '"' ) { out += '\\'; out += c; }
    else out += c;
  }
  return out;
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
  ACHTConfig &cfg = getRuntimeConfig();

  String j = "{";
  if (!isnan(cfg.setpoint)) j += "\"setpoint\":" + String(cfg.setpoint, 1) + ",";
  else j += "\"setpoint\":null,";
  j += "\"lastCmd\":\"" + escapeJson(cfg.lastCommand) + "\",";
  j += "\"lastSource\":\"" + escapeJson(cfg.lastSource) + "\"";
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

  // Формируем команду для платы и отправляем
  char buf[32];
  snprintf(buf, sizeof(buf), "T=%.1f\n", val);
  Serial.print(buf); // отправляем STM32

  // Запоминаем строку отправленную ESP (без CR/LF) чтобы распознать одно эхо
  char sentBuf[16];
  snprintf(sentBuf, sizeof(sentBuf), "T=%.1f", val);
  lastSentCommand = String(sentBuf);

  // Обновляем конфиг (источник WEB)
  ACHTConfig &cfg = getRuntimeConfig();
  cfg.setpoint = val;
  cfg.lastCommand = String("WEB: T=") + String(val,1);
  cfg.lastSource = String("WEB");
  markConfigDirty();

  // Быстрый UI отклик (runtime)
  currentSetpoint = val;
  lastCommand = cfg.lastCommand;
  lastSource = cfg.lastSource;

  srv->send(200, "text/plain", "OK");
}



// --- New: get current AP config (from EEPROM) ---
void handleGetConfig() {
  ACHTConfig &cfg = getRuntimeConfig();
  String s = "{";
  s += "\"ssid\":\"" + escapeJson(cfg.ap_ssid) + "\",";
  s += "\"pass\":\"" + escapeJson(cfg.ap_pass) + "\"";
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
  ssid.trim(); pass.trim();
  if (ssid.length() == 0) {
    srv->send(400, "text/plain", "missing ssid");
    return;
  }
  // reply early
  srv->send(200, "text/plain", "OK");

  // update runtime config and schedule save
  ACHTConfig &cfg = getRuntimeConfig();
  cfg.ap_ssid = ssid;
  cfg.ap_pass = pass;
  markConfigDirty();

  // notify STM and switch AP
  Serial.printf("[CFG] New AP SSID=%s\n", ssid.c_str());
  String notice = String("NOTICE: Точка доступа переименована в '") + ssid + String("'. Подключитесь к новой сети и откройте панель управления.\n");
  Serial.print(notice);

  WiFi.softAPdisconnect(true);
  WiFi.softAP(ssid.c_str(), pass.c_str());
  IPAddress ip = WiFi.softAPIP();
  Serial.printf("[CFG] SoftAP changed to %s -> %s\n", ssid.c_str(), ip.toString().c_str());
}



// Сброс конфигурации AP на дефолт (использует LittleFS / runtime config)
void resetAPConfigToDefault(void)
{
  // build default SSID from MAC
  String mac = WiFi.macAddress(); // XX:XX:XX:YY:YY:YY
  String macShort = mac;
  macShort.replace(":", "");
  if (macShort.length() >= 6) macShort = macShort.substring(macShort.length()-6);
  String ssid = "ACHT_" + macShort;
  String pass = String(""); // empty -> open AP

  // Обновляем runtime config и помечаем на сохранение
  ACHTConfig &cfg = getRuntimeConfig();
  cfg.ap_ssid = ssid;
  cfg.ap_pass = pass;
  markConfigDirty(); // отложенная сохранка в LittleFS

  pushLogLine(String("[CFG] AP config reset to ") + ssid);
  Serial.printf("[CFG] AP config reset to SSID=%s\n", ssid.c_str());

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


// Возвращает весь runtime-конфиг в виде JSON
void handleConfigPage() {
  ACHTConfig &cfg = getRuntimeConfig();

  String j = "{";
  j += "\"version\":" + String(cfg.version) + ",";
  j += "\"ap\":{";
  j += "\"ssid\":\"" + escapeJson(cfg.ap_ssid) + "\",";
  j += "\"pass\":\"" + escapeJson(cfg.ap_pass) + "\"";
  j += "},";

  if (!isnan(cfg.setpoint)) j += "\"setpoint\":" + String(cfg.setpoint, 1) + ",";
  else j += "\"setpoint\":null,";

  j += "\"lastCommand\":\"" + escapeJson(cfg.lastCommand) + "\",";
  j += "\"lastSource\":\"" + escapeJson(cfg.lastSource) + "\"";
  j += "}";

  // Отправляем как application/json — браузер красиво покажет
  srv->send(200, "application/json; charset=utf-8", j);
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

  srv->on("/config", HTTP_GET, handleConfigPage);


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



