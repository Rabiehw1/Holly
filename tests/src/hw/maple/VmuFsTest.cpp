#include "gtest/gtest.h"
#include "hw/maple/vmufs.h"
#include <cstring>

namespace {

// A directory entry for a data or game file
std::array<u8, 32> makeEntry(const char *name, u8 type, u16 blocks, u16 headerOffset = 0)
{
	std::array<u8, 32> e {};
	e[0] = type;
	std::memset(&e[4], ' ', 12);
	std::memcpy(&e[4], name, std::min<size_t>(strlen(name), 12));
	// 2000-06-27 19:00:00, a Tuesday
	const u8 time[8] = { 0x20, 0x00, 0x06, 0x27, 0x19, 0x00, 0x00, 0x01 };
	std::memcpy(&e[0x10], time, 8);
	e[0x18] = blocks & 0xff;
	e[0x19] = blocks >> 8;
	e[0x1a] = headerOffset & 0xff;
	return e;
}

// File data with a VMS header (one icon) at the start of the given block
std::vector<u8> makeData(u16 blocks, const char *desc, u16 headerBlock = 0, u8 fill = 0x5a)
{
	std::vector<u8> d(blocks * 512, fill);
	u8 *h = d.data() + headerBlock * 512;
	std::memset(h, ' ', 0x30);
	std::memcpy(h, "VMS DESC", 8);
	std::memcpy(h + 0x10, desc, strlen(desc));
	std::memset(h + 0x30, 0, 0x50);
	std::memcpy(h + 0x30, "HOLLYTEST", 9);
	if (d.size() - headerBlock * 512 >= 0x80 + 512)
	{
		h[0x40] = 1;					// one icon
		h[0x60] = 0x00; h[0x61] = 0xF0;	// palette 0: opaque black
		h[0x62] = 0x00; h[0x63] = 0xFF;	// palette 1: opaque red
		std::memset(h + 0x80, 0x01, 512);	// pixels 0,1,0,1...
	}
	return d;
}

class VmuFsTest : public ::testing::Test
{
protected:
	void SetUp() override {
		ASSERT_TRUE(vmufs::blankImage(card));
	}
	vmufs::Image card;
};

TEST_F(VmuFsTest, BlankCard)
{
	vmufs::Card c = vmufs::read(card);
	ASSERT_TRUE(c.formatted);
	ASSERT_EQ(200, c.userBlocks);
	ASSERT_EQ(200, c.freeBlocks);
	ASSERT_TRUE(c.files.empty());
}

TEST_F(VmuFsTest, UnformattedCard)
{
	vmufs::Image empty {};
	ASSERT_FALSE(vmufs::read(empty).formatted);
	std::string error;
	ASSERT_FALSE(vmufs::addFile(empty, makeEntry("A", vmufs::Data, 1), makeData(1, "x"), false, error));
}

TEST_F(VmuFsTest, AddDataFile)
{
	std::string error;
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("SONICADV_SYS", vmufs::Data, 3), makeData(3, "Sonic Adventure"), false, error)) << error;
	vmufs::Card c = vmufs::read(card);
	ASSERT_EQ(197, c.freeBlocks);
	ASSERT_EQ(1u, c.files.size());
	const vmufs::File& f = c.files[0];
	ASSERT_EQ("SONICADV_SYS", f.name);
	ASSERT_EQ(vmufs::Data, f.type);
	ASSERT_EQ(3, f.sizeBlocks);
	ASSERT_EQ(199, f.firstBlock);	// data files go at the top, downward
	ASSERT_EQ("Sonic Adventure", f.dcDescription);
	ASSERT_EQ("VMS DESC", f.vmsDescription);
	ASSERT_EQ("HOLLYTEST", f.appId);
	ASSERT_EQ("2000-06-27 19:00", f.created);
	ASSERT_EQ(1, f.iconCount);
	auto rgba = vmufs::iconRgba(f, 0);
	ASSERT_EQ(0, rgba[0]); ASSERT_EQ(255, rgba[3]);		// pixel 0: black
	ASSERT_EQ(255, rgba[4]); ASSERT_EQ(0, rgba[5]); ASSERT_EQ(255, rgba[7]);	// pixel 1: red
	ASSERT_EQ(makeData(3, "Sonic Adventure"), vmufs::fileData(card, f));
}

TEST_F(VmuFsTest, NameTaken)
{
	std::string error;
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("SAVE", vmufs::Data, 1), makeData(1, "one"), false, error));
	ASSERT_FALSE(vmufs::addFile(card, makeEntry("SAVE", vmufs::Data, 2), makeData(2, "two"), false, error));
	ASSERT_NE(std::string::npos, error.find("already"));
	// Replacing frees the old blocks first
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("SAVE", vmufs::Data, 2), makeData(2, "two"), true, error)) << error;
	vmufs::Card c = vmufs::read(card);
	ASSERT_EQ(1u, c.files.size());
	ASSERT_EQ("two", c.files[0].dcDescription);
	ASSERT_EQ(198, c.freeBlocks);
}

