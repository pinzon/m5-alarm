#include "input.h"

#include <M5Unified.h>

// CoreInk in M5Unified: BtnA = G37 dial up, BtnB = G38 dial press, BtnC = G39 dial down,
// BtnEXT = G5 top button: tap = TOP (on release), hold 2 s = TOP_HOLD.
static constexpr uint32_t HOLD_MS = 2000;
static constexpr uint32_t REPEAT_DELAY_MS = 600;
static constexpr uint32_t REPEAT_MS = 150;

static uint32_t next_repeat = 0;
static bool hold_fired = false;

static bool dial(m5::Button_Class& btn) {
  const uint32_t now = millis();
  if (btn.wasPressed()) {
    next_repeat = now + REPEAT_DELAY_MS;
    return true;
  }
  if (btn.isPressed() && (int32_t)(now - next_repeat) >= 0) {
    next_repeat = now + REPEAT_MS;
    return true;
  }
  return false;
}

void input_init() {
  M5.BtnB.setHoldThresh(HOLD_MS);
  M5.BtnEXT.setHoldThresh(HOLD_MS);
}

Input input_poll() {
  // Dial press: HOLD fires once at 2 s while still held; PRESS only on a short release.
  if (M5.BtnB.wasPressed()) hold_fired = false;
  if (M5.BtnB.isPressed() && !hold_fired && M5.BtnB.pressedFor(HOLD_MS)) {
    hold_fired = true;
    return Input::HOLD;
  }
  if (M5.BtnB.wasReleased() && !hold_fired) return Input::PRESS;
  // Top button: same tap/hold pattern as the pokedex (wasClicked only fires for a short press).
  if (M5.BtnEXT.wasHold()) return Input::TOP_HOLD;
  if (M5.BtnEXT.wasClicked()) return Input::TOP;
  if (dial(M5.BtnA)) return Input::UP;
  if (dial(M5.BtnC)) return Input::DOWN;
  return Input::NONE;
}

const char* input_name(Input in) {
  switch (in) {
    case Input::UP: return "UP";
    case Input::DOWN: return "DOWN";
    case Input::PRESS: return "PRESS";
    case Input::HOLD: return "HOLD";
    case Input::TOP: return "TOP";
    case Input::TOP_HOLD: return "TOP_HOLD";
    default: return "NONE";
  }
}
