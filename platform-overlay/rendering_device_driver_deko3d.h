#pragma once

#ifdef DEKO3D_ENABLED

#include "core/templates/paged_allocator.h"
#include "rendering_context_driver_deko3d.h"
#include "servers/rendering/rendering_device_driver.h"
#include "servers/rendering/rendering_shader_container.h"

#include <deko3d.hpp>
#include <switch.h>

class RenderingShaderContainerDeko3D : public RenderingShaderContainer {
	GDSOFTCLASS(RenderingShaderContainerDeko3D, RenderingShaderContainer);

protected:
	virtual uint32_t _format() const override { return 0x444B5348; } // 'DKSH'
	virtual uint32_t _format_version() const override { return 1; }
	virtual bool _set_code_from_spirv(const RenderingShaderContainer::ReflectShader &p_shader) override { return true; }
};

class RenderingShaderContainerFormatDeko3D : public RenderingShaderContainerFormat {
public:
	virtual Ref<RenderingShaderContainer> create_container() const override {
		return memnew(RenderingShaderContainerDeko3D);
	}
	virtual ShaderLanguageVersion get_shader_language_version() const override {
		return SHADER_LANGUAGE_VULKAN_VERSION_1_0;
	}
	virtual ShaderSpirvVersion get_shader_spirv_version() const override {
		return SHADER_SPIRV_VERSION_1_0;
	}
};

class RenderingDeviceDriverDeko3D : public RenderingDeviceDriver {
	GDSOFTCLASS(RenderingDeviceDriverDeko3D, RenderingDeviceDriver);

protected:
	RenderingContextDriverDeko3D *context_driver = nullptr;

	dk::Device dk_device;
	dk::UniqueQueue main_queue;

	uint32_t _frame_count = 1;
	uint32_t _frame_index = 0;
	uint32_t _frames_drawn = 0;

	Capabilities capabilities;
	MultiviewCapabilities multiview_capabilities;
	FragmentShadingRateCapabilities fsr_capabilities;
	FragmentDensityMapCapabilities fdm_capabilities;
	RenderingShaderContainerFormatDeko3D shader_container_format;

protected:
	static constexpr uint32_t MAX_IMAGE_DESCRIPTORS = 4096;
	static constexpr uint32_t MAX_SAMPLER_DESCRIPTORS = 1024;
	static constexpr uint32_t CODE_POOL_SIZE = 4 * 1024 * 1024;    // 4 MB shader code
	static constexpr uint32_t IMAGE_POOL_SIZE = 128 * 1024 * 1024; // 128 MB textures & targets

	struct BumpPool {
		dk::UniqueMemBlock memblock;
		uint8_t *cpu = nullptr;
		DkGpuAddr gpu = 0;
		uint32_t size = 0;
		uint32_t used = 0;

		bool create(dk::Device p_device, uint32_t p_bytes, uint32_t p_flags) {
			size = (p_bytes + DK_MEMBLOCK_ALIGNMENT - 1) & ~(DK_MEMBLOCK_ALIGNMENT - 1);
			memblock = dk::MemBlockMaker{ p_device, size }.setFlags(p_flags).create();
			if (!memblock) {
				return false;
			}
			cpu = (p_flags & (DkMemBlockFlags_CpuUncached | DkMemBlockFlags_CpuCached))
			    ? static_cast<uint8_t *>(memblock.getCpuAddr())
			    : nullptr;
			gpu = memblock.getGpuAddr();
			used = 0;
			return true;
		}

		uint32_t alloc(uint32_t p_bytes, uint32_t p_align) {
			uint32_t off = (used + p_align - 1) & ~(p_align - 1);
			if (off + p_bytes > size) {
				return UINT32_MAX;
			}
			used = off + p_bytes;
			return off;
		}

		void destroy() {
			memblock = nullptr;
			cpu = nullptr;
			gpu = 0;
			size = 0;
			used = 0;
		}
	};

	BumpPool code_pool;
	BumpPool image_pool;
	BumpPool descriptor_pool;
	uint32_t sampler_desc_offset = 0;

public:
	virtual Error initialize(uint32_t p_device_index, uint32_t p_frame_count) override final;

	// ----- BUFFERS -----
public:
	struct BufferInfo {
		dk::UniqueMemBlock memblock;
		uint64_t size_bytes = 0;
		uint64_t alloc_size = 0;
		uint32_t frame_idx = UINT32_MAX;
		DataFormat texel_format = DATA_FORMAT_MAX;

