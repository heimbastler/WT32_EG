#ifndef INDEX_VALIDATION_H
#define INDEX_VALIDATION_H

#include <Arduino.h>
#include <cstdlib>
#include <cmath>
#include <cerrno>

inline bool parseStrictInteger(const String &text, int &value) {
  if (text.length() == 0) return false;
  long number = 0;
  size_t start = 0;
  if (text[0] == '-' || text[0] == '+') {
    if (text.length() == 1) return false;
    start = 1;
  }
  for (size_t i = start; i < text.length(); i++) {
    if (text[i] < '0' || text[i] > '9') return false;
  }
  errno = 0;
  number = strtol(text.c_str(), nullptr, 10);
  if (errno == ERANGE || number < -2147483647L - 1L || number > 2147483647L) return false;
  value = static_cast<int>(number);
  return true;
}

inline bool parseRange(const String &text, int minValue, int maxValue, int &value) {
  if (!parseStrictInteger(text, value)) return false;
  return value >= minValue && value <= maxValue;
}

inline bool parseName(const String &text) {
  return text.length() >= 1 && text.length() <= 30;
}

inline bool parseStrictDouble(const String &text, double &value) {
  if (text.length() == 0) return false;
  char *end = nullptr;
  value = strtod(text.c_str(), &end);
  if (end == text.c_str() || *end != '\0') return false;
  return std::isfinite(value);
}

#endif
