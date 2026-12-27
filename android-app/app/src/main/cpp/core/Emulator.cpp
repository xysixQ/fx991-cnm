#include "Emulator.hpp"

#include "Chipset/Chipset.hpp"
#include "Logger.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include "third_party/stb_image.h"

#include <fstream>
#include <cstring>
#include <algorithm>

namespace casioemu
{
	Emulator::Emulator(const std::string &_model_path) : model_path(_model_path), chipset(*new Chipset(*this))
	{
		paused = false;
		pause_on_mem_error = false;
		argv_map["model"] = _model_path;

		lua_state = luaL_newstate();
		luaL_openlibs(lua_state);

		SetupLuaAPI();
		LoadModelDefinition();

		int hardware_id = GetModelInfo("hardware_id");
		if (hardware_id != HW_ES_PLUS && hardware_id != HW_CLASSWIZ && hardware_id != HW_CLASSWIZ_II)
			PANIC("Unknown hardware id %d\n", hardware_id);
		this->hardware_id = (HardwareId)hardware_id;

		unsigned int cycles_per_second = hardware_id == HW_ES_PLUS ? 128 * 1024 : hardware_id == HW_CLASSWIZ ? 1024 * 1024 * 2 : 2048 * 1024;
		timer_interval = hardware_id == HW_CLASSWIZ_II ? 10 : 20;

		cycles.Setup(cycles_per_second, timer_interval);
		chipset.Setup();

		interface_background = GetModelInfo("rsd_interface");
		if (interface_background.dest.x != 0 || interface_background.dest.y != 0)
			PANIC("rsd_interface must have dest x and y coordinate zero\n");
		fb_width = interface_background.dest.w;
		fb_height = interface_background.dest.h;

		std::string image_path = GetModelFilePath(std::string(GetModelInfo("interface_image_path")));
		int img_w, img_h, channels;
		stbi_uc *pixels = stbi_load(image_path.c_str(), &img_w, &img_h, &channels, 4);
		if (!pixels)
			PANIC("stbi_load failed: %s\n", image_path.c_str());
		bg_width = img_w;
		bg_height = img_h;
		background.resize((size_t)img_w * img_h);
		for (int i = 0; i < img_w * img_h; ++i)
		{
			int r = pixels[i * 4 + 0];
			int g = pixels[i * 4 + 1];
			int b = pixels[i * 4 + 2];
			int a = pixels[i * 4 + 3];
			background[i] = ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
		}
		stbi_image_free(pixels);

		framebuffer.resize((size_t)fb_width * fb_height);

		SetupInternals();
		cycles.Reset();

		chipset.Reset();
	}

	Emulator::~Emulator()
	{
		luaL_unref(lua_state, LUA_REGISTRYINDEX, lua_model_ref);
		lua_close(lua_state);
		delete &chipset;
	}

	void Emulator::CompositeFrame()
	{
		for (int i = 0; i < fb_width * fb_height; ++i)
			framebuffer[i] = 0x00000000u;

		for (int ty = 0; ty < fb_height; ++ty)
		{
			int sy = interface_background.src.y + ty * interface_background.src.h / fb_height;
			for (int tx = 0; tx < fb_width; ++tx)
			{
				int sx = interface_background.src.x + tx * interface_background.src.w / fb_width;
				uint32_t sp = background[sy * bg_width + sx];
				int sa = (sp >> 24) & 0xFF;
				if (sa == 0)
					continue;
				int sr = sp & 0xFF;
				int sg = (sp >> 8) & 0xFF;
				int sb = (sp >> 16) & 0xFF;
				uint32_t &dp = framebuffer[ty * fb_width + tx];
				if (sa == 255)
				{
					dp = 0xFF000000u | ((uint32_t)sb << 16) | ((uint32_t)sg << 8) | (uint32_t)sr;
				}
				else
				{
					int dr = dp & 0xFF;
					int dg = (dp >> 8) & 0xFF;
					int db = (dp >> 16) & 0xFF;
					dr = (sr * sa + dr * (255 - sa)) / 255;
					dg = (sg * sa + dg * (255 - sa)) / 255;
					db = (sb * sa + db * (255 - sa)) / 255;
					dp = 0xFF000000u | ((uint32_t)db << 16) | ((uint32_t)dg << 8) | (uint32_t)dr;
				}
			}
		}
		chipset.Frame();
		chipset.ComposeOverlay(framebuffer.data(), fb_width);
	}

	void Emulator::Step(unsigned int elapsed_ms)
	{
		uint64_t cycles_to_emulate = cycles.GetDelta(elapsed_ms);
		for (uint64_t ix = 0; ix != cycles_to_emulate; ++ix)
			if (!paused)
				Tick();

		if (chipset.GetRequireFrame())
			CompositeFrame();
	}

	void Emulator::Tick()
	{
		if (lua_pre_tick_ref != LUA_REFNIL)
		{
			lua_geti(lua_state, LUA_REGISTRYINDEX, lua_pre_tick_ref);
			if (lua_pcall(lua_state, 0, 0, 0) != LUA_OK)
			{
				logger::Info("pre-tick hook failed: %s\n", lua_tostring(lua_state, -1));
				lua_pop(lua_state, 1);
				luaL_unref(lua_state, LUA_REGISTRYINDEX, lua_pre_tick_ref);
				lua_pre_tick_ref = LUA_REFNIL;
			}
		}

		chipset.Tick();

		if (lua_post_tick_ref != LUA_REFNIL)
		{
			lua_geti(lua_state, LUA_REGISTRYINDEX, lua_post_tick_ref);
			if (lua_pcall(lua_state, 0, 0, 0) != LUA_OK)
			{
				logger::Info("post-tick hook failed: %s\n", lua_tostring(lua_state, -1));
				lua_pop(lua_state, 1);
				luaL_unref(lua_state, LUA_REGISTRYINDEX, lua_post_tick_ref);
				lua_post_tick_ref = LUA_REFNIL;
			}
		}
	}

