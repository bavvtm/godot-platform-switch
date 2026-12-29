#include "rendering_device_driver_deko3d.h"

#ifdef DEKO3D_ENABLED

Error RenderingDeviceDriverDeko3D::initialize(uint32_t p_device_index, uint32_t p_frame_count) {
	ERR_FAIL_NULL_V(context_driver, ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(p_device_index != 0, ERR_INVALID_PARAMETER);

	dk_device = context_driver->get_dk_device();
	ERR_FAIL_COND_V(!dk_device, ERR_UNCONFIGURED);

	_frame_count = MAX(1u, p_frame_count);

	capabilities.device_family = DEVICE_VULKAN;
	capabilities.version_major = 1;
	capabilities.version_minor = 0;

	multiview_capabilities.is_supported = false;
	multiview_capabilities.geometry_shader_is_supported = false;
	multiview_capabilities.tessellation_shader_is_supported = false;
	multiview_capabilities.max_view_count = 0;
	multiview_capabilities.max_instance_count = 0;

	uint32_t total_code_size = CODE_POOL_SIZE + DK_SHADER_CODE_UNUSABLE_SIZE;
	bool ok = code_pool.create(
	    dk_device,
	    total_code_size,
	    DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code);
	ERR_FAIL_COND_V_MSG(!ok, ERR_OUT_OF_MEMORY, "Deko3D: failed to create shader code pool.");

	ok = image_pool.create(
	    dk_device,
	    IMAGE_POOL_SIZE,
	    DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image);
	if (!ok) {
		code_pool.destroy();
		ERR_FAIL_V_MSG(ERR_OUT_OF_MEMORY, "Deko3D: failed to create image pool.");
	}

	uint32_t image_desc_bytes = (MAX_IMAGE_DESCRIPTORS * sizeof(DkImageDescriptor) + DK_IMAGE_DESCRIPTOR_ALIGNMENT - 1) & ~(DK_IMAGE_DESCRIPTOR_ALIGNMENT - 1);
	uint32_t sampler_desc_bytes = (MAX_SAMPLER_DESCRIPTORS * sizeof(DkSamplerDescriptor) + DK_SAMPLER_DESCRIPTOR_ALIGNMENT - 1) & ~(DK_SAMPLER_DESCRIPTOR_ALIGNMENT - 1);
	sampler_desc_offset = image_desc_bytes;
	uint32_t total_desc_size = sampler_desc_offset + sampler_desc_bytes;

	ok = descriptor_pool.create(
	    dk_device,
	    total_desc_size,
	    DkMemBlockFlags_CpuCached | DkMemBlockFlags_GpuCached);
	if (!ok) {
		image_pool.destroy();
		code_pool.destroy();
		ERR_FAIL_V_MSG(ERR_OUT_OF_MEMORY, "Deko3D: failed to create descriptor pool.");
	}

	memset(descriptor_pool.cpu, 0, total_desc_size);
	descriptor_pool.memblock.flushCpuCache(0, total_desc_size);
	descriptor_pool.alloc(sizeof(DkImageDescriptor), DK_IMAGE_DESCRIPTOR_ALIGNMENT);

	return OK;
}

// ----- BUFFERS -----

RenderingDeviceDriver::BufferID RenderingDeviceDriverDeko3D::buffer_create(uint64_t p_size, BitField<BufferUsageBits> p_usage, MemoryAllocationType p_allocation_type, uint64_t p_frames_drawn) {
	return BufferID();
}

bool RenderingDeviceDriverDeko3D::buffer_set_texel_format(BufferID p_buffer, DataFormat p_format) {
	return false;
}

void RenderingDeviceDriverDeko3D::buffer_free(BufferID p_buffer) {
}

uint64_t RenderingDeviceDriverDeko3D::buffer_get_allocation_size(BufferID p_buffer) {
	return 0;
}

uint8_t *RenderingDeviceDriverDeko3D::buffer_map(BufferID p_buffer) {
	return nullptr;
}

void RenderingDeviceDriverDeko3D::buffer_unmap(BufferID p_buffer) {
}

uint8_t *RenderingDeviceDriverDeko3D::buffer_persistent_map_advance(BufferID p_buffer, uint64_t p_frames_drawn) {
	return nullptr;
}

uint64_t RenderingDeviceDriverDeko3D::buffer_get_dynamic_offsets(Span<BufferID> p_buffers) {
	return 0;
}

uint64_t RenderingDeviceDriverDeko3D::buffer_get_device_address(BufferID p_buffer) {
	return 0;
}

// ----- TEXTURE -----

RenderingDeviceDriver::TextureID RenderingDeviceDriverDeko3D::texture_create(const TextureFormat &p_format, const TextureView &p_view) {
	return TextureID();
}

RenderingDeviceDriver::TextureID RenderingDeviceDriverDeko3D::texture_create_from_extension(uint64_t p_native_texture, TextureType p_type, DataFormat p_format, uint32_t p_array_layers, bool p_depth_stencil, uint32_t p_mipmaps) {
	return TextureID();
}

RenderingDeviceDriver::TextureID RenderingDeviceDriverDeko3D::texture_create_shared(TextureID p_original_texture, const TextureView &p_view) {
	return TextureID();
}

RenderingDeviceDriver::TextureID RenderingDeviceDriverDeko3D::texture_create_shared_from_slice(TextureID p_original_texture, const TextureView &p_view, TextureSliceType p_slice_type, uint32_t p_layer, uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps) {
	return TextureID();
}

void RenderingDeviceDriverDeko3D::texture_free(TextureID p_texture) {
}

uint64_t RenderingDeviceDriverDeko3D::texture_get_allocation_size(TextureID p_texture) {
	return 0;
}

void RenderingDeviceDriverDeko3D::texture_get_copyable_layout(TextureID p_texture, const TextureSubresource &p_subresource, TextureCopyableLayout *r_layout) {
}

Vector<uint8_t> RenderingDeviceDriverDeko3D::texture_get_data(TextureID p_texture, uint32_t p_layer) {
	return Vector<uint8_t>();
}

BitField<RenderingDeviceDriver::TextureUsageBits> RenderingDeviceDriverDeko3D::texture_get_usages_supported_by_format(DataFormat p_format, bool p_cpu_readable) {
	return BitField<TextureUsageBits>();
}

bool RenderingDeviceDriverDeko3D::texture_can_make_shared_with_format(TextureID p_texture, DataFormat p_format, bool &r_raw_reinterpretation) {
	return false;
}

// ----- SAMPLER -----

RenderingDeviceDriver::SamplerID RenderingDeviceDriverDeko3D::sampler_create(const SamplerState &p_state) {
	return SamplerID();
}

void RenderingDeviceDriverDeko3D::sampler_free(SamplerID p_sampler) {
}

bool RenderingDeviceDriverDeko3D::sampler_is_format_supported_for_filter(DataFormat p_format, SamplerFilter p_filter) {
	return false;
}

// ----- VERTEX ARRAY -----

RenderingDeviceDriver::VertexFormatID RenderingDeviceDriverDeko3D::vertex_format_create(Span<VertexAttribute> p_vertex_attribs, const VertexAttributeBindingsMap &p_vertex_bindings) {
	return VertexFormatID();
}

void RenderingDeviceDriverDeko3D::vertex_format_free(VertexFormatID p_vertex_format) {
}

// ----- BARRIERS -----

void RenderingDeviceDriverDeko3D::command_pipeline_barrier(
    CommandBufferID p_cmd_buffer,
    BitField<PipelineStageBits> p_src_stages,
    BitField<PipelineStageBits> p_dst_stages,
    VectorView<MemoryAccessBarrier> p_memory_barriers,
    VectorView<BufferBarrier> p_buffer_barriers,
    VectorView<TextureBarrier> p_texture_barriers,
    VectorView<AccelerationStructureBarrier> p_acceleration_structure_barriers) {
}

// ----- FENCES -----

RenderingDeviceDriver::FenceID RenderingDeviceDriverDeko3D::fence_create() {
	return FenceID();
}

Error RenderingDeviceDriverDeko3D::fence_wait(FenceID p_fence) {
	return OK;
}

void RenderingDeviceDriverDeko3D::fence_free(FenceID p_fence) {
}

// ----- SEMAPHORES -----

RenderingDeviceDriver::SemaphoreID RenderingDeviceDriverDeko3D::semaphore_create() {
	return SemaphoreID();
}

void RenderingDeviceDriverDeko3D::semaphore_free(SemaphoreID p_semaphore) {
}

// ----- COMMANDS -----

RenderingDeviceDriver::CommandQueueFamilyID RenderingDeviceDriverDeko3D::command_queue_family_get(BitField<CommandQueueFamilyBits> p_cmd_queue_family_bits, RenderingContextDriver::SurfaceID p_surface) {
	return CommandQueueFamilyID();
}

RenderingDeviceDriver::CommandQueueID RenderingDeviceDriverDeko3D::command_queue_create(CommandQueueFamilyID p_cmd_queue_family, bool p_identify_as_main_queue) {
	return CommandQueueID();
}

Error RenderingDeviceDriverDeko3D::command_queue_execute_and_present(CommandQueueID p_cmd_queue, VectorView<SemaphoreID> p_wait_semaphores, VectorView<CommandBufferID> p_cmd_buffers, VectorView<SemaphoreID> p_cmd_semaphores, FenceID p_cmd_fence, VectorView<SwapChainID> p_swap_chains) {
	return OK;
}

void RenderingDeviceDriverDeko3D::command_queue_free(CommandQueueID p_cmd_queue) {
}

RenderingDeviceDriver::CommandPoolID RenderingDeviceDriverDeko3D::command_pool_create(CommandQueueFamilyID p_cmd_queue_family, CommandBufferType p_cmd_buffer_type) {
	return CommandPoolID();
}

bool RenderingDeviceDriverDeko3D::command_pool_reset(CommandPoolID p_cmd_pool) {
	return true;
}

void RenderingDeviceDriverDeko3D::command_pool_free(CommandPoolID p_cmd_pool) {
}

RenderingDeviceDriver::CommandBufferID RenderingDeviceDriverDeko3D::command_buffer_create(CommandPoolID p_cmd_pool) {
	return CommandBufferID();
}

bool RenderingDeviceDriverDeko3D::command_buffer_begin(CommandBufferID p_cmd_buffer) {
	return true;
}

bool RenderingDeviceDriverDeko3D::command_buffer_begin_secondary(CommandBufferID p_cmd_buffer, RenderPassID p_render_pass, uint32_t p_subpass, FramebufferID p_framebuffer) {
	return true;
}

void RenderingDeviceDriverDeko3D::command_buffer_end(CommandBufferID p_cmd_buffer) {
}

void RenderingDeviceDriverDeko3D::command_buffer_execute_secondary(CommandBufferID p_cmd_buffer, VectorView<CommandBufferID> p_secondary_cmd_buffers) {
}

// ----- SWAPCHAIN -----

RenderingDeviceDriver::SwapChainID RenderingDeviceDriverDeko3D::swap_chain_create(RenderingContextDriver::SurfaceID p_surface) {
	return SwapChainID();
}

Error RenderingDeviceDriverDeko3D::swap_chain_resize(CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, uint32_t p_desired_framebuffer_count) {
	return OK;
}

RenderingDeviceDriver::FramebufferID RenderingDeviceDriverDeko3D::swap_chain_acquire_framebuffer(CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, bool &r_resize_required) {
	r_resize_required = false;
	return FramebufferID();
}

RenderingDeviceDriver::RenderPassID RenderingDeviceDriverDeko3D::swap_chain_get_render_pass(SwapChainID p_swap_chain) {
	return RenderPassID();
}

RenderingDeviceDriver::DataFormat RenderingDeviceDriverDeko3D::swap_chain_get_format(SwapChainID p_swap_chain) {
	return DATA_FORMAT_R8G8B8A8_UNORM;
}

RenderingDeviceDriver::ColorSpace RenderingDeviceDriverDeko3D::swap_chain_get_color_space(SwapChainID p_swap_chain) {
	return COLOR_SPACE_REC709_NONLINEAR_SRGB;
}

bool RenderingDeviceDriverDeko3D::swap_chain_get_hdr_output_supported(SwapChainID p_swap_chain) {
	return false;
}

void RenderingDeviceDriverDeko3D::swap_chain_free(SwapChainID p_swap_chain) {
}

// ----- FRAMEBUFFER -----

RenderingDeviceDriver::FramebufferID RenderingDeviceDriverDeko3D::framebuffer_create(RenderPassID p_render_pass, VectorView<TextureID> p_attachments, uint32_t p_width, uint32_t p_height) {
	return FramebufferID();
}

void RenderingDeviceDriverDeko3D::framebuffer_free(FramebufferID p_framebuffer) {
}

// ----- SHADER -----

RenderingDeviceDriver::ShaderID RenderingDeviceDriverDeko3D::shader_create_from_container(const Ref<RenderingShaderContainer> &p_shader_container, const Vector<ImmutableSampler> &p_immutable_samplers) {
	return ShaderID();
}

void RenderingDeviceDriverDeko3D::shader_free(ShaderID p_shader) {
}

void RenderingDeviceDriverDeko3D::shader_destroy_modules(ShaderID p_shader) {
}

const RenderingShaderContainerFormat &RenderingDeviceDriverDeko3D::get_shader_container_format() const {
	return shader_container_format;
}

// ----- UNIFORM SET -----

RenderingDeviceDriver::UniformSetID RenderingDeviceDriverDeko3D::uniform_set_create(VectorView<BoundUniform> p_uniforms, ShaderID p_shader, uint32_t p_set_index, int p_linear_pool_index) {
	return UniformSetID();
}

void RenderingDeviceDriverDeko3D::uniform_set_free(UniformSetID p_uniform_set) {
}

uint32_t RenderingDeviceDriverDeko3D::uniform_sets_get_dynamic_offsets(VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count) const {
	return 0;
}

void RenderingDeviceDriverDeko3D::command_uniform_set_prepare_for_use(CommandBufferID p_cmd_buffer, UniformSetID p_uniform_set, ShaderID p_shader, uint32_t p_set_index) {
}

// ----- TRANSFER -----

void RenderingDeviceDriverDeko3D::command_clear_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer, uint64_t p_offset, uint64_t p_size) {
}

