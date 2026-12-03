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
// The Saves page: the VMU memory card files Holly keeps, the saves on each,
// and export, import, copy and delete.
#include <cfloat>
#include "settings.h"
#include "gui.h"
#include "gui_util.h"
#include "holly_style.h"
#include "imgui_driver.h"
#include "IconsFontAwesome6.h"
#include "hw/maple/vmufs.h"
#include "oslib/oslib.h"
#include "oslib/storage.h"
#include "cfg/option.h"
#include "emulator.h"
#include "stdclass.h"
#include <nowide/cstdio.hpp>
#include <algorithm>
#include <ctime>

extern ImFont *boldFont;

namespace {

struct CardFile
{
	std::string path;
	std::string fileName;
	std::string label;
	std::string detail;
	vmufs::Image image {};
	vmufs::Card card;
	bool readable = false;
	int generation = 0;		// changes whenever the image does, for icon textures
};

std::vector<CardFile> cards;
int selected = 0;
bool scanned = false;
std::string status;
bool statusIsError = false;

// What the confirmation dialog is about
enum class Pending { None, Delete, Replace, Erase };
Pending pending = Pending::None;
std::string pendingName;		// save to delete or replace
std::vector<u8> pendingDci;		// save waiting to be imported with replace
int pendingTarget = -1;			// card to receive it

void setStatus(const std::string& s, bool error = false)
{
	status = s;
	statusIsError = error;
}

// "vmu_save_A1.bin" -> port A, slot 1; "<id>_vmu_save_A1.bin" -> that game's card
void describe(CardFile& c)
{
	const std::string& n = c.fileName;
	const size_t p = n.rfind("vmu_save_");
	std::string port = p != std::string::npos && n.size() >= p + 11 ? n.substr(p + 9, 2) : "";
	std::string where = port.size() == 2 ? strprintf(T("port %c, slot %c"), port[0], port[1]) : "";
	if (p == 0)
	{
		c.label = strprintf(T("Shared card, %s"), where.c_str());
		c.detail = T("Used by every game that doesn't have its own card");
	}
	else
	{
		std::string id = n.substr(0, p > 0 ? p - 1 : 0);
		std::replace(id.begin(), id.end(), '_', ' ');
		if (!settings.content.gameId.empty() && game_started)
		{
			std::string current = settings.content.gameId;
			std::replace(current.begin(), current.end(), '_', ' ');
			if (current == id && !settings.content.title.empty())
				id = settings.content.title;
		}
		c.label = id;
		c.detail = strprintf(T("This game's own card, %s"), where.c_str());
	}
}

bool loadCard(CardFile& c)
{
	c.readable = false;
	hostfs::File *f = hostfs::storage().openFile(c.path, "rb");
	if (f == nullptr)
		return false;
	c.readable = f->read(c.image.data(), c.image.size(), 1) == 1;
	delete f;
	c.card = c.readable ? vmufs::read(c.image) : vmufs::Card{};
	c.generation++;
	return c.readable;
}

// Writes a card back: keeps the previous file as .bak, writes a new file,
// then puts it in place.
bool saveCard(CardFile& c)
{
	const std::string tmp = c.path + ".tmp";
	FILE *f = nowide::fopen(tmp.c_str(), "wb");
	if (f == nullptr) {
		setStatus(strprintf(T("Couldn't write %s"), tmp.c_str()), true);
		return false;
	}
	const bool ok = std::fwrite(c.image.data(), c.image.size(), 1, f) == 1;
	std::fclose(f);
	if (!ok) {
		nowide::remove(tmp.c_str());
		setStatus(strprintf(T("Couldn't write %s"), tmp.c_str()), true);
		return false;
	}
	const std::string bak = c.path + ".bak";
	nowide::remove(bak.c_str());
	nowide::rename(c.path.c_str(), bak.c_str());
	if (nowide::rename(tmp.c_str(), c.path.c_str()) != 0) {
		nowide::rename(bak.c_str(), c.path.c_str());
		setStatus(strprintf(T("Couldn't replace %s"), c.path.c_str()), true);
		return false;
	}
	c.card = vmufs::read(c.image);
	c.generation++;
	return true;
}

void scanDir(const std::string& dir)
{
	try {
		for (const hostfs::FileInfo& e : hostfs::storage().listContent(dir))
		{
			if (e.isDirectory || e.name.size() < 4 || e.name.find("vmu_save_") == std::string::npos
					|| e.name.compare(e.name.size() - 4, 4, ".bin") != 0)
				continue;
			if (std::any_of(cards.begin(), cards.end(), [&](const CardFile& c) { return c.path == e.path; }))
				continue;
			CardFile c;
			c.path = e.path;
			c.fileName = e.name;
			describe(c);
			loadCard(c);
			cards.push_back(std::move(c));
		}
	} catch (const hostfs::StorageException&) {
	}
}

void scan()
{
	const std::string current = selected >= 0 && selected < (int)cards.size() ? cards[selected].path : "";
	cards.clear();
	if (!config::VMUPath.get().empty())
		scanDir(config::VMUPath);
	scanDir(get_writable_data_path(""));
	// Shared cards first, in port order, then games by name
	std::sort(cards.begin(), cards.end(), [](const CardFile& a, const CardFile& b) {
		const bool sa = a.fileName.rfind("vmu_save_", 0) == 0;
		const bool sb = b.fileName.rfind("vmu_save_", 0) == 0;
		if (sa != sb)
			return sa;
		return sa ? a.fileName < b.fileName : a.label < b.label;
	});
	selected = 0;
	for (size_t i = 0; i < cards.size(); i++)
		if (cards[i].path == current)
			selected = (int)i;
	scanned = true;
}

std::string safeFileName(std::string s)
{
	for (char& ch : s)
		if (std::string_view(" /\\:*?|<>\"").find(ch) != std::string_view::npos)
			ch = '_';
	return s;
}

bool writeFile(const std::string& path, const std::vector<u8>& data)
{
	FILE *f = nowide::fopen(path.c_str(), "wb");
	if (f == nullptr)
		return false;
	const bool ok = data.empty() || std::fwrite(data.data(), data.size(), 1, f) == 1;
	std::fclose(f);
	return ok;
}

bool readFile(const std::string& path, std::vector<u8>& data)
{
	hostfs::File *f = hostfs::storage().openFile(path, "rb");
	if (f == nullptr)
		return false;
	const s64 size = f->size();
	data.resize(size > 0 && size < (1 << 20) ? (size_t)size : 0);
	const bool ok = !data.empty() && f->read(data.data(), data.size(), 1) == 1;
	delete f;
	return ok;
}

// Export, import and back-up use the folder/file picker; its callbacks can't
// capture, so what they act on is kept here.
std::string exportName;
std::vector<u8> exportData;

bool exportTo(bool cancelled, std::string folder)
{
	if (cancelled)
		return true;
	const std::string path = hostfs::storage().getSubPath(folder, exportName);
	if (writeFile(path, exportData))
		setStatus(strprintf(T("Saved %s"), path.c_str()));
	else
		setStatus(strprintf(T("Couldn't write %s"), path.c_str()), true);
	return true;
}

void importInto(int target, const std::vector<u8>& dci, bool replace)
{
	CardFile& c = cards[target];
	std::string error;
	if (vmufs::importDci(c.image, dci, replace, error))
	{
		if (saveCard(c))
			setStatus(strprintf(T("Imported into %s"), c.label.c_str()));
		return;
	}
	if (!replace && error.find("already") != std::string::npos && dci.size() >= 32)
	{
		pending = Pending::Replace;
		pendingName = vmufs::headerText(dci.data() + 4, 12);
		pendingDci = dci;
		pendingTarget = target;
		return;
	}
	setStatus(error, true);
}

bool importFrom(bool cancelled, std::string path)
{
	if (cancelled || selected >= (int)cards.size())
		return true;
	std::vector<u8> dci;
	if (!readFile(path, dci)) {
		setStatus(strprintf(T("Couldn't read %s"), path.c_str()), true);
		return true;
	}
	importInto(selected, dci, false);
	return true;
}

ImTextureID iconTexture(const CardFile& c, const vmufs::File& f)
{
	if (f.iconCount == 0 || !imguiDriver)
		return ImTextureID{};
	const std::string name = "vmuicon:" + c.path + ":" + std::to_string(c.generation) + ":" + f.name;
	ImTextureID id = imguiDriver->getTexture(name);
	if (id == ImTextureID{})
	{
		const auto rgba = vmufs::iconRgba(f, 0);
		id = imguiDriver->updateTexture(name, rgba.data(), 32, 32, true);
	}
	return id;
}

void blocksBar(const vmufs::Card& card)
{
	const hollyui::Palette& p = hollyui::palette();
	const float w = ImGui::GetContentRegionAvail().x;
	const float h = uiScaled(8);
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), ImGui::GetColorU32(p.toggleOff), h * 0.5f);
	if (card.userBlocks > 0)
	{
		const float used = (float)(card.userBlocks - card.freeBlocks) / card.userBlocks;
		if (used > 0.f)
			dl->AddRectFilled(pos, ImVec2(pos.x + std::max(h, w * used), pos.y + h), ImGui::GetColorU32(p.accent), h * 0.5f);
	}
	ImGui::Dummy(ImVec2(w, h));
}

