#include "saltynx_manager.h"

#ifdef SALTYNX_ENABLED

#include "switch_wrap.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstring>

namespace {

constexpr uint32_t NX_FPS_MAGIC = 0x465053;
constexpr size_t SHMEM_PAGE_SIZE = 0x1000;
constexpr u64 SHMEM_ALLOC_SIZE = 310;

struct __attribute__((packed)) ResolutionCalls {
	uint16_t width;
	uint16_t height;
	uint16_t calls;
};

struct __attribute__((packed)) FpsBlock {
	uint32_t magic;
	uint8_t fps;
	float average;
	bool active;
	uint8_t locked;
	uint8_t mode;
	uint8_t zero_sync;
	uint8_t patch;
	uint8_t api;
	uint32_t ticks[10];
	uint8_t buffers;
	uint8_t set_buffers;
	uint8_t active_buffers;
	uint8_t set_active_buffers;
	uint8_t display_sync;
	ResolutionCalls render[8];
	ResolutionCalls viewport[8];
	bool original_refresh;
	bool no_docked_60;
	bool suspend;
	uint8_t refresh;
	float read_speed;
	uint8_t locked_docked;
	uint64_t frame_number;
	int8_t expected_buffers;
};

static_assert(sizeof(FpsBlock) == 174, "SaltyNX NxFpsSharedBlock size mismatch");
static_assert(offsetof(FpsBlock, api) == 14, "FpsBlock::api offset mismatch");
static_assert(offsetof(FpsBlock, ticks) == 15, "FpsBlock::ticks offset mismatch");
static_assert(offsetof(FpsBlock, render) == 60, "FpsBlock::render offset mismatch");
static_assert(offsetof(FpsBlock, viewport) == 108, "FpsBlock::viewport offset mismatch");
static_assert(offsetof(FpsBlock, frame_number) == 165, "FpsBlock::frame_number offset mismatch");

SaltyNXManager *s_singleton = nullptr;

LibnxThread s_publisher_thread = {};
UEvent s_wake_event = {};
bool s_running = false;
std::atomic<bool> s_stopping{ false };

std::atomic<uint64_t> s_frame_count{ 0 };
std::atomic<uint64_t> s_previous_tick{ 0 };
std::atomic<uint32_t> s_resolution{ 0 };
std::atomic<uint8_t> s_graphics_api{ 0 };
std::array<std::atomic<uint32_t>, 10> s_frame_ticks{};

SharedMemory s_shared_mem = {};
uint8_t *s_mapped_page = nullptr;
volatile FpsBlock *s_fps_block = nullptr;

volatile FpsBlock *find_fps_block() {
	if (!s_mapped_page) {
		return nullptr;
	}

	for (size_t offset = 0; offset + sizeof(FpsBlock) <= SHMEM_PAGE_SIZE; offset += 4) {
		uint32_t value = 0;
		std::memcpy(&value, s_mapped_page + offset, sizeof(value));
		if (value == NX_FPS_MAGIC) {
			return reinterpret_cast<volatile FpsBlock *>(s_mapped_page + offset);
		}
	}

	return nullptr;
}

bool make_session_room(bool p_early) {
	u64 raw = 0;
	if (R_FAILED(svcGetInfo(&raw, InfoType_ResourceLimit, INVALID_HANDLE, 0))) {
		return false;
	}

	const Handle limit = Handle(raw);
	s64 current = 0;
	s64 maximum = 0;
	bool has_room = R_FAILED(svcGetResourceLimitCurrentValue(&current, limit, LimitableResource_Sessions)) ||
	    R_FAILED(svcGetResourceLimitLimitValue(&maximum, limit, LimitableResource_Sessions)) ||
	    current < maximum;

	if (!has_room && envIsSyscallHinted(0x7E)) {
		has_room = R_SUCCEEDED(svcSetResourceLimitLimitValue(limit, LimitableResource_Sessions, maximum + 4));
	}

	svcCloseHandle(limit);
	return !has_room && p_early;
}

void attach_shared_memory(bool p_early = false) {
	s_fps_block = find_fps_block();
	if (s_fps_block) {
		return;
	}

	const bool release_sm = make_session_room(p_early);
	if (release_sm) {
		smExit();
	}

	for (const char *port_name : { "SaltySD", "InjectServ" }) {
		Handle handle = INVALID_HANDLE;
		if (R_FAILED(svcConnectToNamedPort(&handle, port_name))) {
			continue;
		}

		Service service = {};
		service.session = handle;

		if (!s_mapped_page) {
			Handle mem_handle = INVALID_HANDLE;
			const Result rc = serviceDispatch(&service, 7,
			    .in_send_pid = true,
			    .out_handle_attrs = { SfOutHandleAttr_HipcCopy },
			    .out_handles = &mem_handle);

			if (R_SUCCEEDED(rc)) {
				shmemLoadRemote(&s_shared_mem, mem_handle, SHMEM_PAGE_SIZE, Perm_Rw);
				if (R_SUCCEEDED(shmemMap(&s_shared_mem))) {
					s_mapped_page = static_cast<uint8_t *>(shmemGetAddr(&s_shared_mem));
					TRACE("SaltyNX: mapped shared memory via %s.", port_name);
				} else {
					shmemClose(&s_shared_mem);
				}
			}
		}

		s_fps_block = find_fps_block();
		if (s_mapped_page && !s_fps_block) {
			u64 offset = 0;
			if (R_SUCCEEDED(serviceDispatchInOut(&service, 6, SHMEM_ALLOC_SIZE, offset, .in_send_pid = true)) &&
			    offset <= SHMEM_PAGE_SIZE - SHMEM_ALLOC_SIZE && offset % 4 == 0) {
				std::memset(s_mapped_page + offset, 0, SHMEM_ALLOC_SIZE);
				s_fps_block = reinterpret_cast<volatile FpsBlock *>(s_mapped_page + offset);
				s_fps_block->magic = NX_FPS_MAGIC;
				TRACE("SaltyNX: reserved fps block at offset 0x%llx.", (unsigned long long)offset);
			}
		}

		const u64 zero = 0;
		serviceDispatchIn(&service, 0, zero, .in_send_pid = true);
		svcCloseHandle(handle);

		if (s_fps_block) {
			break;
		}
	}

	if (release_sm) {
		smInitialize();
	}
}

void publish_metrics() {
	if (!s_fps_block || s_fps_block->magic != NX_FPS_MAGIC) {
		return;
	}

	const uint64_t frames = s_frame_count.load(std::memory_order_acquire);
	const uint64_t last = s_previous_tick.load(std::memory_order_relaxed);
	const uint64_t frequency = armGetSystemTickFreq();
	const bool recent = last && (armGetSystemTick() - last < frequency);

	uint64_t sum = 0;
	unsigned count = 0;
	for (const auto &sample : s_frame_ticks) {
		const uint32_t ticks = sample.load(std::memory_order_relaxed);
		if (ticks) {
			sum += ticks;
			++count;
		}
	}

	const float average = (recent && sum) ? float(double(frequency) * count / sum) : 0.0f;
	const uint32_t estimate = (average > 0.0f) ? uint32_t(average + 0.5f) : 0;

	s_fps_block->fps = uint8_t(std::min(estimate, 255u));
	s_fps_block->average = average;
	s_fps_block->frame_number = frames;
	s_fps_block->api = s_graphics_api.load(std::memory_order_relaxed);

	const uint32_t fallback = estimate ? uint32_t(frequency / estimate) : uint32_t(frequency);
	for (unsigned i = 0; i < s_frame_ticks.size(); ++i) {
		const uint32_t ticks = s_frame_ticks[i].load(std::memory_order_relaxed);
		s_fps_block->ticks[i] = (recent && ticks) ? ticks : fallback;
	}

	const uint32_t size = s_resolution.load(std::memory_order_relaxed);
	for (unsigned i = 0; i < 8; ++i) {
		s_fps_block->render[i].calls = 0;
		s_fps_block->viewport[i].calls = 0;
	}

	if (size) {
		const uint16_t width = uint16_t(size & 0xFFFF);
		const uint16_t height = uint16_t(size >> 16);
		const uint16_t calls = uint16_t(std::clamp(estimate, 1u, 65534u));

		s_fps_block->render[0].width = width;
		s_fps_block->render[0].height = height;
		s_fps_block->render[0].calls = calls;

		s_fps_block->viewport[0].width = width;
		s_fps_block->viewport[0].height = height;
		s_fps_block->viewport[0].calls = calls;
	}

	s_fps_block->active = (frames != 0);
}

void publisher_thread_func(void *p_arg) {
	(void)p_arg;
	if (R_FAILED(svcSetThreadCoreMask(CUR_THREAD_HANDLE, -1, 0x7))) {
		svcSetThreadCoreMask(CUR_THREAD_HANDLE, 0, 0x7);
	}

	unsigned attempts = 0;
	while (!s_stopping.load(std::memory_order_acquire)) {
		if ((!s_fps_block || s_fps_block->magic != NX_FPS_MAGIC) && (attempts++ % 20 == 0)) {
			attach_shared_memory(false);
		}
		publish_metrics();
		waitSingle(waiterForUEvent(&s_wake_event), 50'000'000ULL);
	}

	if (s_fps_block && s_fps_block->magic == NX_FPS_MAGIC) {
		s_fps_block->fps = 0;
		s_fps_block->average = 0.0f;
		s_fps_block->active = false;
	}
}

} // namespace

