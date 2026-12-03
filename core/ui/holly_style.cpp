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
#include <cfloat>
#include "holly_style.h"
#include "gui_util.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cmath>
#include <string>

extern ImFont *boldFont;

namespace hollyui
{

static Palette current;

static ImVec4 rgb(unsigned v, float a = 1.f)
{
	return ImVec4(((v >> 16) & 0xff) / 255.f, ((v >> 8) & 0xff) / 255.f, (v & 0xff) / 255.f, a);
}

static ImVec4 mix(const ImVec4& a, const ImVec4& b, float t)
{
	return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}

static float luminance(const ImVec4& c)
{
	return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
}

const Palette& palette()
{
	return current;
}

void applyHollyTheme()
{
	Palette& p = current;
	p.bg = rgb(0x270C38);
	p.header = rgb(0x451748);
	p.sidebar = rgb(0x220D30);
	p.card = rgb(0x351A43);
	p.cardBorder = rgb(0x533057);
	p.control = rgb(0x2C1638);
	p.controlBorder = rgb(0x69476D);
	p.text = rgb(0xFFF5F0);
	p.textDim = rgb(0xD3BBDD);
	p.accent = rgb(0xFF757F);
	p.accentText = rgb(0xD7A9EB);
	p.onAccent = rgb(0x310F24);
	p.navActive = rgb(0x66355B);
	p.toggleOff = rgb(0x61516B);

	ImGuiStyle& style = ImGui::GetStyle();
	style = ImGuiStyle{};
	ImVec4 *c = style.Colors;
	ImGui::StyleColorsDark();
	c[ImGuiCol_Text] = p.text;
	c[ImGuiCol_TextDisabled] = p.textDim;
	c[ImGuiCol_WindowBg] = p.bg;
	c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
	c[ImGuiCol_PopupBg] = p.card;
	c[ImGuiCol_Border] = p.cardBorder;
	c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
	c[ImGuiCol_FrameBg] = p.control;
	c[ImGuiCol_FrameBgHovered] = rgb(0x48254D);
	c[ImGuiCol_FrameBgActive] = rgb(0x623459);
	c[ImGuiCol_TitleBg] = p.header;
	c[ImGuiCol_TitleBgActive] = p.header;
	c[ImGuiCol_TitleBgCollapsed] = p.header;
	c[ImGuiCol_MenuBarBg] = p.header;
	c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
	c[ImGuiCol_ScrollbarGrab] = rgb(0x553054);
	c[ImGuiCol_ScrollbarGrabHovered] = rgb(0x69436A);
	c[ImGuiCol_ScrollbarGrabActive] = rgb(0x885374);
	c[ImGuiCol_CheckMark] = p.accent;
	c[ImGuiCol_SliderGrab] = p.accent;
	c[ImGuiCol_SliderGrabActive] = p.accentText;
	c[ImGuiCol_Button] = p.navActive;
	c[ImGuiCol_ButtonHovered] = rgb(0x70415F);
	c[ImGuiCol_ButtonActive] = rgb(0x844F70);
	c[ImGuiCol_Header] = p.navActive;
	c[ImGuiCol_HeaderHovered] = rgb(0x562948);
	c[ImGuiCol_HeaderActive] = rgb(0x723451);
	c[ImGuiCol_Separator] = p.cardBorder;
	c[ImGuiCol_SeparatorHovered] = rgb(0x69436A);
	c[ImGuiCol_SeparatorActive] = p.accent;
	c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
	c[ImGuiCol_ResizeGripHovered] = rgb(0x69436A);
	c[ImGuiCol_ResizeGripActive] = p.accent;
	c[ImGuiCol_Tab] = p.header;
	c[ImGuiCol_TabHovered] = rgb(0x562948);
	c[ImGuiCol_TabSelected] = p.navActive;
	c[ImGuiCol_TabSelectedOverline] = p.accent;
	c[ImGuiCol_TabDimmed] = p.header;
	c[ImGuiCol_TabDimmedSelected] = p.navActive;
	c[ImGuiCol_PlotLines] = p.accent;
	c[ImGuiCol_PlotHistogram] = p.accent;
	c[ImGuiCol_TableHeaderBg] = rgb(0x352038);
	c[ImGuiCol_TableBorderStrong] = rgb(0x553054);
	c[ImGuiCol_TableBorderLight] = rgb(0x492549);
	c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
	c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.03f);
	c[ImGuiCol_TextSelectedBg] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.30f);
	c[ImGuiCol_DragDropTarget] = p.accent;
	c[ImGuiCol_NavCursor] = p.accent;

	style.WindowRounding = 0.f;
	style.ChildRounding = 12.f;
	style.FrameRounding = 8.f;
	style.PopupRounding = 10.f;
	style.GrabRounding = 8.f;
	style.TabRounding = 8.f;
	style.ScrollbarRounding = 8.f;
	style.ScrollbarSize = 12.f;
	style.GrabMinSize = 14.f;
	style.FramePadding = ImVec2(12, 8);
	style.ItemSpacing = ImVec2(10, 10);
	style.ItemInnerSpacing = ImVec2(8, 6);
	style.WindowPadding = ImVec2(16, 16);
	style.FrameBorderSize = 1.f;
	style.PopupBorderSize = 1.f;
	style.TabBorderSize = 0.f;
	style.SeparatorTextBorderSize = 1.f;
}

