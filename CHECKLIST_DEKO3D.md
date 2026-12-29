## Deko3D RDD Checklist

### M0: Clean Build & Capabilities
- [x] `initialize`
- [x] `get_capabilities`
- [x] `limit_get`
- [x] `has_feature`
- [x] `get_api_name` / `get_api_version` / `get_pipeline_cache_uuid`
- [x] `get_multiview_capabilities` / `get_fragment_shading_rate_capabilities` / `get_fragment_density_map_capabilities`

### M1: Swapchain, Commands & Clear Screen
- [ ] `command_queue_family_get` / `command_queue_create` / `command_queue_free`
- [ ] `command_pool_create` / `command_pool_reset` / `command_pool_free`
- [ ] `command_buffer_create` / `command_buffer_begin` / `command_buffer_end`
- [ ] `command_buffer_begin_secondary` / `command_buffer_execute_secondary` (Inline / No-op on single command stream)
- [ ] `swap_chain_create` / `swap_chain_resize` / `swap_chain_free`
- [ ] `swap_chain_acquire_framebuffer` / `swap_chain_get_render_pass` / `swap_chain_get_format` / `swap_chain_get_color_space`
- [ ] `render_pass_create` / `render_pass_free`
- [ ] `command_begin_render_pass` / `command_end_render_pass`
- [ ] `fence_create` / `fence_wait` / `fence_free`
- [ ] `semaphore_create` / `semaphore_free`
- [ ] `command_queue_execute_and_present`
- [ ] `begin_segment` / `end_segment`

### M2: Buffers, Textures, Samplers & Transfer
- [ ] `buffer_create` / `buffer_free` / `buffer_get_allocation_size`
- [ ] `buffer_map` / `buffer_unmap` / `buffer_persistent_map_advance`
- [ ] `buffer_set_texel_format` / `buffer_get_dynamic_offsets` / `buffer_get_device_address`
- [ ] `texture_create` / `texture_free` / `texture_get_allocation_size`
- [ ] `texture_create_shared` / `texture_create_shared_from_slice` / `texture_can_make_shared_with_format`
- [ ] `texture_get_copyable_layout` / `texture_get_data` / `texture_get_usages_supported_by_format`
- [ ] `sampler_create` / `sampler_free` / `sampler_is_format_supported_for_filter`
- [ ] `command_clear_buffer` / `command_copy_buffer`
- [ ] `command_copy_texture` / `command_resolve_texture`
- [ ] `command_clear_color_texture` / `command_clear_depth_stencil_texture`
- [ ] `command_copy_buffer_to_texture` / `command_copy_texture_to_buffer`

### M3: Shaders, Pipeline & First Draw
- [ ] `RenderingShaderContainerDeko3D::_set_code_from_spirv` (`TOOLS_ENABLED` only: SPIRV-Cross -> GLSL 460 -> `uam` `.dksh`)
- [ ] `shader_create_from_container` / `shader_free` / `shader_destroy_modules`
- [ ] `vertex_format_create` / `vertex_format_free`
- [ ] `render_pipeline_create` / `pipeline_free`
- [ ] `pipeline_cache_create` / `pipeline_cache_free` / `pipeline_cache_query_size` / `pipeline_cache_serialize` (No-op: `.dksh` shaders are pre-compiled)
- [ ] `command_bind_render_pipeline`
- [ ] `command_render_set_viewport` / `command_render_set_scissor`
- [ ] `command_render_bind_vertex_buffers` / `command_render_bind_index_buffer`
- [ ] `command_render_draw` / `command_render_draw_indexed`
- [ ] `command_render_set_blend_constants` / `command_render_set_line_width`

### M4: Uniforms, Offscreen Framebuffers & Barriers
- [ ] `uniform_set_create` / `uniform_set_free` / `uniform_sets_get_dynamic_offsets`
- [ ] `command_uniform_set_prepare_for_use` / `command_bind_render_uniform_sets`
- [ ] `command_bind_push_constants`
- [ ] `framebuffer_create` / `framebuffer_free`
- [ ] `command_next_render_subpass` / `command_render_clear_attachments`
- [ ] `command_pipeline_barrier`
- [ ] `command_render_draw_indirect` / `command_render_draw_indexed_indirect`

### M5: Compute & Memory Polish
- [ ] `compute_pipeline_create`
- [ ] `command_bind_compute_pipeline` / `command_bind_compute_uniform_sets`
- [ ] `command_compute_dispatch` / `command_compute_dispatch_indirect`
- [ ] `BumpPool` Upgrade -> Free-list / Sub-allocator (first-fit + coalescing + deferred free)
- [ ] `get_total_memory_used` / `get_lazily_memory_used`

### Unsupported / Keep Stubbed
- [x] `blas_create` / `tlas_create` / `raytracing_pipeline_*` / `command_trace_rays` (No RT hardware)
- [x] `command_render_draw_*_indirect_count` (Optional / Fallback)
- [x] `timestamp_query_pool_*` / `command_timestamp_*` (Optional profiling)
- [x] `command_begin_label` / `command_end_label` / `command_insert_breadcrumb` (Debug markers)
