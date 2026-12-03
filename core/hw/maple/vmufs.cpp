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
#include "vmufs.h"
#include <algorithm>
#include <cstring>

bool vmufs_blankImage(u8 *out, size_t size);

namespace vmufs
{

namespace {

constexpr u16 FatFree = 0xFFFC;
constexpr u16 FatLast = 0xFFFA;
constexpr u32 EntrySize = 32;
constexpr u32 MaxEntries = 200;

u16 rd16(const u8 *p) {
	return p[0] | (p[1] << 8);
}

void wr16(u8 *p, u16 v) {
	p[0] = v & 0xff;
	p[1] = v >> 8;
}

// Where the system areas are, from the root block
struct Layout
{
	u16 fatBlock = 254;
	u16 fatSize = 1;
	u16 dirBlock = 253;
	u16 dirSize = 13;
	u16 userBlocks = 200;
};

const u8 *block(const Image& image, u32 n) {
	return image.data() + n * BlockSize;
}

u8 *block(Image& image, u32 n) {
	return image.data() + n * BlockSize;
}

bool layout(const Image& image, Layout& l)
{
	const u8 *root = block(image, 255);
	for (int i = 0; i < 16; i++)
		if (root[i] != 0x55)
			return false;
	l.fatBlock = rd16(root + 0x46);
	l.fatSize = rd16(root + 0x48);
	l.dirBlock = rd16(root + 0x4a);
	l.dirSize = rd16(root + 0x4c);
	l.userBlocks = rd16(root + 0x50);
	// Only the standard single-block FAT is supported
	return l.fatBlock < BlockCount && l.fatSize == 1
			&& l.dirBlock < BlockCount && l.dirSize >= 1 && l.dirSize <= l.dirBlock + 1
			&& l.userBlocks >= 1 && l.userBlocks <= l.dirBlock + 1 - l.dirSize;
}

u16 fat(const Image& image, const Layout& l, u32 n) {
	return rd16(block(image, l.fatBlock) + n * 2);
}

void setFat(Image& image, const Layout& l, u32 n, u16 v) {
	wr16(block(image, l.fatBlock) + n * 2, v);
}

// The directory entry slots, in the order the VMU uses them: from the
// directory's first block downward.
u8 *entrySlot(Image& image, const Layout& l, u32 index) {
	return block(image, l.dirBlock - index / 16) + (index % 16) * EntrySize;
}

const u8 *entrySlot(const Image& image, const Layout& l, u32 index) {
	return block(image, l.dirBlock - index / 16) + (index % 16) * EntrySize;
}

u32 entryCount(const Layout& l) {
	return std::min<u32>(l.dirSize * 16, MaxEntries);
}

int bcd(u8 v) {
	return (v >> 4) * 10 + (v & 15);
}

bool isBcd(u8 v) {
	return (v >> 4) < 10 && (v & 15) < 10;
}

std::string bcdTime(const u8 *p)
{
	for (int i = 0; i < 7; i++)
		if (!isBcd(p[i]))
			return {};
	const int year = bcd(p[0]) * 100 + bcd(p[1]);
	if (year == 0)
		return {};
	char s[32];
	snprintf(s, sizeof(s), "%04d-%02d-%02d %02d:%02d", year, bcd(p[2]), bcd(p[3]), bcd(p[4]), bcd(p[5]));
	return s;
}

std::string entryName(const u8 *entry) {
	return headerText(entry + 4, 12);
}

// Follows a file's block chain. Returns false if it is broken or loops.
bool chain(const Image& image, const Layout& l, u16 first, u16 size, std::vector<u16>& blocks)
{
	blocks.clear();
	u16 b = first;
	for (u32 i = 0; i < size; i++)
	{
		if (b >= l.userBlocks)
			return false;
		blocks.push_back(b);
		const u16 next = fat(image, l, b);
		if (i == size - 1u)
			return next == FatLast;
		b = next;
	}
	return false;
}

void readHeader(const Image& image, const Layout& l, File& f)
{
	std::vector<u16> blocks;
	if (!chain(image, l, f.firstBlock, f.sizeBlocks, blocks) || f.headerOffset >= blocks.size())
		return;
	// The header can run over two blocks (128 bytes + up to 3 icons)
	std::vector<u8> data;
	for (size_t i = f.headerOffset; i < blocks.size() && data.size() < 0x80 + 3 * 512; i++)
		data.insert(data.end(), block(image, blocks[i]), block(image, blocks[i]) + BlockSize);
	if (data.size() < 0x80)
		return;
	const u8 *h = data.data();
	f.vmsDescription = headerText(h, 16);
	f.dcDescription = headerText(h + 0x10, 32);
	f.appId = headerText(h + 0x30, 16);
	f.iconCount = rd16(h + 0x40);
	f.animationSpeed = rd16(h + 0x42);
	if (f.iconCount < 0 || f.iconCount > 3)
		f.iconCount = 0;
	if (data.size() < 0x80 + f.iconCount * 512u)
		f.iconCount = (int)((data.size() - 0x80) / 512);
	for (int i = 0; i < 16; i++)
		f.palette[i] = rd16(h + 0x60 + i * 2);
	f.icons.assign(h + 0x80, h + 0x80 + f.iconCount * 512);
}

bool findFile(const Image& image, const Layout& l, const std::string& name, u32& index)
{
	for (u32 i = 0; i < entryCount(l); i++)
	{
		const u8 *e = entrySlot(image, l, i);
		if (e[0] != None && entryName(e) == name) {
			index = i;
			return true;
		}
	}
	return false;
}

bool removeAt(Image& image, const Layout& l, u32 index)
{
	u8 *e = entrySlot(image, l, index);
	std::vector<u16> blocks;
	if (chain(image, l, rd16(e + 2), rd16(e + 0x18), blocks))
		for (u16 b : blocks)
			setFat(image, l, b, FatFree);
	std::memset(e, 0, EntrySize);
	return true;
}

}	// namespace

bool blankImage(Image& image)
{
	return vmufs_blankImage(image.data(), image.size());
}

std::string headerText(const u8 *p, size_t len)
{
	std::string s;
	for (size_t i = 0; i < len; i++)
	{
		if (p[i] == 0)
			break;
		if (p[i] >= 0x20 && p[i] < 0x7f)
			s += (char)p[i];
		else if ((p[i] >= 0x81 && p[i] <= 0x9f) || (p[i] >= 0xe0 && p[i] <= 0xfc))
			i++;	// skip a Shift-JIS character
	}
	const size_t end = s.find_last_not_of(' ');
	s.erase(end == std::string::npos ? 0 : end + 1);
	return s;
}

bool isFormatted(const Image& image)
{
	Layout l;
	return layout(image, l);
}

Card read(const Image& image)
{
	Card card;
	Layout l;
	if (!layout(image, l))
		return card;
	card.formatted = true;
	card.userBlocks = l.userBlocks;
	for (u32 b = 0; b < l.userBlocks; b++)
		if (fat(image, l, b) == FatFree)
			card.freeBlocks++;
	for (u32 i = 0; i < entryCount(l); i++)
	{
		const u8 *e = entrySlot(image, l, i);
		if (e[0] != Data && e[0] != Game)
			continue;
		File f;
		f.dirIndex = (int)i;
		std::memcpy(f.entry.data(), e, EntrySize);
		f.type = (FileType)e[0];
		f.copyProtected = e[1] == 0xff;
		f.firstBlock = rd16(e + 2);
		f.name = entryName(e);
		f.created = bcdTime(e + 0x10);
		f.sizeBlocks = rd16(e + 0x18);
		f.headerOffset = rd16(e + 0x1a);
		readHeader(image, l, f);
		card.files.push_back(std::move(f));
	}
	return card;
}

std::vector<u8> fileData(const Image& image, const File& file)
{
	Layout l;
	std::vector<u16> blocks;
	if (!layout(image, l) || !chain(image, l, file.firstBlock, file.sizeBlocks, blocks))
		return {};
	std::vector<u8> data;
	data.reserve(blocks.size() * BlockSize);
	for (u16 b : blocks)
		data.insert(data.end(), block(image, b), block(image, b) + BlockSize);
	return data;
}

std::vector<u8> exportDci(const Image& image, const File& file)
{
	std::vector<u8> data = fileData(image, file);
	if (data.empty())
		return {};
	std::vector<u8> dci(file.entry.begin(), file.entry.end());
	for (size_t i = 0; i < data.size(); i += 4)
		for (int j = 3; j >= 0; j--)
			dci.push_back(data[i + j]);
	return dci;
}

bool addFile(Image& image, const std::array<u8, 32>& entry, const std::vector<u8>& data, bool replace, std::string& error)
{
	Layout l;
	if (!layout(image, l)) {
		error = "This memory card is not formatted.";
		return false;
	}
	const FileType type = (FileType)entry[0];
	if (type != Data && type != Game) {
		error = "This is not a VMU save file.";
		return false;
	}
	const std::string name = entryName(entry.data());
	const u16 size = rd16(entry.data() + 0x18);
	if (name.empty() || size == 0 || size > l.userBlocks || data.size() < size * BlockSize) {
		error = "The save file is damaged or incomplete.";
		return false;
	}

	// Work on a copy so a failure leaves the card unchanged
	Image work = image;
	u32 existing;
	if (findFile(work, l, name, existing))
	{
		if (!replace) {
			error = "A save named " + name + " is already on this card.";
			return false;
		}
		removeAt(work, l, existing);
	}

	// Choose the blocks
	std::vector<u16> blocks;
	if (type == Game)
	{
		// A game must sit at block 0 so the VMU can run it in place
		for (u32 i = 0; i < entryCount(l); i++)
			if (entrySlot(work, l, i)[0] == Game) {
				error = "This card already has a VMU game on it; a card holds one at most.";
				return false;
			}
		for (u16 b = 0; b < size; b++)
		{
			if (fat(work, l, b) != FatFree) {
				error = "VMU games need the first " + std::to_string(size) + " blocks free. Move or delete other saves first.";
				return false;
			}
			blocks.push_back(b);
		}
	}
	else
	{
		for (int b = l.userBlocks - 1; b >= 0 && blocks.size() < size; b--)
			if (fat(work, l, b) == FatFree)
				blocks.push_back((u16)b);
		if (blocks.size() < size) {
			error = "Not enough free space: this save needs " + std::to_string(size) + " blocks.";
			return false;
		}
	}

	// A free directory slot
	u32 slot = entryCount(l);
	for (u32 i = 0; i < entryCount(l); i++)
		if (entrySlot(work, l, i)[0] == None) {
			slot = i;
			break;
		}
	if (slot == entryCount(l)) {
		error = "This card's directory is full.";
		return false;
	}

	for (size_t i = 0; i < blocks.size(); i++)
	{
		std::memcpy(block(work, blocks[i]), data.data() + i * BlockSize, BlockSize);
		setFat(work, l, blocks[i], i + 1 < blocks.size() ? blocks[i + 1] : FatLast);
	}
	u8 *e = entrySlot(work, l, slot);
	std::memcpy(e, entry.data(), EntrySize);
	wr16(e + 2, blocks[0]);
	image = work;
	return true;
}

bool importDci(Image& image, const std::vector<u8>& dci, bool replace, std::string& error)
{
	if (dci.size() < EntrySize + BlockSize || (dci.size() - EntrySize) % 4 != 0) {
		error = "This is not a DCI save file.";
		return false;
	}
	std::array<u8, 32> entry;
	std::memcpy(entry.data(), dci.data(), EntrySize);
	std::vector<u8> data(dci.size() - EntrySize);
	for (size_t i = 0; i < data.size(); i += 4)
		for (int j = 0; j < 4; j++)
			data[i + j] = dci[EntrySize + i + 3 - j];
	return addFile(image, entry, data, replace, error);
}

bool deleteFile(Image& image, const std::string& name, std::string& error)
{
	Layout l;
	u32 index;
	if (!layout(image, l) || !findFile(image, l, name, index)) {
		error = "There is no save named " + name + " on this card.";
		return false;
	}
	return removeAt(image, l, index);
}

bool copyFile(const Image& from, const File& file, Image& to, bool replace, std::string& error)
{
	if (file.copyProtected) {
		error = "This save is copy-protected by its game.";
		return false;
	}
	std::vector<u8> data = fileData(from, file);
	if (data.empty()) {
		error = "The save's blocks are damaged.";
		return false;
	}
	return addFile(to, file.entry, data, replace, error);
}

std::array<u8, 32 * 32 * 4> iconRgba(const File& file, int frame)
{
	std::array<u8, 32 * 32 * 4> out {};
	if (file.iconCount == 0)
		return out;
	frame = std::clamp(frame, 0, file.iconCount - 1);
	const u8 *bits = file.icons.data() + frame * 512;
	for (int i = 0; i < 32 * 32; i++)
	{
		const u8 b = bits[i / 2];
		const u16 c = file.palette[(i & 1) ? (b & 15) : (b >> 4)];
		out[i * 4 + 0] = ((c >> 8) & 15) * 17;
		out[i * 4 + 1] = ((c >> 4) & 15) * 17;
		out[i * 4 + 2] = (c & 15) * 17;
		out[i * 4 + 3] = ((c >> 12) & 15) * 17;
	}
	return out;
}

}