		_FORCE_INLINE_ bool is_dynamic() const { return frame_idx != UINT32_MAX; }
		_FORCE_INLINE_ uint64_t current_offset() const { return is_dynamic() ? (size_bytes * frame_idx) : 0; }
	};

public:
	struct CommandBufferData;

private:
	LocalVector<CommandBufferData *> allocated_cmd_buffers;

public:
	virtual BufferID buffer_create(uint64_t p_size, BitField<BufferUsageBits> p_usage, MemoryAllocationType p_allocation_type, uint64_t p_frames_drawn) override final;
	virtual bool buffer_set_texel_format(BufferID p_buffer, DataFormat p_format) override final;
	virtual void buffer_free(BufferID p_buffer) override final;
	virtual uint64_t buffer_get_allocation_size(BufferID p_buffer) override final;
	virtual uint8_t *buffer_map(BufferID p_buffer) override final;
	virtual void buffer_unmap(BufferID p_buffer) override final;
	virtual uint8_t *buffer_persistent_map_advance(BufferID p_buffer, uint64_t p_frames_drawn) override final;
	virtual uint64_t buffer_get_dynamic_offsets(Span<BufferID> p_buffers) override final;
	virtual uint64_t buffer_get_device_address(BufferID p_buffer) override final;

	// ----- TEXTURE -----
public:
	struct TextureInfo {
		dk::UniqueMemBlock memblock;
		DkImage image = {};
		DkImageView view = {};

		DataFormat format = DATA_FORMAT_MAX;

		uint64_t alloc_size = 0;
		uint32_t width = 0;
		uint32_t height = 0;
		uint32_t depth = 1;
		uint32_t mipmaps = 1;
		uint32_t array_layers = 1;

		bool is_view = false;
	};

	virtual TextureID texture_create(const TextureFormat &p_format, const TextureView &p_view) override final;
	virtual TextureID texture_create_from_extension(uint64_t p_native_texture, TextureType p_type, DataFormat p_format, uint32_t p_array_layers, bool p_depth_stencil, uint32_t p_mipmaps) override final;
	virtual TextureID texture_create_shared(TextureID p_original_texture, const TextureView &p_view) override final;
	virtual TextureID texture_create_shared_from_slice(TextureID p_original_texture, const TextureView &p_view, TextureSliceType p_slice_type, uint32_t p_layer, uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps) override final;
	virtual void texture_free(TextureID p_texture) override final;
	virtual uint64_t texture_get_allocation_size(TextureID p_texture) override final;
	virtual void texture_get_copyable_layout(TextureID p_texture, const TextureSubresource &p_subresource, TextureCopyableLayout *r_layout) override final;
	virtual Vector<uint8_t> texture_get_data(TextureID p_texture, uint32_t p_layer) override final;
	virtual BitField<TextureUsageBits> texture_get_usages_supported_by_format(DataFormat p_format, bool p_cpu_readable) override final;
	virtual bool texture_can_make_shared_with_format(TextureID p_texture, DataFormat p_format, bool &r_raw_reinterpretation) override final;

	// ----- SAMPLER -----
public:
	struct SamplerInfo {
		DkSampler sampler = {};
	};

	virtual SamplerID sampler_create(const SamplerState &p_state) override final;
	virtual void sampler_free(SamplerID p_sampler) override final;
	virtual bool sampler_is_format_supported_for_filter(DataFormat p_format, SamplerFilter p_filter) override final;

	// ----- VERTEX ARRAY -----
public:
	virtual VertexFormatID vertex_format_create(Span<VertexAttribute> p_vertex_attribs, const VertexAttributeBindingsMap &p_vertex_bindings) override final;
	virtual void vertex_format_free(VertexFormatID p_vertex_format) override final;

	// ----- BARRIERS -----
public:
	virtual void command_pipeline_barrier(
	    CommandBufferID p_cmd_buffer,
	    BitField<PipelineStageBits> p_src_stages,
	    BitField<PipelineStageBits> p_dst_stages,
	    VectorView<MemoryAccessBarrier> p_memory_barriers,
	    VectorView<BufferBarrier> p_buffer_barriers,
	    VectorView<TextureBarrier> p_texture_barriers,
	    VectorView<AccelerationStructureBarrier> p_acceleration_structure_barriers) override final;

	// ----- FENCES -----
public:
	struct FenceData {
		dk::Fence fence;
	};

