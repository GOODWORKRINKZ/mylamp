#include "time/HttpDate.h"

#include <cstddef>
#include <cstring>

namespace lamp::time {

namespace {

constexpr size_t kHttpDateLength = 29;

// Returns -1 when one of the characters is not a digit.
int readNumber(const char* text, size_t digits) {
  int value = 0;
  for (size_t i = 0; i < digits; ++i) {
    if (text[i] < '0' || text[i] > '9') {
      return -1;
    }
    value = value * 10 + (text[i] - '0');
  }
  return value;
}

// 1..12, or 0 when there is no such month.
int monthFromName(const char* name) {
  static constexpr char kNames[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  for (int month = 1; month <= 12; ++month) {
    if (std::strncmp(name, kNames + (month - 1) * 3, 3) == 0) {
      return month;
    }
  }
  return 0;
}

bool isLeapYear(int year) {
  return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int daysInMonth(int year, int month) {
  static constexpr uint8_t kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return month == 2 && isLeapYear(year) ? 29 : kDays[month - 1];
}

int64_t daysSince1970(int year, int month, int day) {
  constexpr int kLeapDaysBefore1970 = 477;
  const int pastYears = year - 1;
  const int leapDays = pastYears / 4 - pastYears / 100 + pastYears / 400 - kLeapDaysBefore1970;
  int64_t days = static_cast<int64_t>(year - 1970) * 365 + leapDays;
  for (int pastMonth = 1; pastMonth < month; ++pastMonth) {
    days += daysInMonth(year, pastMonth);
  }
  return days + day - 1;
}

bool looksLikeHttpDate(const char* text) {
  return text != nullptr && std::strlen(text) == kHttpDateLength && text[3] == ',' &&
         text[4] == ' ' && text[7] == ' ' && text[11] == ' ' && text[16] == ' ' &&
         text[19] == ':' && text[22] == ':' && std::strcmp(text + 25, " GMT") == 0;
}

}  // namespace

int64_t parseHttpDate(const char* text) {
  if (!looksLikeHttpDate(text)) {
    return 0;
  }

  const int day = readNumber(text + 5, 2);
  const int month = monthFromName(text + 8);
  const int year = readNumber(text + 12, 4);
  if (month == 0 || year < 1970 || day < 1 || day > daysInMonth(year, month)) {
    return 0;
  }

  const int hour = readNumber(text + 17, 2);
  const int minute = readNumber(text + 20, 2);
  const int second = readNumber(text + 23, 2);
  // The 60th second is a leap second.
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60) {
    return 0;
  }

  const int64_t hours = daysSince1970(year, month, day) * 24 + hour;
  return (hours * 60 + minute) * 60 + second;
}

}  // namespace lamp::time
