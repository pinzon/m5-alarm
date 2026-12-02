#pragma once
#include <time.h>

#include "alarm.h"

void ui_init();
void ui_set_quality(bool quality);  // true: slow full-quality refresh (clears ghosting), false: fastest
void ui_draw_clock(time_t now, const AlarmCfg& a, time_t snooze_until, int battery, bool sync_warn,
                   bool awake);  // awake: show the "ON" bar (buttons respond)
void ui_draw_set(int hour, int minute, int field);  // field 0 = hours, 1 = minutes
void ui_draw_ring(time_t now);
void ui_draw_message(const char* line1, const char* line2);
