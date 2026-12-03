#pragma once
#include <time.h>

// All times are local wall-clock, set by hand on the device and kept by the BM8563 RTC.
// time_t values here are "naive local": mktime/gmtime with TZ=UTC0, no offset applied.

void clock_init();          // after M5.begin()
time_t clock_now();         // read RTC; 0 if unreadable
bool clock_valid(time_t t); // RTC holds a plausible date (set at least once)
bool clock_set(time_t t);   // write to RTC (weekday derived from the date)
tm clock_tm(time_t t);
time_t clock_from(int year, int month, int day, int hour, int minute);
time_t clock_at(time_t day, int hour, int minute);  // same calendar day as `day`, at hh:mm:00
int clock_ymd(time_t t);    // yyyymmdd
int clock_days_in_month(int year, int month);
