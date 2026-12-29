#include "rendering_context_driver_deko3d.h"

#ifdef DEKO3D_ENABLED

#include "rendering_device_driver_deko3d.h"

RenderingContextDriverDeko3D::RenderingContextDriverDeko3D() {
	device.name = "NVIDIA Tegra X1 (deko3d)";
	device.vendor = Vendor::VENDOR_NVIDIA;
	device.type = DeviceType::DEVICE_TYPE_INTEGRATED_GPU;
}

RenderingContextDriverDeko3D::~RenderingContextDriverDeko3D() {
}

static void deko3d_debug_callback(void *p_user_data, const char *p_context, DkResult p_result, const char *p_message) {
	print_line(vformat("[deko3d %s] result %d: %s", p_context ? p_context : "?", (int)p_result, p_message ? p_message : ""));
}

Error RenderingContextDriverDeko3D::initialize() {
	dk_device = dk::DeviceMaker{}
	                .setCbDebug(deko3d_debug_callback)
	                .create();
	ERR_FAIL_COND_V_MSG(!dk_device, ERR_CANT_CREATE, "Deko3D: failed create dk::Device.");
	return OK;
}

const RenderingContextDriver::Device &RenderingContextDriverDeko3D::device_get(uint32_t p_device_index) const {
	ERR_FAIL_COND_V(p_device_index != 0, device);
	return device;
}

uint32_t RenderingContextDriverDeko3D::device_get_count() const {
	return 1;
}

RenderingDeviceDriver *RenderingContextDriverDeko3D::driver_create() {
	return memnew(RenderingDeviceDriverDeko3D(this));
}

void RenderingContextDriverDeko3D::driver_free(RenderingDeviceDriver *p_driver) {
	memdelete(p_driver);
}

RenderingContextDriver::SurfaceID RenderingContextDriverDeko3D::surface_create(const void *p_platform_data) {
	const WindowPlatformData *wpd = static_cast<const WindowPlatformData *>(p_platform_data);
	ERR_FAIL_NULL_V(wpd, 0);
	ERR_FAIL_NULL_V(wpd->nwindow, 0);

	Surface *surface = memnew(Surface);
	surface->nwindow = wpd->nwindow;

	u32 w = 1280;
	u32 h = 720;
	nwindowGetDimensions(wpd->nwindow, &w, &h);
	nwindowSetCrop(wpd->nwindow, 0, 0, w, h);

	surface->width = w;
	surface->height = h;
	surface->needs_resize = true;

	return reinterpret_cast<SurfaceID>(surface);
}

void RenderingContextDriverDeko3D::surface_set_size(SurfaceID p_surface, uint32_t p_width, uint32_t p_height) {
	Surface *surface = reinterpret_cast<Surface *>(p_surface);
	ERR_FAIL_NULL(surface);

	if (surface->width != p_width || surface->height != p_height) {
		surface->width = p_width;
		surface->height = p_height;
		if (surface->nwindow) {
			nwindowSetCrop(surface->nwindow, 0, 0, p_width, p_height);
		}
		surface->needs_resize = true;
	}
}

void RenderingContextDriverDeko3D::surface_set_vsync_mode(SurfaceID p_surface, DisplayServerEnums::VSyncMode p_vsync_mode) {
	Surface *surface = reinterpret_cast<Surface *>(p_surface);
	ERR_FAIL_NULL(surface);

	if (surface->vsync_mode != p_vsync_mode) {
		surface->vsync_mode = p_vsync_mode;
		if (surface->swapchain) {
			uint32_t interval = (p_vsync_mode == DisplayServerEnums::VSYNC_DISABLED) ? 0 : 1;
			surface->swapchain.setSwapInterval(interval);
		}
	}
}

DisplayServerEnums::VSyncMode RenderingContextDriverDeko3D::surface_get_vsync_mode(SurfaceID p_surface) const {
	const Surface *surface = reinterpret_cast<const Surface *>(p_surface);
	ERR_FAIL_NULL_V(surface, DisplayServerEnums::VSYNC_ENABLED);
	return surface->vsync_mode;
}

uint32_t RenderingContextDriverDeko3D::surface_get_width(SurfaceID p_surface) const {
	const Surface *surface = reinterpret_cast<const Surface *>(p_surface);
	ERR_FAIL_NULL_V(surface, 0);
	return surface->width;
}

uint32_t RenderingContextDriverDeko3D::surface_get_height(SurfaceID p_surface) const {
	const Surface *surface = reinterpret_cast<const Surface *>(p_surface);
	ERR_FAIL_NULL_V(surface, 0);
	return surface->height;
}

void RenderingContextDriverDeko3D::surface_set_needs_resize(SurfaceID p_surface, bool p_needs_resize) {
	Surface *surface = reinterpret_cast<Surface *>(p_surface);
	ERR_FAIL_NULL(surface);
	surface->needs_resize = p_needs_resize;
}

bool RenderingContextDriverDeko3D::surface_get_needs_resize(SurfaceID p_surface) const {
	const Surface *surface = reinterpret_cast<const Surface *>(p_surface);
	ERR_FAIL_NULL_V(surface, false);
	return surface->needs_resize;
}

void RenderingContextDriverDeko3D::surface_destroy(SurfaceID p_surface) {
	Surface *surface = reinterpret_cast<Surface *>(p_surface);
	ERR_FAIL_NULL(surface);

	surface->swapchain = nullptr;
	memdelete(surface);
}

#endif // DEKO3D_ENABLED
