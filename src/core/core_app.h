#pragma once

#include "world.h"
#include "asset/asset_manager.h"
#include "sample_window.h"

#include <string>
#include <cstdint>
#include <chrono>

namespace RGL
{

struct GPUInfo
{
	std::string description;
	std::string driver_version;
};

struct GPUStats
{
	uint64_t total_memory;
	uint64_t free_memory;
};

class CoreApp
{
public:
	CoreApp();

	CoreApp(const CoreApp&)              = delete;
	CoreApp& operator = (const CoreApp&) = delete;

	virtual void parse_arguments(const std::vector<std::string_view> args) {}

	virtual void init(unsigned int width, unsigned int height, const std::string & title, double framerate = 60.0) final;

	virtual void init_app()                = 0;
	virtual void input()                   = 0;
	virtual void update(std::chrono::nanoseconds delta_time) = 0;
	virtual void render()                  = 0;
	virtual void render_gui();

	uint32_t get_fps() const;

	virtual int run();
	virtual void stop();

	inline AssetManager &assets() { return AssetManager::the(); }

	bool take_screenshot(const std::string & filename);

	GPUInfo gpu_info() const;
	GPUStats gpu_stats() const;

protected:
	inline World &world() { return _world; };

protected:
	double   m_frame_time;

private:
	int run_app();

private:
	World _world;
	uint32_t _fps;
	bool     _is_running;
	SampleWindow<std::chrono::microseconds, 150> _render_time;
};

} // RGL