// One save: its icon, description and details, and its buttons.
void saveRow(CardFile& c, const vmufs::File& f, bool readOnly)
{
	const hollyui::Palette& p = hollyui::palette();
	const ImGuiStyle& style = ImGui::GetStyle();
	ImguiID _(f.name.c_str());

	const float pad = uiScaled(16);
	const float iconSize = uiScaled(48);
	ImGui::PushFont(boldFont, 0.f);
	const float exportW = ImGui::CalcTextSize(T("Export")).x + uiScaled(36);
	const float copyW = ImGui::CalcTextSize(T("Copy to")).x + uiScaled(36);
	const float deleteW = ImGui::CalcTextSize(T("Delete")).x + uiScaled(36);
	ImGui::PopFont();
	const float buttonsW = exportW + copyW + deleteW + style.ItemSpacing.x * 2;
	const float buttonH = ImGui::GetFrameHeight() + uiScaled(4);

	const std::string title = !f.dcDescription.empty() ? f.dcDescription : !f.vmsDescription.empty() ? f.vmsDescription : f.name;
	std::string detail = f.name + " \xC2\xB7 " + strprintf(f.sizeBlocks == 1 ? T("%d block") : T("%d blocks"), f.sizeBlocks);
	if (!f.created.empty())
		detail += " \xC2\xB7 " + f.created;
	if (f.type == vmufs::Game)
		detail += std::string(" \xC2\xB7 ") + T("VMU game");
	if (f.copyProtected)
		detail += std::string(" \xC2\xB7 ") + T("copy-protected");

	const ImVec2 pos = ImGui::GetCursorScreenPos();
	const float width = ImGui::GetContentRegionAvail().x;
	const float textX = pos.x + pad + iconSize + uiScaled(14);
	const float textW = std::max(uiScaled(120), width - (textX - pos.x) - buttonsW - pad * 2);
	const float fs = ImGui::GetFontSize();
	const ImVec2 ts = boldFont->CalcTextSizeA(fs, FLT_MAX, textW, title.c_str());
	const ImVec2 ds = ImGui::GetFont()->CalcTextSizeA(fs * 0.86f, FLT_MAX, textW, detail.c_str());
	const float textH = ts.y + uiScaled(3) + ds.y;
	const float height = std::max({ textH, iconSize, buttonH }) + uiScaled(12) * 2;

	ImDrawList *dl = ImGui::GetWindowDrawList();
	const ImVec2 max(pos.x + width, pos.y + height);
	dl->AddRectFilled(pos, max, ImGui::GetColorU32(p.card), uiScaled(12));
	dl->AddRect(pos, max, ImGui::GetColorU32(p.cardBorder), uiScaled(12), 0, uiScaled(1));
	const ImVec2 iconPos(pos.x + pad, pos.y + (height - iconSize) * 0.5f);
	dl->AddRectFilled(iconPos, ImVec2(iconPos.x + iconSize, iconPos.y + iconSize), ImGui::GetColorU32(p.control), uiScaled(8));
	ImTextureID tex = iconTexture(c, f);
	if (tex != ImTextureID{})
		dl->AddImage(tex, iconPos, ImVec2(iconPos.x + iconSize, iconPos.y + iconSize));
	else
		dl->AddText(ImGui::GetFont(), fs * 1.2f, ImVec2(iconPos.x + iconSize * 0.3f, iconPos.y + iconSize * 0.28f),
				ImGui::GetColorU32(p.textDim), ICON_FA_FLOPPY_DISK);
	const float ty = pos.y + (height - textH) * 0.5f;
	dl->AddText(boldFont, fs, ImVec2(textX, ty), ImGui::GetColorU32(p.text), title.c_str(), nullptr, textW);
	dl->AddText(ImGui::GetFont(), fs * 0.86f, ImVec2(textX, ty + ts.y + uiScaled(3)), ImGui::GetColorU32(p.textDim),
			detail.c_str(), nullptr, textW);

	float x = max.x - pad - buttonsW;
	const float y = pos.y + (height - buttonH) * 0.5f;
	ImGui::SetCursorScreenPos(ImVec2(x, y));
	if (hollyui::quietButton(T("Export"), ImVec2(exportW, buttonH)))
	{
		exportData = vmufs::exportDci(c.image, f);
		if (exportData.empty())
			setStatus(T("This save's blocks are damaged, so it can't be exported."), true);
		else
		{
			exportName = safeFileName(f.name) + ".DCI";
			ImGui::OpenPopup(T("Choose a folder for the save"));
		}
	}
	x += exportW + style.ItemSpacing.x;
	ImGui::SetCursorScreenPos(ImVec2(x, y));
	{
		DisabledScope scope(readOnly || f.copyProtected || cards.size() < 2);
		if (hollyui::quietButton(T("Copy to"), ImVec2(copyW, buttonH)))
			ImGui::OpenPopup("##copyto");
	}
	if (ImGui::BeginPopup("##copyto"))
	{
		ImGui::TextDisabled("%s", T("Copy this save to"));
		for (int i = 0; i < (int)cards.size(); i++)
		{
			if (i == selected || !cards[i].readable)
				continue;
			const std::string item = cards[i].label + "##" + cards[i].path;
			if (ImGui::Selectable(item.c_str()))
			{
				std::string error;
				if (vmufs::copyFile(c.image, f, cards[i].image, false, error))
				{
					if (saveCard(cards[i]))
						setStatus(strprintf(T("Copied %s to %s"), f.name.c_str(), cards[i].label.c_str()));
				}
				else if (error.find("already") != std::string::npos)
				{
					pending = Pending::Replace;
					pendingName = f.name;
					pendingDci = vmufs::exportDci(c.image, f);
					pendingTarget = i;
				}
				else
					setStatus(error, true);
			}
		}
		ImGui::EndPopup();
	}
	x += copyW + style.ItemSpacing.x;
	ImGui::SetCursorScreenPos(ImVec2(x, y));
	{
		DisabledScope scope(readOnly);
		if (hollyui::quietButton(T("Delete"), ImVec2(deleteW, buttonH)))
		{
			pending = Pending::Delete;
			pendingName = f.name;
		}
	}
	ImGui::SetCursorScreenPos(pos);
	ImGui::Dummy(ImVec2(width, height));
}

