#pragma once
#include <time.h>

#include "alarm.h"

void ui_init();
void ui_set_quality(bool quality);  // true: slow full-quality refresh (clears ghosting), false: fastest
void ui_draw_clock(time_t now, const AlarmCfg& a, time_t snooze_until, int battery,
                   bool awake);  // awake: show the "ON" bar (buttons respond)
// Editor for alarm (n = 2: hour, minute) or clock (n = 5: hour, minute, day, month, year).
// field: index into v being edited (underlined).
void ui_draw_set(const char* title, const int* v, int n, int field);
void ui_draw_ring(time_t now);
void ui_draw_message(const char* line1, const char* line2);
