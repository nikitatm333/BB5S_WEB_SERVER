#ifndef SERIAL_PARSER_H
#define SERIAL_PARSER_H

#include <Arduino.h>

void serialParserBegin(HardwareSerial &hwSerial, unsigned long baud = 115200);
void serialParserLoop(); // вызвать из loop()

#endif
