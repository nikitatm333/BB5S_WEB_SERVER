#ifndef LOG_H
#define LOG_H

#include <Arduino.h>

void pushLogLine(const String &line);   // добавляет строку в кольцо (копирует)
String buildLogText();                  // собирает весь лог в одну String (plain text)
void clearLog();                        // очищает журнал

// Настройки (можно менять при compile-time)
#define LOG_LINES 120
#define LOG_LINE_MAX 128

#endif
