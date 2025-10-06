#include "log.h"
#include <Arduino.h>

#ifndef LOG_LINES
#error "LOG_LINES not defined"
#endif
#ifndef LOG_LINE_MAX
#error "LOG_LINE_MAX not defined"
#endif

static char logLinesBuf[LOG_LINES][LOG_LINE_MAX];
static int logHead = 0;   // индекс для следующей записи
static int logCount = 0;  // сколько записей сейчас в буфере

// copy and sanitize: remove trailing CR/LF, ensure NUL-terminated
static void copyLineToBuf(const String &s, char *out, int outLen) {
  if (outLen <= 0) return;
  int maxCopy = outLen - 1;
  int j = 0;
  // i должен быть беззнаковым, чтобы сравнение с s.length() было одинакового знака
  for (unsigned int i = 0; i < s.length() && j < maxCopy; ++i) {
    char c = s.charAt(i);
    if (c == '\r' || c == '\n') break;
    if ((c >= 32 && c <= 126) || c == '\t') out[j++] = c;
    else out[j++] = '?';
  }
  out[j] = 0;
}


void pushLogLine(const String &line) {
  // write into logLinesBuf[logHead]
  copyLineToBuf(line, logLinesBuf[logHead], LOG_LINE_MAX);
  logHead = (logHead + 1) % LOG_LINES;
  if (logCount < LOG_LINES) ++logCount;
}

String buildLogText() {
  // Build string from oldest to newest
  String out;
  // reserve approx size
  int approx = logCount * (LOG_LINE_MAX / 2);
  if (approx < 256) approx = 256;
  out.reserve(approx);

  int start = (logHead - logCount + LOG_LINES) % LOG_LINES;
  for (int i = 0; i < logCount; ++i) {
    int idx = (start + i) % LOG_LINES;
    out += String(logLinesBuf[idx]);
    out += "\r\n";
  }
  return out;
}

void clearLog() {
  for (int i = 0; i < LOG_LINES; ++i) logLinesBuf[i][0] = 0;
  logHead = 0;
  logCount = 0;
}