// The confirmation dialog for delete, replace and erase
void confirmDialog()
{
	const char *popup = T("Are you sure?");
	if (pending != Pending::None && !ImGui::IsPopupOpen(popup))
		ImGui::OpenPopup(popup);
	ImGui::SetNextWindowSize(ScaledVec2(440, 0));
	if (!ImGui::BeginPopupModal(popup, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
		return;
	ImGui::PushTextWrapPos(0.f);
	CardFile *card = selected < (int)cards.size() ? &cards[selected] : nullptr;
	switch (pending)
	{
	case Pending::Delete:
		ImGui::TextWrapped(T("Delete %s from %s? This can't be undone, but the card's previous state is kept as a .bak file."),
				pendingName.c_str(), card ? card->label.c_str() : "");
		break;
	case Pending::Replace:
		ImGui::TextWrapped(T("%s is already on %s. Replace it?"), pendingName.c_str(),
				pendingTarget >= 0 && pendingTarget < (int)cards.size() ? cards[pendingTarget].label.c_str() : "");
		break;
	case Pending::Erase:
		ImGui::TextWrapped(T("Erase every save on %s? The card's previous state is kept as a .bak file."),
				card ? card->label.c_str() : "");
		break;
	default:
		break;
	}
	ImGui::PopTextWrapPos();
	ImGui::Dummy(ScaledVec2(0, 8));
	const char *yes = pending == Pending::Replace ? T("Replace") : pending == Pending::Erase ? T("Erase") : T("Delete");
	bool close = false;
	if (hollyui::accentButton(yes))
	{
		std::string error;
		if (pending == Pending::Delete && card != nullptr)
		{
			if (vmufs::deleteFile(card->image, pendingName, error) && saveCard(*card))
				setStatus(strprintf(T("Deleted %s"), pendingName.c_str()));
			else if (!error.empty())
				setStatus(error, true);
		}
		else if (pending == Pending::Replace && pendingTarget >= 0 && pendingTarget < (int)cards.size())
			importInto(pendingTarget, pendingDci, true);
		else if (pending == Pending::Erase && card != nullptr)
		{
			if (vmufs::blankImage(card->image) && saveCard(*card))
				setStatus(strprintf(T("Erased %s"), card->label.c_str()));
		}
		close = true;
	}
	ImGui::SameLine();
	if (hollyui::quietButton(T("Cancel")))
		close = true;
	if (close)
	{
		pending = Pending::None;
		pendingDci.clear();
		pendingTarget = -1;
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndPopup();
}

}	// namespace

void gui_settings_saves()
{
	const hollyui::Palette& p = hollyui::palette();
	if (!scanned)
		scan();
	// While a game runs it has its cards open; changing them under it would lose saves
	const bool readOnly = game_started;

	if (readOnly)
	{
		ImguiStyleColor c(ImGuiCol_Text, p.accentText);
		ImGui::TextWrapped("%s", T("A game is running, so saves can be viewed and exported but not changed. Close the game to change them."));
	}
	if (!status.empty())
	{
		ImguiStyleColor c(ImGuiCol_Text, statusIsError ? ImVec4(1.f, 0.55f, 0.55f, 1.f) : p.accentText);
		ImGui::TextWrapped("%s", status.c_str());
	}

	header(T("Saving"));
	OptionCheckbox(T("Fast saves"), config::FastSaves,
			T("Run at full speed while a game reads or writes its memory card, so long saves such as Shenmue's take seconds. "
			  "The game is sped up and muted for that moment only."));

	header(T("Memory Cards"));
	if (cards.empty())
	{
		ImGui::TextDisabled("%s", T("No memory cards yet. Holly makes one the first time a game saves."));
		if (hollyui::quietButton(T("Look again")))
			scan();
		return;
	}
	if (selected >= (int)cards.size())
		selected = 0;
	CardFile& card = cards[selected];
	{
		hollyui::RowScope row(T("Memory card"), card.detail.c_str());
		if (ImGui::BeginCombo("##card", card.label.c_str()))
		{
			for (int i = 0; i < (int)cards.size(); i++)
			{
				const std::string item = cards[i].label + "##" + cards[i].path;
				if (ImGui::Selectable(item.c_str(), i == selected))
					selected = i;
				if (i == selected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
	}
	if (!card.readable)
	{
		ImGui::TextDisabled("%s", T("This card's file couldn't be read."));
		return;
	}
	if (!card.card.formatted)
		ImGui::TextDisabled("%s", T("This card isn't formatted. Erase it to start afresh."));
	else
	{
		ImGui::TextUnformatted(strprintf(T("%d of %d blocks free"), card.card.freeBlocks, card.card.userBlocks).c_str());
		blocksBar(card.card);
	}

	{
		DisabledScope scope(readOnly);
		if (hollyui::quietButton((std::string(ICON_FA_FILE_IMPORT "  ") + T("Import a save")).c_str()))
			ImGui::OpenPopup(T("Choose a save file (.DCI)"));
	}
	ImGui::SameLine();
	if (hollyui::quietButton((std::string(ICON_FA_COPY "  ") + T("Back up this card")).c_str()))
	{
		exportData.assign(card.image.begin(), card.image.end());
		char date[32];
		const time_t now = time(nullptr);
		strftime(date, sizeof(date), "%Y-%m-%d", localtime(&now));
		exportName = card.fileName.substr(0, card.fileName.size() - 4) + "-backup-" + date + ".bin";
		ImGui::OpenPopup(T("Choose a folder for the save"));
	}
	ImGui::SameLine();
	{
		DisabledScope scope(readOnly);
		if (hollyui::quietButton(T("Erase card")))
			pending = Pending::Erase;
	}
	ImGui::SameLine();
	if (hollyui::quietButton(T("Refresh")))
	{
		scan();
		setStatus("");
	}

	header(T("Saves on This Card"));
	if (card.card.files.empty())
		ImGui::TextDisabled("%s", T("No saves on this card."));
	for (const vmufs::File& f : card.card.files)
		saveRow(card, f, readOnly);

	select_file_popup(T("Choose a folder for the save"), exportTo);
	select_file_popup(T("Choose a save file (.DCI)"), importFrom, true, "dci");
	confirmDialog();
}

// Forget the cards so they are read again next time the page opens
void gui_settings_saves_reset()
{
	scanned = false;
}
