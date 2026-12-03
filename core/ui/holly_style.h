/*
	Copyright 2026 Rabiehw1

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
// Holly's look: the Indigo and Lime palette and the widgets the settings
// screen is built from (section titles, setting rows, switches).
#pragma once
#include "imgui.h"

namespace hollyui
{

// Colours the custom widgets draw with. The Holly theme sets them directly;
// the other themes derive them from their ImGui colours.
struct Palette
{
	ImVec4 bg;            // window background
	ImVec4 header;        // header bar
	ImVec4 sidebar;       // navigation column
	ImVec4 card;          // setting rows and panels
	ImVec4 cardBorder;
	ImVec4 control;       // inputs, selects
	ImVec4 controlBorder;
	ImVec4 text;
	ImVec4 textDim;       // descriptions, secondary text
	ImVec4 accent;        // buttons, switches, sliders
	ImVec4 accentText;    // section titles and values on dark backgrounds
	ImVec4 onAccent;      // text drawn on the accent colour
	ImVec4 navActive;     // selected navigation item
	ImVec4 toggleOff;     // switch track when off
};

const Palette& palette();
// Applies the Indigo and Lime theme to the current ImGui style.
void applyHollyTheme();
// Recomputes the palette from the current ImGui colours (non-Holly themes).
void derivePalette();

// A section title: small, upper case, in the accent colour.
void sectionTitle(const char *title);
// A large page title with an optional line under it.
void pageTitle(const char *title, const char *subtitle);

// A switch. Returns true when it was toggled.
bool toggleSwitch(const char *id, bool *value);

// A setting row: a rounded panel with the label and description on the left
// and a control of the given size on the right. Call beginRow(), draw the
// control at the cursor position it leaves, then endRow().
struct Row
{
	ImVec2 pos;
	float width = 0.f;
	float height = 0.f;
};
Row beginRow(const char *label, const char *description, float controlWidth, float controlHeight);
void endRow(const Row& row);
// Draws a row and sets the width of the next item, which is drawn as its
// control; the row is closed when the scope ends. Give the control a hidden
// label ("##name").
class RowScope
{
public:
	RowScope(const char *label, const char *description, float controlWidth = -1.f, float controlHeight = -1.f);
	~RowScope();
private:
	Row row;
};
// Width to use for a slider or a select in a row.
float rowControlWidth();

// An accent-coloured or quiet button with rounded corners.
bool accentButton(const char *label, const ImVec2& size = ImVec2(0, 0));
bool quietButton(const char *label, const ImVec2& size = ImVec2(0, 0));

// The Holly mark: berries under a swirl, drawn at the given position.
void drawLogo(ImDrawList *drawList, const ImVec2& pos, float size);

}
