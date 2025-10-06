// main.cpp
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <EEPROM.h>

#include "web_server.h"
#include "serial_parser.h"
#include "globals.h"

#define EEPROM_SIZE 512
#define EEPROM_MAGIC_ADDR 0
#define EEPROM_MAGIC 0xA5
#define EEPROM_SSID_ADDR 1
#define EEPROM_SSID_LEN 32
#define EEPROM_PASS_ADDR (EEPROM_SSID_ADDR + EEPROM_SSID_LEN)
#define EEPROM_PASS_LEN 64

// Глобальные переменные (определения)
volatile float currentCentralTemp = NAN;
volatile float currentSetpoint = NAN;
String lastCommand = "";

ESP8266WebServer server(80);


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

static void loadAPConfig(String &ssid, String &pass) {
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

void setup() {
  // debug serial speed: 115200
  Serial.begin(115200);
  delay(50);
  Serial.println();
  Serial.println("ACHT ESP booting...");

  // load AP config from EEPROM (if any)
  String cfg_ssid, cfg_pass;
  loadAPConfig(cfg_ssid, cfg_pass);

  // Аппаратная точка доступа
  WiFi.mode(WIFI_AP);
  String mac = WiFi.macAddress(); // XX:XX:XX:YY:YY:YY
  String macShort = mac;
  macShort.replace(":", "");
  if (macShort.length() >= 6) macShort = macShort.substring(macShort.length()-6);

  String start_ssid;
  const char *start_pass;

  if (cfg_ssid.length() > 0) {
    start_ssid = cfg_ssid;
    start_pass = cfg_pass.length() ? cfg_pass.c_str() : "";
  } else {
    start_ssid = "ACHT_" + macShort;
    start_pass = "";
  }

  bool ok = WiFi.softAP(start_ssid.c_str(), start_pass);
  if (!ok) {
    Serial.printf("Warning: softAP() returned false for SSID=%s\n", start_ssid.c_str());
  }

  IPAddress myIP = WiFi.softAPIP();
  Serial.printf("AP %s started, IP: %s\n", start_ssid.c_str(), myIP.toString().c_str());
  Serial.printf("MAC: %s\n", mac.c_str());

  // Запускаем сервер
  webServerBegin(server);

  // Настраиваем парсер для соединения со STM32
  serialParserBegin(Serial, 115200);

  Serial.println("Ready.");
}

void loop() {
  // Обрабатываем web запросы
  webServerHandleClient(server);

  // Обрабатываем входящий UART от STM
  serialParserLoop();

  delay(2);
}