void RenderingDeviceDriverDeko3D::command_copy_buffer(CommandBufferID p_cmd_buffer, BufferID p_src_buffer, BufferID p_dst_buffer, VectorView<BufferCopyRegion> p_regions) {
}

void RenderingDeviceDriverDeko3D::command_copy_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture, TextureLayout p_src_texture_layout, TextureID p_dst_texture, TextureLayout p_dst_texture_layout, VectorView<TextureCopyRegion> p_regions) {
}

void RenderingDeviceDriverDeko3D::command_resolve_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture, TextureLayout p_src_texture_layout, uint32_t p_src_layer, uint32_t p_src_mipmap, TextureID p_dst_texture, TextureLayout p_dst_texture_layout, uint32_t p_dst_layer, uint32_t p_dst_mipmap) {
}

void RenderingDeviceDriverDeko3D::command_clear_color_texture(CommandBufferID p_cmd_buffer, TextureID p_texture, TextureLayout p_texture_layout, const Color &p_color, const TextureSubresourceRange &p_subresources) {
}

void RenderingDeviceDriverDeko3D::command_clear_depth_stencil_texture(CommandBufferID p_cmd_buffer, TextureID p_texture, TextureLayout p_texture_layout, float p_depth, uint8_t p_stencil, const TextureSubresourceRange &p_subresources) {
}

