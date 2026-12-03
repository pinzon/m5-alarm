# M5 Alarm

A battery-powered alarm clock for the [M5Stack CoreInk](https://docs.m5stack.com/en/core/coreink): a large clock on the 1.54" e-ink screen and one daily alarm with snooze. The time is set on the device itself; no WiFi needed.

The e-ink screen keeps its image without power, so the clock spends almost all of its time switched off. Once a minute the real-time clock chip turns it on, it redraws the time, and it switches itself off again in under a second.

## Features

- **Big, always-visible clock** with the date, battery level and the alarm time
- **One daily alarm** with a 9-minute snooze; the alarm gets more insistent over the first 40 seconds
- **Hard to turn off by accident**: any button snoozes, but stopping the alarm takes a 2-second hold
- **Set the time on the device**: hours, minutes and date with the dial; the RTC chip keeps it while the device is off
- **Battery friendly**: fully powered off between minute updates
- **Settings survive power loss**: alarm time, on/off and snooze are saved to flash

## Controls

The CoreInk has a three-way dial on the side (up, down, press), a button on top and a power button.

| Screen | Dial up / down | Dial press | Dial hold (2 s) | Top button tap | Top button hold (2 s) |
|---|---|---|---|---|---|
| Clock | - | Turn the alarm on / off | - | Set the alarm | Set the time |
| Set alarm | Change hours / minutes | Next field; saves after the minutes | - | Cancel | - |
| Set time | Change the value | Next field; saves after the year | - | Cancel | - |
| Ringing | Snooze 9 min | Snooze 9 min | Stop the alarm | Snooze 9 min | Snooze 9 min |

Set time goes through hours, minutes, day, month and year, starting from the current values, so to correct only the time you change hours and minutes and press through the rest. Seconds are set to :00 when you save, so save on the minute for the best accuracy. The day of the week is worked out from the date. On first boot (or if the RTC ever loses power) the device opens Set time by itself.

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

Each minute update keeps the device on for about 0.9 s (measured: 0.63 s of firmware time plus boot). From that, a full charge of the 390 mAh battery should last roughly **2 weeks**. This is an estimate, not a measured discharge; each alarm and button session uses a little extra.

Keeping it on USB overnight is the safest setup for an alarm clock.

## What you need

- An M5Stack CoreInk
- A USB-C cable
- [PlatformIO](https://platformio.org/) (`pipx install platformio` or `uv tool install platformio`)

On Linux your user needs access to the serial port, usually by joining the `dialout` group (log out and back in afterwards):

```sh
sudo usermod -aG dialout $USER
```

## Build and flash

```sh
git clone https://github.com/pinzon/m5-alarm.git
cd m5-alarm
pio run -t upload
```

After flashing, the device asks for the time (see Set time above).

The upload port is set to `/dev/ttyACM0` in `platformio.ini`; change `upload_port` and `monitor_port` if your board shows up elsewhere. `pio device monitor` shows each boot (minute tick or button wake), the alarm state, button presses and how long the device stayed on, which helps when something doesn't behave as expected.

If the screen says "Set the time", the RTC has no valid time: press the power button, then hold the top button for 2 seconds.

## How it works

- **Waking up**: before switching off, the firmware arms the RTC countdown timer for the next minute boundary (`M5.Power.timerSleep`). On battery this cuts the power; on USB, where the CoreInk cannot cut its own power, it sleeps and restarts on wake. At boot the RTC timer flag tells a minute tick apart from a button wake.
- **Alarm logic**: every boot compares the RTC time with the alarm. An alarm rings if the time is within 30 minutes after the alarm and today's alarm hasn't been stopped, so a late wake-up still rings. Snooze and stop are saved to flash, so they survive the device switching off between minutes.
- **Time**: the RTC holds local time, set by hand, so there are no time zones or daylight saving to handle (change it on the device when the clocks change). Like any quartz clock it drifts slowly, typically a few seconds a week (not measured on this unit); set it again when it is noticeably off.
- **Screen**: minute updates use the fast e-ink refresh. Once an hour a slower full refresh clears the faint ghosting that fast refreshes leave behind.
- **Sound**: the built-in buzzer at 2500 Hz, the loudest frequency on the tested unit.

## Project layout

```
src/main.cpp        boot, screens, wake handling, idle timers, power-off
src/alarm.cpp       alarm settings, snooze/stop state, ringing pattern
src/clock.cpp       RTC access and date arithmetic
src/ui.cpp          clock, set-alarm/set-time and ringing screens
src/input.cpp       dial and button handling (taps and 2-second holds)
```

Built with [M5Unified](https://github.com/m5stack/M5Unified) and [M5GFX](https://github.com/m5stack/M5GFX) on the Arduino framework.
