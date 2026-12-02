# M5 Alarm

A battery-powered alarm clock for the [M5Stack CoreInk](https://docs.m5stack.com/en/core/coreink): a large clock on the 1.54" e-ink screen, one daily alarm with snooze, and time kept accurate by a daily WiFi sync.

The e-ink screen keeps its image without power, so the clock spends almost all of its time switched off. Once a minute the real-time clock chip turns it on, it redraws the time, and it switches itself off again in under a second.

## Features

- **Big, always-visible clock** with the date, battery level and the alarm time
- **One daily alarm** with a 9-minute snooze; the alarm gets more insistent over the first 40 seconds
- **Hard to turn off by accident**: any button snoozes, but stopping the alarm takes a 2-second hold
- **Accurate time**: synced over WiFi on first boot and every day after 03:00, then kept by the RTC chip
- **Battery friendly**: fully powered off between minute updates
- **Settings survive power loss**: alarm time, on/off and snooze are saved to flash

## Controls

The CoreInk has a three-way dial on the side (up, down, press), a button on top and a power button.

| Screen | Dial up / down | Dial press | Dial hold (2 s) | Top button |
|---|---|---|---|---|
| Clock | - | Turn the alarm on / off | - | Set the alarm time |
| Set alarm | Change hours / minutes | Next field; saves after the minutes | - | Cancel |
| Ringing | Snooze 9 min | Snooze 9 min | Stop the alarm | Snooze 9 min |

On the clock screen the dot next to "Alarm" shows whether it is on (filled) or off (empty). While snoozed it shows "Snooze HH:MM" instead.

Saving an alarm time that is already past today (or switching the alarm on after it) never rings right away; it rings tomorrow.

## Power cycle: when the buttons respond

The buttons only work while the device is **on**, which the screen shows as a black **ON** bar along the bottom with the button hints. No bar means the device is off and the screen is just the last picture.

**On battery**

1. Off: only the clock chip is powered; it counts down to the next minute.
2. At each minute the clock chip turns the device on. It reads the time, checks the alarm, redraws the clock and switches off again (about 1 second). Buttons are ignored during this.
3. To use the buttons, press the **power button**. The ON bar appears and the buttons work; after 30 seconds without a press the bar disappears and the device switches off.

The dial cannot wake it on battery, because the processor is fully unpowered. This is deliberate: it is what makes the battery last.

**On USB**

USB keeps the power on, so the device sleeps instead of switching off. It behaves the same, except that a **dial press** also wakes it.

**When the alarm is due**

The minute update at the alarm time stays on and rings instead of switching off. After a snooze it stays on for 5 seconds and switches off; 9 minutes later it rings again. A 2-second hold stops it until tomorrow. If nobody touches it, it stops by itself after 30 minutes.

## Battery life

Each minute update keeps the device on for about 0.9 s (measured: 0.63 s of firmware time plus boot). From that, a full charge of the 390 mAh battery should last roughly **2 weeks**. This is an estimate, not a measured discharge; each alarm, WiFi sync and button session uses a little extra.

Keeping it on USB overnight is the safest setup for an alarm clock.

## What you need

- An M5Stack CoreInk
- A USB-C cable
- A 2.4 GHz WiFi network for the time sync
- [PlatformIO](https://platformio.org/) (`pipx install platformio` or `uv tool install platformio`)

On Linux your user needs access to the serial port, usually by joining the `dialout` group (log out and back in afterwards):

```sh
sudo usermod -aG dialout $USER
```

## Build and flash

```sh
git clone https://github.com/pinzon/m5-alarm.git
cd m5-alarm
cp include/secrets.h.example include/secrets.h   # then fill in your WiFi name and password
pio run -t upload
```

`include/secrets.h` is ignored by git, so your WiFi password stays out of the repository.

The time zone is set to America/Cancun (UTC-5, no daylight saving) by `TZ_LOCAL` in `src/clock.cpp`. Change it to a [POSIX TZ string](https://www.gnu.org/software/libc/manual/html_node/TZ-Variable.html) for your location, for example `CET-1CEST,M3.5.0,M10.5.0/3` for central Europe.

The upload port is set to `/dev/ttyACM0` in `platformio.ini`; change `upload_port` and `monitor_port` if your board shows up elsewhere. `pio device monitor` shows each boot (minute tick or button wake), the alarm state, button presses and how long the device stayed on, which helps when something doesn't behave as expected.

If the clock shows "No time", the first sync failed: check `secrets.h`. It retries every 5 minutes.

## How it works

- **Waking up**: before switching off, the firmware arms the RTC countdown timer for the next minute boundary (`M5.Power.timerSleep`). On battery this cuts the power; on USB, where the CoreInk cannot cut its own power, it sleeps and restarts on wake. At boot the RTC timer flag tells a minute tick apart from a button wake.
- **Alarm logic**: every boot compares the RTC time with the alarm. An alarm rings if the time is within 30 minutes after the alarm and today's alarm hasn't been stopped, so a late wake-up still rings. Snooze and stop are saved to flash, so they survive the device switching off between minutes.
- **Time**: the RTC holds local time. The daily sync connects to WiFi, gets the time over NTP, writes it to the RTC and turns WiFi off again (about 7 seconds).
- **Screen**: minute updates use the fast e-ink refresh. Once an hour a slower full refresh clears the faint ghosting that fast refreshes leave behind.
- **Sound**: the built-in buzzer at 2500 Hz, the loudest frequency on the tested unit.

## Project layout

```
src/main.cpp        boot, screens, wake handling, idle timers, power-off
src/alarm.cpp       alarm settings, snooze/stop state, ringing pattern
src/clock.cpp       RTC access, WiFi/NTP sync, time zone
src/ui.cpp          clock, set-alarm and ringing screens
src/input.cpp       dial and button handling (2-second hold)
include/secrets.h   your WiFi credentials (not in git)
```

Built with [M5Unified](https://github.com/m5stack/M5Unified) and [M5GFX](https://github.com/m5stack/M5GFX) on the Arduino framework.
