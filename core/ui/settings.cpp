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
#include <type_traits>
#include "imgui_internal.h"
#include "console_menu.h"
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

// Colour stops for the overhead sky, the bright band above the horizon,
// and the haze below it. The darkest part sits behind the navigation.
static void drawTwilight(ImDrawList *dl, ImVec2 origin, float width, float height)
{
	struct SkyStop { float x; ImU32 zenith, glow, haze; };
	static constexpr SkyStop sky[] = {
		{ 0.f,  IM_COL32(39, 9, 52, 255),   IM_COL32(66, 13, 76, 255),    IM_COL32(76, 20, 86, 255) },
		{ .32f, IM_COL32(54, 12, 75, 255),  IM_COL32(92, 20, 112, 255),   IM_COL32(123, 32, 134, 255) },
		{ .62f, IM_COL32(76, 21, 127, 255), IM_COL32(155, 44, 196, 255),  IM_COL32(209, 70, 191, 255) },
		{ .82f, IM_COL32(104, 29, 167, 255), IM_COL32(200, 61, 217, 255), IM_COL32(249, 112, 177, 255) },
		{ 1.f,  IM_COL32(89, 26, 163, 255), IM_COL32(154, 60, 224, 255),  IM_COL32(216, 97, 209, 255) },
	};
	const float glowY = origin.y + height * .58f;
	for (unsigned i = 1; i < std::size(sky); ++i)
	{
		const auto& a = sky[i - 1];
		const auto& b = sky[i];
		const float x0 = origin.x + a.x * width;
		const float x1 = origin.x + b.x * width;
		dl->AddRectFilledMultiColor(ImVec2(x0, origin.y), ImVec2(x1, glowY),
				a.zenith, b.zenith, b.glow, a.glow);
		dl->AddRectFilledMultiColor(ImVec2(x0, glowY), ImVec2(x1, origin.y + height),
				a.glow, b.glow, b.haze, a.haze);
	}
	constexpr unsigned knots = 11;
	static constexpr float distant[knots] = { .99f,.95f,.98f,.83f,.92f,.78f,.84f,.61f,.78f,.69f,.76f };
	static constexpr float near[knots] = { 1.f,.99f,.96f,.98f,.91f,.98f,.89f,.84f,.94f,.85f,.81f };
	auto ridge = [&](const auto& y, ImU32 color) {
		// Fade the silhouette across one framebuffer pixel. Both bands share
		// vertices so there is no double blending at segment boundaries.
		const float feather = 1.f / std::max(ImGui::GetIO().DisplayFramebufferScale.y, 0.01f);
		const ImU32 clear = color & ~IM_COL32_A_MASK;
		constexpr unsigned subdivisions = 16;
		constexpr unsigned steps = (std::extent_v<std::remove_reference_t<decltype(y)>> - 1) * subdivisions;
		const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
		dl->PrimReserve(steps * 12, (steps + 1) * 3);
		const unsigned base = dl->_VtxCurrentIdx;
		for (unsigned n = 0; n <= steps; ++n)
		{
			const unsigned k = std::min(n / subdivisions, knots - 2);
			float t = float(n - k * subdivisions) / subdivisions;
			t = t * t * (3.f - 2.f * t);
			const float x = origin.x + width * n / steps;
			const float edge = origin.y + height * (y[k] + (y[k + 1] - y[k]) * t);
			dl->PrimWriteVtx(ImVec2(x, edge - feather), uv, clear);
			dl->PrimWriteVtx(ImVec2(x, edge), uv, color);
			dl->PrimWriteVtx(ImVec2(x, origin.y + height), uv, color);
			if (n == steps)
				break;
			const unsigned v = base + 3 * n;
			for (unsigned offset : { 0u, 3u, 1u, 1u, 3u, 4u, 1u, 4u, 2u, 2u, 4u, 5u })
				dl->PrimWriteIdx(static_cast<ImDrawIdx>(v + offset));
		}
	};
	ridge(distant, IM_COL32(69, 19, 112, 215));
	ridge(near, IM_COL32(47, 13, 71, 255));
}

