/*
	Copyright 2021 flyinghead

	This file is part of Holly.

    Holly is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    Holly is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Holly.  If not, see <https://www.gnu.org/licenses/>.
*/
#pragma once
#include "build.h"
#ifndef TARGET_UWP
#include "input/keyboard_device.h"
#include "input/mouse.h"
#include <windows.h>

#include <algorithm>

namespace rawinput {

class RawMouse : public Mouse
{
public:
	RawMouse(int maple_port, const std::string& name, const std::string& uniqueId, HANDLE handle);

	void updateState(RAWMOUSE* state);

private:
	void buttonInput(Button button, u16 flags, u16 downFlag, u16 upFlag);

	HANDLE handle = NULL;
};

class RawKeyboard : public KeyboardDevice
{
public:
	RawKeyboard(int maple_port, const std::string& name, const std::string& uniqueId, HANDLE handle)
		: KeyboardDevice(maple_port, "RAW"), handle(handle)
	{
		this->_name = name;
		this->_unique_id = uniqueId;
		std::replace(this->_unique_id.begin(), this->_unique_id.end(), '=', '_');
		std::replace(this->_unique_id.begin(), this->_unique_id.end(), '[', '_');
		std::replace(this->_unique_id.begin(), this->_unique_id.end(), ']', '_');
		loadMapping();
	}

	void input(u8 scancode, bool pressed)
	{
#ifdef USE_SDL
		// Escape also arrives via SDL_KEYDOWN. Do not pass it to a second mapping.
		if (scancode == 0x29 && settings.platform.isConsole() && !settings.naomi.slave
				&& (gui_state == GuiState::Closed || gui_state == GuiState::Commands || gui_state == GuiState::Pause))
			return;
#endif
		u8 keycode;
		if (settings.input.keyboardLangId != KeyboardLayout::US && scancode == 0x31)	// US: backslash and pipe
			keycode = (u8)0x32;	// non-US: hash and tilde
		else
			keycode = (u8)scancode;
		KeyboardDevice::input(keycode, pressed, 0);
	}
private:
	HANDLE handle = NULL;
};

void init();
void term();

}
#endif
