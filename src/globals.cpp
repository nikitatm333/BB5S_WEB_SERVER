#include "globals.h"

// единственные определения переменных
volatile float currentCentralTemp = NAN;
volatile float currentSetpoint = NAN;
String lastCommand = "";
String lastSource = "?";

// Маркер последней отправленной ESP команды (без CR/LF), очищается после распознавания эха
String lastSentCommand = "";
