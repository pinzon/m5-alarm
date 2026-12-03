#pragma once

// UP/DOWN: dial (repeat while held). PRESS: dial press released before 2 s.
// HOLD: dial press held 2 s (alarm stop). TOP: top button tap. TOP_HOLD: top button held 2 s.
enum class Input { NONE, UP, DOWN, PRESS, HOLD, TOP, TOP_HOLD };

void input_init();  // after M5.begin()
// Call once per loop after M5.update().
Input input_poll();
const char* input_name(Input in);