void RenderingDeviceDriverDeko3D::command_copy_buffer_to_texture(CommandBufferID p_cmd_buffer, BufferID p_src_buffer, TextureID p_dst_texture, TextureLayout p_dst_texture_layout, VectorView<BufferTextureCopyRegion> p_regions) {
}

void RenderingDeviceDriverDeko3D::command_copy_texture_to_buffer(CommandBufferID p_cmd_buffer, TextureID p_src_texture, TextureLayout p_src_texture_layout, BufferID p_dst_buffer, VectorView<BufferTextureCopyRegion> p_regions) {
}

// ----- PIPELINE -----

void RenderingDeviceDriverDeko3D::pipeline_free(PipelineID p_pipeline) {
}

void RenderingDeviceDriverDeko3D::command_bind_push_constants(CommandBufferID p_cmd_buffer, ShaderID p_shader, uint32_t p_first_index, VectorView<uint32_t> p_data) {
}

bool RenderingDeviceDriverDeko3D::pipeline_cache_create(const Vector<uint8_t> &p_data) {
	return false;
}

void RenderingDeviceDriverDeko3D::pipeline_cache_free() {
}

size_t RenderingDeviceDriverDeko3D::pipeline_cache_query_size() {
	return 0;
}

Vector<uint8_t> RenderingDeviceDriverDeko3D::pipeline_cache_serialize() {
	return Vector<uint8_t>();
}

