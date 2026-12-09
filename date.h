#pragma once

#include <stdint.h>

class DateTime {
 public:
  static bool unixFromParts(int year, int month, int day, int hour, int minute, int second,
                            uint64_t* out);
  static void partsFromUnix(uint64_t unixTime, int* year, int* month, int* day, int* hour,
                            int* minute, int* second);
};
