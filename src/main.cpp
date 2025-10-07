// main.cpp
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include "web_server.h"
#include "serial_parser.h"
#include "config.h"
#include "globals.h"


ESP8266WebServer server(80);



void sendSetpointToSTM(float val) {
  // Форматируем и отправляем команду в том же виде, что и handleSetTemp()
  char buf[32];
  snprintf(buf, sizeof(buf), "T=%.1f\n", val);
  Serial.print(buf);

  // Сохраняем маркер последней отправленной строки (без CR/LF),
  // чтобы парсер мог распознать и один раз проигнорировать эхо.
  char sentBuf[16];
  snprintf(sentBuf, sizeof(sentBuf), "T=%.1f", val);
  lastSentCommand = String(sentBuf);
}

void setup() {
  // debug serial
  Serial.begin(115200);
  delay(50);
  Serial.println();
  Serial.println("ACHT ESP booting...");

  // Инициализируем FS + читаем/мигрируем конфиг
  configBegin();
  ACHTConfig &cfg = getRuntimeConfig();

  // Если в конфиге есть сохранённая уставка - применяем её в runtime
  if (!isnan(cfg.setpoint)) {
    currentSetpoint = cfg.setpoint;
  }

  // Если есть lastCommand/lastSource в конфиге - подхватываем для UI
  if (cfg.lastCommand.length() > 0) lastCommand = cfg.lastCommand;
  if (cfg.lastSource.length() > 0) lastSource = cfg.lastSource;

  // Формируем SSID (либо из конфига, либо default по MAC)
  String mac = WiFi.macAddress(); // XX:XX:XX:YY:YY:YY
  String macShort = mac;
  macShort.replace(":", "");
  if (macShort.length() >= 6) macShort = macShort.substring(macShort.length()-6);

  String start_ssid;
  const char *start_pass;

  if (cfg.ap_ssid.length() > 0) {
    start_ssid = cfg.ap_ssid;
    start_pass = cfg.ap_pass.length() ? cfg.ap_pass.c_str() : "";
  } else {
    // default SSID если в конфиге пусто — сохраняем его в конфиг (будет записан отложенно)
    start_ssid = "ACHT_" + macShort;
    start_pass = "";
    cfg.ap_ssid = start_ssid;
    cfg.ap_pass = String(start_pass);
    markConfigDirty(); // отложенная сохранка
  }

  // Запускаем SoftAP
  WiFi.mode(WIFI_AP);
  bool ok = WiFi.softAP(start_ssid.c_str(), start_pass);
  if (!ok) {
    Serial.printf("Warning: softAP() returned false for SSID=%s\n", start_ssid.c_str());
  }

  IPAddress myIP = WiFi.softAPIP();
  Serial.printf("AP %s started, IP: %s\n", start_ssid.c_str(), myIP.toString().c_str());
  Serial.printf("MAC: %s\n", mac.c_str());

  // Запускаем web-сервер (маршруты в web_server.cpp)
  webServerBegin(server);

  // Настраиваем парсер для соединения со STM32 (UART)
  serialParserBegin(Serial, 115200);


  // --- NEW: при старте несколько раз отправляем последнюю уставку из конфига ---
  // Отправляем только если в конфиге действительно есть корректная уставка (не NaN)
  if (!isnan(cfg.setpoint)) {
    // Обновляем конфиг/UI, чтобы сразу показывало WEB-источник
    // (это не обязательно, но даёт консистентный быстрый отклик в UI)
    cfg.lastCommand = String("WEB: T=") + String(cfg.setpoint, 1);
    cfg.lastSource = String("WEB");
    markConfigDirty();

    currentSetpoint = cfg.setpoint;
    lastCommand = cfg.lastCommand;
    lastSource = cfg.lastSource;

    // Отправим 3 раза с небольшими паузами — повышает вероятность, что STM примет команду при загрузке.
    const int SEND_COUNT = 3;
    const unsigned long SEND_DELAY_MS = 250; // пауза между отправками
    for (int i = 0; i < SEND_COUNT; ++i) {
      sendSetpointToSTM(cfg.setpoint);
      delay(SEND_DELAY_MS);
    }

    // После отправок даём небольшую паузу чтобы парсер обработал возможные отклики
    delay(100);
  }


  Serial.println("Ready.");
}

void loop() {
  // Обрабатываем web запросы
  webServerHandleClient(server);

  // Обрабатываем входящий UART от STM
  serialParserLoop();

  // Обрабатываем отложенную сохранку конфигурации (debounced)
  configLoop();

  delay(2);
}