	virtual FenceID fence_create() override final;
	virtual Error fence_wait(FenceID p_fence) override final;
	virtual void fence_free(FenceID p_fence) override final;

	// ----- SEMAPHORES -----
public:
	virtual SemaphoreID semaphore_create() override final;
	virtual void semaphore_free(SemaphoreID p_semaphore) override final;

	// ----- COMMANDS -----
public:
	struct CommandBufferData {
		dk::UniqueMemBlock cmd_memblock;
		dk::UniqueCmdBuf cmdbuf;
		DkCmdList cmdlist = 0;
	};

	virtual CommandQueueFamilyID command_queue_family_get(BitField<CommandQueueFamilyBits> p_cmd_queue_family_bits, RenderingContextDriver::SurfaceID p_surface = 0) override final;
	virtual CommandQueueID command_queue_create(CommandQueueFamilyID p_cmd_queue_family, bool p_identify_as_main_queue = false) override final;
	virtual Error command_queue_execute_and_present(CommandQueueID p_cmd_queue, VectorView<SemaphoreID> p_wait_semaphores, VectorView<CommandBufferID> p_cmd_buffers, VectorView<SemaphoreID> p_cmd_semaphores, FenceID p_cmd_fence, VectorView<SwapChainID> p_swap_chains) override final;
	virtual void command_queue_free(CommandQueueID p_cmd_queue) override final;

	virtual CommandPoolID command_pool_create(CommandQueueFamilyID p_cmd_queue_family, CommandBufferType p_cmd_buffer_type) override final;
	virtual bool command_pool_reset(CommandPoolID p_cmd_pool) override final;
	virtual void command_pool_free(CommandPoolID p_cmd_pool) override final;

	virtual CommandBufferID command_buffer_create(CommandPoolID p_cmd_pool) override final;
	virtual bool command_buffer_begin(CommandBufferID p_cmd_buffer) override final;
	virtual bool command_buffer_begin_secondary(CommandBufferID p_cmd_buffer, RenderPassID p_render_pass, uint32_t p_subpass, FramebufferID p_framebuffer) override final;
	virtual void command_buffer_end(CommandBufferID p_cmd_buffer) override final;
	virtual void command_buffer_execute_secondary(CommandBufferID p_cmd_buffer, VectorView<CommandBufferID> p_secondary_cmd_buffers) override final;

	// ----- SWAPCHAIN -----
public:
	struct FramebufferData {
		DkImageView color_view = {};
		int swapchain_image_index = -1;
		uint32_t width = 0;
		uint32_t height = 0;
	};

	struct SwapChainData {
		RenderingContextDriverDeko3D::Surface *surface = nullptr;
		dk::UniqueMemBlock fb_memblock;
		LocalVector<dk::Image> images;
		LocalVector<FramebufferData> framebuffers;
		RenderPassID render_pass;
		DataFormat format = DATA_FORMAT_R8G8B8A8_UNORM;
		ColorSpace color_space = COLOR_SPACE_REC709_NONLINEAR_SRGB;
		int current_image_slot = -1;
	};

	virtual SwapChainID swap_chain_create(RenderingContextDriver::SurfaceID p_surface) override final;
	virtual Error swap_chain_resize(CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, uint32_t p_desired_framebuffer_count) override final;
	virtual FramebufferID swap_chain_acquire_framebuffer(CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, bool &r_resize_required) override final;
	virtual RenderPassID swap_chain_get_render_pass(SwapChainID p_swap_chain) override final;
	virtual DataFormat swap_chain_get_format(SwapChainID p_swap_chain) override final;
	virtual ColorSpace swap_chain_get_color_space(SwapChainID p_swap_chain) override final;
	virtual bool swap_chain_get_hdr_output_supported(SwapChainID p_swap_chain) override final;
	virtual void swap_chain_free(SwapChainID p_swap_chain) override final;

	// ----- FRAMEBUFFER -----
public:
	virtual FramebufferID framebuffer_create(RenderPassID p_render_pass, VectorView<TextureID> p_attachments, uint32_t p_width, uint32_t p_height) override final;
	virtual void framebuffer_free(FramebufferID p_framebuffer) override final;

	// ----- SHADER -----
public:
	struct ShaderInfo {
		dk::UniqueMemBlock code_memblock;
		DkShader stages[SHADER_STAGE_MAX] = {};
		bool has_stage[SHADER_STAGE_MAX] = {};
	};