TEST_F(VmuFsTest, Full)
{
	std::string error;
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("BIG", vmufs::Data, 150), makeData(150, "big"), false, error));
	vmufs::Image before = card;
	ASSERT_FALSE(vmufs::addFile(card, makeEntry("BIG2", vmufs::Data, 60), makeData(60, "big2"), false, error));
	ASSERT_NE(std::string::npos, error.find("Not enough"));
	ASSERT_EQ(before, card);	// unchanged on failure
}

TEST_F(VmuFsTest, GameFile)
{
	std::string error;
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("CHAO", vmufs::Game, 10, 1), makeData(10, "Chao Adventure", 1), false, error)) << error;
	vmufs::Card c = vmufs::read(card);
	ASSERT_EQ(0, c.files[0].firstBlock);	// games sit at block 0
	ASSERT_EQ("Chao Adventure", c.files[0].dcDescription);
	// Only one game per card
	ASSERT_FALSE(vmufs::addFile(card, makeEntry("CHAO2", vmufs::Game, 4, 1), makeData(4, "x", 1), false, error));
}

TEST_F(VmuFsTest, DeleteFreesBlocks)
{
	std::string error;
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("A", vmufs::Data, 5), makeData(5, "a"), false, error));
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("B", vmufs::Data, 7), makeData(7, "b"), false, error));
	ASSERT_TRUE(vmufs::deleteFile(card, "A", error));
	vmufs::Card c = vmufs::read(card);
	ASSERT_EQ(193, c.freeBlocks);
	ASSERT_EQ(1u, c.files.size());
	ASSERT_EQ("B", c.files[0].name);
	ASSERT_FALSE(vmufs::deleteFile(card, "A", error));
}

TEST_F(VmuFsTest, DciRoundTrip)
{
	std::string error;
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("RE_CODE", vmufs::Data, 4), makeData(4, "Resident Evil"), false, error));
	vmufs::Card c = vmufs::read(card);
	std::vector<u8> dci = vmufs::exportDci(card, c.files[0]);
	ASSERT_EQ(32u + 4 * 512, dci.size());
	// The directory entry is stored as is, the data with each 4 bytes reversed
	ASSERT_EQ(vmufs::Data, dci[0]);
	std::vector<u8> data = vmufs::fileData(card, c.files[0]);
	ASSERT_EQ(data[3], dci[32]);
	ASSERT_EQ(data[0], dci[35]);

	vmufs::Image other;
	ASSERT_TRUE(vmufs::blankImage(other));
	ASSERT_TRUE(vmufs::importDci(other, dci, false, error)) << error;
	vmufs::Card c2 = vmufs::read(other);
	ASSERT_EQ(1u, c2.files.size());
	ASSERT_EQ("RE_CODE", c2.files[0].name);
	ASSERT_EQ(data, vmufs::fileData(other, c2.files[0]));
}

TEST_F(VmuFsTest, CopyBetweenCards)
{
	std::string error;
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("SAVE", vmufs::Data, 2), makeData(2, "save"), false, error));
	vmufs::Image other;
	ASSERT_TRUE(vmufs::blankImage(other));
	vmufs::Card c = vmufs::read(card);
	ASSERT_TRUE(vmufs::copyFile(card, c.files[0], other, false, error)) << error;
	ASSERT_EQ(1u, vmufs::read(other).files.size());

	// Copy-protected saves stay put
	std::array<u8, 32> e = makeEntry("LOCKED", vmufs::Data, 1);
	e[1] = 0xff;
	ASSERT_TRUE(vmufs::addFile(card, e, makeData(1, "locked"), false, error));
	c = vmufs::read(card);
	for (const vmufs::File& f : c.files)
	{
		if (f.name == "LOCKED") {
			ASSERT_FALSE(vmufs::copyFile(card, f, other, false, error));
		}
	}
}

TEST_F(VmuFsTest, BrokenChain)
{
	std::string error;
	ASSERT_TRUE(vmufs::addFile(card, makeEntry("A", vmufs::Data, 3), makeData(3, "a"), false, error));
	// Point block 199's chain at itself
	u8 *fat = card.data() + 254 * 512;
	fat[199 * 2] = 199;
	fat[199 * 2 + 1] = 0;
	vmufs::Card c = vmufs::read(card);
	ASSERT_EQ(1u, c.files.size());
	ASSERT_TRUE(vmufs::fileData(card, c.files[0]).empty());
	ASSERT_TRUE(vmufs::exportDci(card, c.files[0]).empty());
}

TEST_F(VmuFsTest, ShiftJisText)
{
	const u8 text[] = { 'A', 0x82, 0xa0, 'B', ' ', ' ' };
	ASSERT_EQ("AB", vmufs::headerText(text, sizeof(text)));
}

}
