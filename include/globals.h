#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>

extern volatile float currentCentralTemp;   
extern volatile float currentSetpoint;      
extern String lastCommand;                  
extern String lastSource;                   

extern String lastSentCommand;

#endif 
