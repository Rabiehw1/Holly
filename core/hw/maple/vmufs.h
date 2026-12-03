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
// Reading and changing the file system of a VMU (memory card) image, as
// stored in Holly's vmu_save_*.bin files: 128 KiB, 256 blocks of 512 bytes,
// in the VMU's own byte order.
//
// Sources: Marcus Comstedt, "VMS flash memory layout" and "VMS file header"
// (mc.pp.se/dc/vms/flashmem.html, fileheader.html); the DCI layout (a 32-byte
// directory entry, then the file's blocks with every 4 bytes reversed) as
// documented by the same author and dcemulation.org ("All about VMU").
#pragma once
#include "types.h"
#include <array>
#include <string>
#include <vector>

namespace vmufs
{

constexpr u32 BlockSize = 512;
constexpr u32 BlockCount = 256;
constexpr u32 ImageSize = BlockSize * BlockCount;
using Image = std::array<u8, ImageSize>;

enum FileType : u8 {
	None = 0x00,
	Data = 0x33,
	Game = 0xCC,
};

struct File
{
	int dirIndex = -1;          // slot in the directory
	std::array<u8, 32> entry {};// the directory entry as stored
	std::string name;           // file name, trailing spaces removed
	FileType type = None;
	bool copyProtected = false;
	u16 firstBlock = 0;
	u16 sizeBlocks = 0;
	u16 headerOffset = 0;       // in blocks
	std::string created;        // "YYYY-MM-DD HH:MM", empty if not valid
	// From the file's VMS header, if it has one
	std::string vmsDescription; // shown on the VMU
	std::string dcDescription;  // shown by the Dreamcast
	std::string appId;
	int iconCount = 0;
	int animationSpeed = 0;
	std::array<u16, 16> palette {};
	std::vector<u8> icons;      // iconCount * 512 bytes, 4 bits per pixel
};

struct Card
{
	bool formatted = false;
	int userBlocks = 0;
	int freeBlocks = 0;
	std::vector<File> files;
};

// A freshly formatted, empty card.
bool blankImage(Image& image);

// Reads the root block, the directory and each file's header.
Card read(const Image& image);
bool isFormatted(const Image& image);

// The file's data, all its blocks in order. Empty if its block chain is broken.
std::vector<u8> fileData(const Image& image, const File& file);
// The file as a DCI.
std::vector<u8> exportDci(const Image& image, const File& file);

// Adds a file described by a directory entry and its data (sizeBlocks * 512
// bytes) to the card. Fails with a message if the name is taken (unless
// replace is set), there isn't room, or a game file can't be placed at block 0.
bool addFile(Image& image, const std::array<u8, 32>& entry, const std::vector<u8>& data, bool replace, std::string& error);
// Adds the file in a DCI.
bool importDci(Image& image, const std::vector<u8>& dci, bool replace, std::string& error);
// Removes a file and frees its blocks.
bool deleteFile(Image& image, const std::string& name, std::string& error);
// Copies a file from one card to another.
bool copyFile(const Image& from, const File& file, Image& to, bool replace, std::string& error);

// A 32x32 RGBA image of one icon frame.
std::array<u8, 32 * 32 * 4> iconRgba(const File& file, int frame);

// Text from a VMU header field, with Shift-JIS bytes left out and spaces trimmed.
std::string headerText(const u8 *p, size_t len);

}
