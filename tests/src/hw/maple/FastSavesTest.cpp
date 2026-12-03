// Fast saves: a game moving save data to or from a VMU runs fast-forwarded.
#include "gtest/gtest.h"
#include "types.h"
#include "cfg/option.h"
#include "hw/maple/maple_devs.h"
#include "hw/maple/maple_cfg.h"
#include "hw/sh4/sh4_sched.h"
#include "hw/mem/addrspace.h"
#include "emulator.h"
#include <vector>

namespace {

class FastSavesTest : public ::testing::Test
{
protected:
	void SetUp() override
	{
		// The CPU state holds emulated time; set it up as the CPU tests do.
		if (!addrspace::reserve())
			die("addrspace::reserve failed");
		emu.init();
		settings.input.fastForwardMode = false;
		settings.input.saveTurboUntil = 0;
		config::FastSaves.set(true);
		vmu = maple_Create(MDT_SegaVMU);
	}
	void TearDown() override
	{
		config::FastSaves.reset();
		settings.input.saveTurboUntil = 0;
	}

	// Sends a block command the way a game does: function, location, 128 bytes.
	u32 send(u32 command, u32 function)
	{
		std::vector<u32> in(2 + 128 / 4, 0);
		in[0] = function;
		in[1] = 0;  // block 0, phase 0
		u32 outLen = 0;
		std::vector<u32> out(256);
		auto* base = static_cast<maple_base*>(vmu.get());
		return base->Dma(command, in.data(), (u32)in.size() * 4, out.data(), outLen);
	}

	std::shared_ptr<maple_device> vmu;
};

TEST_F(FastSavesTest, IdleRunsAtNormalSpeed)
{
	EXPECT_FALSE(fastForwarding());
}

TEST_F(FastSavesTest, SaveDataWriteFastForwards)
{
	EXPECT_EQ(MDRS_DeviceReply, send(MDCF_BlockWrite, MFID_1_Storage));
	EXPECT_TRUE(fastForwarding());
}

TEST_F(FastSavesTest, SaveDataReadFastForwards)
{
	send(MDCF_BlockRead, MFID_1_Storage);
	EXPECT_TRUE(fastForwarding());
}

TEST_F(FastSavesTest, ReadingTheClockDoesNot)
{
	std::vector<u32> in{ MFID_3_Clock, 0 };
	u32 outLen = 0;
	std::vector<u32> out(64);
	static_cast<maple_base*>(vmu.get())->Dma(MDCF_BlockRead, in.data(), 8, out.data(), outLen);
	EXPECT_FALSE(fastForwarding());
}

TEST_F(FastSavesTest, SettingOff)
{
	config::FastSaves.set(false);
	send(MDCF_BlockWrite, MFID_1_Storage);
	EXPECT_FALSE(fastForwarding());
}

TEST_F(FastSavesTest, EndsAfterHalfASecond)
{
	send(MDCF_BlockWrite, MFID_1_Storage);
	// The window is half a second of emulated time from the write.
	EXPECT_EQ(settings.input.saveTurboUntil, sh4_sched_now64() + SH4_MAIN_CLOCK / 2);
	settings.input.saveTurboUntil = sh4_sched_now64();  // as if that time had passed
	EXPECT_FALSE(fastForwarding());
}

TEST_F(FastSavesTest, UserFastForwardStillWorks)
{
	settings.input.fastForwardMode = true;
	EXPECT_TRUE(fastForwarding());
}

}
