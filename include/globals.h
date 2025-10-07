#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>

// только объявления (extern) — определения в globals.cpp
extern volatile float currentCentralTemp;   // последнее прочитанное центральное значение
extern volatile float currentSetpoint;      // последнее runtime значение (отображение)
extern String lastCommand;                  // человекочитаемая команда (UI)
extern String lastSource;                   // источник последней команды ("WEB" или "BUT")

// Последняя строка, отправленная ESP (например "T=42.5") — для распознавания одного эха
extern String lastSentCommand;

#endif // GLOBALS_H
