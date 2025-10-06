//globals.cpp
#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>

extern volatile float currentCentralTemp;   // последнее прочитанное центральное значение
extern volatile float currentSetpoint;      // последняя уставка (как известно из STM или как установил пользователь)
extern String lastCommand;                  // для UI — последняя отправленная / прочитанная команда (человекочитаемо)


String lastSource = "?"; // Источник последней команды WEB или BUT

#endif
