#include "clock.h"

#include <M5Unified.h>

void clock_init() {
  setenv("TZ", "UTC0", 1);
  tzset();
}

time_t clock_now() {
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.getDateTime(&dt)) return 0;
  tm t = dt.get_tm();
  t.tm_isdst = 0;
  return mktime(&t);
}

bool clock_valid(time_t t) { return clock_tm(t).tm_year + 1900 >= 2025; }

bool clock_set(time_t t) {
  const tm x = clock_tm(t);  // gmtime fills tm_wday
  return M5.Rtc.setDateTime(&x);
}

tm clock_tm(time_t t) {
  tm out;
  gmtime_r(&t, &out);
  return out;
}

time_t clock_from(int year, int month, int day, int hour, int minute) {
  tm t = {};
  t.tm_year = year - 1900;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  return mktime(&t);
}

time_t clock_at(time_t day, int hour, int minute) {
  tm t = clock_tm(day);
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = 0;
  return mktime(&t);
}

int clock_ymd(time_t t) {
  const tm x = clock_tm(t);
  return (x.tm_year + 1900) * 10000 + (x.tm_mon + 1) * 100 + x.tm_mday;
}

int clock_days_in_month(int year, int month) {
  static const int DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return month == 2 && leap ? 29 : DAYS[month - 1];
}
