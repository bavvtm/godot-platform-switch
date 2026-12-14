#include "os_switch.h"
#include "switch_wrap.h"

#include "main/main.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <zlib.h>

#include <cstring>

#define FB_WIDTH 1280
#define FB_HEIGHT 720

#ifdef DEBUG_ENABLED
alignas(16) u8 __nx_exception_stack[0x1000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
static char s_crash_log_path[544] = "sdmc:/switch/godot_crash.log";

extern "C" void __libnx_exception_handler(ThreadExceptionDump *ctx) {
	static char crash_buf[2048];
	int len = snprintf(crash_buf, sizeof(crash_buf),
	    "\n=== CRASH DETECTED (Exception: 0x%x) ===\n"
	    "PC : 0x%016llx\n"
	    "LR : 0x%016llx\n"
	    "SP : 0x%016llx\n"
	    "FAR: 0x%016llx\n",
	    ctx->error_desc,
	    (unsigned long long)ctx->pc.x,
	    (unsigned long long)ctx->lr.x,
	    (unsigned long long)ctx->sp.x,
	    (unsigned long long)ctx->far.x);

	if (len > 0) {
		svcOutputDebugString(crash_buf, (size_t)len);
		fwrite(crash_buf, 1, (size_t)len, stderr);

		FILE *f = fopen(s_crash_log_path, "a");
		if (f) {
			fwrite(crash_buf, 1, (size_t)len, f);
			fflush(f);
			fclose(f);
		}
	}

	fflush(stderr);
}
#endif

int main(int argc, char *argv[]) {
	nx::millis();
	csrngInitialize();
	socketInitializeDefault();

	int nxlink_sock = nxlinkStdio();
	if (nxlink_sock >= 0) {
		setvbuf(stdout, nullptr, _IONBF, 0);
		setvbuf(stderr, nullptr, _IONBF, 0);
		TRACE("Connected nxlink stdio (socket=%d)", nxlink_sock);
	}
	romfsInit();

#ifdef DEBUG_ENABLED
	if (argc > 0 && argv && argv[0]) {
		char app_dir[512];
		nx::get_app_dir_from_argv(argv[0], app_dir, sizeof(app_dir));
		nx::ensure_dir("sdmc:/switch");
		nx::ensure_dir(app_dir);
		snprintf(s_crash_log_path, sizeof(s_crash_log_path), "%s/godot_crash.log", app_dir);
	}
#endif

	int apptype = appletGetAppletType();
	if (apptype != AppletType_Application && apptype != AppletType_SystemApplication) {
		TRACE("Launched in Applet mode (type=%d), showing warning splash.", apptype);

		NWindow *win = nwindowGetDefault();
		Framebuffer fb;
		framebufferCreate(&fb, win, FB_WIDTH, FB_HEIGHT, PIXEL_FORMAT_RGBA_8888, 2);
		framebufferMakeLinear(&fb);

		u32 stride;
		u32 *framebuf = (u32 *)framebufferBegin(&fb, &stride);

		FILE *splash = fopen("romfs:/applet_splash.rgba.z", "rb");
		if (splash) {
			fseek(splash, 0, SEEK_END);
			size_t splash_size = ftell(splash);
			rewind(splash);

			u8 *compressed_splash = (u8 *)malloc(splash_size);
			if (compressed_splash) {
				fread(compressed_splash, 1, splash_size, splash);

				memset(framebuf, 0, stride * FB_HEIGHT);

				z_stream stream;
				memset(&stream, 0, sizeof(stream));
				stream.next_in = compressed_splash;
				stream.avail_in = splash_size;
				stream.next_out = (u8 *)framebuf;
				stream.avail_out = stride * FB_HEIGHT;

				if (inflateInit2(&stream, MAX_WBITS) == Z_OK) {
					int err = inflate(&stream, Z_FINISH);
					if (err != Z_STREAM_END) {
						TRACE("Failed to decompress splash screen. Zlib error: %d", err);
					}
					inflateEnd(&stream);
				}
				free(compressed_splash);
			}
			fclose(splash);
		} else {
			TRACE("Splash screen romfs:/applet_splash.rgba.z not found.");
		}

		framebufferEnd(&fb);

		PadState pad;
		padConfigureInput(1, HidNpadStyleSet_NpadStandard);
		padInitializeDefault(&pad);

		while (appletMainLoop()) {
			padUpdate(&pad);
			u64 kDown = padGetButtonsDown(&pad);
			if (kDown != 0) {
				break;
			}
		}

		framebufferClose(&fb);
		romfsExit();
		socketExit();
		csrngExit();
		return 0;
	}

		int exit_code = EXIT_SUCCESS;
#if defined(DEBUG_ENABLED) || defined(ENABLE_NXLINK)
	uint64_t last_ms;
#endif
	{
#if defined(DEBUG_ENABLED) || defined(ENABLE_NXLINK)
		last_ms = nx::millis();
		TRACE("%llu ms: Before Main::setup", (unsigned long long)last_ms);
#endif

		OS_Switch os;
		os.set_executable_path(argv[0]);

		[[maybe_unused]] const Result boost = appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
		TRACE("CPU-Boost (1785 MHz) at main start: %s (0x%x)",
		    R_SUCCEEDED(boost) ? "success" : "invalid", boost);

		char **setup_argv = nullptr;
		int setup_argc = nx::build_setup_args(argc, argv, &setup_argv);

		Error err = Main::setup(argv[0], setup_argc, setup_argv, false);

#if defined(DEBUG_ENABLED) || defined(ENABLE_NXLINK)
		TRACE("After Main::setup (+%llu ms)", (unsigned long long)(nx::millis() - last_ms));
		last_ms = nx::millis();
#endif

		if (err == OK) {
			err = Main::setup2();

#if defined(DEBUG_ENABLED) || defined(ENABLE_NXLINK)
			TRACE("After Main::setup2 (+%llu ms)", (unsigned long long)(nx::millis() - last_ms));
			last_ms = nx::millis();
#endif
		}

		if (err != OK) {
			TRACE("Main::setup failed with error: %d", (int)err);
			appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
			exit_code = (err == ERR_HELP) ? EXIT_SUCCESS : EXIT_FAILURE;
		} else {
			int start_ret = Main::start();
			appletSetCpuBoostMode(ApmCpuBoostMode_Normal);

			if (start_ret == EXIT_SUCCESS) {
#if defined(DEBUG_ENABLED) || defined(ENABLE_NXLINK)
				TRACE("After Main::start (+%llu ms)", (unsigned long long)(nx::millis() - last_ms));
#endif
				os.run();

#if defined(DEBUG_ENABLED) || defined(ENABLE_NXLINK)
				last_ms = nx::millis();
#endif
				Main::cleanup();
#if defined(DEBUG_ENABLED) || defined(ENABLE_NXLINK)
				TRACE("After Main::cleanup (+%llu ms)", (unsigned long long)(nx::millis() - last_ms));
#endif

				exit_code = os.get_exit_code();
			} else {
				TRACE("Main::start failed with return code: %d", start_ret);
				exit_code = EXIT_FAILURE;
			}
		}

		free(setup_argv);
	}

	fflush(nullptr);
	romfsExit();
	socketExit();
	csrngExit();
	return exit_code;
}
