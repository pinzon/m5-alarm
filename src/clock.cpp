#include "clock.h"

#include <M5Unified.h>
#include <WiFi.h>

#include "secrets.h"

static constexpr const char* TZ_LOCAL = "EST5";  // America/Cancun: UTC-5 all year
static constexpr uint32_t WIFI_TIMEOUT_MS = 15000;
static constexpr uint32_t NTP_TIMEOUT_MS = 10000;

static void tz_naive() {
  setenv("TZ", "UTC0", 1);
  tzset();
}

void clock_init() { tz_naive(); }

time_t clock_now() {
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.getDateTime(&dt)) return 0;
  tm t = dt.get_tm();
  t.tm_isdst = 0;
  return mktime(&t);
}

bool clock_valid(time_t t) { return clock_tm(t).tm_year + 1900 >= 2025; }

tm clock_tm(time_t t) {
  tm out;
  gmtime_r(&t, &out);
  return out;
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

bool clock_sync() {
  const uint32_t start = millis();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_TIMEOUT_MS) delay(100);
  bool ok = false;
  if (WiFi.status() == WL_CONNECTED) {
    configTzTime(TZ_LOCAL, "pool.ntp.org", "time.google.com");
    tm local;
    if (getLocalTime(&local, NTP_TIMEOUT_MS) && local.tm_year + 1900 >= 2025) {
      ok = M5.Rtc.setDateTime(&local);
      Serial.printf("sync: %04d-%02d-%02d %02d:%02d:%02d\n", local.tm_year + 1900, local.tm_mon + 1,
                    local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec);
    } else {
      Serial.println("sync: NTP timeout");
    }
  } else {
    Serial.println("sync: WiFi timeout");
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  tz_naive();  // configTzTime changed TZ; keep naive-local arithmetic
  Serial.printf("sync: %s in %lu ms\n", ok ? "ok" : "failed", millis() - start);
  return ok;
}
