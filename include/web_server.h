#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <ESP8266WebServer.h>

void webServerBegin(ESP8266WebServer &server);
void webServerHandleClient(ESP8266WebServer &server);

void resetAPConfigToDefault(void);

#endif