// ----- RENDERING -----

RenderingDeviceDriver::RenderPassID RenderingDeviceDriverDeko3D::render_pass_create(VectorView<Attachment> p_attachments, VectorView<Subpass> p_subpasses, VectorView<SubpassDependency> p_subpass_dependencies, uint32_t p_view_count, AttachmentReference p_fragment_density_map_attachment) {
	return RenderPassID();
}

void RenderingDeviceDriverDeko3D::render_pass_free(RenderPassID p_render_pass) {
}

void RenderingDeviceDriverDeko3D::command_begin_render_pass(CommandBufferID p_cmd_buffer, RenderPassID p_render_pass, FramebufferID p_framebuffer, CommandBufferType p_cmd_buffer_type, const Rect2i &p_rect, VectorView<RenderPassClearValue> p_clear_values) {
}

void RenderingDeviceDriverDeko3D::command_end_render_pass(CommandBufferID p_cmd_buffer) {
}

void RenderingDeviceDriverDeko3D::command_next_render_subpass(CommandBufferID p_cmd_buffer, CommandBufferType p_cmd_buffer_type) {
}

void RenderingDeviceDriverDeko3D::command_render_set_viewport(CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_viewports) {
}

void RenderingDeviceDriverDeko3D::command_render_set_scissor(CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_scissors) {
}

