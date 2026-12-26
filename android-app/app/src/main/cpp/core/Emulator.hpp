#pragma once
#include "Config.hpp"

#include <string>
#include <vector>
#include <map>
#include <cstdint>
#include <lua.hpp>
#include "Data/HardwareId.hpp"
#include "Data/ModelInfo.hpp"
#include "Data/SpriteInfo.hpp"

namespace casioemu
{
	class Chipset;

	class Emulator
	{
		std::string model_path;
		bool paused;
		unsigned int timer_interval;

		struct Cycles
		{
			void Setup(uint64_t cycles_per_second, unsigned int timer_interval);
			void Reset();
			uint64_t GetDelta(unsigned int elapsed_ms);
			uint64_t ticks_now, cycles_emulated, cycles_per_second;
			unsigned int timer_interval;
		} cycles;

		void SetupLuaAPI();
		void LoadModelDefinition();
		void SetupInternals();

	public:
		Emulator(const std::string &_model_path);
		~Emulator();

		bool pause_on_mem_error;
		std::map<std::string, std::string> argv_map;

		lua_State *lua_state;
		int lua_model_ref, lua_pre_tick_ref, lua_post_tick_ref;
		HardwareId hardware_id;

		Chipset &chipset;

		std::vector<uint32_t> background;
		std::vector<uint32_t> framebuffer;
		int bg_width, bg_height;
		int fb_width, fb_height;
		SpriteInfo interface_background;

		std::vector<uint32_t> lcd_bitmap;
		int lcd_bitmap_w = 0, lcd_bitmap_h = 0;
		int lcd_rect[4] = {0, 0, 0, 0};
		bool lcd_bg_transparent = true;

		void Tick();
		void Step(unsigned int elapsed_ms);
		void TouchPress(int x, int y);
		void TouchRelease();
		void TouchUpdate(const int *coords, int count);
		void CompositeFrame();

		bool GetPaused();
		void SetPaused(bool _paused);
		void HandleMemoryError();
		unsigned int GetCyclesPerSecond();

		ModelInfo GetModelInfo(std::string key);
		std::string GetModelFilePath(std::string relative_path);
	};
}
