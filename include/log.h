#ifndef LOG_H
#define LOG_H

#include <Arduino.h>

void pushLogLine(const String &line);   
String buildLogText();                  
void clearLog();                        

#define LOG_LINES 120
#define LOG_LINE_MAX 128

#endif