void derivePalette()
{
	const ImVec4 *c = ImGui::GetStyle().Colors;
	Palette& p = current;
	const ImVec4 bg = c[ImGuiCol_WindowBg];
	const ImVec4 text = c[ImGuiCol_Text];
	p.bg = ImVec4(bg.x, bg.y, bg.z, 1.f);
	p.header = mix(p.bg, text, 0.04f);
	p.sidebar = mix(p.bg, text, 0.02f);
	p.card = mix(p.bg, text, 0.06f);
	p.cardBorder = mix(p.bg, text, 0.14f);
	p.control = c[ImGuiCol_FrameBg];
	p.controlBorder = mix(p.bg, text, 0.22f);
	p.text = text;
	p.textDim = c[ImGuiCol_TextDisabled];
	p.accent = c[ImGuiCol_CheckMark];
	p.accentText = luminance(p.bg) < 0.5f ? mix(p.accent, ImVec4(1, 1, 1, 1), 0.2f) : mix(p.accent, ImVec4(0, 0, 0, 1), 0.3f);
	p.onAccent = luminance(p.accent) > 0.5f ? ImVec4(0.05f, 0.05f, 0.05f, 1) : ImVec4(1, 1, 1, 1);
	p.navActive = c[ImGuiCol_Header];
	p.navActive.w = 1.f;
	p.toggleOff = mix(p.bg, text, 0.18f);
}

static ImU32 col(const ImVec4& v)
{
	return ImGui::GetColorU32(v);	// applies the disabled alpha
}

void sectionTitle(const char *title)
{
	const Palette& p = current;
	ImGui::Dummy(ImVec2(0, uiScaled(8)));
	ImGui::PushFont(boldFont, ImGui::GetFontSize() * 1.18f);
	ImguiStyleColor _(ImGuiCol_Text, p.accentText);
	ImGui::TextUnformatted(title, ImGui::FindRenderedTextEnd(title));
	ImGui::PopFont();
}

void pageTitle(const char *title, const char *subtitle)
{
	const Palette& p = current;
	ImGui::PushFont(boldFont, ImGui::GetFontSize() * 1.65f);
	ImGui::TextUnformatted(title);
	ImGui::PopFont();
	if (subtitle != nullptr && subtitle[0] != '\0')
	{
		ImguiStyleColor _(ImGuiCol_Text, p.textDim);
		ImGui::PushTextWrapPos(0.f);
		ImGui::TextUnformatted(subtitle);
		ImGui::PopTextWrapPos();
	}
	ImGui::Dummy(ImVec2(0, uiScaled(4)));
}

bool toggleSwitch(const char *id, bool *value)
{
	const Palette& p = current;
	const float h = uiScaled(26.f);
	const float w = uiScaled(46.f);
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	const bool pressed = ImGui::InvisibleButton(id, ImVec2(w, h), ImGuiButtonFlags_EnableNav);
	const ImGuiID itemId = ImGui::GetItemID();
	if (pressed)
		*value = !*value;
	const bool hovered = ImGui::IsItemHovered();

	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec4 track = *value ? p.accent : p.toggleOff;
	if (hovered)
		track = mix(track, ImVec4(1, 1, 1, 1), 0.08f);
	dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), col(track), h * 0.5f);
	const float r = h * 0.5f - uiScaled(3.f);
	const float cx = *value ? pos.x + w - h * 0.5f : pos.x + h * 0.5f;
	dl->AddCircleFilled(ImVec2(cx, pos.y + h * 0.5f), r, col(*value ? p.text : p.textDim));
	ImGui::RenderNavCursor(ImRect(pos, ImVec2(pos.x + w, pos.y + h)), itemId);
	return pressed;
}

float rowControlWidth()
{
	return std::min(ImGui::GetContentRegionAvail().x * 0.42f, uiScaled(340.f));
}

