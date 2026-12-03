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
#include "holly_style.h"
#include "settings.h"
#include "gui.h"
#include "IconsFontAwesome6.h"
#include "mainui.h"
#include "oslib/storage.h"
#include "stdclass.h"
#include "achievements/achievements.h"
#include "imgui_stdlib.h"

static std::vector<std::string>* g_currentPathList = nullptr;
static void managePathListCallback(std::string selection)
{
    if (g_currentPathList != nullptr)
    {
        g_currentPathList->push_back(selection);
        g_currentPathList = nullptr;
    }
}

static void manageSinglePath(const char* label, const char *popupName, config::Option<std::string, false>& pathOption, const char* helpText)
{
    ImVec2 size;
    size.x = 0.0f;
    size.y = ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().FramePadding.y * 2.f;
    bool openPopup = false;
    
    ImVec2 childSize;
    if (beginFrame(label, size, &childSize))
    {
        ImGui::AlignTextToFramePadding();
        if (pathOption.get().empty()) {
            ImguiStyleVar _(ImGuiStyleVar_FramePadding, ScaledVec2(24, 3));
            std::string buttonLabel = T("Set") + std::string("##") + label;
            openPopup = ImGui::Button(buttonLabel.c_str());
        }
        else
        {
            float w = childSize.x - ImGui::CalcTextSize(ICON_FA_TRASH_CAN).x - ImGui::GetStyle().FramePadding.x * 2
                - ImGui::GetStyle().ItemSpacing.x;
            std::string s = middleEllipsis(pathOption, w);
            ImGui::Text("%s", s.c_str());
            ImGui::SameLine(0, w - ImGui::CalcTextSize(s.c_str()).x + ImGui::GetStyle().ItemSpacing.x);
            std::string buttonLabel = std::string(ICON_FA_TRASH_CAN "##") + label;
            if (ImGui::Button(buttonLabel.c_str()))
                pathOption.get().clear();
        }
        endFrame();
    }
    ImGui::SameLine();
    ShowHelpMarker(helpText);
    
    static std::string *pCurrentPath;
    pCurrentPath = &pathOption.get();
    select_file_popup(popupName, [](bool cancelled, std::string selection) {
    	if (!cancelled)
    		*pCurrentPath = selection;
    	return true;
    });
    if (openPopup)
        ImGui::OpenPopup(T(popupName));
}

static void managePathList(const char* label, const char *popupName, std::vector<std::string>& paths, const char* helpText)
{
    ImguiID _(label);
    ImVec2 size;
    size.x = 0.0f;
    size.y = (ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().FramePadding.y * 2.f)
                * (paths.size() + 1);

    bool openPopup = false;
    ImVec2 childSize;
    if (beginFrame(label, size, &childSize))
    {
        ImGui::AlignTextToFramePadding();
        int to_delete = -1;
        for (u32 i = 0; i < paths.size(); i++)
        {
            ImguiID _(std::to_string(i).c_str());
            float maxW = childSize.x - ImGui::CalcTextSize(ICON_FA_TRASH_CAN).x - ImGui::GetStyle().FramePadding.x * 2
                         - ImGui::GetStyle().ItemSpacing.x;
            std::string s = middleEllipsis(paths[i], maxW);
            ImGui::Text("%s", s.c_str());
            ImGui::SameLine(0, maxW - ImGui::CalcTextSize(s.c_str()).x + ImGui::GetStyle().ItemSpacing.x);
            if (ImGui::Button(ICON_FA_TRASH_CAN))
                to_delete = (int)i;
        }

        ImguiStyleVar _(ImGuiStyleVar_FramePadding, ScaledVec2(24, 3));
        std::string buttonLabel = T("Add") + std::string("##") + label;
        openPopup = ImGui::Button(buttonLabel.c_str());

        endFrame();
        if (to_delete >= 0)
        {
            paths.erase(paths.begin() + to_delete);
            SaveSettings();
        }
    }
    ImGui::SameLine();
    ShowHelpMarker(helpText);

    // Handle file selection popup (following the same pattern as addContentPath)
    if (openPopup)
	    g_currentPathList = &paths;
    select_file_popup(popupName, [](bool cancelled, std::string selection) {
    	if (!cancelled)
    		managePathListCallback(selection);
    	return true;
    });
#ifdef __ANDROID__
    if (openPopup)
    {
		bool supported = hostfs::addStorage(true, false, T(popupName), [](bool cancelled, std::string selection) {
			if (!cancelled)
				managePathListCallback(selection);
		});
		if (!supported)
			ImGui::OpenPopup(T(popupName));
    }
#else
    if (openPopup)
        ImGui::OpenPopup(T(popupName));
#endif
}

