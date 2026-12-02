#pragma once

// UP/DOWN: dial (repeat while held). PRESS: dial press released before 2 s.
// HOLD: dial press held 2 s (alarm dismiss). TOP: top button tap.
enum class Input { NONE, UP, DOWN, PRESS, HOLD, TOP };

void input_init();  // after M5.begin()
// Call once per loop after M5.update().
Input input_poll();
const char* input_name(Input in);