void RenderingDeviceDriverDeko3D::command_render_clear_attachments(CommandBufferID p_cmd_buffer, VectorView<AttachmentClear> p_attachment_clears, VectorView<Rect2i> p_rects) {
}

void RenderingDeviceDriverDeko3D::command_bind_render_pipeline(CommandBufferID p_cmd_buffer, PipelineID p_pipeline) {
}

void RenderingDeviceDriverDeko3D::command_bind_render_uniform_sets(CommandBufferID p_cmd_buffer, VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count, uint32_t p_dynamic_offsets) {
}

void RenderingDeviceDriverDeko3D::command_render_draw(CommandBufferID p_cmd_buffer, uint32_t p_vertex_count, uint32_t p_instance_count, uint32_t p_base_vertex, uint32_t p_first_instance) {
}

void RenderingDeviceDriverDeko3D::command_render_draw_indexed(CommandBufferID p_cmd_buffer, uint32_t p_index_count, uint32_t p_instance_count, uint32_t p_first_index, int32_t p_vertex_offset, uint32_t p_first_instance) {
}

void RenderingDeviceDriverDeko3D::command_render_draw_indexed_indirect(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride) {
}

void RenderingDeviceDriverDeko3D::command_render_draw_indexed_indirect_count(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer, uint64_t p_count_buffer_offset, uint32_t p_max_draw_count, uint32_t p_stride) {
}

void RenderingDeviceDriverDeko3D::command_render_draw_indirect(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride) {
}

void RenderingDeviceDriverDeko3D::command_render_draw_indirect_count(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer, uint64_t p_count_buffer_offset, uint32_t p_max_draw_count, uint32_t p_stride) {
}

void RenderingDeviceDriverDeko3D::command_render_bind_vertex_buffers(CommandBufferID p_cmd_buffer, uint32_t p_binding_count, const BufferID *p_buffers, const uint64_t *p_offsets, uint64_t p_dynamic_offsets) {
}

void RenderingDeviceDriverDeko3D::command_render_bind_index_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer, IndexBufferFormat p_format, uint64_t p_offset) {
}

void RenderingDeviceDriverDeko3D::command_render_set_blend_constants(CommandBufferID p_cmd_buffer, const Color &p_constants) {
}

void RenderingDeviceDriverDeko3D::command_render_set_line_width(CommandBufferID p_cmd_buffer, float p_width) {
}

RenderingDeviceDriver::PipelineID RenderingDeviceDriverDeko3D::render_pipeline_create(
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
    VectorView<PipelineSpecializationConstant> p_specialization_constants) {
	return PipelineID();
}

