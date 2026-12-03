/*
	Copyright 2025 flyinghead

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
#include "imgui_internal.h"
#include <vector>
#include "settings.h"
#include "version.h"
#include "gui.h"
#include "IconsFontAwesome6.h"
#include "mainui.h"
#include "log/LogManager.h"
#include "hw/maple/maple_if.h"
#include "imgui_stdlib.h"
#include "input/dreampotato.h"

#ifdef GDB_SERVER
#include "hw/mem/addrspace.h"
#endif

static void gui_settings_advanced()
{
#if FEAT_SHREC != DYNAREC_NONE
    header(T("CPU Mode"));
    {
		ImGui::Columns(2, "cpu_modes", false);
		OptionRadioButton(T("Dynarec"), config::DynarecEnabled, true,
				T("Use the dynamic recompiler. Recommended in most cases"));
		ImGui::NextColumn();
		OptionRadioButton(T("Interpreter"), config::DynarecEnabled, false,
				T("Use the interpreter. Very slow but may help in case of a dynarec problem"));
		ImGui::Columns(1, nullptr, false);

		OptionSlider(T("SH4 Clock"), config::Sh4Clock, 100, 300,
				T("Over/Underclock the main SH4 CPU. Default is 200 MHz. Other values may crash, freeze or trigger unexpected nuclear reactions."),
				"%d MHz");
    }
#ifdef GDB_SERVER
	ImGui::Spacing();
	header("Virtual memory addresses");
	{
		void *ram_base, *ram, *vram, *aram;
		addrspace::getAddress(&ram_base, &ram, &vram, &aram);

		ImGui::Text("Base Address: %p", ram_base);

		if (ram == nullptr) {
			const ImVec4 gray(0.75f, 0.75f, 0.75f, 1.f);
			ImGui::TextColored(gray, "%s", "RAM adresses are not available until the emulation is started");
		} else {
			ImGui::Columns(3, "virtualMemoryAddress", false);
			ImGui::Text("RAM: %p", ram);
			ImGui::NextColumn();
			ImGui::Text("VRAM64: %p", vram);
			ImGui::NextColumn();
			ImGui::Text("ARAM: %p", aram);
			ImGui::Columns(1, nullptr, false);
		}

	}
	ImGui::Spacing();
	header("Debugging");
	{
		OptionCheckbox("Enable GDB", config::GDB, "GDB debugging support, disables Dynarec and dramatically reduces performance when a debugger is connected.");
		OptionCheckbox("Wait for connection", config::GDBWaitForConnection, "Start emulation once the debugger is connected.");
#ifndef __ANDROID
		OptionCheckbox("Serial Console", config::SerialConsole, "Dump the Dreamcast serial console to stdout");
		OptionCheckbox("Serial PTY", config::SerialPTY, "Requires the option \"Serial Console\" to work");
#endif

		static int gdbport = config::GDBPort;
		if (ImGui::InputInt("GDB port", &gdbport))
		{
			config::GDBPort = gdbport;
		}
		const ImGuiStyle& style = ImGui::GetStyle();
		ImGui::SameLine(0, style.ItemInnerSpacing.x);
		ShowHelpMarker("Default port is 3263");
	}
#endif
	ImGui::Spacing();
#endif
    header(T("Other"));
    {
    	OptionCheckbox(T("HLE BIOS"), config::UseReios, T("Force high-level BIOS emulation"));
        OptionCheckbox(T("Multi-threaded emulation"), config::ThreadedRendering,
        		T("Run the emulated CPU and GPU on different threads"));
#if !defined(__ANDROID) && !defined(GDB_SERVER)
        OptionCheckbox(T("Serial Console"), config::SerialConsole,
        		T("Dump the Dreamcast serial console to stdout"));
#endif
		{
			DisabledScope scope(game_started);
			OptionCheckbox(T("Dreamcast 32MB RAM Mod"), config::RamMod32MB,
					T("Enables 32MB RAM Mod for Dreamcast. May affect compatibility"));
		}
        OptionCheckbox(T("Dump Textures"), config::DumpTextures,
        		T("Dump all textures into data/texdump/<game id>"));
		ImGui::Indent();
		{
			DisabledScope scope(!config::DumpTextures.get());
			OptionCheckbox(T("Dump Replaced Textures"), config::DumpReplacedTextures,
					T("Always dump textures that are already replaced by custom textures"));
			OptionCheckbox(T("Discard Video and Animated Textures"), config::DumpUniqueTextures,
					T("Skip dumping video (YUV) and already updated textures"));
		}
		ImGui::Unindent();
        bool logToFile = config::loadBool("log", "LogToFile", false);
		if (ImGui::Checkbox(T("Log to File"), &logToFile))
			config::saveBool("log", "LogToFile", logToFile);
        ImGui::SameLine();
        ShowHelpMarker(T("Log debug information to holly.log"));
#ifdef SENTRY_UPLOAD
        OptionCheckbox(T("Automatically Report Crashes"), config::UploadCrashLogs,
        		T("Automatically upload crash reports to sentry.io to help in troubleshooting. No personal information is included."));
#endif
    }

#ifdef USE_LUA
	header(T("Lua Scripting"));
	{
		InputText(T("Lua Filename"), &config::LuaFileName.get(), ImGuiInputTextFlags_CharsNoBlank);
		ImGui::SameLine();
		ShowHelpMarker(T("Specify lua filename to use. Should be located in Holly config folder. Defaults to holly.lua when empty."));
	}
#endif
}

#if !defined(NDEBUG) || defined(DEBUGFAST) || FC_PROFILER

static void gui_debug_tab()
{
	header("Logging");
	{
		LogManager *logManager = LogManager::GetInstance();
		for (LogTypes::LOG_TYPE type = LogTypes::AICA; type < LogTypes::NUMBER_OF_LOGS; type = (LogTypes::LOG_TYPE)(type + 1))
		{
			bool enabled = logManager->IsEnabled(type, logManager->GetLogLevel());
			std::string name = std::string(logManager->GetShortName(type)) + " - " + logManager->GetFullName(type);
			if (ImGui::Checkbox(name.c_str(), &enabled) && logManager->GetLogLevel() > LogTypes::LWARNING) {
				logManager->SetEnable(type, enabled);
				config::saveBool("log", logManager->GetShortName(type), enabled);
			}
		}
		ImGui::Spacing();

		static const char *levels[] = { "Notice", "Error", "Warning", "Info", "Debug" };
		if (ImGui::BeginCombo("Log Verbosity", levels[logManager->GetLogLevel() - 1], ImGuiComboFlags_None))
		{
			for (std::size_t i = 0; i < std::size(levels); i++)
			{
				bool is_selected = logManager->GetLogLevel() - 1 == (int)i;
				if (ImGui::Selectable(levels[i], &is_selected)) {
					logManager->SetLogLevel((LogTypes::LOG_LEVELS)(i + 1));
					config::saveInt("log", "Verbosity", i + 1);
				}
				if (is_selected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		InputText("Log Server", &config::LogServer.get(), ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_CallbackCharFilter, dnsCharFilter);
        ImGui::SameLine();
        ShowHelpMarker("Log to this hostname[:port] with UDP. Default port is 31667.");
	}
#if FC_PROFILER
	ImGui::Spacing();
	header("Profiling");
	{

		OptionCheckbox("Enable", config::ProfilerEnabled, "Enable the profiler.");
		if (!config::ProfilerEnabled)
		{
			ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
		}
		OptionCheckbox("Display", config::ProfilerDrawToGUI, "Draw the profiler output in an overlay.");
		OptionCheckbox("Output to terminal", config::ProfilerOutputTTY, "Write the profiler output to the terminal");
		// TODO frame warning time
		if (!config::ProfilerEnabled)
		{
			ImGui::PopItemFlag();
			ImGui::PopStyleVar();
		}
	}
#endif
}
#endif

extern ImFont *boldFont;

namespace {

struct Section
{
	const char *icon;
	const char *name;
	const char *subtitle;
	void (*draw)();
};

std::array<bool, 4> mapleDevicesChanges;
std::array<std::array<bool, 2>, 4> expDevicesChanges;

void drawControls() {
	gui_settings_controls(mapleDevicesChanges, expDevicesChanges);
}

const std::vector<Section>& sections()
{
	static const std::vector<Section> list = {
		{ ICON_FA_TOOLBOX, "General", "Game folders, language, the interface and saving.", gui_settings_general },
		{ ICON_FA_GAMEPAD, "Controls", "Your input devices, and what is plugged into each Dreamcast port.", drawControls },
		{ ICON_FA_FLOPPY_DISK, "Saves", "Your VMU memory cards and the saves on them: export, import, copy and delete.", gui_settings_saves },
		{ ICON_FA_DISPLAY, "Video", "Resolution, rendering and screen options.", gui_settings_video },
		{ ICON_FA_MUSIC, "Audio", "Sound output, volume and latency.", gui_settings_audio },
		{ ICON_FA_WIFI, "Network", "Online play, the modem and the broadband adapter.", gui_settings_network },
		{ ICON_FA_MICROCHIP, "Advanced", "CPU, debugging and options for troubleshooting.", gui_settings_advanced },
#if !defined(NDEBUG) || defined(DEBUGFAST) || FC_PROFILER
		{ ICON_FA_BUG, "Debug", "Developer tools.", gui_debug_tab },
#endif
		{ ICON_FA_CIRCLE_INFO, "About", "Version and system information.", gui_settings_about },
	};
	return list;
}

int currentSection;

void closeSettings()
{
	if (uiUserScaleUpdated)
	{
		uiUserScaleUpdated = false;
		mainui_reinit();
	}
	if (game_started)
		gui_setState(GuiState::Commands);
	else
		gui_setState(GuiState::Main);
	dreampotato::update();
	if (game_started && settings.platform.isConsole())
	{
		for (unsigned bus = 0; bus < mapleDevicesChanges.size(); bus++)
		{
			if (mapleDevicesChanges[bus]) {
				maple_ReconnectDevice(bus, 5);
			}
			else
			{
				if (expDevicesChanges[bus][0]) {
					maple_ReconnectDevice(bus, 0);
					reset_vmus();
				}
				if (expDevicesChanges[bus][1]) {
					maple_ReconnectDevice(bus, 1);
					reset_vmus();
				}
			}
		}
	}
	mapleDevicesChanges = {};
	expDevicesChanges = {};
	gui_settings_saves_reset();
	SaveSettings();
}

// Header bar: the Holly mark and name, the version, per-game settings and the
// button that leaves the settings.
void drawHeader(float height)
{
	const hollyui::Palette& p = hollyui::palette();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	const float width = ImGui::GetContentRegionAvail().x;
	dl->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), ImGui::GetColorU32(p.header));
	dl->AddRectFilled(ImVec2(origin.x, origin.y + height - uiScaled(2)), ImVec2(origin.x + width, origin.y + height),
			ImGui::GetColorU32(p.accent));

	const float pad = uiScaled(24);
	const float logo = uiScaled(40);
	hollyui::drawLogo(dl, ImVec2(origin.x + pad, origin.y + (height - logo) * 0.5f), logo);
	const float fontSize = ImGui::GetFontSize();
	const float nameSize = fontSize * 1.35f;
	const float tagSize = fontSize * 0.72f;
	const float textX = origin.x + pad + logo + uiScaled(14);
	const float textY = origin.y + (height - nameSize - tagSize - uiScaled(2)) * 0.5f;
	dl->AddText(boldFont, nameSize, ImVec2(textX, textY), ImGui::GetColorU32(p.text), "Holly");
	dl->AddText(ImGui::GetFont(), tagSize, ImVec2(textX, textY + nameSize + uiScaled(2)),
			ImGui::GetColorU32(p.textDim), T("SETTINGS"));

	// Right-hand side, laid out from the right edge
	const char *doneLabel = game_started ? T("Back to game") : T("Done");
	const ImGuiStyle& style = ImGui::GetStyle();
	ImGui::PushFont(boldFont, 0.f);
	const float doneW = ImGui::CalcTextSize(doneLabel).x + uiScaled(36);
	ImGui::PopFont();
	const float buttonH = ImGui::GetFontSize() + uiScaled(20);
	float x = origin.x + width - pad - doneW;
	const float y = origin.y + (height - buttonH) * 0.5f;
	ImGui::SetCursorScreenPos(ImVec2(x, y));
	if (hollyui::accentButton(doneLabel, ImVec2(doneW, buttonH)))
		closeSettings();

	if (game_started)
	{
		const bool perGame = config::Settings::instance().hasPerGameConfig();
		const char *label = perGame ? T("Delete Game Config") : T("Make Game Config");
		ImGui::PushFont(boldFont, 0.f);
		const float w = ImGui::CalcTextSize(label).x + uiScaled(36);
		ImGui::PopFont();
		x -= w + style.ItemSpacing.x;
		ImGui::SetCursorScreenPos(ImVec2(x, y));
		if (hollyui::quietButton(label, ImVec2(w, buttonH)))
		{
			if (perGame)
			{
				config::Settings::instance().setPerGameConfig(false);
				config::Settings::instance().load(false);
				loadGameSpecificSettings();
			}
			else
				config::Settings::instance().setPerGameConfig(true);
		}
	}

	// Version chip
	const std::string version = std::string("Dreamcast \xC2\xB7 ") + GIT_VERSION;
	const float chipSize = fontSize * 0.8f;
	const ImVec2 vs = ImGui::GetFont()->CalcTextSizeA(chipSize, FLT_MAX, 0.f, version.c_str());
	const float chipW = vs.x + uiScaled(24);
	const float chipH = vs.y + uiScaled(12);
	x -= chipW + uiScaled(16);
	if (x > textX + uiScaled(140))
	{
		const ImVec2 cmin(x, origin.y + (height - chipH) * 0.5f);
		dl->AddRect(cmin, ImVec2(cmin.x + chipW, cmin.y + chipH), ImGui::GetColorU32(p.controlBorder), chipH * 0.5f);
		dl->AddText(ImGui::GetFont(), chipSize, ImVec2(cmin.x + uiScaled(12), cmin.y + uiScaled(6)),
				ImGui::GetColorU32(p.textDim), version.c_str());
	}
	ImGui::SetCursorScreenPos(origin);
	ImGui::Dummy(ImVec2(width, height));
}

// One navigation entry. Returns true when clicked.
bool navItem(const Section& section, bool selected, bool iconOnly)
{
	const hollyui::Palette& p = hollyui::palette();
	const float h = uiScaled(44);
	const float w = ImGui::GetContentRegionAvail().x;
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	ImGui::PushID(section.name);
	const bool pressed = ImGui::InvisibleButton("##nav", ImVec2(w, h));
	const bool hovered = ImGui::IsItemHovered();
	ImGui::RenderNavCursor(ImRect(pos, ImVec2(pos.x + w, pos.y + h)), ImGui::GetItemID());
	ImGui::PopID();

	ImDrawList *dl = ImGui::GetWindowDrawList();
	if (selected || hovered)
		dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h),
				ImGui::GetColorU32(selected ? p.navActive : ImVec4(p.navActive.x, p.navActive.y, p.navActive.z, 0.5f)),
				uiScaled(10));
	const float fontSize = ImGui::GetFontSize();
	const float iconX = iconOnly ? pos.x + (w - fontSize) * 0.5f : pos.x + uiScaled(14);
	const float textY = pos.y + (h - fontSize) * 0.5f;
	dl->AddText(ImGui::GetFont(), fontSize, ImVec2(iconX, textY),
			ImGui::GetColorU32(selected ? p.accent : p.textDim), section.icon);
	if (!iconOnly)
		dl->AddText(selected ? boldFont : ImGui::GetFont(), fontSize, ImVec2(pos.x + uiScaled(44), textY),
				ImGui::GetColorU32(selected ? p.text : p.textDim), T(section.name));
	return pressed;
}

}	// namespace

void gui_settings_select(int section)
{
	currentSection = section;
}

void gui_display_settings()
{
	const hollyui::Palette& p = hollyui::palette();
	fullScreenWindow(false);
	ImguiStyleVar _(ImGuiStyleVar_WindowRounding, 0);
	ImguiStyleVar _1(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImguiStyleVar _2(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
	ImguiStyleColor _3(ImGuiCol_WindowBg, p.bg);

	ImGui::Begin(T("Settings"), nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
			| ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

	drawHeader(uiScaled(76));

	const std::vector<Section>& list = sections();
	if (currentSection < 0 || currentSection >= (int)list.size())
		currentSection = 0;

	// Navigation column; icons only on narrow screens
	const float totalW = ImGui::GetContentRegionAvail().x;
	const bool iconOnly = totalW < uiScaled(720);
	const float navW = iconOnly ? uiScaled(72) : uiScaled(230);
	{
		ImguiStyleColor c(ImGuiCol_ChildBg, p.sidebar);
		ImguiStyleVar v(ImGuiStyleVar_WindowPadding, ScaledVec2(14, 20));
		ImguiStyleVar v1(ImGuiStyleVar_ItemSpacing, ScaledVec2(0, 4));
		ImguiStyleVar v2(ImGuiStyleVar_ChildRounding, 0.f);
		ImGui::BeginChild("##nav", ImVec2(navW, 0), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened);
		for (int i = 0; i < (int)list.size(); i++)
			if (navItem(list[i], i == currentSection, iconOnly))
				currentSection = i;
		ImGui::EndChild();
	}
	ImGui::SameLine(0, 0);

	// The page
	{
		ImguiStyleVar v(ImGuiStyleVar_WindowPadding, iconOnly ? ScaledVec2(16, 20) : ScaledVec2(40, 28));
		ImguiStyleVar v1(ImGuiStyleVar_ItemSpacing, ScaledVec2(10, 10));
		ImGui::BeginChild("##page", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened,
				ImGuiWindowFlags_DragScrolling);
		const float maxW = uiScaled(1000);
		const float avail = ImGui::GetContentRegionAvail().x;
		ImGui::PushItemWidth(std::min(avail, maxW) * 0.6f);
		ImGui::BeginGroup();
		ImGui::PushID(currentSection);
		{
			// Limit the width of everything on the page
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImGui::GetStyle().FramePadding);
			ImGui::BeginChild("##content", ImVec2(std::min(avail, maxW), 0),
					ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
			const Section& section = list[currentSection];
			hollyui::pageTitle(T(section.name), T(section.subtitle));
			section.draw();
			ImGui::Dummy(ScaledVec2(0, 24));
			ImGui::EndChild();
			ImGui::PopStyleVar();
		}
		ImGui::PopID();
		ImGui::EndGroup();
		ImGui::PopItemWidth();
		scrollWhenDraggingOnVoid();
		windowDragScroll();
		ImGui::EndChild();
	}
	ImGui::End();
}
