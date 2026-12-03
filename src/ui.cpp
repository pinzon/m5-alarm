#include "ui.h"

#include <M5Unified.h>

#include "clock.h"

static constexpr int W = 200;
static auto& gfx = M5.Display;

void ui_init() {
  gfx.setRotation(0);
  gfx.setTextWrap(false);
  ui_set_quality(false);
}

void ui_set_quality(bool quality) {
  gfx.setEpdMode(quality ? epd_mode_t::epd_quality : epd_mode_t::epd_fastest);
}

static void begin(uint16_t bg = TFT_WHITE) {
  gfx.startWrite();
  gfx.fillScreen(bg);
  gfx.setTextColor(bg == TFT_WHITE ? TFT_BLACK : TFT_WHITE, bg);
  gfx.setTextSize(1);
}

static void end() { gfx.endWrite(); }

// Large 7-segment HH:MM centered at y, scaled to fit max_w.
static void big_time(int hour, int minute, int y, int max_w) {
  char s[6];
  snprintf(s, sizeof(s), "%02d:%02d", hour, minute);
  gfx.setFont(&fonts::Font7);
  gfx.setTextSize(1);
  const float scale = std::min(2.0f, (float)max_w / gfx.textWidth("88:88"));
  gfx.setTextSize(scale);
  gfx.setTextDatum(middle_center);
  gfx.drawString(s, W / 2, y);
  gfx.setTextSize(1);
}

static void text(const char* s, int x, int y, textdatum_t datum, const lgfx::IFont* font) {
  gfx.setFont(font);
  gfx.setTextDatum(datum);
  gfx.drawString(s, x, y);
}

void ui_draw_clock(time_t now, const AlarmCfg& a, time_t snooze_until, int battery, bool awake) {
  static const char* DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static const char* MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                 "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  const tm t = clock_tm(now);
  char buf[32];
  begin();

  snprintf(buf, sizeof(buf), "%s %d %s", DAYS[t.tm_wday], t.tm_mday, MONTHS[t.tm_mon]);
  text(buf, 4, 4, top_left, &fonts::FreeSansBold9pt7b);
  snprintf(buf, sizeof(buf), "%d%%", battery);
  text(buf, W - 4, 6, top_right, &fonts::Font2);
  gfx.drawFastHLine(0, 26, W, TFT_BLACK);

  big_time(t.tm_hour, t.tm_min, 80, W - 10);

  gfx.drawFastHLine(0, 124, W, TFT_BLACK);
  if (!a.on) {
    snprintf(buf, sizeof(buf), "Alarm off");
  } else if (snooze_until) {
    const tm s = clock_tm(snooze_until);
    snprintf(buf, sizeof(buf), "Snooze %02d:%02d", s.tm_hour, s.tm_min);
  } else {
    snprintf(buf, sizeof(buf), "Alarm %02d:%02d", a.hour, a.minute);
  }
  if (a.on) gfx.fillCircle(14, 142, 5, TFT_BLACK);
  else gfx.drawCircle(14, 142, 5, TFT_BLACK);
  text(buf, 26, 142, middle_left, &fonts::FreeSansBold12pt7b);
  // Awake indicator: inverted bar with the button hints, only while buttons respond.
  if (awake) {
    gfx.fillRect(0, 160, W, 40, TFT_BLACK);
    gfx.setTextColor(TFT_WHITE, TFT_BLACK);
    text("ON   press: alarm on/off", W / 2, 170, middle_center, &fonts::Font2);
    text("top: alarm   hold top: time", W / 2, 189, middle_center, &fonts::Font2);
    gfx.setTextColor(TFT_BLACK, TFT_WHITE);
  }
  end();
}

void ui_draw_set(const char* title, const int* v, int n, int field) {
  begin();
  text(title, W / 2, 6, top_center, &fonts::FreeSansBold12pt7b);
  const bool date = n == 5;
  const int time_y = date ? 68 : 95;
  big_time(v[0], v[1], time_y, W - 10);
  // Underline the field being edited: hours left of the colon, minutes right.
  const int bar_w = 76;
  if (field < 2) gfx.fillRect(field == 0 ? 8 : W - 8 - bar_w, time_y + 37, bar_w, 5, TFT_BLACK);
  if (date) {
    // Date as DD.MM.YYYY, drawn in parts so the active part can be underlined.
    char parts[5][6];
    snprintf(parts[0], 6, "%02d", v[2]);
    snprintf(parts[1], 6, ".");
    snprintf(parts[2], 6, "%02d", v[3]);
    snprintf(parts[3], 6, ".");
    snprintf(parts[4], 6, "%04d", v[4]);
    gfx.setFont(&fonts::FreeSansBold12pt7b);
    gfx.setTextDatum(middle_left);
    int total = 0;
    for (auto& p : parts) total += gfx.textWidth(p);
    int x = (W - total) / 2;
    for (int i = 0; i < 5; ++i) {
      const int w = gfx.textWidth(parts[i]);
      gfx.drawString(parts[i], x, 128);
      if (i % 2 == 0 && field == 2 + i / 2) gfx.fillRect(x, 141, w, 4, TFT_BLACK);
      x += w;
    }
  }
  text("dial: change  press: next", W / 2, date ? 160 : 162, top_center, &fonts::Font2);
  text("top: cancel", W / 2, date ? 178 : 180, top_center, &fonts::Font2);
  end();
}

void ui_draw_ring(time_t now) {
  const tm t = clock_tm(now);
  begin(TFT_BLACK);
  text("ALARM", W / 2, 8, top_center, &fonts::FreeSansBold18pt7b);
  big_time(t.tm_hour, t.tm_min, 95, W - 10);
  text("press / dial: snooze 9 min", W / 2, 150, top_center, &fonts::Font2);
  text("hold press 2 s: stop", W / 2, 172, top_center, &fonts::Font2);
  end();
}

void ui_draw_message(const char* line1, const char* line2) {
  begin();
  text(line1, W / 2, 80, middle_center, &fonts::FreeSansBold12pt7b);
  if (line2) text(line2, W / 2, 115, middle_center, &fonts::Font2);
  end();
}