// ----- COMPUTE -----

void RenderingDeviceDriverDeko3D::command_bind_compute_pipeline(CommandBufferID p_cmd_buffer, PipelineID p_pipeline) {
}

void RenderingDeviceDriverDeko3D::command_bind_compute_uniform_sets(CommandBufferID p_cmd_buffer, VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count, uint32_t p_dynamic_offsets) {
}

void RenderingDeviceDriverDeko3D::command_compute_dispatch(CommandBufferID p_cmd_buffer, uint32_t p_x_groups, uint32_t p_y_groups, uint32_t p_z_groups) {
}

void RenderingDeviceDriverDeko3D::command_compute_dispatch_indirect(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset) {
}

RenderingDeviceDriver::PipelineID RenderingDeviceDriverDeko3D::compute_pipeline_create(ShaderID p_shader, VectorView<PipelineSpecializationConstant> p_specialization_constants) {
	return PipelineID();
}

// ----- RAYTRACING (unsupported) -----

RenderingDeviceDriver::AccelerationStructureID RenderingDeviceDriverDeko3D::blas_create(VectorView<AccelerationStructureGeometry> p_geometries, BitField<AccelerationStructureFlagBits> p_flags) {
	return AccelerationStructureID();
}

RenderingDeviceDriver::AccelerationStructureID RenderingDeviceDriverDeko3D::tlas_create(uint32_t p_max_instance_count, BitField<AccelerationStructureFlagBits> p_flags) {
	return AccelerationStructureID();
}

void RenderingDeviceDriverDeko3D::acceleration_structure_instance_write(uint8_t *r_driver_instance, const AccelerationStructureInstance &p_instance) {
}

void RenderingDeviceDriverDeko3D::acceleration_structure_free(AccelerationStructureID p_acceleration_structure) {
}

uint32_t RenderingDeviceDriverDeko3D::acceleration_structure_get_scratch_size_bytes(AccelerationStructureID p_acceleration_structure) {
	return 0;
}

RenderingDeviceDriver::RaytracingPipelineID RenderingDeviceDriverDeko3D::raytracing_pipeline_create(VectorView<PipelineShader> p_shaders, VectorView<uint32_t> p_raygen_shader_indices, VectorView<uint32_t> p_miss_shader_indices, VectorView<HitGroup> p_hit_groups, uint32_t p_max_trace_recursion_depth, ShaderID p_layout_defining_shader) {
	return RaytracingPipelineID();
}

void RenderingDeviceDriverDeko3D::raytracing_pipeline_free(RaytracingPipelineID p_pipeline) {
}

bool RenderingDeviceDriverDeko3D::raytracing_pipeline_get_shader_group_handles(RaytracingPipelineID p_pipeline, uint32_t p_group_index_offset, VectorView<uint32_t> p_group_indices, uint8_t *r_data, uint32_t p_data_stride_bytes) {
	return false;
}

void RenderingDeviceDriverDeko3D::command_build_blas(CommandBufferID p_cmd_buffer, AccelerationStructureID p_acceleration_structure, BufferID p_scratch_buffer) {
}

void RenderingDeviceDriverDeko3D::command_build_tlas(CommandBufferID p_cmd_buffer, AccelerationStructureID p_acceleration_structure, BufferID p_scratch_buffer, BufferID p_instance_buffer, uint32_t p_instance_offset, uint32_t p_instance_count) {
}

void RenderingDeviceDriverDeko3D::command_bind_raytracing_pipeline(CommandBufferID p_cmd_buffer, RaytracingPipelineID p_pipeline) {
}

void RenderingDeviceDriverDeko3D::command_bind_raytracing_uniform_set(CommandBufferID p_cmd_buffer, UniformSetID p_uniform_set, ShaderID p_shader, uint32_t p_set_index) {
}

void RenderingDeviceDriverDeko3D::command_trace_rays(CommandBufferID p_cmd_buffer, const ShaderBindingTable &p_raygen_sbt, const ShaderBindingTable &p_miss_sbt, const ShaderBindingTable &p_hit_sbt, uint32_t p_width, uint32_t p_height, uint32_t p_depth) {
}

// ----- QUERIES, LABELS, DEBUG & SUBMISSION -----

