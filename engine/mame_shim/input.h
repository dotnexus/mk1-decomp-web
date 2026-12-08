#pragma once

enum { KEYCODE_L = 0 };

struct input_manager {
	bool code_pressed(int) const { return false; }
};