void drawHeader(float height)
{
	const hollyui::Palette& p = hollyui::palette();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	const float width = ImGui::GetContentRegionAvail().x;

	const float pad = std::min(uiScaled(18), width * .05f);
	const float logo = uiScaled(38);
	const float fontSize = ImGui::GetFontSize();
	const float nameSize = fontSize * 1.65f;
	const float textX = origin.x + pad + logo + uiScaled(8);
	const float nameWidth = boldFont->CalcTextSizeA(nameSize, FLT_MAX, 0.f, "Holly").x;
	const char *doneLabel = game_started ? T("Game menu") : T("Done");
	const bool perGame = game_started && config::Settings::instance().hasPerGameConfig();
	const char *configLabel = perGame ? T("Delete Game Config") : T("Make Game Config");
	const ImGuiStyle& style = ImGui::GetStyle();
	const float available = std::max(1.f, width - 2 * pad);
	ImGui::PushFont(boldFont, 0.f);
	const float doneW = std::min(available, ImGui::CalcTextSize(doneLabel).x + uiScaled(36));
	const float configW = std::min(available, ImGui::CalcTextSize(configLabel).x + uiScaled(36));
	ImGui::PopFont();
	const float buttonH = ImGui::GetFontSize() + uiScaled(20);
	const bool stackButtons = game_started && doneW + style.ItemSpacing.x + configW > available;
	const float rowGap = uiScaled(8);
	const float headerHeight = height + (stackButtons ? buttonH + rowGap : 0.f);
	drawTwilight(dl, origin, width, headerHeight);

	const float leftmostButton = origin.x + width - pad
			- (stackButtons ? std::max(doneW, configW) : doneW + (game_started ? style.ItemSpacing.x + configW : 0.f));
	const bool showBrand = textX + nameWidth + pad <= leftmostButton;
	if (showBrand)
	{
		hollyui::drawLogo(dl, ImVec2(origin.x + pad, origin.y + (height - logo) * .5f), logo);
		dl->AddText(boldFont, nameSize, ImVec2(textX, origin.y + (height - nameSize) * .5f),
				ImGui::GetColorU32(p.text), "Holly");
	}

	// Right-hand side, laid out from the right edge
	const float doneX = origin.x + width - pad - doneW;
	const float y = origin.y + (height - buttonH) * 0.5f;
	ImGui::SetCursorScreenPos(ImVec2(doneX, y));
	if (hollyui::accentButton(doneLabel, ImVec2(doneW, buttonH)))
		closeSettings();

	if (game_started)
	{
		const float x = stackButtons ? origin.x + width - pad - configW : doneX - configW - style.ItemSpacing.x;
		ImGui::SetCursorScreenPos(ImVec2(x, stackButtons ? y + buttonH + rowGap : y));
		if (hollyui::quietButton(configLabel, ImVec2(configW, buttonH)))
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

	// Reserve space for the exit and per-game actions before laying out tabs.
	const float navX = textX + nameWidth + pad;
	const char *library = T("Library");
	const char *saves = "VMU";
	const char *settingsLabel = T("Settings");
	const float navWidth = ImGui::CalcTextSize(library).x + ImGui::CalcTextSize(saves).x
			+ ImGui::CalcTextSize(settingsLabel).x + uiScaled(150);
	if (showBrand && !stackButtons && navX + navWidth < leftmostButton)
	{
		ImGui::SetCursorScreenPos(ImVec2(navX, y));
		{
			DisabledScope disabled(game_started);
			if (hollyui::quietButton(library))
				closeSettings();
		}
		ImGui::SameLine(0, uiScaled(8));
		if (hollyui::quietButton(saves))
			currentSection = 2;
		ImGui::SameLine(0, uiScaled(8));
		if (hollyui::accentButton(settingsLabel))
			currentSection = 0;
	}
	ImGui::SetCursorScreenPos(origin);
	ImGui::Dummy(ImVec2(width, headerHeight));
}

// One navigation entry. Returns true when clicked.
bool navItem(const Section& section, bool selected, bool iconOnly)
{
	const hollyui::Palette& p = hollyui::palette();
	const float h = uiScaled(44);
	const float w = ImGui::GetContentRegionAvail().x;
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	ImGui::PushID(section.name);
	const bool pressed = ImGui::InvisibleButton("##nav", ImVec2(w, h), ImGuiButtonFlags_EnableNav);
	const bool hovered = ImGui::IsItemHovered();
	const ImGuiID navId = ImGui::GetItemID();
	ImGui::PopID();

	ImDrawList *dl = ImGui::GetWindowDrawList();
	if (selected || hovered)
		dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h),
				ImGui::GetColorU32(selected ? p.navActive : ImVec4(p.navActive.x, p.navActive.y, p.navActive.z, 0.5f)),
				uiScaled(10));
	const float fontSize = ImGui::GetFontSize();
	const float iconX = iconOnly ? pos.x + (w - fontSize) * 0.5f : pos.x + uiScaled(14);
	const float textY = pos.y + (h - fontSize) * 0.5f;
	if (selected)
		dl->AddRectFilled(pos, ImVec2(pos.x + uiScaled(4), pos.y + h), ImGui::GetColorU32(p.accent), uiScaled(2));
	if (iconOnly)
		dl->AddText(ImGui::GetFont(), fontSize, ImVec2(iconX, textY),
			ImGui::GetColorU32(selected ? p.accent : p.textDim), section.icon);
	if (!iconOnly)
		dl->AddText(selected ? boldFont : ImGui::GetFont(), fontSize, ImVec2(pos.x + uiScaled(16), textY),
				ImGui::GetColorU32(selected ? p.text : p.textDim), T(section.name));
	ImGui::RenderNavCursor(ImRect(pos, ImVec2(pos.x + w, pos.y + h)), navId);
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
	if (game_started)
		centeredGamePanel();
	else
		fullScreenWindow(false);
	ImguiStyleVar _(ImGuiStyleVar_WindowRounding, game_started ? uiScaled(8.f) : 0.f);
	ImguiStyleVar _1(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImguiStyleVar _2(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
	ImguiStyleColor _3(ImGuiCol_WindowBg, p.bg);

	ImGui::Begin(T("Settings"), nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
			| ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

	// Keep category labels legible at desktop viewing distance. The compact
	// layout keeps the configured font size on smaller windows.
	const float width = ImGui::GetContentRegionAvail().x;
	const float fontScale = std::clamp(width / uiScaled(850.f), 1.f, 1.5f);
	ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * fontScale);
	drawHeader(uiScaled(68));
	const float gutter = uiScaled(12);
	ImGui::SetCursorPos(ImVec2(gutter, ImGui::GetCursorPosY() + gutter));

	const std::vector<Section>& list = sections();
	if (currentSection < 0 || currentSection >= (int)list.size())
		currentSection = 0;

	// Navigation column; icons only on narrow screens
	const float totalW = ImGui::GetContentRegionAvail().x;
	const bool iconOnly = totalW < uiScaled(720);
	const float navW = iconOnly ? uiScaled(72) : uiScaled(195);
	const bool showHints = ImGui::GetContentRegionAvail().y > uiScaled(360);
	const float footer = showHints ? ImGui::GetFrameHeight() + 2 * gutter : gutter;
	{
		ImguiStyleColor c(ImGuiCol_ChildBg, p.sidebar);
		ImguiStyleVar v(ImGuiStyleVar_WindowPadding, ScaledVec2(14, 20));
		ImguiStyleVar v1(ImGuiStyleVar_ItemSpacing, ScaledVec2(0, 4));
		ImguiStyleVar v2(ImGuiStyleVar_ChildRounding, uiScaled(14));
		ImGui::BeginChild("##nav", ImVec2(navW, -footer), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened);
		if (!iconOnly)
			hollyui::pageTitle(T("Settings"), nullptr);
		for (int i = 0; i < (int)list.size(); i++)
			if (navItem(list[i], i == currentSection, iconOnly))
				currentSection = i;
		ImGui::EndChild();
	}
	ImGui::SameLine(0, gutter);

	// The page
	{
		ImguiStyleVar v(ImGuiStyleVar_WindowPadding, iconOnly ? ScaledVec2(16, 20) : ScaledVec2(40, 28));
		ImguiStyleVar v1(ImGuiStyleVar_ItemSpacing, ScaledVec2(10, 10));
		ImguiStyleColor panel(ImGuiCol_ChildBg, p.sidebar);
		ImGui::BeginChild("##page", ImVec2(-gutter, -footer), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened,
				ImGuiWindowFlags_DragScrolling);
		const float avail = ImGui::GetContentRegionAvail().x;
		ImGui::PushItemWidth(avail * 0.6f);
		ImGui::BeginGroup();
		ImGui::PushID(currentSection);
		{
			// Keep per-page widget IDs and scroll state independent.
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImGui::GetStyle().FramePadding);
			ImGui::BeginChild("##content", ImVec2(avail, 0),
					ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
			const Section& section = list[currentSection];
			hollyui::pageTitle(T(section.name), nullptr);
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
	if (showHints)
	{
		const char *select = T("Select");
		const char *back = T("Back");
		const float h = ImGui::GetFrameHeight();
		const float gap = uiScaled(8);
		const float width = 2 * h + 5 * gap + ImGui::CalcTextSize(select).x + ImGui::CalcTextSize(back).x;
		const ImVec2 pos = ImGui::GetWindowPos();
		const ImVec2 size = ImGui::GetWindowSize();
		const ImVec2 end(pos.x + size.x, pos.y + size.y);
		float x = end.x - width - gutter;
		const float y = end.y - footer * .5f;
		auto hint = [&](const char *key, const char *label) {
			auto *dl = ImGui::GetWindowDrawList();
			dl->AddCircleFilled(ImVec2(x + h * .5f, y), h * .45f, ImGui::GetColorU32(p.accent));
			const ImVec2 keySize = ImGui::CalcTextSize(key);
			dl->AddText(ImVec2(x + (h - keySize.x) * .5f, y - keySize.y * .5f), ImGui::GetColorU32(p.onAccent), key);
			x += h + gap;
			dl->AddText(ImVec2(x, y - ImGui::GetFontSize() * .5f), ImGui::GetColorU32(p.text), label);
			x += ImGui::CalcTextSize(label).x + 3 * gap;
		};
		hint("A", select);
		hint("B", back);
	}
	// Let open pickers, input widgets and modal dialogs handle cancel first.
	if (gui_state == GuiState::Settings && !ImGui::IsAnyItemActive()
			&& !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)
			&& (ImGui::Shortcut(ImGuiKey_GamepadFaceRight) || ImGui::Shortcut(ImGuiKey_Escape)))
		closeSettings();
	ImGui::PopFont();
	ImGui::End();
}

void gui_session_actions();
ImTextureID hollyMenuArtwork();

void gui_overlay_back()
{
	if (currentSection == 2)
		currentSection = 0;
	else
		closeSettings();
}

// Reuse every native page and the existing save/device reconnect path.
void gui_overlay_settings(const char* exitLabel)
{
	console_menu::Skin skin;
	console_menu::shade();
	console_menu::Layout layout;
	console_menu::parentCard(hollyMenuArtwork(), exitLabel);
	layout.position(true);
	bool close=false;
	if (ImGui::Begin("##HollySettings",nullptr,console_menu::flags)) {
		const auto& list=sections();
		if(currentSection<0 || currentSection>=int(list.size())) currentSection=0;
		int tab=currentSection==3?1:currentSection==4?2:currentSection==1?3:currentSection>=5?4:0;
		ImGui::TextUnformatted(ICON_FA_GEAR "  Settings");
		ImGui::SameLine();
		ImGui::SetCursorPosX(ImGui::GetCursorPosX()+std::max(0.f,ImGui::GetContentRegionAvail().x-ImGui::GetFrameHeight()*1.6f));
		if(ImGui::SmallButton("x##dismiss")) close=true;
		int next=console_menu::tabs(tab);
		bool free=!ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopup);
		if(free) {
			if(ImGui::IsKeyPressed(ImGuiKey_GamepadL1,false)||ImGui::IsKeyPressed(ImGuiKey_PageUp,false)) next=(tab+4)%5;
			if(ImGui::IsKeyPressed(ImGuiKey_GamepadR1,false)||ImGui::IsKeyPressed(ImGuiKey_PageDown,false)) next=(tab+1)%5;
		}
		const int first[]={0,3,4,1,5};
		if(next!=tab) currentSection=first[next];
		ImGui::PushID(currentSection);
		if(ImGui::BeginChild("##settingsBody",{0,-ImGui::GetFrameHeightWithSpacing()*1.3f},ImGuiChildFlags_Borders|ImGuiChildFlags_NavFlattened)) {
			if(currentSection==0) {
				gui_session_actions();
				if(ImGui::Button("Manage VMU")) currentSection=2;
				const bool perGame=config::Settings::instance().hasPerGameConfig();
				if(ImGui::Button(perGame ? T("Delete Game Config") : T("Make Game Config"))) {
					if(perGame) ImGui::OpenPopup("Delete game config?");
					else config::Settings::instance().setPerGameConfig(true);
				}
				if(ImGui::BeginPopupModal("Delete game config?",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
					if(ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false)
						|| ImGui::IsKeyPressed(ImGuiKey_Escape,false)) ImGui::CloseCurrentPopup();
					ImGui::SetItemDefaultFocus();
					ImGui::SameLine();
					if(ImGui::Button("Delete")) {
						config::Settings::instance().setPerGameConfig(false);
						config::Settings::instance().load(false);
						loadGameSpecificSettings();
						ImGui::CloseCurrentPopup();
					}
					ImGui::EndPopup();
				}
				ImGui::Separator();
			} else if(currentSection==2) {
				if(ImGui::Button("Back to saves & storage")) currentSection=0;
			} else if(currentSection>=5) {
				for(int i=5;i<int(list.size());++i) {
					if(i>5 && ImGui::GetContentRegionAvail().x>ImGui::CalcTextSize(list[i].name).x+40) ImGui::SameLine();
					if(ImGui::Button(list[i].name)) currentSection=i;
				}
			}
			const auto& section=list[currentSection];
			ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(console_menu::heading),"%s",section.name);
			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x*.58f);
			section.draw();
			ImGui::PopItemWidth();
		}
		ImGui::EndChild();
		ImGui::PopID();
		ImGui::TextDisabled("LB / RB  Tabs    D-pad  Navigate    A  Select    B  Back");
		if(free && (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false) || ImGui::IsKeyPressed(ImGuiKey_Escape,false))) {
			if(currentSection==2) currentSection=0;
			else close=true;
		}
	}
	ImGui::End();
	if(close && gui_state==GuiState::Settings) closeSettings();
}