RenderingDeviceDriver::QueryPoolID RenderingDeviceDriverDeko3D::timestamp_query_pool_create(uint32_t p_query_count) {
	return QueryPoolID();
}

void RenderingDeviceDriverDeko3D::timestamp_query_pool_free(QueryPoolID p_pool_id) {
}

void RenderingDeviceDriverDeko3D::timestamp_query_pool_get_results(QueryPoolID p_pool_id, uint32_t p_query_count, uint64_t *r_results) {
}

uint64_t RenderingDeviceDriverDeko3D::timestamp_query_result_to_time(uint64_t p_result) {
	return 0;
}

void RenderingDeviceDriverDeko3D::command_timestamp_query_pool_reset(CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_query_count) {
}

void RenderingDeviceDriverDeko3D::command_timestamp_write(CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_index) {
}

void RenderingDeviceDriverDeko3D::command_begin_label(CommandBufferID p_cmd_buffer, const char *p_label_name, const Color &p_color) {
}

void RenderingDeviceDriverDeko3D::command_end_label(CommandBufferID p_cmd_buffer) {
}

void RenderingDeviceDriverDeko3D::command_insert_breadcrumb(CommandBufferID p_cmd_buffer, uint32_t p_data) {
}

void RenderingDeviceDriverDeko3D::begin_segment(uint32_t p_frame_index, uint32_t p_frames_drawn) {
	_frame_index = p_frame_index;
	_frames_drawn = p_frames_drawn;
}

void RenderingDeviceDriverDeko3D::end_segment() {
}

// ----- MISC -----

void RenderingDeviceDriverDeko3D::set_object_name(ObjectType p_type, ID p_driver_id, const String &p_name) {
}

uint64_t RenderingDeviceDriverDeko3D::get_resource_native_handle(DriverResource p_type, ID p_driver_id) {
	return 0;
}

uint64_t RenderingDeviceDriverDeko3D::get_total_memory_used() {
	return 0;
}

uint64_t RenderingDeviceDriverDeko3D::get_lazily_memory_used() {
	return 0;
}

const RenderingDeviceDriver::MultiviewCapabilities &RenderingDeviceDriverDeko3D::get_multiview_capabilities() {
	return multiview_capabilities;
}

const RenderingDeviceDriver::FragmentShadingRateCapabilities &RenderingDeviceDriverDeko3D::get_fragment_shading_rate_capabilities() {
	return fsr_capabilities;
}

const RenderingDeviceDriver::FragmentDensityMapCapabilities &RenderingDeviceDriverDeko3D::get_fragment_density_map_capabilities() {
	return fdm_capabilities;
}

String RenderingDeviceDriverDeko3D::get_api_name() const {
	return "Deko3D";
}

String RenderingDeviceDriverDeko3D::get_api_version() const {
	return "0.5.0";
}

String RenderingDeviceDriverDeko3D::get_pipeline_cache_uuid() const {
	return "tegra-x1-deko3d";
}

const RenderingDeviceDriver::Capabilities &RenderingDeviceDriverDeko3D::get_capabilities() const {
	return capabilities;
}

