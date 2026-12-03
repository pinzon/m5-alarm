#include "alarm.h"

#include <M5Unified.h>
#include <Preferences.h>

#include "clock.h"

static Preferences prefs;
static AlarmCfg cfg;
static int dismissed_ymd;  // occurrence (by its scheduled day) already handled
static uint32_t snooze_until;
static int snooze_occ;     // occurrence the snooze belongs to
static int ringing_occ;    // occurrence currently ringing

void alarm_init() {
  prefs.begin("alarm");
  cfg.hour = prefs.getUChar("h", 7);
  cfg.minute = prefs.getUChar("m", 0);
  cfg.on = prefs.getBool("on", false);
  dismissed_ymd = prefs.getInt("dis", 0);
  snooze_until = prefs.getULong("snz", 0);
  snooze_occ = prefs.getInt("socc", 0);
}

AlarmCfg alarm_cfg() { return cfg; }

void alarm_log(const char* what) {
  Serial.printf("alarm %s: %02u:%02u %s, dismissed %d, snooze %lu (occ %d)\n", what, cfg.hour, cfg.minute,
                cfg.on ? "on" : "off", dismissed_ymd, (unsigned long)snooze_until, snooze_occ);
}

static void save_state() {
  prefs.putInt("dis", dismissed_ymd);
  prefs.putULong("snz", snooze_until);
  prefs.putInt("socc", snooze_occ);
}

// If today's occurrence is already past, mark it handled so changing settings never rings at once.
static void reset_occurrences(time_t now) {
  snooze_until = 0;
  snooze_occ = 0;
  dismissed_ymd = now >= clock_at(now, cfg.hour, cfg.minute) ? clock_ymd(now) : 0;
  save_state();
}

void alarm_set(uint8_t hour, uint8_t minute, time_t now) {
  cfg = {hour, minute, true};
  prefs.putUChar("h", hour);
  prefs.putUChar("m", minute);
  prefs.putBool("on", true);
  reset_occurrences(now);
  alarm_log("set");
}

void alarm_toggle(time_t now) {
  cfg.on = !cfg.on;
  prefs.putBool("on", cfg.on);
  reset_occurrences(now);
  alarm_log("toggle");
}

void alarm_clock_changed(time_t now) {
  reset_occurrences(now);
  alarm_log("clock changed");
}

bool alarm_due(time_t now) {
  if (!cfg.on) return false;
  if (snooze_until) {
    ringing_occ = snooze_occ;
    return now >= (time_t)snooze_until;
  }
  // Check today's and yesterday's occurrence (an alarm at 23:50 rings past midnight).
  for (int back = 0; back <= 1; ++back) {
    const time_t a = clock_at(now - back * 86400, cfg.hour, cfg.minute);
    const int occ = clock_ymd(a);
    if (now >= a && now < a + ALARM_WINDOW_MIN * 60 && dismissed_ymd != occ) {
      ringing_occ = occ;
      return true;
    }
  }
  return false;
}

time_t alarm_snooze_until() { return snooze_until; }

void alarm_snooze(time_t now) {
  snooze_until = (now + SNOOZE_MIN * 60) / 60 * 60;  // minute boundary, matches the wake schedule
  snooze_occ = ringing_occ;
  save_state();
  alarm_log("snooze");
}

void alarm_dismiss() {
  dismissed_ymd = ringing_occ;
  snooze_until = 0;
  snooze_occ = 0;
  save_state();
  alarm_log("dismiss");
}

// Escalating pattern: 0-20 s one beep/s, 20-40 s two beeps/s, then 4 fast beeps every 1.2 s.
static uint32_t next_beep;
static int beep_in_group;

void alarm_sound_start() {
  M5.Speaker.setVolume(255);
  next_beep = 0;
  beep_in_group = 0;
}

void alarm_sound_update(uint32_t elapsed) {
  if (elapsed < next_beep) return;
  int count, len, gap, period;
  if (elapsed < 20000) { count = 1; len = 250; gap = 0; period = 1000; }
  else if (elapsed < 40000) { count = 2; len = 150; gap = 150; period = 1000; }
  else { count = 4; len = 100; gap = 80; period = 1200; }
  M5.Speaker.tone(ALARM_FREQ_HZ, len);
  if (++beep_in_group < count) {
    next_beep = elapsed + len + gap;
  } else {  // last beep of the group: wait out the rest of the period
    beep_in_group = 0;
    next_beep = elapsed + period - (count - 1) * (len + gap);
  }
}

void alarm_sound_stop() { M5.Speaker.stop(); }