	virtual ShaderID shader_create_from_container(const Ref<RenderingShaderContainer> &p_shader_container, const Vector<ImmutableSampler> &p_immutable_samplers) override final;
	virtual void shader_free(ShaderID p_shader) override final;
	virtual void shader_destroy_modules(ShaderID p_shader) override final;
	virtual const RenderingShaderContainerFormat &get_shader_container_format() const override final;

	// ----- UNIFORM SET -----
public:
	struct UniformSetInfo {
		dk::UniqueMemBlock desc_memblock;
		uint32_t set_index = 0;
	};

	virtual UniformSetID uniform_set_create(VectorView<BoundUniform> p_uniforms, ShaderID p_shader, uint32_t p_set_index, int p_linear_pool_index) override final;
	virtual void uniform_set_free(UniformSetID p_uniform_set) override final;
	virtual uint32_t uniform_sets_get_dynamic_offsets(VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count) const override final;
	virtual void command_uniform_set_prepare_for_use(CommandBufferID p_cmd_buffer, UniformSetID p_uniform_set, ShaderID p_shader, uint32_t p_set_index) override final;

	// ----- TRANSFER -----
public:
	virtual void command_clear_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer, uint64_t p_offset, uint64_t p_size) override final;
	virtual void command_copy_buffer(CommandBufferID p_cmd_buffer, BufferID p_src_buffer, BufferID p_dst_buffer, VectorView<BufferCopyRegion> p_regions) override final;
	virtual void command_copy_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture, TextureLayout p_src_texture_layout, TextureID p_dst_texture, TextureLayout p_dst_texture_layout, VectorView<TextureCopyRegion> p_regions) override final;
	virtual void command_resolve_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture, TextureLayout p_src_texture_layout, uint32_t p_src_layer, uint32_t p_src_mipmap, TextureID p_dst_texture, TextureLayout p_dst_texture_layout, uint32_t p_dst_layer, uint32_t p_dst_mipmap) override final;
	virtual void command_clear_color_texture(CommandBufferID p_cmd_buffer, TextureID p_texture, TextureLayout p_texture_layout, const Color &p_color, const TextureSubresourceRange &p_subresources) override final;
	virtual void command_clear_depth_stencil_texture(CommandBufferID p_cmd_buffer, TextureID p_texture, TextureLayout p_texture_layout, float p_depth, uint8_t p_stencil, const TextureSubresourceRange &p_subresources) override final;
	virtual void command_copy_buffer_to_texture(CommandBufferID p_cmd_buffer, BufferID p_src_buffer, TextureID p_dst_texture, TextureLayout p_dst_texture_layout, VectorView<BufferTextureCopyRegion> p_regions) override final;
	virtual void command_copy_texture_to_buffer(CommandBufferID p_cmd_buffer, TextureID p_src_texture, TextureLayout p_src_texture_layout, BufferID p_dst_buffer, VectorView<BufferTextureCopyRegion> p_regions) override final;

	// ----- PIPELINE -----
public:
	virtual void pipeline_free(PipelineID p_pipeline) override final;
	virtual void command_bind_push_constants(CommandBufferID p_cmd_buffer, ShaderID p_shader, uint32_t p_first_index, VectorView<uint32_t> p_data) override final;
	virtual bool pipeline_cache_create(const Vector<uint8_t> &p_data) override final;
	virtual void pipeline_cache_free() override final;
	virtual size_t pipeline_cache_query_size() override final;
	virtual Vector<uint8_t> pipeline_cache_serialize() override final;

	// ----- RENDERING -----