Error SaltyNXManager::initialize() {
	if (s_running) {
		return OK;
	}

	s_frame_count.store(0, std::memory_order_relaxed);
	s_previous_tick.store(0, std::memory_order_relaxed);
	s_resolution.store(0, std::memory_order_relaxed);
	s_graphics_api.store(API_UNKNOWN, std::memory_order_relaxed);
	for (auto &ticks : s_frame_ticks) {
		ticks.store(0, std::memory_order_relaxed);
	}

	attach_shared_memory(true);

	s_stopping.store(false, std::memory_order_relaxed);
	ueventCreate(&s_wake_event, true);

	Result rc = threadCreate(&s_publisher_thread, publisher_thread_func, nullptr, nullptr, 0x8000, 0x3B, -2);
	if (R_FAILED(rc)) {
		if (s_mapped_page) {
			shmemClose(&s_shared_mem);
			s_mapped_page = nullptr;
			s_fps_block = nullptr;
		}
		ERR_FAIL_V_MSG(ERR_CANT_CREATE, "SaltyNXManager: failed to create publisher thread.");
	}

	rc = threadStart(&s_publisher_thread);
	if (R_FAILED(rc)) {
		threadClose(&s_publisher_thread);
		if (s_mapped_page) {
			shmemClose(&s_shared_mem);
			s_mapped_page = nullptr;
			s_fps_block = nullptr;
		}
		ERR_FAIL_V_MSG(ERR_CANT_CREATE, "SaltyNXManager: failed to start publisher thread.");
	}

	s_running = true;
	TRACE("SaltyNXManager: publisher thread started.");
	return OK;
}

