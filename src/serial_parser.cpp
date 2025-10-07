#include "serial_parser.h"
#include "globals.h"
#include "log.h"
#include "web_server.h"
#include "config.h"

#include <Arduino.h>

static HardwareSerial *serialPort = nullptr;
static String lineBuf = "";

// парсер чисел (как было)
static bool tryParseFloatsFromLine(const String &line, float floats[], int maxF, int &found) {
  found = 0;
  String s = line;
  s.replace(',', '.');
  int len = (int)s.length();
  String cur;
  for (int i = 0; i < len; ++i) {
    char c = s.charAt(i);
    if ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+') {
      cur += c;
    } else {
      if (cur.length() > 0) {
        if (found < maxF) {
          floats[found++] = cur.toFloat();
        }
        cur = "";
      }
    }
  }
  if (cur.length() > 0 && found < maxF) {
    floats[found++] = cur.toFloat();
  }
  return (found > 0);
}

void serialParserBegin(HardwareSerial &hwSerial, unsigned long baud) {
  serialPort = &hwSerial;
  serialPort->begin(baud);
  lineBuf.reserve(180);
}

void processLine(const String &ln) {
  String s = ln;
  s.trim();
  if (s.length() == 0) return;

  // 0) RESET
  if (s.equalsIgnoreCase("RESET")) {
    pushLogLine("[STM32] RESET received - resetting AP config");
    Serial.println("[STM32] RESET received - resetting AP config");
    resetAPConfigToDefault();
    return;
  }

  // 1) Если строка содержит "T=" — от платы (кнопки) или эхо
  int pT = s.indexOf("T=");
  if (pT >= 0) {
    int st = pT + 2;
    String num = "";
    while (st < (int)s.length()) {
      char c = s.charAt(st);
      if ((c >= '0' && c <= '9') || c == '.' || c == '-' ) num += c;
      else break;
      st++;
    }
    float t = num.toFloat();
    if (!isnan(t)) {
      String incoming = String("T=") + String(t, 1); // normalized incoming

      // Если совпадает с последней строкой, которую отправили мы — это эхо: игнорируем один раз
      if (lastSentCommand.length() > 0 && lastSentCommand == incoming) {
        // очистим маркер и не будем писать в конфиг
        lastSentCommand = "";
        // Но обновим runtime-view переменную, чтоб UI видел текущее значение
        currentSetpoint = t;
        return;
      }

      // Это реальное изменение от платы — записываем в конфиг как кнопочное (BUT)
      currentSetpoint = t;
      ACHTConfig &cfg = getRuntimeConfig();
      cfg.setpoint = t;
      cfg.lastCommand = String("BUT: T=") + String(t, 1);
      cfg.lastSource = String("BUT");
      markConfigDirty();

      // Обновляем runtime-ui представление
      lastCommand = cfg.lastCommand;
      lastSource = cfg.lastSource;
    }
    return;
  }

  // 2) SP: — ТОЛЬКО отчёт о текущей уставке, не трогаем cfg (это статус)
  int pSP = s.indexOf("SP:");
  if (pSP >= 0) {
    int after = pSP + 3;
    String num = "";
    while (after < (int)s.length()) {
      char c = s.charAt(after);
      if ((c >= '0' && c <= '9') || c == '.' || c == '-') num += c;
      else if (num.length() > 0) break;
      after++;
    }
    if (num.length() > 0) {
      float sp = num.toFloat();
      if (!isnan(sp)) {
        // SP — только отображение текущей уставки, не меняем конфиг
        currentSetpoint = sp;
        // не меняем lastCommand/lastSource в cfg
      }
    }
    // continue — дальше могут быть данные с датчиков
  }

  // 3) Попробуем извлечь числа — центральный датчик
  float arr[16];
  int cnt = 0;
  if (tryParseFloatsFromLine(s, arr, 16, cnt)) {
    if (cnt >= 6) {
      float central = arr[4];
      currentCentralTemp = central;
    }
  }

  // 4) не затираем lastCommand лишними строками
}

void serialParserLoop() {
  if (!serialPort) return;
  while (serialPort->available()) {
    int c = serialPort->read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (lineBuf.length() > 0) {
        pushLogLine(lineBuf);
        processLine(lineBuf);
        lineBuf = "";
      }
    } else {
      if (lineBuf.length() < 400) lineBuf += (char)c;
      else lineBuf = lineBuf.substring(lineBuf.length() - 200);
    }
  }
}