public:
	virtual RenderPassID render_pass_create(VectorView<Attachment> p_attachments, VectorView<Subpass> p_subpasses, VectorView<SubpassDependency> p_subpass_dependencies, uint32_t p_view_count, AttachmentReference p_fragment_density_map_attachment) override final;
	virtual void render_pass_free(RenderPassID p_render_pass) override final;

	virtual void command_begin_render_pass(CommandBufferID p_cmd_buffer, RenderPassID p_render_pass, FramebufferID p_framebuffer, CommandBufferType p_cmd_buffer_type, const Rect2i &p_rect, VectorView<RenderPassClearValue> p_clear_values) override final;
	virtual void command_end_render_pass(CommandBufferID p_cmd_buffer) override final;
	virtual void command_next_render_subpass(CommandBufferID p_cmd_buffer, CommandBufferType p_cmd_buffer_type) override final;
	virtual void command_render_set_viewport(CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_viewports) override final;
	virtual void command_render_set_scissor(CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_scissors) override final;
	virtual void command_render_clear_attachments(CommandBufferID p_cmd_buffer, VectorView<AttachmentClear> p_attachment_clears, VectorView<Rect2i> p_rects) override final;

	virtual void command_bind_render_pipeline(CommandBufferID p_cmd_buffer, PipelineID p_pipeline) override final;
	virtual void command_bind_render_uniform_sets(CommandBufferID p_cmd_buffer, VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count, uint32_t p_dynamic_offsets) override final;

	virtual void command_render_draw(CommandBufferID p_cmd_buffer, uint32_t p_vertex_count, uint32_t p_instance_count, uint32_t p_base_vertex, uint32_t p_first_instance) override final;
	virtual void command_render_draw_indexed(CommandBufferID p_cmd_buffer, uint32_t p_index_count, uint32_t p_instance_count, uint32_t p_first_index, int32_t p_vertex_offset, uint32_t p_first_instance) override final;
	virtual void command_render_draw_indexed_indirect(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride) override final;
	virtual void command_render_draw_indexed_indirect_count(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer, uint64_t p_count_buffer_offset, uint32_t p_max_draw_count, uint32_t p_stride) override final;
	virtual void command_render_draw_indirect(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride) override final;
	virtual void command_render_draw_indirect_count(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer, uint64_t p_count_buffer_offset, uint32_t p_max_draw_count, uint32_t p_stride) override final;

	virtual void command_render_bind_vertex_buffers(CommandBufferID p_cmd_buffer, uint32_t p_binding_count, const BufferID *p_buffers, const uint64_t *p_offsets, uint64_t p_dynamic_offsets) override final;
	virtual void command_render_bind_index_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer, IndexBufferFormat p_format, uint64_t p_offset) override final;

	virtual void command_render_set_blend_constants(CommandBufferID p_cmd_buffer, const Color &p_constants) override final;
	virtual void command_render_set_line_width(CommandBufferID p_cmd_buffer, float p_width) override final;

	virtual PipelineID render_pipeline_create(
	    ShaderID p_shader,
	    VertexFormatID p_vertex_format,
	    RenderPrimitive p_render_primitive,
	    PipelineRasterizationState p_rasterization_state,
	    PipelineMultisampleState p_multisample_state,
	    PipelineDepthStencilState p_depth_stencil_state,
	    PipelineColorBlendState p_blend_state,
	    VectorView<int32_t> p_color_attachments,
	    BitField<PipelineDynamicStateFlags> p_dynamic_state,
	    RenderPassID p_render_pass,
	    uint32_t p_render_subpass,
	    VectorView<PipelineSpecializationConstant> p_specialization_constants) override final;

	// ----- COMPUTE -----
public:
	virtual void command_bind_compute_pipeline(CommandBufferID p_cmd_buffer, PipelineID p_pipeline) override final;
	virtual void command_bind_compute_uniform_sets(CommandBufferID p_cmd_buffer, VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count, uint32_t p_dynamic_offsets) override final;
	virtual void command_compute_dispatch(CommandBufferID p_cmd_buffer, uint32_t p_x_groups, uint32_t p_y_groups, uint32_t p_z_groups) override final;
	virtual void command_compute_dispatch_indirect(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset) override final;
	virtual PipelineID compute_pipeline_create(ShaderID p_shader, VectorView<PipelineSpecializationConstant> p_specialization_constants) override final;

	// ----- RAYTRACING (unsupported) -----
