#pragma once
#include <stdint.h>
#include <time.h>

constexpr int ALARM_FREQ_HZ = 2500;      // loudest on this unit (tested)
constexpr int SNOOZE_MIN = 9;
constexpr int ALARM_WINDOW_MIN = 30;     // late wake still rings within this window
constexpr uint32_t RING_MAX_MS = 30UL * 60 * 1000;  // give up after 30 min of ringing

struct AlarmCfg {
  uint8_t hour, minute;
  bool on;
};

void alarm_init();  // opens Preferences
AlarmCfg alarm_cfg();
void alarm_log(const char* what);  // state to Serial
void alarm_set(uint8_t hour, uint8_t minute, time_t now);  // also turns it on
void alarm_toggle(time_t now);
void alarm_clock_changed(time_t now);  // after setting the time: no instant ring, snooze cleared
bool alarm_due(time_t now);        // should ring now (scheduled or end of snooze)
time_t alarm_snooze_until();       // 0 if not snoozed
void alarm_snooze(time_t now);
void alarm_dismiss();

void alarm_sound_start();
void alarm_sound_update(uint32_t elapsed_ms);  // call every loop while ringing; escalates over 40 s
void alarm_sound_stop();