void SaltyNXManager::set_resolution(uint32_t p_width, uint32_t p_height) {
	if (p_width && p_height) {
		const uint32_t packed = std::min(p_width, 65535u) | (std::min(p_height, 65535u) << 16);
		s_resolution.store(packed, std::memory_order_relaxed);
	}
}

void SaltyNXManager::on_frame(GraphicsAPI p_api) {
	on_frame_count(p_api, 1u);
}

void SaltyNXManager::on_frame_count(GraphicsAPI p_api, uint32_t p_count) {
	const uint32_t frames = std::max(p_count, 1u);
	const uint64_t now = armGetSystemTick();
	const uint64_t previous = s_previous_tick.exchange(now, std::memory_order_relaxed);
	const uint64_t base_index = s_frame_count.fetch_add(frames, std::memory_order_acq_rel);

	if (previous && now > previous) {
		const uint64_t delta = now - previous;
		if (delta >= armGetSystemTickFreq()) {
			for (auto &ticks : s_frame_ticks) {
				ticks.store(0, std::memory_order_relaxed);
			}
		} else {
			const uint32_t per_frame = uint32_t(std::clamp<uint64_t>(delta / frames, 1u, UINT32_MAX));
			for (uint32_t i = 0; i < frames; ++i) {
				s_frame_ticks[(base_index + i) % s_frame_ticks.size()].store(per_frame, std::memory_order_relaxed);
			}
		}
	}

	s_graphics_api.store(static_cast<uint8_t>(p_api), std::memory_order_relaxed);
}

SaltyNXManager *SaltyNXManager::get_singleton() {
	return s_singleton;
}

SaltyNXManager::SaltyNXManager() {
	ERR_FAIL_COND(s_singleton != nullptr);
	s_singleton = this;
}

SaltyNXManager::~SaltyNXManager() {
	if (s_running) {
		s_stopping.store(true, std::memory_order_release);
		ueventSignal(&s_wake_event);
		threadWaitForExit(&s_publisher_thread);
		threadClose(&s_publisher_thread);

		if (s_mapped_page) {
			shmemClose(&s_shared_mem);
		}
		s_mapped_page = nullptr;
		s_fps_block = nullptr;
		s_running = false;
	}

	if (s_singleton == this) {
		s_singleton = nullptr;
	}
}

#endif // SALTYNX_ENABLED
