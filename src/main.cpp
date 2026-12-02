// CoreInk alarm clock.
// Normal state is off: every boot draws the clock and powers off again with an RTC wake at the
// next minute (battery: full power-off; USB: deep sleep, since the board can't cut power on USB).
// A user boot (power button, or dial press on USB) stays awake for interaction.

#include <M5Unified.h>
#include <Preferences.h>

#include "alarm.h"
#include "clock.h"
#include "input.h"
#include "ui.h"

enum class Screen : uint8_t { CLOCK, SET, RING };

static constexpr uint32_t AWAKE_USER_MS = 30000;  // stay on after a user boot / last input
static constexpr uint32_t AWAKE_TICK_MS = 0;      // minute tick: draw and sleep
static constexpr uint32_t AWAKE_AFTER_RING_MS = 5000;
static constexpr uint32_t SET_TIMEOUT_MS = 60000;
static constexpr uint32_t RETRY_NO_TIME_S = 300;  // RTC never set and sync failed

static Preferences sys;
static Screen screen = Screen::CLOCK;
static time_t now_t = 0;
static int drawn_minute = -1;
static uint32_t last_input = 0;
static uint32_t awake_ms = AWAKE_USER_MS;
static uint32_t ring_start = 0;
static bool sync_warn = false;
static int set_h, set_m, set_field;

// Awake for interaction (buttons respond): the clock screen shows the "ON" bar.
// Minute ticks draw without it; it is removed before going back to sleep.
static bool awake = false;
static bool drawn_awake = false;

static void draw() {
  switch (screen) {
    case Screen::CLOCK:
      ui_draw_clock(now_t, alarm_cfg(), alarm_snooze_until(), M5.Power.getBatteryLevel(), sync_warn,
                    awake);
      drawn_awake = awake;
      break;
    case Screen::SET: ui_draw_set(set_h, set_m, set_field); break;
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

[[noreturn]] static void sleep_to_next_minute() {
  awake = false;
  now_t = clock_now();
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

// Daily sync once the day reaches 03:00 (catches up if that wake was missed).
static void maybe_sync(bool force) {
  const tm t = clock_tm(now_t);
  const int today = clock_ymd(now_t);
  if (!force && (sys.getInt("sync_ymd", 0) == today || t.tm_hour < 3)) return;
  const bool ok = clock_sync();
  now_t = clock_now();
  sys.putInt("sync_ymd", clock_ymd(now_t));
  sys.putBool("sync_ok", ok);
  sync_warn = !ok;
}

static void handle_clock(Input in) {
  switch (in) {
    case Input::PRESS: alarm_toggle(now_t); draw(); break;
    case Input::TOP: {
      const AlarmCfg a = alarm_cfg();
      set_h = a.hour;
      set_m = a.minute;
      set_field = 0;
      screen = Screen::SET;
      draw();
      break;
    }
    default: break;
  }
}

static void handle_set(Input in) {
  switch (in) {
    case Input::UP:
    case Input::DOWN: {
      const int d = in == Input::UP ? 1 : -1;
      if (set_field == 0) set_h = (set_h + d + 24) % 24;
      else set_m = (set_m + d + 60) % 60;
      draw();
      break;
    }
    case Input::PRESS:
      if (set_field == 0) {
        set_field = 1;
      } else {
        alarm_set(set_h, set_m, now_t);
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
  sys.begin("sys");
  sync_warn = !sys.getBool("sync_ok", true);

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
  if (!clock_valid(now_t) || !sys.isKey("sync_ymd")) {
    ui_draw_message("Syncing time...", "connecting to WiFi");
    maybe_sync(true);
    if (!clock_valid(now_t)) {
      ui_draw_message("No time", "Check WiFi in secrets.h");
      sleep_for(RETRY_NO_TIME_S);
    }
  }

  {
    const tm t = clock_tm(now_t);
    Serial.printf("now %02d:%02d:%02d\n", t.tm_hour, t.tm_min, t.tm_sec);
  }
  if (alarm_due(now_t)) {
    start_ring();
  } else {
    maybe_sync(false);
    // Clean e-ink ghosting once an hour with a slow full refresh.
    if (clock_tm(now_t).tm_min == 0) ui_set_quality(true);
    draw();
    ui_set_quality(false);
  }
  last_input = millis();
}

void loop() {
  M5.update();
  const uint32_t ms = millis();
  static uint32_t last_read = 0;
  if (ms - last_read >= 1000) {
    last_read = ms;
    now_t = clock_now();
    if (screen != Screen::RING && alarm_due(now_t)) start_ring();
    else if (screen == Screen::CLOCK && clock_tm(now_t).tm_min != drawn_minute) draw();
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
    case Screen::SET:
      handle_set(in);
      if (ms - last_input >= SET_TIMEOUT_MS) sleep_to_next_minute();
      break;
    case Screen::CLOCK:
      handle_clock(in);
      if (screen == Screen::CLOCK && ms - last_input >= awake_ms) sleep_to_next_minute();
      break;
  }
  delay(5);
}
