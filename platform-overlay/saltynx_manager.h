#pragma once

#ifdef SALTYNX_ENABLED

#include "core/error/error_list.h"
#include "core/error/error_macros.h"

#include <cstdint>

class SaltyNXManager {
public:
	enum GraphicsAPI : uint8_t {
		API_UNKNOWN = 0,
		API_NVN = 1,
		API_EGL = 2,
		API_VULKAN = 3,
	};

	static SaltyNXManager *get_singleton();

	Error initialize();

	void set_resolution(uint32_t p_width, uint32_t p_height);
	void on_frame(GraphicsAPI p_api);
	void on_frame_count(GraphicsAPI p_api, uint32_t p_count);

	SaltyNXManager();
	~SaltyNXManager();
};

#endif // SALTYNX_ENABLED
