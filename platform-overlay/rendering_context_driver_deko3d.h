#pragma once

#ifdef DEKO3D_ENABLED

#include "switch_wrap.h"

#include "servers/rendering/rendering_context_driver.h"
#include "servers/rendering/rendering_device_driver.h"

#include <deko3d.hpp>

class RenderingContextDriverDeko3D : public RenderingContextDriver {
protected:
	dk::UniqueDevice dk_device;
	Device device;

public:
	struct WindowPlatformData {
		NWindow *nwindow = nullptr;
	};

	struct Surface {
		NWindow *nwindow = nullptr;
		dk::UniqueSwapchain swapchain;
		uint32_t width = 1280;
		uint32_t height = 720;
		DisplayServerEnums::VSyncMode vsync_mode = DisplayServerEnums::VSYNC_ENABLED;
		bool needs_resize = false;
	};

	Error initialize() final override;
	const Device &device_get(uint32_t p_device_index) const final override;
	uint32_t device_get_count() const final override;
	bool device_supports_present(uint32_t p_device_index, SurfaceID p_surface) const final override { return true; }

	RenderingDeviceDriver *driver_create() final override;
	void driver_free(RenderingDeviceDriver *p_driver) final override;

	SurfaceID surface_create(const void *p_platform_data) final override;
	void surface_set_size(SurfaceID p_surface, uint32_t p_width, uint32_t p_height) final override;
	void surface_set_vsync_mode(SurfaceID p_surface, DisplayServerEnums::VSyncMode p_vsync_mode) final override;
	DisplayServerEnums::VSyncMode surface_get_vsync_mode(SurfaceID p_surface) const final override;
	uint32_t surface_get_width(SurfaceID p_surface) const final override;
	uint32_t surface_get_height(SurfaceID p_surface) const final override;
	void surface_set_needs_resize(SurfaceID p_surface, bool p_needs_resize) final override;
	bool surface_get_needs_resize(SurfaceID p_surface) const final override;
	void surface_destroy(SurfaceID p_surface) final override;

	void surface_set_hdr_output_enabled(SurfaceID p_surface, bool p_enabled) final override {}
	bool surface_get_hdr_output_enabled(SurfaceID p_surface) const final override { return false; }
	void surface_set_hdr_output_reference_luminance(SurfaceID p_surface, float p_reference_luminance) final override {}
	float surface_get_hdr_output_reference_luminance(SurfaceID p_surface) const final override { return 100.0f; }
	void surface_set_hdr_output_max_luminance(SurfaceID p_surface, float p_max_luminance) final override {}
	float surface_get_hdr_output_max_luminance(SurfaceID p_surface) const final override { return 100.0f; }
	void surface_set_hdr_output_linear_luminance_scale(SurfaceID p_surface, float p_linear_luminance_scale) final override {}
	float surface_get_hdr_output_linear_luminance_scale(SurfaceID p_surface) const final override { return 100.0f; }
	float surface_get_hdr_output_max_value(SurfaceID p_surface) const final override { return 1.0f; }

	bool is_debug_utils_enabled() const final override { return false; }

	dk::Device get_dk_device() const { return dk_device; }

	RenderingContextDriverDeko3D();
	~RenderingContextDriverDeko3D() override;
};

#endif // DEKO3D_ENABLED
