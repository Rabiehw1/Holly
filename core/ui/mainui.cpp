/*
	Copyright 2020 flyinghead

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

#include "mainui.h"
#include "power-on.h"
#include <algorithm>
#include "hw/pvr/Renderer_if.h"
#include "gui.h"
#include "oslib/oslib.h"
#include "wsi/context.h"
#include "cfg/option.h"
#include "../arcadia_tv.h"
#include "emulator.h"
#include "imgui_driver.h"
#include "profiler/fc_profiler.h"
#include "oslib/i18n.h"

#ifdef TEST_AUTOMATION
#include "input/gamepad_device.h"
#include "rend/TexCache.h"
#endif

#include <chrono>
#include <thread>

static bool mainui_enabled;
u32 MainFrameCount;
static bool forceReinit;

bool mainui_rend_frame()
{
	FC_PROFILE_SCOPE;

	os_DoEvents();
	os_UpdateInputState();

#ifdef HOLLY_POWER_ON
	static bool pausedForOpening = false;
	if (power_on_active()) {
		if (!power_on_tick(int(config::AudioVolume.dbPower() * 100))) {
			if (imguiDriver) imguiDriver->deleteTexture("arcadia-power-on");
			const bool resume = pausedForOpening && mainui_enabled && !gui_is_open();
			pausedForOpening = false;
			if (resume) {
				// The guest can leave its first loading screen unchanged for
				// seconds. Present that framebuffer without the overlay before
				// waiting for another guest draw or swap.
				if (imguiDriver) gui_display_opening();
				emu.start();
				return imguiDriver != nullptr;
			}
		} else if (pausedForOpening) {
			gui_display_opening();
			std::this_thread::sleep_for(std::chrono::milliseconds(3));
			return true;
		}
	}
#endif

	// Loading is cancellable through the regular menu key. Never send that
	// key on disconnect, and never dismiss a menu already on screen.
	if (arcadia_tv::active()) {
		bool ready = gui_state != GuiState::Loading && (gui_is_open() || emu.running());
#ifdef HOLLY_POWER_ON
		ready = ready && !power_on_active();
#endif
		if (arcadia_tv::take_pause(ready) && !gui_is_open())
			gui_open_settings();
	}

	if (gui_is_open())
	{
		try {
			gui_display_ui();
		} catch (const HollyException& e) {
			// Assume this is a graphics API issue
			forceReinit = true;
			return false;
		}
#ifndef TARGET_IPHONE
		std::this_thread::sleep_for(std::chrono::milliseconds(16));
#endif
	}
	else
	{
		try {
			if (!emu.render()) {
#ifdef HOLLY_POWER_ON
				// Disc loading sometimes produces no guest swaps. Keep
				// presenting the movie on its own clock in that case.
				if (power_on_active() && imguiDriver && emu.running()) {
					gui_display_opening();
					return true;
				}
#endif
				return false;
			}
#ifdef HOLLY_POWER_ON
			if (power_on_active() && renderer && emu.running()) {
				std::vector<u8> pixels;
				int w = 320, h = 0;
				if (renderer->GetLastFrame(pixels, w, h) &&
				    std::any_of(pixels.begin(), pixels.end(), [](u8 p) { return p > 3; })) {
					emu.stop();
					INFO_LOG(RENDERER, "Power On held first visible guest frame");
					pausedForOpening = true;
				}
			}
#endif
			if (config::ProfilerEnabled && config::ProfilerDrawToGUI)
				gui_display_profiler();
		} catch (const RendererException& e) {
			gui_error(i18n::Ts("Renderer error:") + "\n" + e.what() + "\n\n"
					+ i18n::Ts("The game has been paused but it is recommended to restart Holly"));
			rend_term_renderer();
			if (!rend_init_renderer())
				ERROR_LOG(RENDERER, "Renderer re-initialization failed");
			gui_open_settings();
			return false;
		} catch (const HollyException& e) {
			gui_stop_game(e.what());
			return false;
		}
	}
	MainFrameCount++;

	return true;
}

void mainui_init()
{
	if (!rend_init_renderer()) {
		ERROR_LOG(RENDERER, "Renderer initialization failed");
		gui_error(i18n::T("Renderer initialization failed.\nPlease select a different graphics API"));
	}
}

void mainui_term()
{
	rend_term_renderer();
}

#ifdef TEST_AUTOMATION
static void captureReplayFrame()
{
	ReplayCapture request = replayCapture.exchange(ReplayCapture::None);
	if (request == ReplayCapture::None)
		return;

	std::vector<u8> pixels;
	int width = 640;
	int height = 0;
	bool finalFrame = request == ReplayCapture::Final;
	if (renderer == nullptr || !renderer->GetLastFrame(pixels, width, height) || pixels.empty()
			|| !dump_screenshot(pixels.data(), width, height, finalFrame))
	{
		// A final request can arrive while the render thread handles a checkpoint.
		ReplayCapture pending = ReplayCapture::None;
		replayCapture.compare_exchange_strong(pending, request);
		return;
	}
	if (finalFrame)
		dc_exit();
}
#endif

void mainui_loop(bool forceStart)
{
	ThreadName _("Holly-rend");
	if (forceStart)
		mainui_enabled = true;
	mainui_init();
	RenderType currentRenderer = config::RendererType;

	while (mainui_enabled)
	{
		fc_profiler::startThread("main");

		if (mainui_rend_frame() && imguiDriver != nullptr)
		{
			try {
				imguiDriver->present();
			} catch (const HollyException& e) {
				forceReinit = true;
			}
		}

#ifdef TEST_AUTOMATION
		captureReplayFrame();
		if (!mainui_enabled)
			break;
#endif

		if (imguiDriver == nullptr)
			forceReinit = true;

		if (config::RendererType != currentRenderer || forceReinit)
		{
			mainui_term();
			int prevApi = isOpenGL(currentRenderer) ? 0 : isVulkan(currentRenderer) ? 1 : currentRenderer == RenderType::DirectX9 ? 2 : 3;
			int newApi = isOpenGL(config::RendererType) ? 0 : isVulkan(config::RendererType) ? 1 : config::RendererType == RenderType::DirectX9 ? 2 : 3;
			if (newApi != prevApi || forceReinit)
			{
				try {
					switchRenderApi();
				} catch (const HollyException& e) {
					ERROR_LOG(RENDERER, "switchRenderApi failed: %s", e.what());
					if (prevApi == newApi)
						// fatal
						throw;
					// try to go back to the previous API
					config::RendererType = currentRenderer;
					try {
						switchRenderApi();
					} catch (const HollyException& e) {
						ERROR_LOG(RENDERER, "Falling back to previous renderer also failed: %s", e.what());
						// fatal
						throw;
					}
				}
			}
			mainui_init();
			forceReinit = false;
			currentRenderer = config::RendererType;
		}

		fc_profiler::endThread(config::ProfilerFrameWarningTime);
	}

	power_on_cancel();
	mainui_term();
}

void mainui_start()
{
	mainui_enabled = true;
}

void mainui_stop()
{
	mainui_enabled = false;
}

void mainui_reinit()
{
	forceReinit = true;
}
