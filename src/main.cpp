// CoreInk alarm clock.
// Normal state is off: every boot draws the clock and powers off again with an RTC wake at the
// next minute (battery: full power-off; USB: deep sleep, since the board can't cut power on USB).
// A user boot (power button, or dial press on USB) stays awake for interaction.

#include <M5Unified.h>

#include "alarm.h"
#include "clock.h"
#include "input.h"
#include "ui.h"

enum class Screen : uint8_t { CLOCK, SET_ALARM, SET_TIME, RING };

static constexpr uint32_t AWAKE_USER_MS = 30000;  // stay on after a user boot / last input
static constexpr uint32_t AWAKE_TICK_MS = 0;      // minute tick: draw and sleep
static constexpr uint32_t AWAKE_AFTER_RING_MS = 5000;
static constexpr uint32_t SET_TIMEOUT_MS = 60000;
static constexpr uint32_t NO_TIME_SLEEP_S = 3600;  // RTC never set: nothing to update, wait for a button

static Screen screen = Screen::CLOCK;
static time_t now_t = 0;
static int drawn_minute = -1;
static uint32_t last_input = 0;
static uint32_t awake_ms = AWAKE_USER_MS;
static uint32_t ring_start = 0;

// Editor state shared by SET_ALARM (2 fields) and SET_TIME (5 fields): hour, minute, day, month, year.
static int set_v[5];
static int set_n = 0;
static int set_field = 0;

// Awake for interaction (buttons respond): the clock screen shows the "ON" bar.
// Minute ticks draw without it; it is removed before going back to sleep.
static bool awake = false;
static bool drawn_awake = false;

static void draw() {
  switch (screen) {
    case Screen::CLOCK:
      ui_draw_clock(now_t, alarm_cfg(), alarm_snooze_until(), M5.Power.getBatteryLevel(), awake);
      drawn_awake = awake;
      break;
    case Screen::SET_ALARM: ui_draw_set("Set alarm", set_v, set_n, set_field); break;
    case Screen::SET_TIME: ui_draw_set("Set time", set_v, set_n, set_field); break;
    case Screen::RING: ui_draw_ring(now_t); break;
  }
  drawn_minute = clock_tm(now_t).tm_min;
}

[[noreturn]] static void sleep_for(uint32_t seconds) {
  Serial.printf("sleep %lu s (awake %lu ms)\n", seconds, millis());
  Serial.flush();
  M5.Display.waitDisplay();
  // USB only (battery power-off ignores this): dial press wakes from deep sleep.
  esp_sleep_enable_ext1_wakeup(1ULL << GPIO_NUM_38, ESP_EXT1_WAKEUP_ALL_LOW);
  M5.Power.timerSleep((int)seconds);
  // timerSleep returned: it could not arm the RTC. Fall back to plain deep sleep.
  Serial.println("timerSleep failed, deep sleep fallback");
  esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
  esp_deep_sleep_start();
}

[[noreturn]] static void sleep_no_time() {
  ui_draw_message("Set the time", "power on, then hold top 2 s");
  sleep_for(NO_TIME_SLEEP_S);
}

[[noreturn]] static void sleep_to_next_minute() {
  awake = false;
  now_t = clock_now();
  if (!clock_valid(now_t)) sleep_no_time();
  if (screen != Screen::CLOCK || drawn_awake || drawn_minute != clock_tm(now_t).tm_min) {
    screen = Screen::CLOCK;
    draw();  // without the "ON" bar
  }
  sleep_for(61 - clock_tm(now_t).tm_sec);  // land 1 s past the minute boundary
}

static void start_ring() {
  Serial.println("ring");
  screen = Screen::RING;
  ring_start = millis();
  awake = true;
  alarm_sound_start();
  draw();
}

static void stop_ring(bool snooze) {
  alarm_sound_stop();
  if (snooze) alarm_snooze(now_t);
  else alarm_dismiss();
  Serial.println(snooze ? "snooze" : "dismiss");
  screen = Screen::CLOCK;
  awake_ms = AWAKE_AFTER_RING_MS;
  last_input = millis();
  draw();
}

static void open_set_alarm() {
  const AlarmCfg a = alarm_cfg();
  set_v[0] = a.hour;
  set_v[1] = a.minute;
  set_n = 2;
  set_field = 0;
  screen = Screen::SET_ALARM;
  draw();
}

static void open_set_time() {
  // Start from the current time, or 12:00 1.1.2026 if the RTC was never set.
  const tm t = clock_tm(clock_valid(now_t) ? now_t : clock_from(2026, 1, 1, 12, 0));
  set_v[0] = t.tm_hour;
  set_v[1] = t.tm_min;
  set_v[2] = t.tm_mday;
  set_v[3] = t.tm_mon + 1;
  set_v[4] = t.tm_year + 1900;
  set_n = 5;
  set_field = 0;
  screen = Screen::SET_TIME;
  draw();
}

static void save_time() {
  const int day = std::min(set_v[2], clock_days_in_month(set_v[4], set_v[3]));
  const time_t t = clock_from(set_v[4], set_v[3], day, set_v[0], set_v[1]);  // seconds = :00
  const bool ok = clock_set(t);
  now_t = clock_now();
  const tm x = clock_tm(now_t);
  Serial.printf("time set %s: %04d-%02d-%02d %02d:%02d:%02d\n", ok ? "ok" : "FAILED", x.tm_year + 1900,
                x.tm_mon + 1, x.tm_mday, x.tm_hour, x.tm_min, x.tm_sec);
  alarm_clock_changed(now_t);
}