uint64_t RenderingDeviceDriverDeko3D::limit_get(Limit p_limit) {
	switch (p_limit) {
		case LIMIT_MAX_BOUND_UNIFORM_SETS:
			return 8;
		case LIMIT_MAX_FRAMEBUFFER_COLOR_ATTACHMENTS:
			return 8;
		case LIMIT_MAX_TEXTURES_PER_UNIFORM_SET:
		case LIMIT_MAX_SAMPLERS_PER_UNIFORM_SET:
			return 32;
		case LIMIT_MAX_STORAGE_BUFFERS_PER_UNIFORM_SET:
		case LIMIT_MAX_STORAGE_IMAGES_PER_UNIFORM_SET:
		case LIMIT_MAX_UNIFORM_BUFFERS_PER_UNIFORM_SET:
			return 16;
		case LIMIT_MAX_DRAW_INDEXED_INDEX:
			return UINT32_MAX;
		case LIMIT_MAX_FRAMEBUFFER_HEIGHT:
		case LIMIT_MAX_FRAMEBUFFER_WIDTH:
			return 16384;
		case LIMIT_MAX_TEXTURE_ARRAY_LAYERS:
			return 2048;
		case LIMIT_MAX_TEXTURE_SIZE_1D:
		case LIMIT_MAX_TEXTURE_SIZE_2D:
		case LIMIT_MAX_TEXTURE_SIZE_CUBE:
			return 16384;
		case LIMIT_MAX_TEXTURE_SIZE_3D:
			return 2048;
		case LIMIT_MAX_TEXTURES_PER_SHADER_STAGE:
		case LIMIT_MAX_SAMPLERS_PER_SHADER_STAGE:
			return 32;
		case LIMIT_MAX_STORAGE_BUFFERS_PER_SHADER_STAGE:
		case LIMIT_MAX_STORAGE_IMAGES_PER_SHADER_STAGE:
		case LIMIT_MAX_UNIFORM_BUFFERS_PER_SHADER_STAGE:
			return 16;
		case LIMIT_MAX_PUSH_CONSTANT_SIZE:
			return 128;
		case LIMIT_MAX_UNIFORM_BUFFER_SIZE:
			return DK_UNIFORM_BUF_MAX_SIZE; // 65536
		case LIMIT_MAX_VERTEX_INPUT_ATTRIBUTE_OFFSET:
			return 2047;
		case LIMIT_MAX_VERTEX_INPUT_ATTRIBUTES:
		case LIMIT_MAX_VERTEX_INPUT_BINDINGS:
			return 16;
		case LIMIT_MAX_VERTEX_INPUT_BINDING_STRIDE:
			return 2048;
		case LIMIT_MIN_UNIFORM_BUFFER_OFFSET_ALIGNMENT:
			return DK_UNIFORM_BUF_ALIGNMENT; // 256
		case LIMIT_MAX_COMPUTE_SHARED_MEMORY_SIZE:
			return 49152; // 48 KB
		case LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_X:
		case LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Y:
		case LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Z:
			return 65535;
		case LIMIT_MAX_COMPUTE_WORKGROUP_INVOCATIONS:
			return 1024;
		case LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_X:
		case LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_Y:
			return 1024;
		case LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_Z:
			return 64;
		case LIMIT_MAX_VIEWPORT_DIMENSIONS_X:
		case LIMIT_MAX_VIEWPORT_DIMENSIONS_Y:
			return 16384;
		case LIMIT_SUBGROUP_SIZE:
		case LIMIT_SUBGROUP_MIN_SIZE:
		case LIMIT_SUBGROUP_MAX_SIZE:
			return 32; // NVIDIA Maxwell warp size = 32
		case LIMIT_SUBGROUP_IN_SHADERS:
			return SHADER_STAGE_FRAGMENT_BIT | SHADER_STAGE_COMPUTE_BIT;
		case LIMIT_SUBGROUP_OPERATIONS:
			return SUBGROUP_BASIC_BIT | SUBGROUP_VOTE_BIT | SUBGROUP_ARITHMETIC_BIT | SUBGROUP_BALLOT_BIT | SUBGROUP_SHUFFLE_BIT | SUBGROUP_SHUFFLE_RELATIVE_BIT | SUBGROUP_QUAD_BIT;
		case LIMIT_MAX_SHADER_VARYINGS:
			return 32;
		default:
			return 0;
	}
}

bool RenderingDeviceDriverDeko3D::has_feature(Features p_feature) {
	switch (p_feature) {
		case SUPPORTS_HALF_FLOAT:
		case SUPPORTS_BUFFER_DEVICE_ADDRESS:
		case SUPPORTS_IMAGE_ATOMIC_32_BIT:
		case SUPPORTS_POINT_SIZE:
		case SUPPORTS_FRAGMENT_SHADER_WITH_ONLY_SIDE_EFFECTS:
			return true;
		default:
			return false;
	}
}

RenderingDeviceDriverDeko3D::RenderingDeviceDriverDeko3D(RenderingContextDriverDeko3D *p_context_driver) {
	context_driver = p_context_driver;
}

RenderingDeviceDriverDeko3D::~RenderingDeviceDriverDeko3D() {
	descriptor_pool.destroy();
	image_pool.destroy();
	code_pool.destroy();
	main_queue = nullptr;
}

#endif // DEKO3D_ENABLED