public:
	virtual AccelerationStructureID blas_create(VectorView<AccelerationStructureGeometry> p_geometries, BitField<AccelerationStructureFlagBits> p_flags) override final;
	virtual AccelerationStructureID tlas_create(uint32_t p_max_instance_count, BitField<AccelerationStructureFlagBits> p_flags) override final;
	virtual void acceleration_structure_instance_write(uint8_t *r_driver_instance, const AccelerationStructureInstance &p_instance) override final;
	virtual void acceleration_structure_free(AccelerationStructureID p_acceleration_structure) override final;
	virtual uint32_t acceleration_structure_get_scratch_size_bytes(AccelerationStructureID p_acceleration_structure) override final;
	virtual RaytracingPipelineID raytracing_pipeline_create(VectorView<PipelineShader> p_shaders, VectorView<uint32_t> p_raygen_shader_indices, VectorView<uint32_t> p_miss_shader_indices, VectorView<HitGroup> p_hit_groups, uint32_t p_max_trace_recursion_depth, ShaderID p_layout_defining_shader) override final;
	virtual void raytracing_pipeline_free(RaytracingPipelineID p_pipeline) override final;
	virtual bool raytracing_pipeline_get_shader_group_handles(RaytracingPipelineID p_pipeline, uint32_t p_group_index_offset, VectorView<uint32_t> p_group_indices, uint8_t *r_data, uint32_t p_data_stride_bytes) override final;
	virtual void command_build_blas(CommandBufferID p_cmd_buffer, AccelerationStructureID p_acceleration_structure, BufferID p_scratch_buffer) override final;
	virtual void command_build_tlas(CommandBufferID p_cmd_buffer, AccelerationStructureID p_acceleration_structure, BufferID p_scratch_buffer, BufferID p_instance_buffer, uint32_t p_instance_offset, uint32_t p_instance_count) override final;
	virtual void command_bind_raytracing_pipeline(CommandBufferID p_cmd_buffer, RaytracingPipelineID p_pipeline) override final;
	virtual void command_bind_raytracing_uniform_set(CommandBufferID p_cmd_buffer, UniformSetID p_uniform_set, ShaderID p_shader, uint32_t p_set_index) override final;
	virtual void command_trace_rays(CommandBufferID p_cmd_buffer, const ShaderBindingTable &p_raygen_sbt, const ShaderBindingTable &p_miss_sbt, const ShaderBindingTable &p_hit_sbt, uint32_t p_width, uint32_t p_height, uint32_t p_depth) override final;

	// ----- QUERIES, LABELS, DEBUG & SUBMISSION -----
public:
	virtual QueryPoolID timestamp_query_pool_create(uint32_t p_query_count) override final;
	virtual void timestamp_query_pool_free(QueryPoolID p_pool_id) override final;
	virtual void timestamp_query_pool_get_results(QueryPoolID p_pool_id, uint32_t p_query_count, uint64_t *r_results) override final;
	virtual uint64_t timestamp_query_result_to_time(uint64_t p_result) override final;
	virtual void command_timestamp_query_pool_reset(CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_query_count) override final;
	virtual void command_timestamp_write(CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_index) override final;

	virtual void command_begin_label(CommandBufferID p_cmd_buffer, const char *p_label_name, const Color &p_color) override final;
	virtual void command_end_label(CommandBufferID p_cmd_buffer) override final;
	virtual void command_insert_breadcrumb(CommandBufferID p_cmd_buffer, uint32_t p_data) override final;

	virtual void begin_segment(uint32_t p_frame_index, uint32_t p_frames_drawn) override final;
	virtual void end_segment() override final;

	// ----- MISC -----
public:
	virtual void set_object_name(ObjectType p_type, ID p_driver_id, const String &p_name) override final;
	virtual uint64_t get_resource_native_handle(DriverResource p_type, ID p_driver_id) override final;
	virtual uint64_t get_total_memory_used() override final;
	virtual uint64_t get_lazily_memory_used() override final;
	virtual const MultiviewCapabilities &get_multiview_capabilities() override final;
	virtual const FragmentShadingRateCapabilities &get_fragment_shading_rate_capabilities() override final;
	virtual const FragmentDensityMapCapabilities &get_fragment_density_map_capabilities() override final;
	virtual String get_api_name() const override final;
	virtual String get_api_version() const override final;
	virtual String get_pipeline_cache_uuid() const override final;
	virtual const Capabilities &get_capabilities() const override final;

	virtual uint64_t limit_get(Limit p_limit) override final;
	virtual bool has_feature(Features p_feature) override final;

	_FORCE_INLINE_ uint32_t frame_count() const { return _frame_count; }
	_FORCE_INLINE_ uint32_t frame_index() const { return _frame_index; }
	_FORCE_INLINE_ uint32_t frames_drawn() const { return _frames_drawn; }

	// ----- BOOKKEEPING -----
private:
	using VersatileResource = VersatileResourceTemplate<
	    BufferInfo,
	    TextureInfo,
	    SamplerInfo,
	    ShaderInfo,
	    UniformSetInfo>;
	PagedAllocator<VersatileResource, true> resources_allocator;

public:
	RenderingDeviceDriverDeko3D(RenderingContextDriverDeko3D *p_context_driver);
	~RenderingDeviceDriverDeko3D() override;
};

#endif // DEKO3D_ENABLED