Row beginRow(const char *label, const char *description, float controlWidth, float controlHeight)
{
	const Palette& p = current;
	Row row;
	row.pos = ImGui::GetCursorScreenPos();
	row.width = ImGui::GetContentRegionAvail().x;
	const float padX = uiScaled(18.f);
	const float padY = uiScaled(12.f);
	const float gap = uiScaled(20.f);
	const float fontSize = ImGui::GetFontSize();
	const float smallSize = fontSize * 0.86f;
	float textWidth = row.width - padX * 2.f - controlWidth - gap;
	textWidth = std::max(textWidth, uiScaled(120.f));

	const char *labelEnd = ImGui::FindRenderedTextEnd(label);
	ImFont *regular = ImGui::GetFont();
	const ImVec2 labelSize = boldFont->CalcTextSizeA(fontSize, FLT_MAX, textWidth, label, labelEnd);
	ImVec2 descSize(0, 0);
	const bool hasHint = description != nullptr && description[0] != '\0';
	const bool hasDesc = hasHint && config::UITheme != 0;
	if (hasDesc)
		descSize = regular->CalcTextSizeA(smallSize, FLT_MAX, textWidth, description);
	const float textHeight = labelSize.y + (hasDesc ? uiScaled(3.f) + descSize.y : 0.f);
	row.height = std::max(textHeight, controlHeight) + padY * 2.f;

	ImDrawList *dl = ImGui::GetWindowDrawList();
	const ImVec2 max(row.pos.x + row.width, row.pos.y + row.height);
	const float rounding = uiScaled(12.f);
	dl->AddRectFilled(row.pos, max, col(p.card), rounding);
	dl->AddRect(row.pos, max, col(p.cardBorder), rounding, 0, uiScaled(1.f));

	ImVec2 textPos(row.pos.x + padX, row.pos.y + (row.height - textHeight) * 0.5f);
	dl->AddText(boldFont, fontSize, textPos, col(p.text), label, labelEnd, textWidth);
	if (hasDesc)
		dl->AddText(regular, smallSize, ImVec2(textPos.x, textPos.y + labelSize.y + uiScaled(3.f)),
				col(p.textDim), description, nullptr, textWidth);

	if (hasHint && !hasDesc && ImGui::IsWindowHovered() &&
			ImGui::IsMouseHoveringRect(row.pos, ImVec2(max.x - padX - controlWidth, max.y)))
		ImGui::SetTooltip("%s", description);

	ImGui::SetCursorScreenPos(ImVec2(max.x - padX - controlWidth, row.pos.y + (row.height - controlHeight) * 0.5f));
	return row;
}

void endRow(const Row& row)
{
	ImGuiContext& g = *ImGui::GetCurrentContext();
	if (g.NavCursorVisible && g.NavId && g.NavWindow == ImGui::GetCurrentWindow())
	{
		ImRect bounds(row.pos, ImVec2(row.pos.x + row.width, row.pos.y + row.height));
		if (bounds.Contains(ImGui::WindowRectRelToAbs(g.NavWindow, g.NavWindow->NavRectRel[g.NavLayer]).GetCenter()))
			ImGui::GetWindowDrawList()->AddRect(bounds.Min, bounds.Max, col(current.accent), uiScaled(12), 0, uiScaled(2));
	}
	ImGui::SetCursorScreenPos(row.pos);
	ImGui::Dummy(ImVec2(row.width, row.height));
}

RowScope::RowScope(const char *label, const char *description, float controlWidth, float controlHeight)
{
	if (controlWidth < 0.f)
		controlWidth = rowControlWidth();
	if (controlHeight < 0.f)
		controlHeight = ImGui::GetFrameHeight();
	row = beginRow(label, description, controlWidth, controlHeight);
	ImGui::SetNextItemWidth(controlWidth);
}

RowScope::~RowScope()
{
	endRow(row);
}

static bool styledButton(const char *label, const ImVec2& size, const ImVec4& bg, const ImVec4& fg, const ImVec4& border)
{
	ImguiStyleColor c1(ImGuiCol_Button, bg);
	ImguiStyleColor c2(ImGuiCol_ButtonHovered, mix(bg, ImVec4(1, 1, 1, 1), 0.10f));
	ImguiStyleColor c3(ImGuiCol_ButtonActive, mix(bg, ImVec4(1, 1, 1, 1), 0.20f));
	ImguiStyleColor c4(ImGuiCol_Text, fg);
	ImguiStyleColor c5(ImGuiCol_Border, border);
	ImguiStyleVar v1(ImGuiStyleVar_FrameRounding, uiScaled(10.f));
	ImguiStyleVar v2(ImGuiStyleVar_FrameBorderSize, uiScaled(1.f));
	ImguiStyleVar v3(ImGuiStyleVar_FramePadding, ScaledVec2(18, 10));
	ImGui::PushFont(boldFont, 0.f);
	const bool pressed = ImGui::Button(label, size);
	ImGui::PopFont();
	return pressed;
}

bool accentButton(const char *label, const ImVec2& size)
{
	const Palette& p = current;
	return styledButton(label, size, p.accent, p.onAccent, p.accent);
}

bool quietButton(const char *label, const ImVec2& size)
{
	const Palette& p = current;
	return styledButton(label, size, ImVec4(0, 0, 0, 0), p.accentText, p.controlBorder);
}

void drawLogo(ImDrawList *dl, const ImVec2& pos, float size)
{
	const ImVec2 center(pos.x + size * .5f, pos.y + size * .5f);
	// The spindle hole opens into a narrow radial cut at two o'clock.
	dl->PathArcTo(center, size * .30f, -IM_PI * .18f, IM_PI * 1.72f, 48);
	dl->PathStroke(IM_COL32(255, 117, 127, 255), 0, size * .30f);
}

}
