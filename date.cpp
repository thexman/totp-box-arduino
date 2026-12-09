#include "date.h"

static const uint64_t secondsPerDay = UINT64_C(86400);

static const uint16_t daysBeforeMonth[12] = {0,   31,  59,  90,  120, 151,
                                            181, 212, 243, 273, 304, 334};

static bool isLeap(int year) {
  return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

bool DateTime::unixFromParts(int year, int month, int day, int hour, int minute, int second,
                             uint64_t* out) {
  if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 ||
      second > 59) {
    return false;
  }
  uint64_t days = 0;
  for (int yearI = 1970; yearI < year; yearI++) {
    days += isLeap(yearI) ? 366 : 365;
  }
  days += daysBeforeMonth[month - 1];
  if (month > 2 && isLeap(year)) {
    days += 1;
  }
  days += (uint64_t)(day - 1);
  *out = days * secondsPerDay + (uint64_t)hour * 3600 + (uint64_t)minute * 60 + (uint64_t)second;
  return true;
}

void DateTime::partsFromUnix(uint64_t unixTime, int* year, int* month, int* day, int* hour,
                             int* minute, int* second) {
  uint64_t days = unixTime / secondsPerDay;
  uint32_t secondsOfDay = (uint32_t)(unixTime % secondsPerDay);
  *hour = (int)(secondsOfDay / 3600);
  *minute = (int)((secondsOfDay % 3600) / 60);
  *second = (int)(secondsOfDay % 60);

  int yearValue = 1970;
  while (true) {
    uint32_t daysInYear = isLeap(yearValue) ? 366 : 365;
    if (days < daysInYear) {
      break;
    }
    days -= daysInYear;
    yearValue++;
  }
  *year = yearValue;

  int monthValue = 1;
  while (monthValue < 12) {
    uint32_t daysInMonth =
        (uint32_t)(daysBeforeMonth[monthValue] - daysBeforeMonth[monthValue - 1]);
    if (monthValue == 2 && isLeap(yearValue)) {
      daysInMonth += 1;
    }
    if (days < daysInMonth) {
      break;
    }
    days -= daysInMonth;
    monthValue++;
  }
  *month = monthValue;
  *day = (int)days + 1;
}