static void handle_clock(Input in) {
  switch (in) {
    case Input::PRESS: alarm_toggle(now_t); draw(); break;
    case Input::TOP: open_set_alarm(); break;
    case Input::TOP_HOLD: open_set_time(); break;
    default: break;
  }
}

static void handle_set(Input in) {
  static constexpr int MIN[] = {0, 0, 1, 1, 2025};
  static constexpr int MAX[] = {23, 59, 31, 12, 2099};
  switch (in) {
    case Input::UP:
    case Input::DOWN: {
      const int lo = MIN[set_field], span = MAX[set_field] - lo + 1;
      int& v = set_v[set_field];
      v = lo + ((v - lo + (in == Input::UP ? 1 : -1)) % span + span) % span;  // wrap around
      draw();
      break;
    }
    case Input::PRESS:
      if (++set_field == set_n) {
        if (screen == Screen::SET_ALARM) alarm_set(set_v[0], set_v[1], now_t);
        else save_time();
        screen = Screen::CLOCK;
      }
      draw();
      break;
    case Input::TOP: screen = Screen::CLOCK; draw(); break;
    default: break;
  }
}

static void handle_ring(Input in) {
  switch (in) {
    case Input::HOLD: stop_ring(false); break;
    case Input::NONE: break;
    default: stop_ring(true); break;  // any other button snoozes
  }
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  // Boot speed: the e-ink still shows the last screen; skip clearing and unused hardware.
  cfg.clear_display = false;
  cfg.external_display_value = 0;
  cfg.internal_imu = false;
  cfg.internal_mic = false;
  cfg.disable_rtc_irq = false;  // keep the timer flag so setup() can tell a minute tick from a user boot
  M5.begin(cfg);
  input_init();
  ui_init();
  clock_init();
  alarm_init();

  const auto cause = esp_sleep_get_wakeup_cause();
  // Minute tick = the RTC countdown timer fired (control/status 2, TF bit 0x04). Not getIRQstatus():
  // that also reports the alarm flag (AF), which can be set by stale alarm registers and made
  // button wakes look like ticks (device went straight back to sleep).
  const uint8_t rtc_status = M5.In_I2C.readRegister8(0x51, 0x01, 400000);
  const bool tick = cause == ESP_SLEEP_WAKEUP_TIMER || cause == ESP_SLEEP_WAKEUP_EXT0 || (rtc_status & 0x04);
  M5.Rtc.clearIRQ();
  M5.Rtc.setTimerIRQ(0);
  awake_ms = tick ? AWAKE_TICK_MS : AWAKE_USER_MS;
  awake = !tick;
  Serial.printf("boot: cause %d, rtc 0x%02x, %s\n", (int)cause, rtc_status, tick ? "tick" : "user");
  alarm_log("boot");

  now_t = clock_now();
  const tm t = clock_tm(now_t);
  Serial.printf("now %04d-%02d-%02d %02d:%02d:%02d\n", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                t.tm_hour, t.tm_min, t.tm_sec);
  last_input = millis();

  if (!clock_valid(now_t)) {  // first boot or RTC lost power: ask for the time
    if (tick) sleep_no_time();
    open_set_time();
    return;
  }
  if (alarm_due(now_t)) {
    start_ring();
    return;
  }
  // Clean e-ink ghosting once an hour with a slow full refresh.
  if (t.tm_min == 0) ui_set_quality(true);
  draw();
  ui_set_quality(false);
}

void loop() {
  M5.update();
  const uint32_t ms = millis();
  static uint32_t last_read = 0;
  if (ms - last_read >= 1000) {
    last_read = ms;
    now_t = clock_now();
    if (clock_valid(now_t)) {
      if (screen != Screen::RING && alarm_due(now_t)) start_ring();
      else if (screen == Screen::CLOCK && clock_tm(now_t).tm_min != drawn_minute) draw();
    }
  }

  const Input in = input_poll();
  if (in != Input::NONE) {
    Serial.printf("input %s\n", input_name(in));
    last_input = ms;
    awake_ms = AWAKE_USER_MS;
    if (!awake) {  // a press during a minute tick keeps it awake
      awake = true;
      if (screen == Screen::CLOCK) draw();
    }
  }

  switch (screen) {
    case Screen::RING:
      handle_ring(in);
      if (screen == Screen::RING) {
        // Fresh millis(): ring_start can be later than `ms` when the ring started in this loop pass,
        // and the unsigned difference would wrap to a huge value (instant auto-dismiss).
        const uint32_t elapsed = millis() - ring_start;
        if (elapsed >= RING_MAX_MS) stop_ring(false);
        else alarm_sound_update(elapsed);
      }
      break;
    case Screen::SET_ALARM:
    case Screen::SET_TIME:
      handle_set(in);
      if (screen != Screen::CLOCK && ms - last_input >= SET_TIMEOUT_MS) sleep_to_next_minute();
      break;
    case Screen::CLOCK:
      handle_clock(in);
      if (screen == Screen::CLOCK && ms - last_input >= awake_ms) sleep_to_next_minute();
      break;
  }
  delay(5);
}
