#include "globals.h"

volatile float currentCentralTemp = NAN;
volatile float currentSetpoint = NAN;
String lastCommand = "";
String lastSource = "?";

String lastSentCommand = "";