	void Emulator::TouchPress(int x, int y)
	{
		chipset.TouchPress(x, y);
	}

	void Emulator::TouchRelease()
	{
		chipset.TouchRelease();
	}

	bool Emulator::TouchUpdate(const int *coords, int count)
	{
		return chipset.TouchUpdate(coords, count);
	}

	bool Emulator::GetPaused()
	{
		return paused;
	}

	void Emulator::SetPaused(bool _paused)
	{
		paused = _paused;
	}

	void Emulator::HandleMemoryError()
	{
		if (pause_on_mem_error)
		{
			logger::Info("execution paused due to memory error\n");
			SetPaused(true);
		}
	}

	unsigned int Emulator::GetCyclesPerSecond()
	{
		return cycles.cycles_per_second;
	}

	void Emulator::SetupLuaAPI()
	{
		*(Emulator **)lua_newuserdata(lua_state, sizeof(Emulator *)) = this;
		lua_newtable(lua_state);
		lua_newtable(lua_state);
		lua_pushcfunction(lua_state, [](lua_State *lua_state) {
			Emulator *emu = *(Emulator **)lua_topointer(lua_state, 1);
			emu->Tick();
			return 0;
		});
		lua_setfield(lua_state, -2, "tick");
		lua_pushcfunction(lua_state, [](lua_State *lua_state) {
			Emulator *emu = *(Emulator **)lua_topointer(lua_state, 1);
			emu->SetPaused(true);
			return 0;
		});
		lua_setfield(lua_state, -2, "shutdown");
		lua_pushcfunction(lua_state, [](lua_State *lua_state) {
			Emulator *emu = *(Emulator **)lua_topointer(lua_state, 1);
			emu->SetPaused(lua_toboolean(lua_state, 2));
			return 0;
		});
		lua_setfield(lua_state, -2, "set_paused");
		lua_model_ref = LUA_REFNIL;
		lua_pushcfunction(lua_state, [](lua_State *lua_state) {
			Emulator *emu = *(Emulator **)lua_topointer(lua_state, 1);
			switch (lua_gettop(lua_state))
			{
			case 1:
				lua_geti(lua_state, LUA_REGISTRYINDEX, emu->lua_model_ref);
				return 1;

			case 2:
				if (emu->lua_model_ref != LUA_REFNIL)
					PANIC("emu.model invoked twice\n");
				emu->lua_model_ref = luaL_ref(lua_state, LUA_REGISTRYINDEX);
				return 0;

			default:
				PANIC("Invalid number of arguments (%d)\n", lua_gettop(lua_state));
			}
		});
		lua_setfield(lua_state, -2, "model");
		lua_pre_tick_ref = LUA_REFNIL;
		lua_pushcfunction(lua_state, [](lua_State *lua_state) {
			Emulator *emu = *(Emulator **)lua_topointer(lua_state, 1);
			luaL_unref(lua_state, LUA_REGISTRYINDEX, emu->lua_pre_tick_ref);
			emu->lua_pre_tick_ref = luaL_ref(lua_state, LUA_REGISTRYINDEX);
			return 0;
		});
		lua_setfield(lua_state, -2, "pre_tick");
		lua_post_tick_ref = LUA_REFNIL;
		lua_pushcfunction(lua_state, [](lua_State *lua_state) {
			Emulator *emu = *(Emulator **)lua_topointer(lua_state, 1);
			luaL_unref(lua_state, LUA_REGISTRYINDEX, emu->lua_post_tick_ref);
			emu->lua_post_tick_ref = luaL_ref(lua_state, LUA_REGISTRYINDEX);
			return 0;
		});
		lua_setfield(lua_state, -2, "post_tick");
		lua_setfield(lua_state, -2, "__index");
		lua_pushcfunction(lua_state, [](lua_State *) {
			return 0;
		});
		lua_setfield(lua_state, -2, "__newindex");
		lua_setmetatable(lua_state, -2);
		lua_setglobal(lua_state, "emu");
	}

	void Emulator::SetupInternals()
	{
		chipset.SetupInternals();
	}

	void Emulator::LoadModelDefinition()
	{
		if (luaL_loadfile(lua_state, (model_path + "/model.lua").c_str()) != LUA_OK)
			PANIC("LoadModelDefinition failed: %s\n", lua_tostring(lua_state, -1));

		if (lua_pcall(lua_state, 0, 0, 0) != LUA_OK)
			PANIC("LoadModelDefinition failed: %s\n", lua_tostring(lua_state, -1));

		if (lua_model_ref == LUA_REFNIL)
			PANIC("LoadModelDefinition failed: model failed to call emu.model\n");
	}

	std::string Emulator::GetModelFilePath(std::string relative_path)
	{
		return model_path + "/" + relative_path;
	}

	void Emulator::Cycles::Setup(uint64_t _cycles_per_second, unsigned int _timer_interval)
	{
		ticks_now = 0;
		cycles_emulated = 0;
		cycles_per_second = _cycles_per_second;
		timer_interval = _timer_interval;
	}

	void Emulator::Cycles::Reset()
	{
		ticks_now = 0;
		cycles_emulated = 0;
	}

	uint64_t Emulator::Cycles::GetDelta(unsigned int elapsed_ms)
	{
		ticks_now += elapsed_ms;
		uint64_t cycles_to_have_been_emulated_by_now = ticks_now * cycles_per_second / 1000;
		uint64_t diff = cycles_to_have_been_emulated_by_now - cycles_emulated;
		cycles_emulated = cycles_to_have_been_emulated_by_now;
		return diff;
	}
}
