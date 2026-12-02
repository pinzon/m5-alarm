#pragma once
#include <time.h>

// All times are local wall-clock (America/Cancun, UTC-5, no DST) stored in the BM8563 RTC.
// time_t values here are "naive local": mktime/gmtime with TZ=UTC0, no offset applied.

void clock_init();          // after M5.begin()
time_t clock_now();         // read RTC; 0 if unreadable
bool clock_valid(time_t t); // RTC holds a plausible date (set at least once)
bool clock_sync();          // WiFi + NTP -> RTC. Blocks up to ~25 s. WiFi off afterwards.
tm clock_tm(time_t t);
time_t clock_at(time_t day, int hour, int minute);  // same calendar day as `day`, at hh:mm:00
int clock_ymd(time_t t);    // yyyymmdd
