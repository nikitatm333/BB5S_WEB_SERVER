// serial_parser.cpp
#include "serial_parser.h"
#include "globals.h"
#include "log.h"
#include "web_server.h"   
#include <Arduino.h>

static HardwareSerial *serialPort = nullptr;
static String lineBuf = "";

void serialParserBegin(HardwareSerial &hwSerial, unsigned long baud) {
  serialPort = &hwSerial;
  serialPort->begin(baud);
  lineBuf.reserve(180);
}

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

void processLine(const String &ln) {
  String s = ln;
  s.trim();
  if (s.length() == 0) return;

  int len = (int)s.length();

  // 0) Проверяем RESET (обычно приходит отдельной строкой). Строго сравниваем без лишних символов.
  if (s.equalsIgnoreCase("RESET")) {
    // добавим в лог и вызовем функцию сброса конфигурации AP
    pushLogLine("[STM32] RESET received - resetting AP config");
    Serial.println("[STM32] RESET received - resetting AP config");
    // вызов функции в web_server.cpp
    resetAPConfigToDefault();
    // мы обработали RESET — не парсим дальше
    return;
  }

  // 1) Если строка содержит "T=" (уставка с платы) — обрабатываем и завершаем
  int pT = s.indexOf("T=");
  if (pT >= 0) {
    int st = pT + 2;
    String num = "";
    while (st < len) {
      char c = s.charAt(st);
      if ((c >= '0' && c <= '9') || c == '.' || c == '-' ) num += c;
      else break;
      st++;
    }
    float t = num.toFloat();
    if (!isnan(t)) {
      currentSetpoint = t;
      lastCommand = String("T=") + String(t, 1);
      lastSource = String("BUT");
    }
    return;
  }

  // 2) Если строка содержит "SP:" — это отчёт о текущей уставке от STM.
  int pSP = s.indexOf("SP:");
  if (pSP >= 0) {
    int after = pSP + 3;
    String num = "";
    while (after < len) {
      char c = s.charAt(after);
      if ((c >= '0' && c <= '9') || c == '.' || c == '-' ) num += c;
      else if (num.length() > 0) break;
      after++;
    }
    if (num.length() > 0) {
      float sp = num.toFloat();
      if (!isnan(sp)) {
        currentSetpoint = sp;
        lastCommand = String("SP:") + String(sp, 1);
        lastSource = String("BUT");
      }
    }
  }

  // 3) Попробуем извлечь числа — нам интересны позиции 4 или 5 (центральный)
  float arr[16];
  int cnt = 0;
  if (tryParseFloatsFromLine(s, arr, 16, cnt)) {
    if (cnt >= 6) {
      float central = arr[4];
      currentCentralTemp = central;
    }
  }

  // 4) Не затираем lastCommand лишними строками (лог уже сохранён).
}

void serialParserLoop() {
  if (!serialPort) return;
  while (serialPort->available()) {
    int c = serialPort->read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (lineBuf.length() > 0) {
        // логируем raw-строку до обработки (чтобы не потерять её)
        pushLogLine(lineBuf);

        // обрабатываем
        processLine(lineBuf);

        lineBuf = "";
      }
    } else {
      if (lineBuf.length() < 400) lineBuf += (char)c;
      else {
        // если очень длинная строка — обрезаем последние 200 символов
        lineBuf = lineBuf.substring(lineBuf.length() - 200);
      }
    }
  }
}