static void addContentPathCallback(const std::string& path)
{
	auto& contentPath = config::ContentPath.get();
	if (std::count(contentPath.begin(), contentPath.end(), path) == 0)
	{
		scanner.stop();
		contentPath.push_back(path);
		if (gui_state == GuiState::Main)
			// when adding content path from empty game list
			SaveSettings();
		scanner.refresh();
	}
}

void addContentPath(bool start)
{
    const char *title = T("Select a Content Folder");
    select_file_popup(title, [](bool cancelled, std::string selection) {
		if (!cancelled)
			addContentPathCallback(selection);
		return true;
    });
#ifdef __ANDROID__
    if (start)
    {
    	bool supported = hostfs::addStorage(true, false, title, [](bool cancelled, std::string selection) {
    		if (!cancelled)
    			addContentPathCallback(selection);
    	});
    	if (!supported)
    		ImGui::OpenPopup(title);
    }
#else
    if (start)
    	ImGui::OpenPopup(title);
#endif
}

void gui_settings_general()
{
	struct
	{
		const char* label;
		const char* value;
	}
	UILanguages[] = {
		{ T("System Default"), "" },
		{ "English", "en" },
		{ "Français", "fr" },
		{ "Magyar", "hu" },
		{ "日本語", "ja" },
		{ "Português (Brasil)", "pt_BR" },
		{ "Svenska", "sv" },
	};

	// Determine the preview text
	const std::string currentLanguage = config::UILanguage.get();
	std::string preview;
	for (const auto& it : UILanguages)
	{
		if (currentLanguage == it.value) {
			preview = it.label;
			break;
		}
	}

	{
	hollyui::RowScope langRow(T("UI Language"), T("The language of Holly's menus"));
	if (ImGui::BeginCombo("##UILanguage", preview.c_str()))
	{
		for (const auto& lang : UILanguages)
		{
			const bool selected = (currentLanguage == lang.value);

			if (ImGui::Selectable(lang.label, selected)) {
				config::UILanguage = lang.value;
				i18n::reloadLanguage();
			}
			if (selected)
				ImGui::SetItemDefaultFocus();
		}

		ImGui::EndCombo();
	}
	}

	{
		DisabledScope scope(settings.platform.isArcade());

		const char *languages[] = { T("Japanese"), T("English"), T("German"), T("French"), T("Spanish"), T("Italian"), T("Default") };
		OptionComboBox(T("Dreamcast Language"), config::Language, languages, std::size(languages),
				T("The language as configured in the Dreamcast BIOS"));

		const char *broadcast[] = { "NTSC", "PAL", "PAL/M", "PAL/N", T("Default") };
		OptionComboBox(T("Broadcast"), config::Broadcast, broadcast, std::size(broadcast),
				T("TV broadcasting standard for non-VGA modes"));
	}

	const char *consoleRegion[] = { T("Japan"), T("USA"), T("Europe"), T("Default") };
	const char *arcadeRegion[] = { T("Japan"), T("USA"), i18n::translateCtx("region", "Export"), T("Korea") };
	const char **region = settings.platform.isArcade() ? arcadeRegion : consoleRegion;
	OptionComboBox(T("Region"), config::Region, region, std::size(consoleRegion),
			T("BIOS region"));

	const char *cable[] = { T("VGA"), T("RGB Component"), T("TV Composite") };
	{
		DisabledScope scope(config::Cable.isReadOnly() || settings.platform.isArcade());

		const char *value = config::Cable == 0 ? cable[0]
				: config::Cable > 0 && config::Cable <= (int)std::size(cable) ? cable[config::Cable - 1]
				: "?";
		hollyui::RowScope cableRow(T("Cable"), T("Video connection type"));
		if (ImGui::BeginCombo("##Cable", value, ImGuiComboFlags_None))
		{
			for (int i = 0; i < IM_ARRAYSIZE(cable); i++)
			{
				bool is_selected = i == 0 ? config::Cable <= 1 : config::Cable - 1 == i;
				if (ImGui::Selectable(cable[i], &is_selected))
					config::Cable = i == 0 ? 0 : i + 1;
				if (is_selected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
	}

#if !defined(TARGET_IPHONE)
    ImVec2 size;
    size.x = 0.0f;
    size.y = (ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().FramePadding.y * 2.f)
    				* (config::ContentPath.get().size() + 1);

    ImVec2 childSize;
    if (beginFrame(T("Content Location"), size, &childSize))
    {
    	int to_delete = -1;
        for (u32 i = 0; i < config::ContentPath.get().size(); i++)
        {
        	ImguiID _(config::ContentPath.get()[i].c_str());
            ImGui::AlignTextToFramePadding();
            float maxW = childSize.x - ImGui::CalcTextSize(ICON_FA_TRASH_CAN).x - ImGui::GetStyle().FramePadding.x * 2
            		 - ImGui::GetStyle().ItemSpacing.x;
            std::string s = middleEllipsis(config::ContentPath.get()[i], maxW);
        	ImGui::Text("%s", s.c_str());
        	ImGui::SameLine(0, maxW - ImGui::CalcTextSize(s.c_str()).x + ImGui::GetStyle().ItemSpacing.x);
        	if (ImGui::Button(ICON_FA_TRASH_CAN))
        		to_delete = i;
        }

        ImguiStyleVar _(ImGuiStyleVar_FramePadding, ScaledVec2(24, 3));
        const bool addContent = ImGui::Button((T("Add") + std::string("##") + "ContentLocation").c_str());
        addContentPath(addContent);
        ImGui::SameLine();

        if (ImGui::Button(T("Rescan Content")))
			scanner.refresh();

		endFrame();
    	if (to_delete >= 0)
    	{
    		scanner.stop();
    		config::ContentPath.get().erase(config::ContentPath.get().begin() + to_delete);
			scanner.refresh();
    	}
    }
    ImGui::SameLine();
    ShowHelpMarker(T("The folders where your games are stored"));

    size.y = ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().FramePadding.y * 2.0f;
    ImGui::Spacing();

#if defined(__linux__) && !defined(__ANDROID__)
    if (beginFrame(T("Data Folder"), size, &childSize))
    {
    	float w = childSize.x - ImGui::GetStyle().FramePadding.x;
    	std::string s = middleEllipsis(get_writable_data_path(""), w);
        ImGui::Text("%s", s.c_str());
        endFrame();
    }
    ImGui::SameLine();
    ShowHelpMarker(T("The folder containing BIOS files, as well as saved VMUs and states"));
#else
#if defined(__ANDROID__) || defined(TARGET_MAC)
    size.y += ImGui::GetTextLineHeightWithSpacing();
#endif
    if (beginFrame(T("Home Folder"), size, &childSize))
    {
    	float w = childSize.x - ImGui::GetStyle().FramePadding.x;
    	std::string s = middleEllipsis(get_writable_config_path(""), w);
        ImGui::Text("%s", s.c_str());
        ImguiStyleVar _(ImGuiStyleVar_FramePadding, ScaledVec2(24, 3));
#ifdef __ANDROID__
        {
        	DisabledScope _(!config::UseSafFilePicker);
			if (ImGui::Button(i18n::translateCtx("action", "Import")))
				hostfs::importHomeDirectory();
			ImGui::SameLine();
			if (ImGui::Button(i18n::translateCtx("action", "Export")))
				hostfs::exportHomeDirectory();
        }
#endif
#ifdef TARGET_MAC
        if (ImGui::Button(T("Reveal in Finder")))
        {
            char temp[512];
            snprintf(temp, sizeof(temp), "open \"%s\"", get_writable_config_path("").c_str());
            system(temp);
        }
#endif
        endFrame();
    }
    ImGui::SameLine();
    ShowHelpMarker(T("The folder where Holly saves configuration files and VMUs. BIOS files should be in a subfolder named \"data\""));
#endif // !linux
    ImGui::Spacing();
#else // TARGET_IPHONE
    {
    	ImguiStyleVar _(ImGuiStyleVar_FramePadding, ScaledVec2(24, 3));
		if (ImGui::Button(T("Rescan Content")))
			scanner.refresh();
    }
#endif
    ImGui::Spacing();
	OptionCheckbox(T("Box Art Game List"), config::BoxartDisplayMode,
			T("Display game cover art in the game list."));
	OptionCheckbox(T("Fetch Box Art"), config::FetchBoxart,
			T("Fetch cover images from TheGamesDB.net."));
	if (OptionSlider(T("UI Scaling"), config::UIScaling, 50, 200, T("Adjust the size of UI elements and fonts."), "%d%%"))
		uiUserScaleUpdated = true;
	if (uiUserScaleUpdated)
	{
		ImGui::SameLine();
		if (ImGui::Button(T("Apply"))) {
			mainui_reinit();
			uiUserScaleUpdated = false;
		}
	}

	if (OptionCheckbox(T("Hide Legacy Naomi Roms"), config::HideLegacyNaomiRoms,
			T("Hide .bin, .dat and .lst files from the content browser")))
		scanner.refresh();
#ifdef __ANDROID__
	OptionCheckbox(T("Use SAF File Picker"), config::UseSafFilePicker,
			T("Use Android Storage Access Framework file picker to select folders and files. Ignored on Android 10 and later."));
#endif

	ImGui::Text("%s", T("Automatic State:"));
	OptionCheckbox(T("Load"), config::AutoLoadState,
			T("Load the last saved state of the game when starting"));
	ImGui::SameLine();
	OptionCheckbox(T("Save"), config::AutoSaveState,
			T("Save the state of the game when stopping"));
	OptionCheckbox(T("Naomi Free Play"), config::ForceFreePlay, T("Configure Naomi games in Free Play mode."));
#if USE_DISCORD
	OptionCheckbox(T("Discord Presence"), config::DiscordPresence, T("Show which game you are playing on Discord"));
#endif
#ifdef USE_RACHIEVEMENTS
	OptionCheckbox(T("Enable RetroAchievements"), config::EnableAchievements, T("Track your game achievements using RetroAchievements.org"));
	{
		DisabledScope _(!config::EnableAchievements);
		ImGui::Indent();
		OptionCheckbox(T("Hardcore Mode"), config::AchievementsHardcoreMode,
				T("Enable RetroAchievements hardcore mode. Using cheats and loading a state are not allowed in this mode."));
		InputText(T("Username"), &config::AchievementsUserName.get(),
				achievements::isLoggedOn() ? ImGuiInputTextFlags_ReadOnly : ImGuiInputTextFlags_None);
		if (config::EnableAchievements)
		{
			static std::future<void> futureLogin;
			achievements::init();
			if (achievements::isLoggedOn())
			{
				ImGui::Text("%s", T("Authentication successful"));
				if (futureLogin.valid())
					futureLogin.get();
				if (ImGui::Button(T("Logout"), ScaledVec2(100, 0)))
					achievements::logout();
			}
			else
			{
				static char password[256];
				InputText(T("Password"), password, sizeof(password), ImGuiInputTextFlags_Password);
				if (futureLogin.valid())
				{
					if (futureLogin.wait_for(std::chrono::seconds::zero()) == std::future_status::timeout) {
						ImGui::Text("%s", T("Authenticating..."));
					}
					else
					{
						try {
							futureLogin.get();
						} catch (const HollyException& e) {
							gui_error(e.what());
						}
					}
				}
				{
					DisabledScope _(config::AchievementsUserName.get().empty() || password[0] == '\0');
					if (ImGui::Button(T("Login"), ScaledVec2(100, 0)) && !futureLogin.valid())
					{
						futureLogin = achievements::login(config::AchievementsUserName.get().c_str(), password);
						memset(password, 0, sizeof(password));
					}
				}
			}
		}
		ImGui::Unindent();
	}
#endif

// Custom Paths section - hidden on Android and iOS
#if !defined(TARGET_IPHONE)
    ImGui::Spacing();
    header(T("Custom Paths"));

    managePathList(T("BIOS Folders"), T("Select a BIOS folder"), config::BiosPath.get(),
    		T("Folders containing BIOS files (e.g. dc_boot.bin or dc_bios.bin) and arcade BIOS"));
    ImGui::Spacing();

#if !defined(__ANDROID__)
    manageSinglePath(T("VMU Folder"), T("Select the VMU folder"), config::VMUPath,
    		T("Folder where VMU (.bin) saves are stored"));
    ImGui::Spacing();

    managePathList(T("Savestate Folders"), T("Select a savestate folder"), config::SavestatePath.get(),
    		T("Folders for save states. First path is used for new states; all are searched when loading"));
    ImGui::Spacing();

    manageSinglePath(T("Game Save Folder"), T("Select the game save folder"), config::SavePath,
    		T("Folder for game save data (e.g. arcade NVRAM)"));
    ImGui::Spacing();
#endif

    managePathList(T("Texture Pack Folders"), T("Select a texture pack folder"), config::TexturePath.get(),
    		T("Folders containing textures/<gameId> or <gameId> under a textures subfolder"));
    ImGui::Spacing();

#if !defined(__ANDROID__)
    manageSinglePath(T("Texture Dump Folder"), T("Select the texture dump folder"), config::TextureDumpPath,
    		T("Folder where texture dumps are saved. Game-specific subfolders will be created automatically"));
    ImGui::Spacing();
    
    manageSinglePath(T("Box Art Folder"), T("Select the box art folder"), config::BoxartPath,
    		T("Folder containing box art images (png/jpg). If empty, Holly will use the default Home Folder/boxart for downloads and generated art"));
    ImGui::Spacing();

    managePathList(T("Controller Mapping Folders"), T("Select a controller mapping folder"), config::MappingsPath.get(),
    		T("Folders containing controller mapping files (.cfg). The emulator also looks in Home Folder/mappings. Per-game mappings are suffixed with _<gameId>.cfg"));
    ImGui::Spacing();

    managePathList(T("Cheat Folders"), T("Select a cheat folder"), config::CheatPath.get(),
    		T("Folders containing cheat files (.cht/.txt) named with the game ID. Holly will auto-load matching files if present"));
    ImGui::Spacing();
#endif  // !ANDROID
#endif  // !IPHONE
}
