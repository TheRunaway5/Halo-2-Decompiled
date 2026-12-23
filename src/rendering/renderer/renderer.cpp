#include "rendering/renderer/renderer_shader_directory.hpp"
#include "platform/startup_texture_fingerprints.hpp"
#include "rendering/renderer/renderer_pipeline_cache.hpp"
#include "rendering/renderer/scene_pass_dependencies.hpp"
#include "rendering/renderer/renderer_gpu_timings.hpp"
#include "rendering/renderer/framerate_counter.hpp"
#include "rendering/renderer/present_worker.hpp"
#include "rendering/renderer/renderer_shadow_bitmap_pages.hpp"
#include "rendering/renderer/renderer_upload_batch.hpp"
#include "rendering/renderer/host_buffer_memory.hpp"
#include "halo2/vulkan_portability.hpp"
#include "halo2/cinematic_letterbox.hpp"
#include "halo2/source_shadow_native_prefix_tu15.hpp"
#include "halo2/macos/bundle.hpp"
#include "halo2/macos/vulkan_math.hpp"
#include <numeric>
#include <functional>
#include <string_view>
#include <ranges>
#include "rendering/renderer/shader_constant_compare.hpp"
#include "rendering/renderer/renderer_image_residency.hpp"
#include "rendering/renderer/frame_vertex_reuse.hpp"
#include "rendering/renderer/frame_bsp_plan.hpp"
#include "rendering/renderer/frame_geometry_runs.hpp"
#include "rendering/models/model_material_runs.hpp"
#include "rendering/renderer/frame_material_updates.hpp"
#include "rendering/renderer/resident_vertex_indices.hpp"
#include "rendering/renderer/frame_vertex_upload_plan.hpp"
#include "rendering/renderer/presentation_copy_worker.hpp"
#include "rendering/models/model_skin_gpu.hpp"
#include "rendering/models/model_skin_cpu_materialization.hpp"
#include "rendering/renderer/frame_model_skin_plan.hpp"
#include "rendering/models/model_skin_vertices.hpp"
#include <cfenv>
#include <cerrno>
#include "rendering/renderer/material_descriptor_range.hpp"
#include "rendering/renderer/material_fog_phase.hpp"
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include "halo2/renderer.hpp"
#include "halo2/source_world_depth_input.hpp"
#include "halo2/source_model_depth_input.hpp"
#include "halo2/source_hologram_depth_input.hpp"
#include "halo2/source_world_depth_position_contract.hpp"
#include "halo2/source_world_depth_raster_contract.hpp"
#include "halo2/source_world_depth_scope.hpp"
#include "halo2/source_view_projection.hpp"
#include "halo2/temporal_upscaler.hpp"
#include "rendering/renderer/object_motion_blur_history.hpp"
#include "rendering/renderer/temporal_geometry.hpp"
#include "halo2/pstencil/light_response_material.hpp"
#include "halo2/pstencil/texture_accumulation_2003.hpp"
#include "halo2/atmosphere.hpp"
#include "halo2/menu_fog_state.hpp"
#include "halo2/bloom.hpp"
#include "halo2/math.hpp"
#include "halo2/vertex_program.hpp"
#include "halo2/bitmap_frame_animation.hpp"
#include "halo2/world_material_uniform.hpp"
#include "halo2/world_material.hpp"
#include "halo2/presentation_format.hpp"
#include "halo2/pstencil/capture_presentation.hpp"
#include "halo2/sampler.hpp"
#include "halo2/texture_program.hpp"
#include "halo2/water.hpp"
#include "halo2/bsp_postprocess.hpp"
#include "halo2/cinematic_crossfade_render.hpp"
#include "halo2/texture.hpp"
#include "halo2/source_weather_depth_alias.hpp"
#include "halo2/source_scene_copy_gpu.hpp"
#include "halo2/source_camouflage_material.hpp"
#include "halo2/source_vertex_extern.hpp"
#include "halo2/source_shader_state.hpp"
#include "halo2/scope_render.hpp"
#include "halo2/menu_projection.hpp"
#include "halo2/frontend_canvas.hpp"
#include "halo2/frontend_frame_sampling.hpp"
#include "halo2/frontend_post_raster.hpp"
#include "halo2/particle_renderer.hpp"
#include "halo2/source_decal_renderer.hpp"
#include "halo2/source_contrail_renderer.hpp"
#include "halo2/source_bsp_resident_plan.hpp"
#include "halo2/native_parallel.hpp"
#include "halo2/source_render_policy.hpp"
#include "halo2/source_bsp_admission.hpp"
#include "halo2/source_shader_lod.hpp"
#include "halo2/source_shadow_render.hpp"
#include "halo2/pstencil/frame.hpp"
#include "halo2/pstencil/geometry.hpp"
#include "halo2/pstencil/environment.hpp"
#include "halo2/pstencil/combined_environment.hpp"
#include "halo2/pstencil/adaptation.hpp"
#include "halo2/pstencil/detail.hpp"
#include "halo2/pstencil/specular_mask.hpp"
#include "halo2/path_tracing/render.hpp"
#include "halo2/path_tracing/scene.hpp"
#include "halo2/path_tracing/source_ambient.hpp"
#include "halo2/path_tracing/material_alias.hpp"
#include "halo2/path_tracing/geometry.hpp"
#include "halo2/path_tracing/material_residency.hpp"
#include "halo2/path_tracing/color_guide.hpp"
#include "halo2/path_tracing/lightmap_emission.hpp"
#include "halo2/source_shadow_draw_storage.hpp"
#include "rendering/renderer/resident_draw_storage.hpp"
#include "halo2/mainmenu_world_source.hpp"
#include "halo2/menu_world_vertex_source.hpp"
#include "halo2/native_world_kernel.hpp"
#include "halo2/native_fragment_kernel.hpp"
#include "native_world_kernels.generated.hpp"
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
#include "halo2/menu_world_native_packet.hpp"
#include "halo2/menu_world_depth.hpp"
#include "halo2/menu_world_entry_stencil.hpp"
#include "menu_world_vertex_catalog.generated.hpp"
#endif
#include <SDL_vulkan.h>
#include <vulkan/vulkan.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <deque>
#include <bit>
#include <charconv>
#include <atomic>
#include <cmath>
#include <chrono>
#include <cstring>
#include <new>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace halo2 {
namespace {
void check(VkResult result, const char* operation) {
    if (result != VK_SUCCESS) throw std::runtime_error(std::string(operation) + ": Vulkan result " + std::to_string(result));
}
// Retail12490 and the observed128C0 integer-depth setting use D24S8.
// Packed weather depth cannot be supplied by a D32/D16 fallback.
constexpr VkFormat source_depth_format=VK_FORMAT_D24_UNORM_S8_UINT;
constexpr VkImageUsageFlags source_depth_usage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|
    VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
void write_haze_trace(const std::filesystem::path &path,const void *data,std::size_t bytes) {
    std::ofstream file(path,std::ios::binary);
    if(!file.write(static_cast<const char *>(data),std::streamsize(bytes)))
        throw FormatError("cannot write actual live title haze trace");
}
std::array<float,49> haze_trace_frame(const PatchyFogFrame &frame) {
    std::array<float,49> words;
    for(unsigned i=0;i<4;++i)std::copy(frame.weights[i].begin(),frame.weights[i].end(),words.begin()+i*4);
    for(unsigned i=0;i<8;++i)std::copy(frame.rows[i].begin(),frame.rows[i].end(),words.begin()+16+i*4);
    words.back()=frame.vertical;
    return words;
}
bool source_depth_supported(VkPhysicalDevice physical,VkImageFormatProperties &image) {
    VkFormatProperties format;
    vkGetPhysicalDeviceFormatProperties(physical,source_depth_format,&format);
    constexpr VkFormatFeatureFlags required=VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT|
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    if((format.optimalTilingFeatures&required)!=required)return false;
    const auto result=vkGetPhysicalDeviceImageFormatProperties(physical,source_depth_format,
        VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,source_depth_usage,0,&image);
    if(result==VK_ERROR_FORMAT_NOT_SUPPORTED)return false;
    check(result,"query original integer-depth image support");
    return (image.sampleCounts&VK_SAMPLE_COUNT_1_BIT) && image.maxMipLevels>=1 && image.maxArrayLayers>=1;
}
std::vector<std::uint32_t> shader_file(const std::filesystem::path& directory,const char* name) {
    const auto path = directory / name;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) throw std::runtime_error("cannot open shader " + path.string());
    const auto end = file.tellg();
    if (end <= 0 || end % 4 != 0) throw std::runtime_error("invalid SPIR-V length");
    std::vector<std::uint32_t> words(static_cast<std::size_t>(end) / 4);
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(words.data()), end)) throw std::runtime_error("short SPIR-V read");
    return words;
}
VKAPI_ATTR VkBool32 VKAPI_CALL debug_callback(VkDebugUtilsMessageSeverityFlagBitsEXT,
    VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* data, void*) {
    std::cerr << "Vulkan validation: " << data->pMessage << '\n';
    return VK_FALSE;
}
RenderViewport model_viewport(const ModelView& view,VkExtent2D extent) {
    if(view.source_ui_viewport) {
        const auto &r=*view.source_ui_viewport;
        return {float(r[1]),float(r[0]),float(r[3]-r[1]),float(r[2]-r[0])};
    }
    if(view.full_surface)
        return full_surface_viewport({view.left,view.top,view.width,view.height},extent.width,extent.height);
    const auto canvas=frontend_canvas(extent.width,extent.height);
    return {canvas.left+view.left*canvas.scale,canvas.top+view.top*canvas.scale,
        view.width*canvas.scale,view.height*canvas.scale};
}
std::int16_t camouflage_camera_edge(float value) {
    if(!std::isfinite(value) || value<-32768.f || value>=32768.f)
        throw FormatError("Camouflage source viewport exceeds its signed camera rectangle");
    return std::int16_t(value);
}
glm::mat4 view_projection(const Camera& camera, VkExtent2D extent, bool title = false,
                         std::optional<Vec2> clip_planes = {}) {
    const glm::vec3 eye(camera.position.x, camera.position.y, camera.position.z);
    const glm::vec3 forward = camera.oriented ? glm::vec3(camera.forward.x, camera.forward.y, camera.forward.z) : glm::vec3(std::cos(camera.pitch) * std::cos(camera.yaw),
                            std::cos(camera.pitch) * std::sin(camera.yaw), std::sin(camera.pitch));
    const glm::vec3 up = camera.oriented ? glm::vec3(camera.up.x, camera.up.y, camera.up.z) : glm::vec3(0, 0, 1);
    const float aspect = float(extent.width) / float(extent.height);
    const auto planes=clip_planes.value_or(title?Vec2{.015625f,1024.f}:Vec2{.05f,10000.f});
    if(!std::isfinite(planes.x) || !std::isfinite(planes.y) || planes.x<=0 || planes.y<=planes.x)
        throw FormatError("invalid camera clipping planes");
    auto projection = glm::perspective(camera_vertical_field_of_view(camera, aspect), aspect,
        planes.x,planes.y); // Retail 00467014/18 for title and authored UI cameras.
    projection[0][0] *= camera.projection_clip_scale.x;
    projection[1][1] *= camera.projection_clip_scale.y;
    projection[2][0] -= camera.projection_clip_offset.x;
    projection[2][1] += camera.projection_clip_offset.y;
    projection[1][1] *= -1;
    return projection * glm::lookAt(eye, eye + forward, up);
}
glm::mat4 source_water_reflection_clip(const std::array<ShaderVector,7> &constants) {
    // Original12D30 already produced the complete view/projection products.
    // Their common W normalization cancels in perspective division. Retain
    // every source row and convert only source-up clipY to Vulkan-down clipY.
    // No camera pose, aspect, clipping plane or GLM perspective is rebuilt.
    glm::mat4 result;
    for(unsigned row=0;row<4;++row)for(unsigned column=0;column<4;++column) {
        const auto value=constants[row][column];
        if(!std::isfinite(value))throw FormatError("Water reflection source clip coefficient is nonfinite");
        result[column][row]=row==1?-value:value;
    }
    return result;
}
// The view-projection the native world kernels draw with, for Path Tracing's
// raster: source rows c0..c3 are Original 12D30's view/projection products
// (clip Y up, W scaled by a common factor). The ordinary camera can use a
// different field of view (campaign views: about 80 against 71 degrees), so
// a path-traced frame would not line up with the authored overlays, glow
// layers and effects drawn with the source rows. X and Y come from the
// source, rescaled to the ordinary camera's W; Z keeps the ordinary depth
// mapping, which the source W-depth path does not use. Empty unless both
// describe the same eye and view direction (their W rows agree).
template<std::size_t N>
std::optional<glm::mat4> source_view_clip(const std::array<ShaderVector,N> &rows,const glm::mat4 &ordinary) {
    static_assert(N>=4);
    const auto row=[&](unsigned r){return glm::vec4(ordinary[0][r],ordinary[1][r],ordinary[2][r],ordinary[3][r]);};
    const auto source=[&](unsigned r){return glm::vec4(rows[r][0],rows[r][1],rows[r][2],rows[r][3]);};
    const auto ordinary_w=row(3),source_w=source(3);
    const float ordinary_length=glm::length(glm::vec3(ordinary_w)),source_length=glm::length(glm::vec3(source_w));
    if(!(ordinary_length>0.f) || !(source_length>0.f) || !std::isfinite(source_length))return {};
    const float scale=ordinary_length/source_length;
    const auto difference=source_w*scale-ordinary_w;
    if(glm::length(glm::vec3(difference))>1.e-3f*ordinary_length ||
       std::abs(difference.w)>1.e-3f*std::max(1.f,std::abs(ordinary_w.w)))return {};
    glm::mat4 result=ordinary;
    for(unsigned column=0;column<4;++column) {
        result[column][0]=rows[0][column]*scale;
        result[column][1]=-rows[1][column]*scale;
    }
    for(unsigned column=0;column<4;++column)for(unsigned r=0;r<2;++r)
        if(!std::isfinite(result[column][r]))return {};
    return result;
}
} // namespace

struct Renderer::Impl {
    std::filesystem::path shader_directory{runtime_shader_directory(detail::renderer_shader_directory())};
    std::vector<std::uint32_t> shader(const char* name)const{return shader_file(shader_directory,name);}
    // One platform window retains one Vulkan instance/surface across scene
    // devices. Destroying the old scene must not tear down the native surface
    // underlying the new scene's first image acquisition.
    struct Presentation {
        SDL_Window *window{};
        VkInstance instance{};
        VkDebugUtilsMessengerEXT debug{};
        VkSurfaceKHR surface{};
        std::uint32_t api_version{};
        bool validation{};
        ~Presentation() {
            if(surface)vkDestroySurfaceKHR(instance,surface,nullptr);
            if(debug) {
                const auto destroy=reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
                    vkGetInstanceProcAddr(instance,"vkDestroyDebugUtilsMessengerEXT"));
                if(destroy)destroy(instance,debug,nullptr);
            }
            if(instance)vkDestroyInstance(instance,nullptr);
        }
    };
    std::shared_ptr<Presentation> presentation;
    bool measure_frames{};
    RendererFrameTiming frame_timing;
    std::ofstream timing_report;
    std::unique_ptr<detail::RendererGpuTimings> gpu_timings;
    std::uint64_t gpu_timing_serial{};
    SourceShadowNativePrefixTu15Stats timing_previous_shadow_prefix{};
    unsigned timing_frame{};
    std::chrono::steady_clock::time_point timing_previous{};
    FramerateCounter framerate_counter;
    using PresentClock=detail::PresentWorker::Clock;
    struct PresentTiming {
        double interval{};
        PresentClock::time_point begin{},cpu_done{};
        std::string tail;
    };
    std::unique_ptr<detail::PresentWorker> presenter;
    std::optional<PresentTiming> present_timing;
    PresentClock::time_point present_started{};
    bool presenting{},count_present{},present_invalidated{},present_unavailable{};
    std::uint64_t asynchronous_presents{},overlapped_views{};

    void timing_header(double timing_interval,PresentClock::duration duration) {
        timing_report<<timing_frame++<<'\t'<<timing_interval<<'\t'
            <<std::chrono::duration<double,std::milli>(duration).count();
        for(const auto value:{frame_timing.fence_ms,frame_timing.global_constants_ms,
            frame_timing.view_constants_ms,frame_timing.geometry_pack_ms,frame_timing.geometry_upload_ms,
            frame_timing.geometry_diagnostics_ms,frame_timing.acquire_ms,frame_timing.commands_ms,
            frame_timing.submit_ms,frame_timing.present_ms,frame_timing.screenshot_ms})timing_report<<'\t'<<value;

    }
    void finish_presentation(bool wait=true) {
        if(!presenting)return;
        const auto receipt=presenter->finish(wait);
        if(!receipt) {
            ++overlapped_views;
            return;
        }
        presenting=false;
        const auto result=receipt->result;
        if(result==VK_ERROR_OUT_OF_DATE_KHR || result==VK_SUBOPTIMAL_KHR) {
            // Another view can already be using this target generation.
            // Record the request separately until its next preparation
            // boundary. A resize or settings change can still set dirty.
            present_invalidated=true;
        } else check(result,"present frame");
        if(count_present && (result==VK_SUCCESS || result==VK_SUBOPTIMAL_KHR))
            framerate_counter.presented(receipt->completed);
        if(frame_timing.measured)
            frame_timing.present_ms=std::chrono::duration<double,std::milli>(receipt->completed-present_started).count();
        if(present_timing) {
            const auto &row=*present_timing;
            // Record the actual return, regardless of when it was collected.
            timing_header(row.interval,std::max(row.cpu_done,receipt->completed)-row.begin);
            timing_report<<row.tail<<'\n'<<std::flush;
            present_timing.reset();
            if(!timing_report)throw FormatError("Write renderer presentation timings");
        }
    }
    bool prepare_presenter() {
        if(presenter)return true;
        if(present_unavailable)return false;
        try {presenter=std::make_unique<detail::PresentWorker>(&vkQueuePresentKHR);}
        catch(const std::system_error&) {present_unavailable=true;return false;}
        return true;
    }
    bool group_input_diagnostic_done{};
    std::vector<Vertex> dynamic_vertex_staging;
    struct DynamicImageUpdate {std::vector<std::byte> pixels;bool pending{};};
    std::map<unsigned,DynamicImageUpdate> dynamic_images;
    std::vector<unsigned> pending_images;
    VkBuffer dynamic_image_buffer{};
    VkDeviceMemory dynamic_image_memory{};
    VkDeviceSize dynamic_image_capacity{};
    SDL_Window* window{};
    DisplaySettings display_preferences;
    DisplaySettings* shared_display=&display_preferences;
    VkInstance instance{};
    VkDebugUtilsMessengerEXT debug{};
    VkSurfaceKHR surface{};
    VkPhysicalDevice physical{};
    VkDevice device{};
    std::unique_ptr<detail::RendererPipelineCache> pipeline_cache;
    detail::StartupTextureFingerprints* startup_fingerprints{};
    VkQueue queue{};
    std::uint32_t queue_family{};
    std::string gpu;
    SourceWorldDeviceState source_world_device;
    VkSwapchainKHR swapchain{};
    VkFormat format{}, depth_format{};
    VkExtent2D extent{};
    VkExtent2D presentation_extent{};
    struct DrawableSize {int width{},height{};};
    DrawableSize world_drawable{};
    DrawableSize sample_drawable() const {
        DrawableSize size;
        SDL_Vulkan_GetDrawableSize(window,&size.width,&size.height);
        return size;
    }
    // Only the command executor issues tickets. Any copy can consume the
    // current ticket once. A stale copy cannot retire a newer preparation.
    std::uint64_t issued_drawable{};
    std::atomic<std::uint64_t> pending_drawable{};
    bool prepared_queries_polled{};
    std::uint64_t target_generation{};
    std::optional<std::uint32_t> last_submitted_color;
    bool source_double_buffer{};
    std::uint64_t source_frames_submitted{};
    bool lens_precise_queries{};
    std::unique_ptr<SourceLensQueryGpu> lens_queries;
    std::unique_ptr<SourceLensDrawGpu> lens_reflections;
    std::vector<SourceLensQueryResult> lens_query_results;
    std::uint64_t lens_query_revision{};
    std::size_t lens_retirement_tokens{};
    bool lens_queries_polled{};
    const std::thread::id renderer_executor=std::this_thread::get_id();
    void touch_lens_queries() noexcept {
        lens_queries_polled=false;
        if(lens_query_revision!=std::numeric_limits<std::uint64_t>::max())++lens_query_revision;
    }
    void harvest_lens_queries() {
        if(!lens_queries)return;
        auto completed=lens_queries->completed();
        lens_query_results.insert(lens_query_results.end(),completed.begin(),completed.end());
    }
    void poll_lens_queries() {
        if(!lens_queries || !lens_queries->pending())return;
        // The pool reset is recorded in the producing command buffer. Until
        // that submission retires, availability can still describe the previous
        // generation of the same slot. Leave both pools and the pending IDs
        // untouched. The regular post-fence harvest runs before the next reset.
        const auto status=vkGetFenceStatus(device,fence);
        if(status==VK_NOT_READY)return;
        check(status,"poll lens query submission");
        harvest_lens_queries();
    }
    std::array<bool,2> source_color_written{};
    std::vector<VkImage> presentation_images;
    unsigned active_internal_width{},active_internal_height{},active_detail{};
    Upscaler active_upscaler=Upscaler::Off;
    UpscalingQuality active_upscaling_quality=UpscalingQuality::Quality;
    std::unique_ptr<TemporalUpscaler> temporal_upscaler;
    std::unique_ptr<ObjectMotionBlurPass> object_motion_blur;
    struct ObjectMotionView {
        ObjectMotionBlurHistory world,foreground;
        std::array<std::uint64_t,3> camera_epochs{};
        std::optional<VkRect2D> clip;
    };
    std::vector<ObjectMotionView> object_motion_views;
    std::uint64_t object_motion_frame{};
    std::chrono::steady_clock::time_point object_motion_time{};
    pstencil::GraphicsMode object_motion_mode=pstencil::GraphicsMode::Original;
    pstencil::GraphicsMode temporal_graphics_mode=pstencil::GraphicsMode::Original;
    std::unique_ptr<NativeUpscaler> prepared_upscaler;
    Upscaler prepared_method=Upscaler::Off;
    UpscalingQuality prepared_quality=UpscalingQuality::Quality;
    VkExtent2D prepared_input{},prepared_output{};
    std::vector<VkImage> images;
    std::vector<VkImageView> views;
    std::vector<VkFramebuffer> framebuffers;
    // Presentation completion is tied to each acquired image, per Vulkan's semaphore reuse rule.
    std::vector<VkSemaphore> present_ready;
    VkImage depth{};
    VkDeviceMemory depth_memory{};
    VkImageView depth_view{};
    VkImageView depth_attachment_view{};
    VkRenderPass render_pass{};
    VkImageLayout scene_layout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkRenderPass continuation_pass{}, fog_pass{};
    VkRenderPass projected_depth_read_pass{};
    bool projected_depth_quad_enabled{};
    std::vector<VkFramebuffer> fog_framebuffers;
    VkPipeline fog_pipeline{};
    std::map<std::string_view,VkPipeline> fog_pipelines;
    VkPipelineLayout fog_layout{};
    VkDescriptorSetLayout fog_texture_layout{};
    VkDescriptorPool fog_pool{};
    VkDescriptorSet fog_descriptor{};
    std::array<VkDescriptorSet,4> view_fog_descriptors{};
    std::array<VkBuffer,4> view_fog_buffers{};
    std::array<VkDeviceMemory,4> view_fog_memories{};
    SourceFogDrawControls fog_draw_controls{};
    VkSampler fog_depth_sampler{}, fog_gradient_sampler{};
    VkBuffer fog_buffer{};
    VkDeviceMemory fog_memory{};
    VkRenderPass patchy_pass{};
    VkFramebuffer patchy_framebuffer{};
    VkPipeline patchy_noise_pipeline{},patchy_composite_pipeline{};
    std::map<std::string_view,VkPipeline> patchy_noise_pipelines,patchy_composite_pipelines;
    VkPipelineLayout patchy_layout{};
    VkDescriptorSetLayout patchy_texture_layout{};
    VkDescriptorPool patchy_pool{};
    std::array<VkDescriptorSet,2> patchy_descriptors{};
    std::array<VkBuffer,2> patchy_buffers{};
    std::array<VkDeviceMemory,2> patchy_memories{};
    std::array<VkBuffer,2> patchy_quad_buffers{};
    std::array<VkDeviceMemory,2> patchy_quad_memories{};
    VkSampler patchy_sampler{};
    VkExtent2D patchy_extent{};
    PatchyFogState patchy_state;
    std::uint32_t patchy_random{};
    std::uint64_t patchy_trace_frame{};
    VkPipelineLayout bloom_layout{};
    VkDescriptorSetLayout bloom_texture_layout{};
    VkDescriptorPool bloom_pool{};
    // Reserve two channel boundaries; the measured settled title/profile
    // and title/keyboard states each submit one. Every boundary owns four
    // constants until the GPU completes.
    static constexpr unsigned popup_channel_count=2;
    static constexpr unsigned postprocess_count=7+4*popup_channel_count;
    // 0..6: world bloom/filter; the remaining slots are full-size UI blur.
    std::array<VkDescriptorSet,postprocess_count> bloom_descriptors{};
    std::array<VkBuffer,postprocess_count> bloom_buffers{};
    std::array<VkDeviceMemory,postprocess_count> bloom_memories{};
    std::map<std::string_view,VkPipeline> bloom_filter_pipelines,bloom_composite_pipelines,scene_filter_pipelines;
    std::array<VkPipeline,postprocess_count> postprocess_pipelines{};
    VkPipeline crt_pipeline{},display_pipeline{};
    VkPipelineLayout crt_layout{},display_layout{};
    std::array<VkFramebuffer,2> bloom_framebuffers{};
    VkExtent2D bloom_extent{};
    std::optional<float> bloom_threshold;
    std::optional<PixelProgram> scene_filter;
    bool bloom_scene_initialized{};
    VkRenderPass accumulation_pass{};
    VkRenderPass world_accumulation_pass{},foreground_accumulation_pass{};
    VkFramebuffer accumulation_framebuffer{};
    VkImage accumulation_image{};
    VkDeviceMemory accumulation_memory{};
    VkImageView accumulation_view{};
    VkRenderPass water_reflection_pass{},water_copy_pass{};
    VkFramebuffer water_reflection_framebuffer{},water_copy_framebuffer{};
    VkPipeline water_copy_pipeline{};
    VkDescriptorPool water_copy_pool{};
    std::array<VkDescriptorSet,4> water_copy_descriptors{};
    std::array<VkBuffer,4> water_copy_buffers{};
    std::array<VkDeviceMemory,4> water_copy_memories{};
    bool water_scene_initialized{};
    std::size_t material_count{};
    std::vector<unsigned> environment_materials;
    std::vector<unsigned> pstencil_texture_mask_materials;
    std::vector<unsigned> pstencil_environment_companions;
    std::vector<std::unique_ptr<Material>> pstencil_environment_owned;
    std::set<unsigned> pstencil_environment_companion_slots;
    std::optional<unsigned> pstencil_environment_carrier_layer;
    std::optional<Texture> pstencil_visor_cube;
    std::vector<std::optional<unsigned>> source_material_layers;
    std::vector<std::array<unsigned,2>> source_material_identities;
    std::vector<std::vector<unsigned>> source_layer15_passes;
    std::vector<std::vector<unsigned>> world_before, world_after, world_bloom;
    std::vector<std::array<unsigned,5>> camouflage_variants;
    std::vector<std::uint32_t> camouflage_original_layers;
    std::vector<bool> camouflage_scene_materials;
    std::vector<bool> camouflage_group_materials;
    std::array<std::vector<VkDescriptorSet>,4> camouflage_descriptors;
    std::array<std::unique_ptr<SourceSceneCopyGpu>,4> camouflage_copies;
    bool hologram_scene_required{};
    struct HologramCopy {std::unique_ptr<SourceSceneCopyGpu> image;bool pending{};};
    std::vector<HologramCopy> hologram_copies;
    std::unique_ptr<SourceWorldDrawStorage> hologram_storage;
    std::vector<bool> texture_camera_materials;
    bool texture_camera_scene_required{};
    std::array<std::vector<VkDescriptorSet>,2> texture_camera_descriptors;
    std::array<std::unique_ptr<SourceSceneCopyGpu>,2> texture_camera_copies;
    std::array<SourceSceneCopyGpuBinding,2> texture_camera_bindings{};
    std::array<std::optional<SourceSceneCopyContext>,2> texture_camera_copy_contexts;
    std::array<std::int32_t,2> texture_camera_coordinate_extent{};
    std::array<bool,2> texture_camera_pending{},texture_camera_produced{},texture_camera_before_produced{};
    std::uint64_t texture_camera_epoch{};
    std::uint64_t texture_camera_submit_serial{};
    std::array<bool,4> camouflage_copy_pending{};
    std::unique_ptr<SourceWeatherDepthAlias> camouflage_alias;
    bool camouflage_alias_pending{};
    VkRenderPass camouflage_alias_pass{};
    VkFramebuffer camouflage_alias_framebuffer{};
    std::vector<bool> baked_materials;
    std::map<std::pair<unsigned,unsigned>,VkDescriptorSet> geometry_descriptors;
    VkPipelineLayout pipeline_layout{},source_world_depth_layout{};
    std::vector<SourceWorldDepthMaterialIdentity> source_world_depth_identities;
    std::vector<const Material*> source_depth_constructor_materials;
    std::vector<Vertex> source_depth_constructor_atlas;
    // The depth input's resident atlas whose bytes were last compared with
    // source_depth_constructor_atlas. Both buffers are immutable while this
    // renderer and its resident plan live, so one comparison per buffer pair
    // suffices. HALO2_REFERENCE_DEPTH_ATLAS_EVERY_FRAME=1 compares every frame.
    std::span<const Vertex> compared_depth_atlas;
    VkPipeline pipeline{}, sky_pipeline{};
    VkPipeline light_volume_pipeline{};
    bool light_volume_materials{};
    VkPipeline overlay{},popup_tint_pipeline{},player_flash_pipeline{},ui_backdrop_pipeline{};
    VkPipeline player_flash_darken_pipeline{},player_flash_invert_pipeline{};
    VkPipeline source_water_alpha_clear_pipeline{};
    VkPipeline ui_pipeline{};
    VkPipeline ui_frame_pipeline{},ui_frame_backdrop_pipeline{};
    VkPipelineLayout ui_frame_layout{};
    VkPipelineLayout vista_loading_layout{};
    std::array<VkPipeline,3> vista_loading_pipelines{};
    std::vector<std::optional<VistaLoadingMaterial>> vista_loading_materials;
    std::vector<bool> source_loading_wait_materials;
    std::vector<bool> network_transition_materials;
    std::map<std::string_view,std::array<VkPipeline,5>> hud_pipelines;
    std::vector<unsigned> hud_materials;
    std::vector<bool> ui_emblem_materials;
    std::vector<bool> ui_full_surfaces;
    std::vector<bool> ui_widescreen_backgrounds;
    std::vector<UiFrameExtension> ui_frame_extensions;
    std::vector<unsigned> ui_frame_widths;
    struct ForwardPipeline {
        unsigned blend{};
        ForwardRasterState state;
        VkPipeline handle{}, sky_handle{};
        bool extended_vertex_bank{};
        std::optional<std::array<std::uint32_t,60>> controls;
        bool emblem_w_depth{};
        bool pstencil_mask{};
        bool camouflage_alias{};
        unsigned native_kernel=~0u;
        bool base_world{};
        bool source_world_depth{};
        bool source_model_depth{};
        // Source depth has exactly two variants of each *completed*
        // pipeline, indexed by the model-receiver flag.
        std::array<unsigned,2> depth_variants{~0u,~0u};
    };
    static std::array<std::uint32_t,60> combiner_controls(std::array<std::uint32_t,60> program) {
        std::fill(program.begin()+10,program.begin()+26,0);
        program[43]=program[44]=0;
        return program;
    }
    static bool native_kernel_matches(const NativeWorldKernelEntry& entry,const Material& material) {
        const auto bytes=std::as_bytes(entry.vertex_program);
        return (material.forward_pass || material.static_lightmap_pass) &&
            entry.declaration==pack_source_vertex_declaration(material.vertex_declaration,material.world_vertex_input_transform) &&
            entry.extended_vertex_bank==bool(material.vertex_bank) && bytes.size()==material.vertex_program.size() &&
            std::equal(bytes.begin(),bytes.end(),material.vertex_program.begin());
    }
    static unsigned lookup_native_world_kernel(const Material &material) {
        const auto declaration=pack_source_vertex_declaration(material.vertex_declaration,material.world_vertex_input_transform);
        const bool extended=bool(material.vertex_bank);
        const auto size=material.vertex_program.size();
        const auto bucket_key=[](const PackedSourceVertexDeclaration &decl,bool ext,std::size_t bytes) {
            std::uint64_t h=14695981039346656037ull;
            for(auto w:decl){h^=w;h*=1099511628211ull;}
            h^=std::uint64_t(ext);h*=1099511628211ull;
            h^=std::uint64_t(bytes);h*=1099511628211ull;
            return h;
        };
        static const auto index=[&] {
            std::unordered_map<std::uint64_t,std::vector<unsigned>> map;
            const auto &entries=generated_native_world_kernels::entries;
            map.reserve(entries.size()*2);
            for(unsigned k=0;k<entries.size();++k) {
                const auto &e=entries[k];
                const auto bytes=std::as_bytes(e.vertex_program);
                map[bucket_key(e.declaration,e.extended_vertex_bank,bytes.size())].push_back(k);
            }
            return map;
        }();
        const auto found=index.find(bucket_key(declaration,extended,size));
        if(found==index.end())return ~0u;
        const auto &entries=generated_native_world_kernels::entries;
        for(unsigned kernel:found->second) {
            const auto &entry=entries[kernel];
            const auto bytes=std::as_bytes(entry.vertex_program);
            if(entry.declaration==declaration && entry.extended_vertex_bank==extended &&
               bytes.size()==size && std::equal(bytes.begin(),bytes.end(),material.vertex_program.begin()))
                return kernel;
        }
        return ~0u;
    }
    static VkFormat vulkan_texture_format(std::uint16_t format) {
        if(format==native_rgba32f)return VK_FORMAT_R32G32B32A32_SFLOAT;
        if(format==14)return VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
        if(format==15)return VK_FORMAT_BC2_UNORM_BLOCK;
        if(format==16)return VK_FORMAT_BC3_UNORM_BLOCK;
        return VK_FORMAT_R8G8B8A8_UNORM;
    }
    detail::FramePipelineSlots active_forward_pipeline_indices;
    std::array<detail::FramePipelineSlots,4> view_native_pipeline_indices,source_depth_pipelines;
    detail::MaterialFamilies material_families;
    std::vector<unsigned> native_world_kernel_indices;
    std::vector<ForwardPipeline> forward_pipelines;
    std::mutex native_forward_pipeline_mutex;
    std::map<std::pair<unsigned,std::array<std::uint32_t,60>>,unsigned> native_forward_variants;
    std::vector<unsigned> pstencil_response_phases;
    std::vector<unsigned> forward_pipeline_indices;
    VkPipelineLayout overlay_layout{};
    VkCommandPool command_pool{};
    VkCommandBuffer command{};
    VkSemaphore acquired{};
    VkFence fence{};
    VkBuffer vertex_buffer{};
    VkDeviceSize resident_index_offset{};
    VkDeviceMemory vertex_memory{};
    VkBuffer debug_buffer{},skin_input{};
    VkDeviceMemory skin_input_memory{};
    VkDeviceSize skin_input_size{};
    bool can_stage_skin{},staged_last_frame{},staging_pending{};
    PresentationCopyWorker::Changes overwritten_skin;
    VkDeviceMemory debug_memory{};
    // VkBuffer values can be recycled after retirement. The skin-input
    // descriptor cache also needs this owner's actual allocation generation.
    std::uint64_t debug_buffer_generation{1};
    std::unique_ptr<PresentationCopyWorker> presentation_copy_worker;
    std::unique_ptr<ModelSkinGpu> model_skin_gpu;
    VkBuffer light_volume_buffer{};
    VkDeviceMemory light_volume_memory{};
    std::size_t light_volume_capacity{};
    std::vector<LightVolumeInstance> light_volumes;
    std::vector<LightVolumeVertex> light_volume_staging;
    std::vector<bool> light_volume_slots;
    std::vector<ParticleDraw> particle_draws;
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
    std::unique_ptr<ParticleRenderer> particle_renderer;
    std::vector<RendererParticleView::Use> prepared_particle_views;
#endif
#if HALO2_SOURCE_DECALS_AVAILABLE
    std::unique_ptr<SourceDecalRenderer> decal_renderer;
#if HALO2_SOURCE_CONTRAILS_AVAILABLE
    std::unique_ptr<SourceContrailRenderer> contrail_renderer;
#endif
#endif
    std::shared_ptr<const ShaderFunctionTables> light_volume_tables;
    struct LightVolumeDraw { std::uint32_t first{},count{},material{}; float sort_depth{}; };
    std::size_t debug_capacity = 100000;
    static constexpr std::size_t dynamic_limit = 30000000;
    std::uint32_t vertex_count{};
    const SourceBspResidentPlan *bsp_resident_plan{};
    std::array<detail::FrameBspPlan,4> bsp_frame_plans;
    std::uint64_t resident_bsp_admission_views{},resident_bsp_admitted{},resident_bsp_hidden{};
    std::uint64_t bsp_plan_views{},bsp_plan_hits{},bsp_depth_hidden{};
    struct Draw {
        std::uint32_t first{}, count{}, material{}, lightmap{};
        VkDescriptorSet descriptor{}; int cluster=-1;
        std::uint32_t source_section=0xffffffffu,source_part=0xffffffffu;
        bool source_resident{};
        // Index into this frame's owner-constant descriptor aliases.
        std::size_t object_alias=std::numeric_limits<std::size_t>::max();
        // Capture-only, borrowed from this frame's completed BSP plan.
        std::optional<SourceBspDrawToken> observed_bsp_token;
        std::optional<SourceBspPartBinding> observed_bsp_binding;
        const SourceBspResidentPart* observed_bsp_part{};
        std::span<const Vertex> observed_bsp_vertices;
        std::size_t observed_object=std::numeric_limits<std::size_t>::max();
        bool source_depth_owned{};
        std::uint8_t visibility_view=0xff;
        bool source_visible{};
        const SourceModelDepthInput* source_model_depth_owned{};
        const SourceHologramDepthInput* source_hologram_depth_owned{};
        std::uint32_t source_depth_first{},source_depth_count{};
        SourceBspDrawKey source_depth_key;
    };
    using DrawKey=detail::FrameDrawKey;
    static DrawKey draw_key(const Vertex &vertex) {
        return detail::frame_draw_key(vertex);
    }
    struct SharedImage {
        VkDevice device{}; VkImage image{}; VkDeviceMemory memory{}; VkImageView view{},cube_view{};
        ~SharedImage() {
            if(view)vkDestroyImageView(device,view,nullptr);
            if(cube_view)vkDestroyImageView(device,cube_view,nullptr);
            if(image)vkDestroyImage(device,image,nullptr);
            if(memory)vkFreeMemory(device,memory,nullptr);
        }
    };
    struct GpuTexture { VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}, cube_view{}; VkDescriptorSet descriptor{};
        std::shared_ptr<SharedImage> shared_image;
        std::uint32_t width{}, height{}, mip_count{}, depth{}; std::uint16_t format{};
        // Metadata for this exact uploaded page, never a fabricated fallback
        // binding. Pixel ownership remains in the source material bank.
        Texture source_shape;
        std::uint64_t source_pixel_fingerprint{};
        bool source_mutated{};
        bool source_image{};
    };
    void destroy_gpu_texture(GpuTexture &texture) {
        if(texture.shared_image){texture.shared_image.reset();texture={};return;}
        if(texture.view)vkDestroyImageView(device,texture.view,nullptr);
        if(texture.cube_view)vkDestroyImageView(device,texture.cube_view,nullptr);
        if(texture.image)vkDestroyImage(device,texture.image,nullptr);
        if(texture.memory)vkFreeMemory(device,texture.memory,nullptr);
        texture={};
    }

    bool capture_bsp_draw_bindings=[] {
        const auto* value=std::getenv("HALO2_CAPTURE_BSP_DRAW_BINDINGS");
        if(!value || !*value || std::strcmp(value,"0")==0)return false;
        if(std::strcmp(value,"1")!=0)throw FormatError("HALO2_CAPTURE_BSP_DRAW_BINDINGS must be explicitly0 or1");
        return true;
    }();
    template<class T> static std::uint64_t observed_handle(T value) {
        if constexpr(std::is_pointer_v<T>)return std::uint64_t(reinterpret_cast<std::uintptr_t>(value));
        else return std::uint64_t(value);
    }
    std::map<std::uint64_t,RendererObservedImageBinding> observed_image_views;
    std::map<std::uint64_t,RendererObservedDescriptor> observed_descriptors;
    std::map<std::uint64_t,std::vector<std::uint32_t>> observed_shader_modules;
    std::map<std::uint64_t,RendererObservedPipeline> observed_pipelines;
    void observe_texture_views(const GpuTexture& page,VkFormat actual_format) {
        if(!capture_bsp_draw_bindings)return;
        RendererObservedImageBinding image;image.image=observed_handle(page.image);
        image.width=page.width;image.height=page.height;image.depth=page.depth;
        image.layers=page.source_shape.layers;image.mip_count=page.mip_count;image.format=actual_format;
        image.image_owner_known=true;
        for(auto view:{page.view,page.cube_view})if(view) {
            image.view=observed_handle(view);observed_image_views[image.view]=image;
        }
    }
    void observe_descriptor_writes(const VkWriteDescriptorSet* writes,std::size_t count) {
        if(object_draw_storage)object_draw_storage->descriptors_written({writes,count});
        if(!capture_bsp_draw_bindings)return;
        for(std::size_t n=0;n<count;++n) {
            const auto& write=writes[n];auto& descriptor=observed_descriptors[observed_handle(write.dstSet)];
            descriptor.handle=observed_handle(write.dstSet);
            if(write.descriptorType==VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER && write.pImageInfo) {
                for(unsigned j=0;j<write.descriptorCount;++j) {
                    unsigned table{},stage{};
                    if(write.dstBinding<4){table=0;stage=write.dstBinding+write.dstArrayElement+j;}
                    else if(write.dstBinding==5 || write.dstBinding==6){table=write.dstBinding-4;stage=write.dstArrayElement+j;}
                    else continue;
                    if(stage>=4)continue;
                    const auto& actual=write.pImageInfo[j];RendererObservedImageBinding image;
                    if(const auto found=observed_image_views.find(observed_handle(actual.imageView));found!=observed_image_views.end())image=found->second;
                    image.present=true;image.view=observed_handle(actual.imageView);image.sampler=observed_handle(actual.sampler);image.layout=actual.imageLayout;
                    descriptor.images[table][stage]=image;
                }
            } else if((write.dstBinding==4 || write.dstBinding==7) && write.pBufferInfo && write.descriptorCount==1) {
                const auto& actual=*write.pBufferInfo;
                descriptor.buffers[write.dstBinding==4?0:1]={observed_handle(actual.buffer),actual.offset,actual.range};
            }
        }
    }
    void observe_descriptor_copies(std::span<const VkCopyDescriptorSet> copies) {
        if(object_draw_storage)object_draw_storage->descriptors_copied(copies);
        if(!capture_bsp_draw_bindings)return;
        for(const auto &copy:copies) {
            const auto source=observed_descriptors.find(observed_handle(copy.srcSet));
            if(source==observed_descriptors.end() || copy.srcBinding!=copy.dstBinding ||
               copy.srcArrayElement || copy.dstArrayElement)
                throw FormatError("Actual owner descriptor copy escaped its observed source bank");
            auto &target=observed_descriptors[observed_handle(copy.dstSet)];target.handle=observed_handle(copy.dstSet);
            if(copy.srcBinding<4 && copy.descriptorCount==1)
                target.images[0][copy.dstBinding]=source->second.images[0][copy.srcBinding];
            else if((copy.srcBinding==5 || copy.srcBinding==6) && copy.descriptorCount==4)
                target.images[copy.dstBinding-4]=source->second.images[copy.srcBinding-4];
            else if(copy.srcBinding==7 && copy.descriptorCount==1)
                target.buffers[1]=source->second.buffers[1];
            else throw FormatError("Actual owner descriptor copy has an unsupported binding extent");
        }
    }
    void observe_shader(VkShaderModule module,std::span<const std::uint32_t> words) {
        if(capture_bsp_draw_bindings)observed_shader_modules[observed_handle(module)]={words.begin(),words.end()};
    }
    void observe_pipeline(VkPipeline handle,const VkGraphicsPipelineCreateInfo& info) {
        if(!capture_bsp_draw_bindings)return;
        RendererObservedPipeline result;result.handle=observed_handle(handle);
        result.layout=observed_handle(info.layout);result.render_pass=observed_handle(info.renderPass);
        const auto& r=*info.pRasterizationState;result.raster={r.depthClampEnable,r.rasterizerDiscardEnable,std::uint32_t(r.polygonMode),r.cullMode,std::uint32_t(r.frontFace),r.depthBiasEnable};
        result.raster_floats={r.depthBiasConstantFactor,r.depthBiasClamp,r.depthBiasSlopeFactor,r.lineWidth};
        const auto& d=*info.pDepthStencilState;result.depth_bounds={d.minDepthBounds,d.maxDepthBounds};result.depth={d.depthTestEnable,d.depthWriteEnable,std::uint32_t(d.depthCompareOp),d.depthBoundsTestEnable,d.stencilTestEnable};
        const auto stencil=[](const VkStencilOpState& s){return std::array<std::uint32_t,7>{std::uint32_t(s.failOp),std::uint32_t(s.passOp),std::uint32_t(s.depthFailOp),std::uint32_t(s.compareOp),s.compareMask,s.writeMask,s.reference};};
        result.stencil={stencil(d.front),stencil(d.back)};
        const auto& b=info.pColorBlendState->pAttachments[0];result.blend={b.blendEnable,std::uint32_t(b.srcColorBlendFactor),std::uint32_t(b.dstColorBlendFactor),std::uint32_t(b.colorBlendOp),std::uint32_t(b.srcAlphaBlendFactor),std::uint32_t(b.dstAlphaBlendFactor),std::uint32_t(b.alphaBlendOp),b.colorWriteMask};
        const auto& sample=*info.pMultisampleState;result.samples={std::uint32_t(sample.rasterizationSamples),sample.sampleShadingEnable,sample.alphaToCoverageEnable,sample.alphaToOneEnable};result.minimum_sample_shading=sample.minSampleShading;
        if(sample.pSampleMask)result.sample_mask.assign(sample.pSampleMask,sample.pSampleMask+(unsigned(sample.rasterizationSamples)+31)/32);
        if(info.pDynamicState)for(unsigned n=0;n<info.pDynamicState->dynamicStateCount;++n)result.dynamic_states.push_back(info.pDynamicState->pDynamicStates[n]);
        result.assembly={std::uint32_t(info.pInputAssemblyState->topology),info.pInputAssemblyState->primitiveRestartEnable};
        const auto& input=*info.pVertexInputState;
        for(unsigned j=0;j<input.vertexBindingDescriptionCount;++j){const auto& v=input.pVertexBindingDescriptions[j];result.vertex_bindings.push_back({v.binding,v.stride,std::uint32_t(v.inputRate)});}
        for(unsigned j=0;j<input.vertexAttributeDescriptionCount;++j){const auto& v=input.pVertexAttributeDescriptions[j];result.vertex_attributes.push_back({v.location,v.binding,std::uint32_t(v.format),v.offset});}
        for(unsigned j=0;j<info.stageCount;++j) {
            const auto& actual=info.pStages[j];RendererObservedPipelineShader shader;shader.stage=actual.stage;shader.module=observed_handle(actual.module);
            shader.words=observed_shader_modules.at(shader.module);
            if(const auto* s=actual.pSpecializationInfo) {
                for(unsigned k=0;k<s->mapEntryCount;++k){const auto& e=s->pMapEntries[k];shader.specialization_entries.push_back({e.constantID,e.offset,std::uint32_t(e.size)});}
                const auto* bytes=static_cast<const std::byte*>(s->pData);shader.specialization_bytes.assign(bytes,bytes+s->dataSize);
            }
            result.shaders.push_back(std::move(shader));
        }
        observed_pipelines[result.handle]=std::move(result);
    }
    std::vector<Draw> draws;
    FrameModelSkinPlan skin_plan_scratch;
    std::vector<GpuTexture> textures;
    std::vector<GpuTexture> scene_targets;
    // The world is reconstructed before any interface geometry is drawn.
    // These targets retain the presentation size even at the lowest quality.
    bool world_upscaling_enabled=true,frame_has_game_world=true;
    bool theater_still_requested{},theater_still_internal{};
    std::vector<GpuTexture> native_ui_colors;
    std::vector<VkImage> native_ui_images;
    std::vector<VkFramebuffer> native_ui_framebuffers,native_ui_fog_framebuffers;
    GpuTexture native_ui_depth,native_ui_scene;
    VkExtent2D native_ui_extent{};
    VkRenderPass native_ui_pass{};
    VkDescriptorPool native_ui_pool{};
    std::array<VkDescriptorSet,postprocess_count> native_ui_descriptors{};
    bool native_ui_scene_initialized{};
    struct TextureStaging { VkBuffer buffer{}; VkDeviceMemory memory{}; };
    std::vector<TextureStaging> texture_staging;
    detail::TextureUploadBatch texture_upload_batch;
    VkBuffer texture_upload_buffer{};
    VkDeviceMemory texture_upload_memory{};
    void *texture_upload_mapping{};
    bool batch_texture_uploads{},texture_upload_pool_failed{};
    std::vector<GpuTexture> detail_textures, bump_textures, lightmap_textures;
    std::vector<GpuTexture> auxiliary_textures;
    std::vector<std::array<std::vector<GpuTexture>,4>> animated_textures;
    std::vector<std::array<std::uint32_t,4>> wanted_frames, bound_frames;
    // Materials whose wanted animated frames changed since the last bind; the
    // per-frame rebinding visits only these instead of every material.
    std::vector<std::uint32_t> frame_dirty_materials;std::vector<std::uint8_t> frame_dirty;
    std::vector<std::array<VkSampler,4>> stage_samplers;
    std::vector<std::array<ShaderTextureState,4>> stage_sampler_states;
    std::vector<bool> scope_materials;
    std::vector<VkDescriptorSet> scope_descriptors;
    std::unique_ptr<ScopeRender> scope_render;
    std::vector<SourceShadowPlanMaterial> shadow_materials;
    std::vector<SourceShadowRawPlanMaterial> raw_shadow_materials;
    std::unique_ptr<SourceShadowRender> shadow_render;
    std::unique_ptr<pstencil::Render> pstencil_render;
    // Borrow the existing asset owner; inactive RT retains no geometry/image
    // snapshots. The explicit binder guarantees the Mesh lifetime.
    const Mesh* path_tracing_source_mesh{};
    // Shaders that lit the map's lightmap bake (by shader datum): their
    // surfaces are light sources to the path tracer too.
    std::unordered_map<std::uint32_t,path_tracing::LightmapEmission> path_tracing_emissions;
    struct PathTracingState {
        std::array<std::unique_ptr<path_tracing::Render>,5> renderers;
        std::array<std::optional<path_tracing::Scene>,5> scenes;
        std::array<std::unique_ptr<ResidentDrawStorage>,5> sky_storage;
        std::array<std::unique_ptr<ResidentDrawStorage>,4> ambient_storage;
        // The static world (resident BSP) of each view's ray scene. While its
        // source identity and alias bindings are unchanged, its converted
        // triangles are kept and only dynamic geometry is rebuilt per frame.
        struct StaticWorld {
            std::uint64_t key{};
            bool valid{};
            std::vector<path_tracing::MaterialAliasKey> keys; // Unique (unowned, material, lightmap).
            std::vector<std::uint32_t> bound;                 // Ray material each key resolved to.
        };
        std::array<StaticWorld,5> static_world;
    };
    bool path_tracing_fragment_stores{};
    // VK_KHR_acceleration_structure + VK_KHR_ray_query were enabled: Path
    // Tracing traverses with the GPU's ray-tracing hardware.
    bool path_tracing_hardware_rays{};
    std::unique_ptr<PathTracingState> path_tracing_state;
    void retire_path_tracing_storage() {
        if(!path_tracing_state)return;
        if(std::ranges::any_of(path_tracing_state->renderers,[](const auto& renderer){return bool(renderer);}))
            pipeline_cache->publish();
        path_tracing_state.reset();
    }
    void release_path_tracing() {
        if(!path_tracing_state)return;
        if(std::any_of(path_tracing_state->renderers.begin(),path_tracing_state->renderers.end(),[](const auto& p){return bool(p);}))
            check(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"retire Path Tracing resources");
        retire_path_tracing_storage();
    }
    std::vector<std::uint8_t> pstencil_caster_materials;
    std::unique_ptr<SourceShadowDrawStorage> shadow_storage;
    SourceWorldDrawDescriptorStats raw_shadow_descriptor_stats;
    std::unique_ptr<SourceWorldDrawStorage> raw_shadow_storage;
    std::unique_ptr<SourceWorldDrawStorage> effect_light_storage;
    std::vector<bool> effect_light_materials;
    std::vector<unsigned> effect_light_blends;
    std::vector<ForwardRasterState> material_forward_states;
    std::vector<unsigned> material_forward_blends;
    std::vector<bool> accumulation_materials;
    // A material whose own selected pass is source layer 7 (self-illumination)
    // and which has no lighting pass, such as a character's inset lights. The
    // original submits it with the other layer 7 passes, after every
    // lightmap pass; drawn with the texture-mapping passes it would be
    // overwritten by the lightmap pass of the surface beneath it.
    std::vector<bool> emissive_forward_materials;
    // Texture stages a light material binds to its shadow buffer (extern 13).
    std::vector<std::uint8_t> shadow_stage_masks;
    // A shadowed projected light's depth target (TU1.5 target 9, 48ED0): the
    // layer 10 casters render into it before the main pass and the light's
    // layer 11 comparison passes sample it. The color image only keeps the
    // pass compatible with the light pipelines; nothing reads it.
    struct LightShadowTarget {
        VkImage color{},depth{};
        VkDeviceMemory color_memory{},depth_memory{};
        VkImageView color_view{},attachment_view{},sample_view{};
        VkFramebuffer framebuffer{};
    };
    std::vector<LightShadowTarget> light_shadow_targets;
    VkRenderPass light_shadow_pass{};
    static constexpr std::uint32_t light_shadow_size=512;
    std::unique_ptr<ResidentDrawStorage> object_draw_storage;
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
    std::unique_ptr<MenuWorldNativeDraw> menu_world_native;
    std::unique_ptr<MenuWorldNativeDraw> effect_light_native;
    std::unique_ptr<MenuWorldNativeDraw> hologram_native;
    std::array<std::unique_ptr<MenuWorldNativeDraw>,2> raw_shadow_native;
    bool menu_world_reported{};
    using MenuWorldDrawPair=std::pair<std::size_t,std::optional<std::size_t>>;
    using MenuWorldDrawMap=std::map<DrawKey,std::vector<MenuWorldDrawPair>>;
#endif
    GpuTexture cube_fallback, volume_fallback, image_fallback;
    GpuTexture fog_gradient;
    GpuTexture patchy_bitmap,patchy_target;
    GpuTexture bloom_scene;
    GpuTexture water_scene,water_reflection,water_refraction,water_depth;
    GpuTexture particle_scene;
    bool particle_scene_initialized{};
    SourceParticleSamplerBank particle_sampler_state{};
    const BspAtmosphere *bsp_bank{};
    std::unique_ptr<BspPostprocess> bsp_postprocess;
    bool campaign_cinematic{};
    CinematicBloomOverride campaign_bloom;
    std::unique_ptr<CinematicCrossfadeRender> cinematic_crossfade;
    CinematicCrossfadeFrame campaign_crossfade;
    std::optional<float> campaign_letterbox_aspect;
    bool campaign_capture_completed{};
    std::optional<BspPostprocessState> bsp_postprocess_state;
    std::vector<GpuTexture> bsp_postprocess_textures;
    std::map<const Texture *,GpuTexture> weather_sprites;
    VkSampler weather_sprite_sampler{};
    bool weather_large_points{};
    bool weather_wide_lines{};
    std::vector<std::unique_ptr<SourceWeatherPointRender>> weather_point_renderers;
    std::vector<std::unique_ptr<SourceWeatherLineRender>> weather_line_renderers;
    std::vector<std::unique_ptr<SourceWeatherPlateRender>> weather_plate_renderers;
    std::vector<std::unique_ptr<SourceWeatherDepthAlias>> weather_aliases;
    std::unique_ptr<SourceWeatherDepthAlias> source_framebuffer_depth_aliases;
    std::vector<bool> weather_alias_pending;
    std::array<GpuTexture,2> bloom_targets{};
    std::vector<bool> after_fog;
    std::vector<unsigned> projected_decal_layers;
    std::vector<unsigned> planar_materials;
    std::map<unsigned,MaterialPass> planar_passes;
    std::vector<std::array<unsigned,3>> world_planar_materials;
    std::map<unsigned,MaterialPass> fog_material_passes;
    // Rebuilt after each residency change, including remapped child slots.
    // Only immutable metadata is indexed. Times, shader inputs and selected
    // frames still come from the current view and object.
    struct MaterialBindings {
        const MaterialPass* pass{};
        const std::array<std::int32_t,8>* switches{};
        const ShaderAnimation* animation{};
        const std::vector<BitmapFrameAnimation>* bitmaps{};
    };
    std::vector<MaterialBindings> material_bindings;
    std::map<unsigned,ShaderAnimation> owner_material_animations;
    std::map<unsigned,std::vector<BitmapFrameAnimation>> owner_bitmap_animations;
    std::map<unsigned,std::array<std::int32_t,8>> fog_material_switches;
    std::vector<unsigned> material_roots;
    std::vector<std::vector<ShaderRemap>> view_direction_remaps,view_fog_remaps;
    // The map and authored mappings are immutable after initialization. Keep
    // its order and stable pass addresses without walking unrelated nodes.
    std::vector<std::pair<unsigned,const MaterialPass *>> view_direction_materials;
    static bool view_diagnostic_flag(const char* name) {
        const auto saved_errno=errno;
        const auto *value=std::getenv(name);
        const bool enabled=value && *value;
        errno=saved_errno;return enabled;
    }
    const bool reference_view_direction_scan=view_diagnostic_flag("HALO2_REFERENCE_VIEW_DIRECTION_SCAN");
    const bool reference_view_material_reuse=view_diagnostic_flag("HALO2_REFERENCE_VIEW_MATERIAL_REUSE");
    const bool reference_raw_shadow_descriptors=view_diagnostic_flag("HALO2_REFERENCE_RAW_SHADOW_DESCRIPTORS");
    const bool collect_raw_shadow_descriptors=view_diagnostic_flag("HALO2_RAW_SHADOW_DESCRIPTOR_STATS");
    const bool collect_view_reuse_stats=view_diagnostic_flag("HALO2_VIEW_MATERIAL_REUSE_STATS");
    std::uint64_t view_reuse_views{},view_reuse_slots{},view_reuse_hits{};
    const bool reference_view_lighting=view_diagnostic_flag("HALO2_REFERENCE_VIEW_LIGHTING") ||
        view_diagnostic_flag("HALO2_REFERENCE_FOG_PASS_MAP") ||
        view_diagnostic_flag("HALO2_REFERENCE_MATERIAL_BANK_WRITES");
    const bool verify_view_lighting=view_diagnostic_flag("HALO2_VERIFY_VIEW_LIGHTING");
    std::uint64_t light_slots{},light_direct{};
    const bool reference_foreground_layout=view_diagnostic_flag("HALO2_REFERENCE_FOREGROUND_LAYOUT");
    const bool reference_model_layout=view_diagnostic_flag("HALO2_REFERENCE_MODEL_LAYOUT");
    const bool collect_model_layout_stats=view_diagnostic_flag("HALO2_MODEL_LAYOUT_STATS");
    std::uint64_t model_layout_banks{},model_layout_vertices{},model_layout_runs{};
    const bool collect_foreground_layout_stats=view_diagnostic_flag("HALO2_FOREGROUND_LAYOUT_STATS");
    std::uint64_t foreground_layout_views{},foreground_layout_vertices{},foreground_layout_runs{};
    std::array<detail::ViewMaterialUpdates,4> view_material_updates;
    std::vector<std::array<float,2>> material_lighting_brightness;
    std::vector<int> water_material_definitions;
    std::vector<bool> water_materials;
    std::vector<bool> water_edge_materials;
    bool source_water_alpha_order=[] {
        const auto* reference=std::getenv("HALO2_REFERENCE_EARLY_WATER_MASK");
        return !reference || !*reference || std::strcmp(reference,"0")==0;
    }();
    std::vector<std::array<bool,2>> water_texture_bindings;
    VkBuffer material_buffer{};
    VkDeviceMemory material_memory{};
    void *material_mapping{};
    std::size_t material_buffer_capacity{};
    bool base_camera_initialized{};
    std::optional<std::array<ShaderVector,7>> base_camera;
    VkBuffer vertex_bank_buffer{};
    VkDeviceMemory vertex_bank_memory{};
    VkDeviceSize vertex_bank_stride{};
    using VertexBankUniform=PackedVertexProgramBank;
    static_assert(sizeof(VertexBankUniform)==2544);
    static VertexBankUniform source_vertex_bank(const Material &material) {
        VertexBankUniform result;
        if(!material.vertex_bank)return result;
        if(!material.forward_pass)
            throw FormatError("draw vertex globals require an authored forward pass");
        return pack_vertex_program_bank(*material.vertex_bank);
    }
    std::vector<VertexBankUniform> vertex_bank_uniforms;
    // Native programs already address logical c0..191 through the explicit
    // camera/fog/material/extended banks. Vulkan injects no reserved constants.
    std::uint32_t source_constant_mode=0x11;
    // Existing world passes use integer W depth. Native source startup
    // selects that same mode; each pass retains its authored raster policy.
    std::uint32_t source_depth_mode=2;
    std::uint32_t source_depth_write=1,source_depth_function=0x203,source_depth_bias=0;
    std::array<std::uint32_t,8> source_output_state=renderer_cold_output_values;
    std::array<std::uint32_t,4> source_coordinate_registers=renderer_passthrough_registers;
    std::vector<bool> extended_vertex_banks;
    std::vector<bool> required_owner_prt_banks;
    std::vector<std::size_t> changed_vertex_banks;
    using MaterialUniform=WorldMaterialUniform;
    std::vector<MaterialUniform> material_uniforms;
    // Reuse storage only. Owner lighting, programs and descriptor contents
    // are computed anew for every frame. Each upload worker owns one view.
    std::vector<MaterialUniform> object_uniforms;
    detail::NativeMaterialBank object_gpu_uniforms;
    std::array<detail::NativeMaterialBank,4> depth_uniforms;
    std::vector<bool> pstencil_environment_materials;
    std::vector<bool> pstencil_combined_visors;
    std::vector<std::optional<unsigned>> pstencil_neutral_detail_stages;
    std::vector<bool> pstencil_combined_environment_strengths,pstencil_polished_armor;
    std::vector<const pstencil::EnvironmentParameters*> pstencil_environment_parameters;
    std::vector<std::uint32_t> material_blend_colors;
    std::vector<std::optional<ObjectColors>> material_object_render_colors;
    // Pixel remaps address fragments before the assembled combiner stages.
    // These CPU offsets are part of the active program, beyond its GPU words.
    std::vector<std::array<std::uint8_t,8>> material_fragment_offsets;
    std::vector<std::size_t> changed_materials;
    std::vector<std::uint8_t> material_pending,vertex_bank_pending;
    std::vector<std::uint8_t> material_bank0_mutated,vertex_bank_mutated;
    void mark_material_changed(std::size_t index) {
        material_bank0_mutated[index]=1;
        if(!material_pending[index]) {
            for(auto& updates:view_material_updates)updates.invalidate(unsigned(index));
            material_pending[index]=1;
            changed_materials.push_back(index);
        }
    }
    void mark_vertex_bank_changed(std::size_t index) {
        vertex_bank_mutated[index]=1;
        if(!vertex_bank_pending[index]) {vertex_bank_pending[index]=1;changed_vertex_banks.push_back(index);}
    }
    VkDeviceSize material_stride{};
    VkDescriptorSetLayout texture_layout{};
    VkDescriptorPool texture_pool{};
    VkSampler sampler{};
    VkSampler lightmap_sampler{};
    std::map<std::pair<ShaderTextureState,unsigned>,VkSampler> authored_samplers;
    bool sampler_anisotropy{}, custom_border_color{}, sampler_mirror_clamp{}, sampler_non_seamless_cube{};
    VkPhysicalDeviceLimits sampler_limits{};
    bool dirty{}, can_capture{};
    std::uint64_t diagnostic_frame{};
    std::optional<Vec3> scene_clear;
    std::optional<MenuAtmosphere> atmosphere;
    std::optional<BspAtmosphere> title_atmosphere_source;
    bool bsp_atmosphere{};

    static bool shadow_texture_equal(const Texture &a,const Texture &b) {
        if(a.width!=b.width || a.height!=b.height || a.format!=b.format ||
           a.layers!=b.layers || a.depth!=b.depth || a.pixels!=b.pixels || a.mips.size()!=b.mips.size())return false;
        for(std::size_t i=0;i<a.mips.size();++i) {
            const auto &x=a.mips[i],&y=b.mips[i];
            if(std::tie(x.width,x.height,x.depth,x.offset,x.size)!=
               std::tie(y.width,y.height,y.depth,y.offset,y.size))return false;
        }
        return true;
    }
    static std::uint64_t texture_pixel_fingerprint(const Texture &texture) {
        static const bool reference=[] {const auto *p=std::getenv("HALO2_REFERENCE_TEXTURE_FINGERPRINTS");return p && *p;}();
        return reference?detail::texture_bytes_fnv1a({texture.pixels.data(),texture.pixels.size()}):texture.pixels.fingerprint();
    }
    static void shadow_resident_identity(const Mesh &mesh,unsigned slot,const SourceShadowMaterial &record) {
        const auto &authored=record.material;
        const auto &material=mesh.materials[slot];
        if(!authored.forward_pass || authored.forward_pass_index>=authored.passes.size() ||
           !material.forward_pass || material.forward_pass_index!=authored.forward_pass_index ||
           material.source_shader_datum!=authored.source_shader_datum ||
           material.forward_vertex!=authored.forward_vertex ||
           material.forward_raster!=authored.forward_raster || material.forward_blend!=authored.forward_blend ||
           material.vertex_program!=authored.vertex_program ||
           material.vertex_declaration!=authored.vertex_declaration ||
           material.world_vertex_input_transform!=authored.world_vertex_input_transform ||
           material.texture_states!=authored.texture_states)
            throw FormatError("resident shadow slot differs from its authored pass");
        const Texture *actual[]{&material.diffuse,&material.detail,&material.bump,&material.auxiliary};
        const Texture *expected[]{&authored.diffuse,&authored.detail,&authored.bump,&authored.auxiliary};
        for(unsigned stage=0;stage<4;++stage) {
            if(record.external_targets[stage]==10)continue;
            const auto &frames=authored.animated_textures[stage];
            const auto &resident_frames=material.animated_textures[stage];
            if(frames.size()!=resident_frames.size() ||
               !std::equal(frames.begin(),frames.end(),resident_frames.begin(),shadow_texture_equal) ||
               (!shadow_texture_equal(*actual[stage],*expected[stage]) &&
                std::none_of(frames.begin(),frames.end(),[&](const auto &frame){return shadow_texture_equal(*actual[stage],frame);})))
                throw FormatError("resident shadow image differs from its authored bitmap/mip bank");
        }
    }
    void shadow_residency(const Mesh &mesh,std::span<const SourceShadowPlanMaterial> resident) {
        std::set<unsigned> slots;
        for(const auto &entry:resident) {
            if(!entry.authored || entry.material_slot>=mesh.materials.size() ||
               !slots.insert(entry.material_slot).second)
                throw FormatError("invalid resident source shadow slot");
            shadow_resident_identity(mesh,entry.material_slot,*entry.authored);
            const auto &authored=entry.authored->material;
            const auto &material=mesh.materials[entry.material_slot];
            const auto &pass=authored.passes.at(authored.forward_pass_index);
            const auto phase=pass.vertex_shader.ends_with("\\shadow_buffer_generation")?
                SourceShadowPhase::Generate:SourceShadowPhase::Apply;
            validate_source_shadow_plan_material(*entry.authored,phase);
            const auto program=decode_vertex_program(material.vertex_program);
            if(program.relative_constants || !program.count)
                throw FormatError("resident shadow slot lacks admitted world program");
        }
        shadow_materials.assign(resident.begin(),resident.end());
    }
    void raw_shadow_residency(const Mesh &mesh,std::span<const SourceShadowRawPlanMaterial> resident) {
        std::set<unsigned> slots;
        for(const auto &entry:resident) {
            if(!entry.authored || entry.material_slot>=mesh.materials.size() ||
               !slots.insert(entry.material_slot).second)
                throw FormatError("invalid resident raw source shadow slot");
            shadow_resident_identity(mesh,entry.material_slot,*entry.authored);
            const auto &material=entry.authored->material;
            const auto &pass=material.passes.at(material.forward_pass_index);
            const auto &resident_material=mesh.materials[entry.material_slot];
            if(resident_material.selected_shader_lod!=material.selected_shader_lod ||
               resident_material.forward_pass_index>=resident_material.passes.size() ||
               resident_material.passes[resident_material.forward_pass_index].template_pass!=pass.template_pass ||
               resident_material.passes[resident_material.forward_pass_index].implementation!=pass.implementation)
                throw FormatError("resident raw shadow slot differs from its selected source LOD/pass");
            const auto phase=pass.vertex_shader.ends_with("\\shadow_buffer_generation")?
                SourceShadowPhase::Generate:SourceShadowPhase::Apply;
            validate_source_shadow_raw_material(*entry.authored,phase);
        }
        raw_shadow_materials.assign(resident.begin(),resident.end());
    }

    ~Impl() {
        try{finish_presentation();}
        catch(const std::exception& error){std::cerr<<"Final Vulkan presentation: "<<error.what()<<'\n';}
        presenter.reset();
        if(asynchronous_presents && std::getenv("HALO2_LOCAL_PUBLICATION_STATS"))
            std::cerr<<"Queued display: submitted="<<asynchronous_presents<<" preparing_during_present="<<overlapped_views<<'\n';
        if(resident_bsp_admission_views)
            std::cerr<<"Resident BSP admission: views="<<resident_bsp_admission_views
                <<" admitted="<<resident_bsp_admitted<<" hidden="<<resident_bsp_hidden<<'\n';
        if(bsp_plan_views)
            std::cerr<<"Resident BSP plans: views="<<bsp_plan_views<<" reused="<<bsp_plan_hits
                <<" hidden_depth_draws="<<bsp_depth_hidden<<'\n';
        if(collect_view_reuse_stats)
            std::cerr<<"View material reuse: views="<<view_reuse_views<<" slots="<<view_reuse_slots
                <<" hits="<<view_reuse_hits<<'\n';
        if(collect_view_reuse_stats)
            std::cerr<<"View lighting: slots="<<light_slots<<" direct="<<light_direct<<'\n';
        if(collect_raw_shadow_descriptors) {
            const auto &stats=raw_shadow_descriptor_stats;
            std::cerr<<"Raw shadow descriptors: reference="<<reference_raw_shadow_descriptors
                <<" uploads="<<stats.uploads<<" uploaded_sets="<<stats.uploaded_sets
                <<" pools="<<stats.pools<<" resets="<<stats.resets<<" allocation_calls="<<stats.allocation_calls
                <<" allocated_sets="<<stats.allocated_sets<<" reused_sets="<<stats.reused_sets<<'\n';
        }
        if(collect_model_layout_stats)
            std::cerr<<"Retained model layout: banks="<<model_layout_banks<<" vertices="<<model_layout_vertices
                <<" runs="<<model_layout_runs<<'\n';
        if(collect_foreground_layout_stats)
            std::cerr<<"Foreground layout views="<<foreground_layout_views<<" vertices="<<foreground_layout_vertices
                <<" runs="<<foreground_layout_runs<<'\n';
        presentation_copy_worker.reset();
        if (device) {
            vkDeviceWaitIdle(device);
            if(gpu_timings) {
                try{gpu_timings->harvest();}
                catch(const std::exception &error){std::cerr<<"Final GPU timing: "<<error.what()<<'\n';}
                gpu_timings.reset();
            }
            for(auto &copy:texture_camera_copies)copy.reset();texture_camera_pending={};
            model_skin_gpu.reset();
            release_texture_staging();
            release_texture_upload_pool();
            destroy_swapchain();
            prepared_upscaler.reset();
            cinematic_crossfade.reset();
            if(bloom_pool)vkDestroyDescriptorPool(device,bloom_pool,nullptr);
            if(bloom_layout)vkDestroyPipelineLayout(device,bloom_layout,nullptr);
            if(bloom_texture_layout)vkDestroyDescriptorSetLayout(device,bloom_texture_layout,nullptr);
            for(unsigned i=0;i<bloom_buffers.size();++i) {
                if(bloom_buffers[i])vkDestroyBuffer(device,bloom_buffers[i],nullptr);
                if(bloom_memories[i])vkFreeMemory(device,bloom_memories[i],nullptr);
            }
            if(patchy_pool)vkDestroyDescriptorPool(device,patchy_pool,nullptr);
            if(patchy_layout)vkDestroyPipelineLayout(device,patchy_layout,nullptr);
            if(patchy_texture_layout)vkDestroyDescriptorSetLayout(device,patchy_texture_layout,nullptr);
            if(patchy_sampler)vkDestroySampler(device,patchy_sampler,nullptr);
            for(unsigned i=0;i<2;++i) {
                if(patchy_buffers[i])vkDestroyBuffer(device,patchy_buffers[i],nullptr);
                if(patchy_memories[i])vkFreeMemory(device,patchy_memories[i],nullptr);
                if(patchy_quad_buffers[i])vkDestroyBuffer(device,patchy_quad_buffers[i],nullptr);
                if(patchy_quad_memories[i])vkFreeMemory(device,patchy_quad_memories[i],nullptr);
            }
            if(patchy_bitmap.view)vkDestroyImageView(device,patchy_bitmap.view,nullptr);
            if(patchy_bitmap.image)vkDestroyImage(device,patchy_bitmap.image,nullptr);
            if(patchy_bitmap.memory)vkFreeMemory(device,patchy_bitmap.memory,nullptr);
            if(fog_pool)vkDestroyDescriptorPool(device,fog_pool,nullptr);
            if(fog_layout)vkDestroyPipelineLayout(device,fog_layout,nullptr);
            if(fog_texture_layout)vkDestroyDescriptorSetLayout(device,fog_texture_layout,nullptr);
            if(fog_depth_sampler)vkDestroySampler(device,fog_depth_sampler,nullptr);
            if(fog_gradient_sampler)vkDestroySampler(device,fog_gradient_sampler,nullptr);
            if(fog_buffer)vkDestroyBuffer(device,fog_buffer,nullptr);
            if(fog_memory)vkFreeMemory(device,fog_memory,nullptr);
            if(water_copy_pool)vkDestroyDescriptorPool(device,water_copy_pool,nullptr);
            for(unsigned i=0;i<4;++i) {
                if(water_copy_buffers[i])vkDestroyBuffer(device,water_copy_buffers[i],nullptr);
                if(water_copy_memories[i])vkFreeMemory(device,water_copy_memories[i],nullptr);
            }
            for(unsigned i=0;i<4;++i) {
                if(view_fog_buffers[i])vkDestroyBuffer(device,view_fog_buffers[i],nullptr);
                if(view_fog_memories[i])vkFreeMemory(device,view_fog_memories[i],nullptr);
            }
            if(fog_gradient.view)vkDestroyImageView(device,fog_gradient.view,nullptr);
            if(fog_gradient.image)vkDestroyImage(device,fog_gradient.image,nullptr);
            if(fog_gradient.memory)vkFreeMemory(device,fog_gradient.memory,nullptr);
            if (texture_pool) vkDestroyDescriptorPool(device, texture_pool, nullptr);
            for (auto* images : {&textures,&detail_textures,&bump_textures,&lightmap_textures,&auxiliary_textures,&bsp_postprocess_textures}) for (auto& texture : *images) {
                if(texture.shared_image){texture.shared_image.reset();continue;}
                if (texture.view) vkDestroyImageView(device, texture.view, nullptr);
                if (texture.cube_view) vkDestroyImageView(device, texture.cube_view, nullptr);
                if (texture.image) vkDestroyImage(device, texture.image, nullptr);
                if (texture.memory) vkFreeMemory(device, texture.memory, nullptr);
            }
            for(auto &material:animated_textures) for(auto &stage:material) for(auto &texture:stage) {
                if(texture.shared_image){texture.shared_image.reset();continue;}
                if(texture.view) vkDestroyImageView(device,texture.view,nullptr);
                if(texture.cube_view) vkDestroyImageView(device,texture.cube_view,nullptr);
                if(texture.image) vkDestroyImage(device,texture.image,nullptr);
                if(texture.memory) vkFreeMemory(device,texture.memory,nullptr);
            }
            if(cube_fallback.view) vkDestroyImageView(device,cube_fallback.view,nullptr);
            if(cube_fallback.cube_view) vkDestroyImageView(device,cube_fallback.cube_view,nullptr);
            if(cube_fallback.image) vkDestroyImage(device,cube_fallback.image,nullptr);
            if(cube_fallback.memory) vkFreeMemory(device,cube_fallback.memory,nullptr);
            for(const auto *texture:{&volume_fallback,&image_fallback}) {
                if(texture->view)vkDestroyImageView(device,texture->view,nullptr);
                if(texture->image)vkDestroyImage(device,texture->image,nullptr);
                if(texture->memory)vkFreeMemory(device,texture->memory,nullptr);
            }
            if (sampler) vkDestroySampler(device, sampler, nullptr);
            if (lightmap_sampler) vkDestroySampler(device, lightmap_sampler, nullptr);
            for(const auto &[state,handle]:authored_samplers)
                vkDestroySampler(device,handle,nullptr);
            if (material_buffer) vkDestroyBuffer(device, material_buffer, nullptr);
            if (material_mapping) vkUnmapMemory(device, material_memory);
            if (material_memory) vkFreeMemory(device, material_memory, nullptr);
            if (vertex_bank_buffer) vkDestroyBuffer(device, vertex_bank_buffer, nullptr);
            if (vertex_bank_memory) vkFreeMemory(device, vertex_bank_memory, nullptr);
            if (vertex_buffer) vkDestroyBuffer(device, vertex_buffer, nullptr);
            if (vertex_memory) vkFreeMemory(device, vertex_memory, nullptr);
            retire_skin_input();
            if (debug_buffer) vkDestroyBuffer(device, debug_buffer, nullptr);
            if (debug_memory) vkFreeMemory(device, debug_memory, nullptr);
            if(light_volume_buffer)vkDestroyBuffer(device,light_volume_buffer,nullptr);
            if(light_volume_memory)vkFreeMemory(device,light_volume_memory,nullptr);
            if(dynamic_image_buffer)vkDestroyBuffer(device,dynamic_image_buffer,nullptr);
            if(dynamic_image_memory)vkFreeMemory(device,dynamic_image_memory,nullptr);
            if (fence) vkDestroyFence(device, fence, nullptr);
            if (acquired) vkDestroySemaphore(device, acquired, nullptr);
            if (command_pool) vkDestroyCommandPool(device, command_pool, nullptr);
            if (pipeline_layout) vkDestroyPipelineLayout(device, pipeline_layout, nullptr);
        if(source_world_depth_layout)vkDestroyPipelineLayout(device,source_world_depth_layout,nullptr);
            if (ui_frame_layout) vkDestroyPipelineLayout(device, ui_frame_layout, nullptr);
            if (vista_loading_layout) vkDestroyPipelineLayout(device, vista_loading_layout, nullptr);
            if (overlay_layout) vkDestroyPipelineLayout(device, overlay_layout, nullptr);
            if (texture_layout) vkDestroyDescriptorSetLayout(device, texture_layout, nullptr);
            pipeline_cache.reset();
            vkDestroyDevice(device, nullptr);
        }
    }

    std::uint32_t memory_type(std::uint32_t bits, VkMemoryPropertyFlags flags) const {
        VkPhysicalDeviceMemoryProperties properties;
        vkGetPhysicalDeviceMemoryProperties(physical, &properties);
        for (std::uint32_t i = 0; i < properties.memoryTypeCount; ++i) {
            if ((bits & (1u << i)) && (properties.memoryTypes[i].propertyFlags & flags) == flags) return i;
        }
        throw std::runtime_error("no compatible Vulkan memory type");
    }

    void make_buffer(VkDeviceSize size, VkBufferUsageFlags usage, VkBuffer& buffer, VkDeviceMemory& memory) {
        VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        info.size = size;
        info.usage = usage;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        check(vkCreateBuffer(device, &info, nullptr, &buffer), "create buffer");
        VkMemoryRequirements requirements;
        vkGetBufferMemoryRequirements(device, buffer, &requirements);
        VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        allocation.allocationSize = requirements.size;
        VkPhysicalDeviceMemoryProperties properties;
        vkGetPhysicalDeviceMemoryProperties(physical,&properties);
        VkDeviceMemory allocated{};
        const auto allocation_result=detail::allocate_host_buffer(properties, requirements.memoryTypeBits, usage,
            [&](std::uint32_t index) {
                allocation.memoryTypeIndex=index;
                return vkAllocateMemory(device, &allocation, nullptr, &allocated);
            });
        if(allocation_result!=VK_SUCCESS) {
            const auto &type=properties.memoryTypes[allocation.memoryTypeIndex];
            throw std::runtime_error("allocate buffer memory: Vulkan result "+std::to_string(allocation_result)+
                ", requested="+std::to_string(size)+", allocated="+std::to_string(allocation.allocationSize)+
                ", usage="+std::to_string(usage)+", type="+std::to_string(allocation.memoryTypeIndex)+
                ", flags="+std::to_string(type.propertyFlags)+", heap="+std::to_string(type.heapIndex));
        }
        memory=allocated;
        check(vkBindBufferMemory(device, buffer, memory, 0), "bind buffer memory");
    }

    // The skin shader deforms the destination in place. Retain an intact
    // local vertex stream on host-visible VRAM when both allocations fit.
    // An unsupported heap or quota leaves the ordinary direct path intact.
    bool local_vertex_allocation(VkDeviceSize size, VkBufferUsageFlags usage,
                                 VkBuffer &out, VkDeviceMemory &memory) {
        VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        info.size=size;info.usage=usage;info.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        const auto unavailable=[](VkResult result) {
            return result==VK_ERROR_OUT_OF_DEVICE_MEMORY || result==VK_ERROR_OUT_OF_HOST_MEMORY ||
                   result==VK_ERROR_TOO_MANY_OBJECTS;
        };
        VkBuffer buffer{};
        auto result=vkCreateBuffer(device,&info,nullptr,&buffer);
        if(unavailable(result))return false;
        check(result,"create device-local vertex buffer");
        VkMemoryRequirements req;
        vkGetBufferMemoryRequirements(device,buffer,&req);
        VkPhysicalDeviceMemoryProperties props;
        vkGetPhysicalDeviceMemoryProperties(physical,&props);
        constexpr auto flags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|
                             VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        for(unsigned i=0;i<props.memoryTypeCount;++i) {
            if(!(req.memoryTypeBits & (1u<<i)) || (props.memoryTypes[i].propertyFlags&flags)!=flags)continue;
            VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
            alloc.allocationSize=req.size;alloc.memoryTypeIndex=i;
            VkDeviceMemory owned{};
            result=vkAllocateMemory(device,&alloc,nullptr,&owned);
            if(unavailable(result))continue;
            if(result==VK_SUCCESS) {
                result=vkBindBufferMemory(device,buffer,owned,0);
                if(result==VK_SUCCESS){out=buffer;memory=owned;return true;}
                vkFreeMemory(device,owned,nullptr);
                if(unavailable(result))continue;
            }
            vkDestroyBuffer(device,buffer,nullptr);
            check(result,"allocate device-local vertex memory");
        }
        vkDestroyBuffer(device,buffer,nullptr);
        return false;
    }

    void make_debug_buffer() {
        retire_skin_input();
        constexpr auto usage=VK_BUFFER_USAGE_VERTEX_BUFFER_BIT|VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        const auto bytes=debug_capacity*sizeof(Vertex);
        can_stage_skin=local_vertex_allocation(bytes,usage|VK_BUFFER_USAGE_TRANSFER_DST_BIT,debug_buffer,debug_memory);
        if(!can_stage_skin)make_buffer(bytes,usage,debug_buffer,debug_memory);
    }

    void retire_skin_input() {
        if(skin_input)vkDestroyBuffer(device,skin_input,nullptr);
        if(skin_input_memory)vkFreeMemory(device,skin_input_memory,nullptr);
        skin_input=VK_NULL_HANDLE;skin_input_memory=VK_NULL_HANDLE;skin_input_size=0;
    }

    bool map_skin_input(VkDeviceSize size, void **data) {
        constexpr VkDeviceSize limit=PresentationCopyWorker::Changes::bytes;
        if(!can_stage_skin || size>limit)return false;
        if(size>skin_input_size) {
            retire_skin_input();
            const auto capacity=std::bit_ceil(size);
            if(!local_vertex_allocation(capacity,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,skin_input,skin_input_memory)) {
                can_stage_skin=false;return false;
            }
            skin_input_size=capacity;
            staged_last_frame=false;
        }
        const auto status=vkMapMemory(device,skin_input_memory,0,size,0,data);
        if(status==VK_ERROR_MEMORY_MAP_FAILED || status==VK_ERROR_OUT_OF_DEVICE_MEMORY ||
           status==VK_ERROR_OUT_OF_HOST_MEMORY) {
            retire_skin_input();can_stage_skin=false;return false;
        }
        check(status,"map local vertex sources");
        return true;
    }

    VkDeviceSize record_skin_input(PresentationCopyWorker::Changes changes,
                                    std::size_t prefix, std::size_t vertices) {
        const VkDeviceSize size=vertices*sizeof(Vertex);
        // Preserve old destinations even after a layout change. Newly added
        // destinations may already have intact inputs in the draw buffer.
        changes.dirty|=overwritten_skin.dirty;
        std::array<VkBufferCopy,64> regions;
        std::size_t count{};
        VkDeviceSize bytes{};
        changes.ranges(prefix,vertices,[&](std::size_t first,std::size_t length) {
            const auto offset=first*sizeof(Vertex),n=length*sizeof(Vertex);
            if(count<regions.size())regions[count]={offset,offset,n};
            ++count;bytes+=n;
        });
        if(count>regions.size()){
            regions[0]={0,0,size};count=1;bytes=size;
        }
        if(!count)return 0;
        vkCmdCopyBuffer(command,skin_input,debug_buffer,std::uint32_t(count),regions.data());
        VkBufferMemoryBarrier edge{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
        edge.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
        edge.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT|
                           VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT|VK_ACCESS_HOST_READ_BIT;
        edge.srcQueueFamilyIndex=edge.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        edge.buffer=debug_buffer;edge.size=size;
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT|VK_PIPELINE_STAGE_VERTEX_INPUT_BIT|VK_PIPELINE_STAGE_HOST_BIT,
            0,0,nullptr,1,&edge,0,nullptr);
        return bytes;
    }

    void initialize_presentation(SDL_Window* target, bool validation) {
        window = target;
        if(presentation) {
            if(presentation->window!=window || presentation->validation!=validation)
                throw FormatError("renderer handoff changed its platform presentation owner");
            instance=presentation->instance;debug=presentation->debug;surface=presentation->surface;
            source_world_device.instance_api_version=presentation->api_version;
            return;
        }
        presentation=std::make_shared<Presentation>();
        presentation->window=window;presentation->validation=validation;
        unsigned extension_count = 0;
        if (!SDL_Vulkan_GetInstanceExtensions(window, &extension_count, nullptr)) throw std::runtime_error(SDL_GetError());
        std::vector<const char*> extensions(extension_count);
        if (!SDL_Vulkan_GetInstanceExtensions(window, &extension_count, extensions.data())) throw std::runtime_error(SDL_GetError());
        const auto ngx_extensions=NativeUpscaler::instance_extensions();
        std::uint32_t available_count{};
        check(vkEnumerateInstanceExtensionProperties(nullptr,&available_count,nullptr),"query upscaler instance extensions");
        std::vector<VkExtensionProperties> available(available_count);
        check(vkEnumerateInstanceExtensionProperties(nullptr,&available_count,available.data()),"read upscaler instance extensions");
        for(const auto& name:ngx_extensions)if(std::any_of(available.begin(),available.end(),[&](const auto& e){return name==e.extensionName;}) &&
            std::none_of(extensions.begin(),extensions.end(),[&](const auto* e){return name==e;}))extensions.push_back(name.c_str());
        const char* layer = "VK_LAYER_KHRONOS_validation";
        VkDebugUtilsMessengerCreateInfoEXT debug_info{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        debug_info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        debug_info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        debug_info.pfnUserCallback = debug_callback;
        if (validation) {
            std::uint32_t count;
            check(vkEnumerateInstanceLayerProperties(&count, nullptr), "enumerate instance layers");
            std::vector<VkLayerProperties> layers(count);
            check(vkEnumerateInstanceLayerProperties(&count, layers.data()), "enumerate instance layers");
            if (std::none_of(layers.begin(), layers.end(), [&](const auto& item) { return std::strcmp(item.layerName, layer) == 0; }))
                throw std::runtime_error("VK_LAYER_KHRONOS_validation is unavailable; install the layer to use --validation");
            extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }
        VkApplicationInfo application{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        application.pApplicationName = "Halo 2 native workbench";
        std::uint32_t loader_version=VK_API_VERSION_1_0;
        const auto enumerate_version=reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
            vkGetInstanceProcAddr(nullptr,"vkEnumerateInstanceVersion"));
        if(enumerate_version)check(enumerate_version(&loader_version),"query Vulkan loader version");
        if(loader_version<VK_API_VERSION_1_1)
            throw FormatError("native renderer requires Vulkan 1.1 or newer");
        // The raw menu-world shaders are SPIR-V1.6, compiled for Vulkan1.3.
        // Preserve the ordinary renderer on older loaders; never admit those
        // shaders through an extension-only demote feature on a1.1 instance.
        application.apiVersion=loader_version>=VK_API_VERSION_1_3?
            VK_API_VERSION_1_3:VK_API_VERSION_1_1;
        source_world_device.instance_api_version=application.apiVersion;
        presentation->api_version=application.apiVersion;
        VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        info.flags=enable_vulkan_portability_instance(available,extensions);
        info.pApplicationInfo = &application;
        info.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
        info.ppEnabledExtensionNames = extensions.data();
        info.enabledLayerCount = validation ? 1 : 0;
        info.ppEnabledLayerNames = validation ? &layer : nullptr;
        info.pNext = validation ? &debug_info : nullptr;
        macos::SourceShaderMath source_math;
        source_math.configure(info,available,extensions);
        check(vkCreateInstance(&info, nullptr, &instance), "create instance");
        presentation->instance=instance;
        if (validation) {
            auto create = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
            if (!create) throw std::runtime_error("debug utils extension unavailable");
            check(create(instance, &debug_info, nullptr, &debug), "create debug messenger");
            presentation->debug=debug;
        }
        if (!SDL_Vulkan_CreateSurface(window, instance, &surface)) throw std::runtime_error(SDL_GetError());
        presentation->surface=surface;
    }

    void initialize(SDL_Window* target, const Mesh& mesh, bool validation,
                    const std::function<void()> &before_presentation) {
        initialize_presentation(target,validation);
        std::uint32_t count = 0;
        check(vkEnumeratePhysicalDevices(instance, &count, nullptr), "enumerate GPUs");
        std::vector<VkPhysicalDevice> devices(count);
        check(vkEnumeratePhysicalDevices(instance, &count, devices.data()), "enumerate GPUs");
        int best = -1;
        for (const auto candidate : devices) {
            std::uint32_t queue_count;
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queue_count, nullptr);
            std::vector<VkQueueFamilyProperties> queues(queue_count);
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queue_count, queues.data());
            std::uint32_t ext_count;
            check(vkEnumerateDeviceExtensionProperties(candidate, nullptr, &ext_count, nullptr), "enumerate device extensions");
            std::vector<VkExtensionProperties> device_extensions(ext_count);
            check(vkEnumerateDeviceExtensionProperties(candidate, nullptr, &ext_count, device_extensions.data()), "enumerate device extensions");
            if (std::none_of(device_extensions.begin(), device_extensions.end(), [](const auto& ext) {
                return std::strcmp(ext.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0;
            })) continue;
            VkPhysicalDeviceProperties properties;
            vkGetPhysicalDeviceProperties(candidate, &properties);
            VkImageFormatProperties depth_properties;
            if(!source_depth_supported(candidate,depth_properties))continue;
            for (std::uint32_t q = 0; q < queue_count; ++q) {
                VkBool32 present = VK_FALSE;
                check(vkGetPhysicalDeviceSurfaceSupportKHR(candidate, q, surface, &present), "query presentation support");
                const int score = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 100 : 10;
                constexpr auto required_queue=VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT;
                if (present && (queues[q].queueFlags & required_queue)==required_queue && score > best) {
                    best = score;
                    physical = candidate;
                    queue_family = q;
                    gpu = properties.deviceName;
                }
            }
        }
        if (!physical) throw std::runtime_error("no Vulkan GPU supports original D24S8 with graphics, compute and window presentation");
        float priority = 1;
        VkDeviceQueueCreateInfo queue_info{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        queue_info.queueFamilyIndex = queue_family;
        queue_info.queueCount = 1;
        queue_info.pQueuePriorities = &priority;
        const char* device_extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
        VkDeviceCreateInfo device_info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        VkPhysicalDeviceFeatures features{};
        vkGetPhysicalDeviceFeatures(physical, &features);
        VkPhysicalDeviceFeatures enabled{};
        enabled.textureCompressionBC = features.textureCompressionBC;
        enabled.shaderStorageImageExtendedFormats=features.shaderStorageImageExtendedFormats;
        enabled.fragmentStoresAndAtomics=features.fragmentStoresAndAtomics;
        path_tracing_fragment_stores=enabled.fragmentStoresAndAtomics;
        if(!features.depthClamp)throw FormatError("original sky rasterization requires depth clamp support");
        enabled.depthClamp=VK_TRUE;
        enabled.geometryShader=features.geometryShader;
        enabled.occlusionQueryPrecise=features.occlusionQueryPrecise;
        lens_precise_queries=enabled.occlusionQueryPrecise;
        enabled.shaderTessellationAndGeometryPointSize=features.shaderTessellationAndGeometryPointSize;
        enabled.largePoints=features.largePoints;
        enabled.wideLines=features.wideLines;
        weather_wide_lines=enabled.wideLines;
        weather_large_points=enabled.largePoints;
        enabled.samplerAnisotropy = features.samplerAnisotropy;
        sampler_anisotropy = features.samplerAnisotropy;
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(physical,&properties);
        sampler_limits=properties.limits;
        source_world_device.physical_api_version=properties.apiVersion;
        source_world_device.geometry_shader_enabled=enabled.geometryShader;
        source_world_device.geometry_point_size_enabled=enabled.shaderTessellationAndGeometryPointSize;
        source_world_device.depth_clamp_enabled=enabled.depthClamp;
        source_world_device.anisotropy_enabled=enabled.samplerAnisotropy;
        source_world_device.maximum_anisotropy=properties.limits.maxSamplerAnisotropy;
        source_world_device.maximum_lod_bias=properties.limits.maxSamplerLodBias;
        VkPhysicalDeviceVulkan13Features world_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
        if(source_world_device.instance_api_version>=VK_API_VERSION_1_3 && properties.apiVersion>=VK_API_VERSION_1_3) {
            VkPhysicalDeviceVulkan13Features available{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
            VkPhysicalDeviceFeatures2 query{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
            query.pNext=&available;
            vkGetPhysicalDeviceFeatures2(physical,&query);
            world_features.shaderDemoteToHelperInvocation=available.shaderDemoteToHelperInvocation;
            source_world_device.demote_to_helper_enabled=world_features.shaderDemoteToHelperInvocation;
        }
        std::uint32_t device_extension_count{};
        check(vkEnumerateDeviceExtensionProperties(physical,nullptr,&device_extension_count,nullptr),"query sampler extensions");
        std::vector<VkExtensionProperties> available_extensions(device_extension_count);
        check(vkEnumerateDeviceExtensionProperties(physical,nullptr,&device_extension_count,available_extensions.data()),"read sampler extensions");
        std::vector<const char*> enabled_extensions{device_extension};
        const auto ngx_device_extensions=NativeUpscaler::device_extensions(instance,physical);
        for(const auto& name:ngx_device_extensions)if(std::any_of(available_extensions.begin(),available_extensions.end(),[&](const auto& e){return name==e.extensionName;}) &&
            std::none_of(enabled_extensions.begin(),enabled_extensions.end(),[&](const auto* e){return name==e;}))enabled_extensions.push_back(name.c_str());
        enable_vulkan_portability_device(available_extensions,enabled_extensions);
        if(std::any_of(available_extensions.begin(),available_extensions.end(),[](const auto &e){
            return std::strcmp(e.extensionName,VK_KHR_SAMPLER_MIRROR_CLAMP_TO_EDGE_EXTENSION_NAME)==0;})) {
            sampler_mirror_clamp=true;
            enabled_extensions.push_back(VK_KHR_SAMPLER_MIRROR_CLAMP_TO_EDGE_EXTENSION_NAME);
        }
        VkPhysicalDeviceCustomBorderColorFeaturesEXT border_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT};
        if(std::any_of(available_extensions.begin(),available_extensions.end(),[](const auto &e){
            return std::strcmp(e.extensionName,VK_EXT_CUSTOM_BORDER_COLOR_EXTENSION_NAME)==0;})) {
            VkPhysicalDeviceFeatures2 query{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
            query.pNext=&border_features;vkGetPhysicalDeviceFeatures2(physical,&query);
            if(border_features.customBorderColors) {
                custom_border_color=true;
                border_features.customBorderColorWithoutFormat=VK_FALSE;
                enabled_extensions.push_back(VK_EXT_CUSTOM_BORDER_COLOR_EXTENSION_NAME);
                device_info.pNext=&border_features;
                source_world_device.custom_border_colors_enabled=true;
            }
        }
        VkPhysicalDeviceNonSeamlessCubeMapFeaturesEXT cube_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_NON_SEAMLESS_CUBE_MAP_FEATURES_EXT};
        if(std::any_of(available_extensions.begin(),available_extensions.end(),[](const auto &e){
            return std::strcmp(e.extensionName,VK_EXT_NON_SEAMLESS_CUBE_MAP_EXTENSION_NAME)==0;})) {
            VkPhysicalDeviceFeatures2 query{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
            query.pNext=&cube_features;vkGetPhysicalDeviceFeatures2(physical,&query);
            if(cube_features.nonSeamlessCubeMap) {
                sampler_non_seamless_cube=true;
                enabled_extensions.push_back(VK_EXT_NON_SEAMLESS_CUBE_MAP_EXTENSION_NAME);
                cube_features.pNext=const_cast<void*>(device_info.pNext);
                device_info.pNext=&cube_features;
            }
        }
        if(world_features.shaderDemoteToHelperInvocation) {
            world_features.pNext=const_cast<void*>(device_info.pNext);
            device_info.pNext=&world_features;
        }
        VkPhysicalDeviceBufferDeviceAddressFeatures address_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES};
        if(source_world_device.instance_api_version>=VK_API_VERSION_1_2 && properties.apiVersion>=VK_API_VERSION_1_2) {
            VkPhysicalDeviceFeatures2 query{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};query.pNext=&address_features;
            vkGetPhysicalDeviceFeatures2(physical,&query);
            address_features.bufferDeviceAddressCaptureReplay=address_features.bufferDeviceAddressMultiDevice=VK_FALSE;
            if(address_features.bufferDeviceAddress){address_features.pNext=const_cast<void*>(device_info.pNext);device_info.pNext=&address_features;}
        }
        // Optional ray-tracing hardware for Path Tracing. Without it (or with
        // HALO2_PATH_TRACING_SOFTWARE_RAYS=1) rays use the portable shader BVH.
        VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration_features{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
        VkPhysicalDeviceRayQueryFeaturesKHR ray_query_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
        {
            const auto available=[&](const char* name) {
                return std::any_of(available_extensions.begin(),available_extensions.end(),
                    [&](const auto& e){return std::strcmp(e.extensionName,name)==0;});
            };
            const auto* software=std::getenv("HALO2_PATH_TRACING_SOFTWARE_RAYS");
            if(address_features.bufferDeviceAddress && !(software && *software && std::strcmp(software,"0")!=0) &&
               available(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) && available(VK_KHR_RAY_QUERY_EXTENSION_NAME) &&
               available(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME) && properties.apiVersion>=VK_API_VERSION_1_2 &&
               source_world_device.instance_api_version>=VK_API_VERSION_1_2) {
                acceleration_features.pNext=&ray_query_features;
                VkPhysicalDeviceFeatures2 query{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};query.pNext=&acceleration_features;
                vkGetPhysicalDeviceFeatures2(physical,&query);
                if(acceleration_features.accelerationStructure && ray_query_features.rayQuery) {
                    acceleration_features.accelerationStructureCaptureReplay=VK_FALSE;
                    acceleration_features.accelerationStructureIndirectBuild=VK_FALSE;
                    acceleration_features.accelerationStructureHostCommands=VK_FALSE;
                    acceleration_features.descriptorBindingAccelerationStructureUpdateAfterBind=VK_FALSE;
                    for(const char* name:{VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,VK_KHR_RAY_QUERY_EXTENSION_NAME,
                                          VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME})
                        if(std::none_of(enabled_extensions.begin(),enabled_extensions.end(),
                            [&](const char* e){return std::strcmp(e,name)==0;}))enabled_extensions.push_back(name);
                    ray_query_features.pNext=const_cast<void*>(device_info.pNext);
                    device_info.pNext=&acceleration_features;
                    path_tracing_hardware_rays=true;
                }
            }
        }
#if defined(HALO2_NATIVE_PROJECTED_DEPTH_QUAD) && defined(HALO2_MENU_WORLD_NATIVE_AVAILABLE)
        VkPhysicalDeviceVulkanMemoryModelFeatures projected_memory{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_MEMORY_MODEL_FEATURES};
        VkPhysicalDeviceShaderMaximalReconvergenceFeaturesKHR projected_merge{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_MAXIMAL_RECONVERGENCE_FEATURES_KHR};
        VkPhysicalDeviceShaderQuadControlFeaturesKHR projected_quad{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_QUAD_CONTROL_FEATURES_KHR};
        if(source_world_device.instance_api_version>=VK_API_VERSION_1_3 && properties.apiVersion>=VK_API_VERSION_1_3 &&
           world_features.shaderDemoteToHelperInvocation && properties.vendorID==0x10deu &&
           properties.driverVersion==2601615744u && std::string_view(properties.deviceName)=="NVIDIA GeForce RTX 5080" &&
           properties.limits.maxBoundDescriptorSets>=3 && properties.limits.maxPerStageDescriptorSamplers>=13 &&
           properties.limits.maxPerStageDescriptorSampledImages>=13) {
            // The complete normalized D24 round trip and hardware EQUAL
            // decisions are qualified on this driver/GPU pair (620.70.06).
            constexpr const char *projected_extensions[]{VK_KHR_SHADER_QUAD_CONTROL_EXTENSION_NAME,
                VK_KHR_SHADER_MAXIMAL_RECONVERGENCE_EXTENSION_NAME};
            VkPhysicalDeviceDriverProperties driver{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
            VkPhysicalDeviceProperties2 query_properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
            query_properties.pNext=&driver;vkGetPhysicalDeviceProperties2(physical,&query_properties);
            if(driver.driverID==VK_DRIVER_ID_NVIDIA_PROPRIETARY && std::ranges::all_of(projected_extensions,[&](const char *name) {
                return std::ranges::any_of(available_extensions,[&](const auto &extension) {
                    return std::strcmp(name,extension.extensionName)==0;
                });
            })) {
                projected_memory.pNext=&projected_merge;projected_merge.pNext=&projected_quad;
                VkPhysicalDeviceFeatures2 query_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
                query_features.pNext=&projected_memory;vkGetPhysicalDeviceFeatures2(physical,&query_features);
                if(projected_memory.vulkanMemoryModel && projected_merge.shaderMaximalReconvergence && projected_quad.shaderQuadControl) {
                    projected_memory.vulkanMemoryModelDeviceScope=projected_memory.vulkanMemoryModelAvailabilityVisibilityChains=VK_FALSE;
                    for(const auto *name:projected_extensions)
                        if(std::ranges::none_of(enabled_extensions,[&](const char *extension){return std::strcmp(name,extension)==0;}))
                            enabled_extensions.push_back(name);
                    projected_quad.pNext=const_cast<void*>(device_info.pNext);device_info.pNext=&projected_memory;
                    projected_depth_quad_enabled=true;
                }
            }
        }
#endif
        device_info.pEnabledFeatures = &enabled;
        device_info.queueCreateInfoCount = 1;
        device_info.pQueueCreateInfos = &queue_info;
        device_info.enabledExtensionCount = std::uint32_t(enabled_extensions.size());
        device_info.ppEnabledExtensionNames = enabled_extensions.data();
        check(vkCreateDevice(physical, &device_info, nullptr, &device), "create device");
        vkGetDeviceQueue(device, queue_family, 0, &queue);
        if(const auto *path=std::getenv("HALO2_RENDER_GPU_TIMINGS");path && *path)
            gpu_timings=std::make_unique<detail::RendererGpuTimings>(device,physical,queue_family,path);
        pipeline_cache=std::make_unique<detail::RendererPipelineCache>(device,properties);
        depth_format=source_depth_format;
        VkCommandPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pool_info.queueFamilyIndex = queue_family;
        check(vkCreateCommandPool(device, &pool_info, nullptr, &command_pool), "create command pool");
        VkCommandBufferAllocateInfo allocate{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        allocate.commandPool = command_pool;
        allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocate.commandBufferCount = 1;
        check(vkAllocateCommandBuffers(device, &allocate, &command), "allocate command buffer");
        VkSemaphoreCreateInfo semaphore_info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        check(vkCreateSemaphore(device, &semaphore_info, nullptr, &acquired), "create acquire semaphore");
        VkFenceCreateInfo fence_info{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        check(vkCreateFence(device, &fence_info, nullptr, &fence), "create fence");
        VkPushConstantRange push{VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(glm::mat4)+3*sizeof(glm::vec4)};
        VkDescriptorSetLayoutBinding texture_bindings[8]{};
        for(unsigned i=0;i<4;++i) texture_bindings[i]={i,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        texture_bindings[4]={4,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        texture_bindings[5]={5,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,4,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        texture_bindings[6]={6,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,4,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        texture_bindings[7]={7,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        VkDescriptorSetLayoutCreateInfo texture_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        texture_info.bindingCount = 8;
        texture_info.pBindings = texture_bindings;
        check(vkCreateDescriptorSetLayout(device, &texture_info, nullptr, &texture_layout), "create texture descriptor layout");
        VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout_info.pushConstantRangeCount = 1;
        layout_info.pPushConstantRanges = &push;
        layout_info.setLayoutCount = 1;
        layout_info.pSetLayouts = &texture_layout;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &pipeline_layout), "create pipeline layout");
        // Preserve the default layout exactly; original ordinary depth has a
        // separate compatible descriptor prefix and explicit fragment tail.
        const VkPushConstantRange source_ranges[]{{VK_SHADER_STAGE_VERTEX_BIT,0,112},
            {VK_SHADER_STAGE_FRAGMENT_BIT,112,16}};
        auto source_layout=layout_info;source_layout.pushConstantRangeCount=2;
        source_layout.pPushConstantRanges=source_ranges;
        check(vkCreatePipelineLayout(device,&source_layout,nullptr,&source_world_depth_layout),"create source world depth layout");

        VkPushConstantRange frame_push{VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(ShaderVector)};
        layout_info.pPushConstantRanges=&frame_push;
        check(vkCreatePipelineLayout(device,&layout_info,nullptr,&ui_frame_layout),"create frame sampling layout");
        VkPushConstantRange loading_push{VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,32};
        layout_info.pPushConstantRanges=&loading_push;
        check(vkCreatePipelineLayout(device,&layout_info,nullptr,&vista_loading_layout),"create Vista loading layout");
        push = {VK_SHADER_STAGE_FRAGMENT_BIT, 0, 32};
        layout_info.pPushConstantRanges=&push;
        layout_info.setLayoutCount = 0;
        layout_info.pSetLayouts = nullptr;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &overlay_layout), "create overlay layout");
        upload_static_vertices(mesh);
        make_debug_buffer();
        make_textures(mesh);
        make_fog_bindings();
        make_water_bindings();
        if(before_presentation)before_presentation();
        create_swapchain();
    }

    void upload_static_vertices(const Mesh& mesh) {
        if(vertex_buffer){vkDestroyBuffer(device,vertex_buffer,nullptr);vertex_buffer=VK_NULL_HANDLE;}
        if(vertex_memory){vkFreeMemory(device,vertex_memory,nullptr);vertex_memory=VK_NULL_HANDLE;}
        draws.clear();
        vertex_count = static_cast<std::uint32_t>(mesh.vertices.size());
        // Preserve authored parts as well as their material/lightmap bindings.
        // A shader shared by multiple parts does not make them one draw token.
        std::map<DrawKey,std::size_t> draw_indices;
        for (const auto& vertex : mesh.vertices) {
            if (vertex.material >= mesh.materials.size() || vertex.lightmap > mesh.lightmaps.size()) throw std::runtime_error("invalid native material/lightmap index");
            const auto key=draw_key(vertex);
            auto [it,inserted]=draw_indices.emplace(key,draws.size());
            if(inserted) draws.push_back({0,0,vertex.material,vertex.lightmap,{},vertex.bsp_cluster,
                vertex.source_section,vertex.source_part});
            ++draws[it->second].count;
        }
        std::uint32_t first = 0;
        for (auto& draw : draws) { draw.first = first; first += draw.count; }
        std::vector<std::uint32_t> cursor;
        for (const auto& draw : draws) cursor.push_back(draw.first);
        std::vector<Vertex> grouped(mesh.vertices.size());
        for (const auto& vertex : mesh.vertices) grouped[cursor[draw_indices.at(draw_key(vertex))]++] = vertex;
        if(bsp_resident_plan) {
            const auto &bank=bsp_resident_plan->resident_vertices();
            if(bank.size()!=grouped.size() ||
               (!bank.empty() && std::memcmp(bank.data(),grouped.data(),bank.size()*sizeof(Vertex))!=0))
                throw FormatError("source BSP resident atlas differs from exact renderer vertex bank");
            const auto &parts=bsp_resident_plan->parts();
            if(parts.size()!=draws.size())throw FormatError("source BSP resident catalogue differs from renderer draws");
            for(std::size_t i=0;i<parts.size();++i) {
                const auto &p=parts[i];const auto &d=draws[i];
                if(p.first!=d.first || p.count!=d.count ||
                   DrawKey{p.original.material,p.original.lightmap,p.original.geometry,p.original.section,p.original.part}!=
                     DrawKey{d.material,d.lightmap,d.cluster,d.source_section,d.source_part})
                    throw FormatError("source BSP resident physical range differs from renderer draw");
            }
        }
        if(bsp_resident_plan)source_depth_constructor_atlas=grouped;
        else source_depth_constructor_atlas.clear();
        compared_depth_atlas={};
        const VkDeviceSize bytes = std::max<std::size_t>(1,grouped.size()) * sizeof(Vertex);
        static_assert(sizeof(Vertex)%sizeof(std::uint32_t)==0);
        const auto* reference=std::getenv("HALO2_REFERENCE_NONINDEXED_BSP");
        const auto indices=bsp_resident_plan && !capture_bsp_draw_bindings && !(reference && *reference)?
            detail::resident_vertex_indices(grouped):std::vector<std::uint32_t>{};
        resident_index_offset=indices.empty()?0:bytes;
        const auto total=bytes+indices.size()*sizeof(std::uint32_t);
        const VkBufferUsageFlags usage=VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
            (indices.empty()?0u:VkBufferUsageFlags(VK_BUFFER_USAGE_INDEX_BUFFER_BIT));
        make_buffer(total,usage,vertex_buffer,vertex_memory);
        void* mapped;
        check(vkMapMemory(device, vertex_memory, 0, total, 0, &mapped), "map vertices");
        if(!grouped.empty())std::memcpy(mapped,grouped.data(),grouped.size()*sizeof(Vertex));
        if(!indices.empty())std::memcpy(static_cast<std::byte*>(mapped)+bytes,indices.data(),total-bytes);
        vkUnmapMemory(device, vertex_memory);
    }

    void make_fog_bindings() {
        VkDescriptorSetLayoutBinding bindings[]{
            {0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
            {1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
            {2,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
        VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layout.bindingCount=3;layout.pBindings=bindings;
        check(vkCreateDescriptorSetLayout(device,&layout,nullptr,&fog_texture_layout),"create fog descriptor layout");
        VkPipelineLayoutCreateInfo pipeline_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pipeline_info.setLayoutCount=1;pipeline_info.pSetLayouts=&fog_texture_layout;
        check(vkCreatePipelineLayout(device,&pipeline_info,nullptr,&fog_layout),"create fog pipeline layout");
        VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,10},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,5}};
        VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool.maxSets=5;pool.poolSizeCount=2;pool.pPoolSizes=sizes;
        check(vkCreateDescriptorPool(device,&pool,nullptr,&fog_pool),"create fog descriptor pool");
        VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocation.descriptorPool=fog_pool;allocation.descriptorSetCount=1;allocation.pSetLayouts=&fog_texture_layout;
        check(vkAllocateDescriptorSets(device,&allocation,&fog_descriptor),"allocate fog descriptors");
        make_buffer(272,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,fog_buffer,fog_memory);
        VkSamplerCreateInfo sampler_info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        sampler_info.magFilter=sampler_info.minFilter=VK_FILTER_NEAREST;
        sampler_info.addressModeU=sampler_info.addressModeV=sampler_info.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(device,&sampler_info,nullptr,&fog_depth_sampler),"create fog depth sampler");
        sampler_info.magFilter=sampler_info.minFilter=VK_FILTER_LINEAR;
        check(vkCreateSampler(device,&sampler_info,nullptr,&fog_gradient_sampler),"create fog gradient sampler");
        VkDescriptorBufferInfo buffer{fog_buffer,0,272};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet=fog_descriptor;write.dstBinding=2;write.descriptorCount=1;
        write.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;write.pBufferInfo=&buffer;
        {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        for(unsigned i=0;i<4;++i) {
            check(vkAllocateDescriptorSets(device,&allocation,&view_fog_descriptors[i]),"allocate viewport fog descriptors");
            make_buffer(272,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,view_fog_buffers[i],view_fog_memories[i]);
            const VkDescriptorBufferInfo view_buffer{view_fog_buffers[i],0,272};
            write.dstSet=view_fog_descriptors[i];write.pBufferInfo=&view_buffer;
            {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        }
        make_patchy_bindings();
        make_bloom_bindings();
    }

    void make_water_bindings() {
        VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,8},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,4}};
        VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool.maxSets=4;pool.poolSizeCount=2;pool.pPoolSizes=sizes;
        check(vkCreateDescriptorPool(device,&pool,nullptr,&water_copy_pool),"create water copy descriptor pool");
        VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocate.descriptorPool=water_copy_pool;allocate.descriptorSetCount=1;allocate.pSetLayouts=&fog_texture_layout;
        for(unsigned i=0;i<4;++i) {
            check(vkAllocateDescriptorSets(device,&allocate,&water_copy_descriptors[i]),"allocate water copy descriptors");
            make_buffer(272,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,water_copy_buffers[i],water_copy_memories[i]);
            const VkDescriptorBufferInfo buffer{water_copy_buffers[i],0,272};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet=water_copy_descriptors[i];write.dstBinding=2;write.descriptorCount=1;
            write.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;write.pBufferInfo=&buffer;
            {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        }
    }

    void make_bloom_bindings() {
        VkDescriptorSetLayoutBinding bindings[]{
            {0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
            {1,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
        VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layout.bindingCount=2;layout.pBindings=bindings;
        check(vkCreateDescriptorSetLayout(device,&layout,nullptr,&bloom_texture_layout),"create bloom descriptor layout");
        VkPipelineLayoutCreateInfo pi{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};pi.setLayoutCount=1;pi.pSetLayouts=&bloom_texture_layout;
        check(vkCreatePipelineLayout(device,&pi,nullptr,&bloom_layout),"create bloom pipeline layout");
        VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,postprocess_count},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,postprocess_count}};
        VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};pool.maxSets=postprocess_count;pool.poolSizeCount=2;pool.pPoolSizes=sizes;
        check(vkCreateDescriptorPool(device,&pool,nullptr,&bloom_pool),"create bloom descriptor pool");
        std::array<VkDescriptorSetLayout,postprocess_count> layouts;layouts.fill(bloom_texture_layout);
        VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocation.descriptorPool=bloom_pool;allocation.descriptorSetCount=postprocess_count;allocation.pSetLayouts=layouts.data();
        check(vkAllocateDescriptorSets(device,&allocation,bloom_descriptors.data()),"allocate bloom descriptors");
        for(unsigned i=0;i<bloom_buffers.size();++i) {
            make_buffer(272,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,bloom_buffers[i],bloom_memories[i]);
            const VkDescriptorBufferInfo buffer{bloom_buffers[i],0,272};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet=bloom_descriptors[i];write.dstBinding=1;write.descriptorCount=1;
            write.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;write.pBufferInfo=&buffer;
            {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        }
    }
    void make_post_image(GpuTexture &target,VkExtent2D size,VkFormat image_format,VkImageUsageFlags usage) {
        VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        image.imageType=VK_IMAGE_TYPE_2D;image.format=image_format;image.extent={size.width,size.height,1};
        image.mipLevels=image.arrayLayers=1;image.samples=VK_SAMPLE_COUNT_1_BIT;image.tiling=VK_IMAGE_TILING_OPTIMAL;
        image.usage=usage|VK_IMAGE_USAGE_SAMPLED_BIT;
        check(vkCreateImage(device,&image,nullptr,&target.image),"create bloom image");
        VkMemoryRequirements requirements;vkGetImageMemoryRequirements(device,target.image,&requirements);
        VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};allocation.allocationSize=requirements.size;
        allocation.memoryTypeIndex=memory_type(requirements.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device,&allocation,nullptr,&target.memory),"allocate bloom image");
        check(vkBindImageMemory(device,target.image,target.memory,0),"bind bloom image");
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image=target.image;view.viewType=VK_IMAGE_VIEW_TYPE_2D;view.format=image_format;
        view.subresourceRange={usage&VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT?VkImageAspectFlags(VK_IMAGE_ASPECT_DEPTH_BIT):VkImageAspectFlags(VK_IMAGE_ASPECT_COLOR_BIT),0,1,0,1};
        if((usage&VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) && image_format==source_depth_format)
            view.subresourceRange.aspectMask|=VK_IMAGE_ASPECT_STENCIL_BIT;
        check(vkCreateImageView(device,&view,nullptr,&target.view),"create bloom image view");
    }

    void make_patchy_bindings() {
        std::array<VkDescriptorSetLayoutBinding,5> bindings{};
        for(unsigned i=0;i<4;++i)bindings[i]={i,i==3?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[4]={4,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT,nullptr};
        VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layout.bindingCount=bindings.size();layout.pBindings=bindings.data();
        check(vkCreateDescriptorSetLayout(device,&layout,nullptr,&patchy_texture_layout),"create patchy descriptor layout");
        VkPipelineLayoutCreateInfo pi{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pi.setLayoutCount=1;pi.pSetLayouts=&patchy_texture_layout;
        check(vkCreatePipelineLayout(device,&pi,nullptr,&patchy_layout),"create patchy pipeline layout");
        VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,6},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,4}};
        VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool.maxSets=2;pool.poolSizeCount=2;pool.pPoolSizes=sizes;
        check(vkCreateDescriptorPool(device,&pool,nullptr,&patchy_pool),"create patchy descriptor pool");
        const VkDescriptorSetLayout layouts[]{patchy_texture_layout,patchy_texture_layout};
        VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocation.descriptorPool=patchy_pool;allocation.descriptorSetCount=2;allocation.pSetLayouts=layouts;
        check(vkAllocateDescriptorSets(device,&allocation,patchy_descriptors.data()),"allocate patchy descriptors");
        for(unsigned i=0;i<2;++i) {
            make_buffer(sizeof(PatchyFogUniform),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,patchy_buffers[i],patchy_memories[i]);
            VkDescriptorBufferInfo buffer{patchy_buffers[i],0,sizeof(PatchyFogUniform)};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet=patchy_descriptors[i];write.dstBinding=3;write.descriptorCount=1;
            write.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;write.pBufferInfo=&buffer;
            {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        }
        for(unsigned i=0;i<2;++i) {
            make_buffer(sizeof(PatchyFogQuad),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,patchy_quad_buffers[i],patchy_quad_memories[i]);
            VkDescriptorBufferInfo quad_buffer{patchy_quad_buffers[i],0,sizeof(PatchyFogQuad)};
            VkWriteDescriptorSet quad_write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            quad_write.dstSet=patchy_descriptors[i];quad_write.dstBinding=4;quad_write.descriptorCount=1;
            quad_write.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;quad_write.pBufferInfo=&quad_buffer;
            {vkUpdateDescriptorSets(device,1,&quad_write,0,nullptr);observe_descriptor_writes(&quad_write,1);}
        }
        VkSamplerCreateInfo sampler_info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        sampler_info.magFilter=sampler_info.minFilter=VK_FILTER_LINEAR;
        // Original Vulkan draw 8005 binds all four noise stages with
        // minLOD=maxLOD=0. The bitmap has a mip chain, but the title pass
        // explicitly samples its top level even when the slices are minified.
        sampler_info.mipmapMode=VK_SAMPLER_MIPMAP_MODE_LINEAR;sampler_info.maxLod=0;
        sampler_info.addressModeU=sampler_info.addressModeV=sampler_info.addressModeW=VK_SAMPLER_ADDRESS_MODE_REPEAT;
        check(vkCreateSampler(device,&sampler_info,nullptr,&patchy_sampler),"create patchy noise sampler");
    }
    void patchy_image(unsigned descriptor,unsigned binding,VkImageView view,VkSampler sampler) {
        const VkDescriptorImageInfo image{sampler,view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet=patchy_descriptors[descriptor];write.dstBinding=binding;write.descriptorCount=1;
        write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
        {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
    }

    std::vector<LightVolumeDraw> prepare_light_volumes(const Camera &camera,RenderViewport viewport,
                                                     Vec2 extension) {
        if(light_volumes.empty())return {};
        if(!light_volume_tables)throw FormatError("missing light-volume curve tables");
        const auto forward=camera.oriented?camera.forward:direction(camera.yaw,camera.pitch);
        const auto up=camera.oriented?camera.up:Vec3{0,0,1};
        auto lens=menu_projection_lens(camera.field_of_view);
        lens.scale={lens.scale.x*extension.x,lens.scale.y*extension.y};
        const auto projection=light_volume_title_projection(camera.position,forward,up,lens.scale,viewport);
        const LightVolumeView view{camera.position,projection.world_to_view,
            {lens.scale.x*viewport.width*.5f,lens.scale.y*viewport.height*.5f}};
        std::vector<const LightVolumeInstance*> ordered;
        for(const auto &instance:light_volumes)ordered.push_back(&instance);
        const auto depth=[&](const auto *instance) {
            const auto delta=instance->state.marker.position-camera.position;
            return 0.f-((forward.z*delta.z+forward.y*delta.y)+forward.x*delta.x);
        };
        // 42850's negative camera depth and 1E700's non-plane comparison.
        std::stable_sort(ordered.begin(),ordered.end(),[&](auto *a,auto *b){return depth(a)<depth(b);});
        auto &vertices=light_volume_staging;
        std::vector<LightVolumeDraw> draws;
        for(const auto *instance:ordered) {
            if(!instance->definition || instance->material>=material_count)
                throw FormatError("invalid title light-volume binding");
            const auto batches=light_volume_sprites(*instance->definition,instance->state,view,*light_volume_tables);
            for(const auto &batch:batches) {
                if(batch.fuzzy || batch.bitmap!=0xffffffffu)
                    throw FormatError("unsupported title light-volume texture/fuzzy path");
                LightVolumeDraw draw{std::uint32_t(vertices.size()),0,instance->material};
                draw.sort_depth=depth(instance);
                for(const auto &sprite:batch.sprites)
                    if(const auto quad=light_volume_quad(sprite,batch.cosine,batch.sine,projection))
                        for(const auto index:{0u,1u,2u,0u,2u,3u})vertices.push_back((*quad)[index]);
                draw.count=std::uint32_t(vertices.size())-draw.first;
                if(draw.count)draws.push_back(draw);
            }
        }
        return draws;
    }
    void upload_light_volumes() {
        const auto &vertices=light_volume_staging;
        if(vertices.empty())return;
        if(vertices.size()>dynamic_limit)throw FormatError("title light-volume geometry exceeds native limit");
        if(vertices.size()>light_volume_capacity) {
            if(light_volume_buffer)vkDestroyBuffer(device,light_volume_buffer,nullptr);
            if(light_volume_memory)vkFreeMemory(device,light_volume_memory,nullptr);
            light_volume_buffer=VK_NULL_HANDLE;light_volume_memory=VK_NULL_HANDLE;
            light_volume_capacity=vertices.size();
            make_buffer(light_volume_capacity*sizeof(LightVolumeVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                light_volume_buffer,light_volume_memory);
        }
        void *mapped{};
        check(vkMapMemory(device,light_volume_memory,0,vertices.size()*sizeof(LightVolumeVertex),0,&mapped),"map title light volumes");
        std::memcpy(mapped,vertices.data(),vertices.size()*sizeof(LightVolumeVertex));
        vkUnmapMemory(device,light_volume_memory);
    }

    void set_atmosphere(MenuAtmosphere fog,BspAtmosphere source) {
        if(atmosphere)throw FormatError("title atmosphere is already bound");
        upload_texture(fog.gradient,fog_gradient);
        const VkDescriptorImageInfo image{fog_gradient_sampler,fog_gradient.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet=fog_descriptor;write.dstBinding=1;write.descriptorCount=1;
        write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
        {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        if(fog.patchy) {
            upload_texture(fog.patchy->noise.at(0),patchy_bitmap);
            patchy_image(0,2,patchy_bitmap.view,patchy_sampler);
            patchy_image(1,1,fog_gradient.view,fog_gradient_sampler);
            // 146240 mixes wall time, CRT random state and platform ticks.
            // Native startup has its own unsynchronized random stream; exact
            // original noise placement requires replaying the same RNG state.
            const auto crt_random=((214013u+2531011u)>>16)&32767u;
            patchy_random=std::uint32_t(std::time(nullptr))^crt_random^SDL_GetTicks();
            // Optional native screenshot diagnostic. Normal startup retains
            // the original seed derivation; comparison runs can pin it.
            if(const auto* seed=std::getenv("HALO2_MENU_FOG_SEED")) {
                const auto* end=seed+std::strlen(seed);
                const auto parsed=std::from_chars(seed,end,patchy_random);
                if(parsed.ec!=std::errc{} || parsed.ptr!=end)
                    throw FormatError("HALO2_MENU_FOG_SEED must be a uint32 decimal value");
            }
            std::cout<<"Retail patchy-fog random seed: "<<patchy_random<<'\n';
        }
        atmosphere=std::move(fog);
        title_atmosphere_source=std::move(source);
    }

    void set_bsp_atmosphere(const BspAtmosphere &fog) {
        if(atmosphere || bsp_atmosphere)throw FormatError("scene atmosphere is already bound");
        upload_texture(fog.gradient,fog_gradient);
        const VkDescriptorImageInfo image{fog_gradient_sampler,fog_gradient.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstBinding=1;write.descriptorCount=1;
        write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
        for(const auto descriptor:view_fog_descriptors) {
            write.dstSet=descriptor;{vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        }
        bsp_atmosphere=true;
        bsp_bank=&fog;
        make_bsp_postprocess();
    }

    void make_bsp_postprocess() {
        if(!bsp_bank)return;
        if(!can_capture)throw FormatError("BSP postprocessing requires readable color targets");
        BspPostprocessContext context{device,physical,extent,format,depth_format,
            fog_pass,continuation_pass,depth,depth_view,shader_directory};
        context.scene_layout=scene_layout;
        std::size_t texture_index=0;
        bsp_postprocess=std::make_unique<BspPostprocess>(context,*bsp_bank,[&](const Texture &source) {
            if(texture_index==bsp_postprocess_textures.size()) {
                bsp_postprocess_textures.emplace_back();
                upload_texture(source,bsp_postprocess_textures.back());
            }
            return bsp_postprocess_textures.at(texture_index++).view;
        });
        if(bsp_postprocess_state)bsp_postprocess->restore_state(*bsp_postprocess_state);
    }

    void release_texture_staging() {
        for(const auto &staging:texture_staging) {
            vkDestroyBuffer(device,staging.buffer,nullptr);
            vkFreeMemory(device,staging.memory,nullptr);
        }
        texture_staging.clear();
        texture_upload_batch.clear();
    }
    void release_texture_upload_pool() {
        if(texture_upload_mapping)vkUnmapMemory(device,texture_upload_memory);
        if(texture_upload_buffer)vkDestroyBuffer(device,texture_upload_buffer,nullptr);
        if(texture_upload_memory)vkFreeMemory(device,texture_upload_memory,nullptr);
        texture_upload_mapping=nullptr;texture_upload_buffer=VK_NULL_HANDLE;texture_upload_memory=VK_NULL_HANDLE;
    }

    void flush_texture_uploads() {
        if(texture_upload_batch.empty())return;
        finish_presentation();
        check(vkEndCommandBuffer(command), "end texture upload");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.commandBufferCount=1;
        submit.pCommandBuffers=&command;
        check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE), "submit texture upload");
        check(vkQueueWaitIdle(queue), "wait texture upload");
        release_texture_staging();
    }

    void upload_texture(const Texture& source, GpuTexture& texture) {
        finish_presentation();
        // Keep the original copies, mip/layer ranges and layout barriers, but
        // retire startup transfers together instead of stalling per image.
        // Bound both payload bytes and allocations (including tiny fallbacks).
        if(!texture_upload_batch.fits(source.pixels.size()))flush_texture_uploads();
        texture.source_shape={source.width,source.height,source.format,{},{}};
        texture.source_shape.layers=source.layers;
        texture.source_shape.depth=source.depth;
        texture.source_shape.mips=source.mips;

        texture.source_image=!source.pixels.empty();
        if (source.layers != 1 && source.layers != 6) throw std::runtime_error("invalid texture layer count");
        if(source.depth && source.layers!=1)throw FormatError("volume texture cannot have cube layers");
        if (source.layers == 6 && (source.width != source.height || source.mips.empty() || source.mips.size()%6))
            throw std::runtime_error("invalid cube texture mip layout");
        const auto mip_count = source.mips.empty() ? 1u : static_cast<std::uint32_t>(source.mips.size()/source.layers);
        texture.width=source.width; texture.height=source.height;
        texture.depth=source.depth;
        texture.format=source.format; texture.mip_count=mip_count;
        VkFormat texture_format = VK_FORMAT_R8G8B8A8_UNORM;
        if (source.format == native_rgba32f) texture_format = VK_FORMAT_R32G32B32A32_SFLOAT;
        if (source.format == 14) texture_format = VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
        if (source.format == 15) texture_format = VK_FORMAT_BC2_UNORM_BLOCK;
        if (source.format == 16) texture_format = VK_FORMAT_BC3_UNORM_BLOCK;
        VkFormatProperties properties;
        vkGetPhysicalDeviceFormatProperties(physical, texture_format, &properties);
        if (!(properties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) ||
            !(properties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT))
            throw std::runtime_error("GPU does not support required diffuse texture format");
        VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        image.imageType = source.depth?VK_IMAGE_TYPE_3D:VK_IMAGE_TYPE_2D;
        image.flags = source.layers == 6 ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
        image.format = texture_format;
        image.extent = {source.width, source.height, source.depth?source.depth:1};
        image.mipLevels = mip_count;
        image.arrayLayers = source.layers;
        image.samples = VK_SAMPLE_COUNT_1_BIT;
        image.tiling = VK_IMAGE_TILING_OPTIMAL;
        image.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        image.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        check(vkCreateImage(device, &image, nullptr, &texture.image), "create diffuse image");
        VkMemoryRequirements requirements;
        vkGetImageMemoryRequirements(device, texture.image, &requirements);
        VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        allocation.allocationSize = requirements.size;
        allocation.memoryTypeIndex = memory_type(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device, &allocation, nullptr, &texture.memory), "allocate diffuse memory");
        check(vkBindImageMemory(device, texture.image, texture.memory, 0), "bind diffuse memory");
        VkBuffer staging{};
        VkDeviceMemory staging_memory{};
        struct Staging { VkDevice d; VkBuffer& b; VkDeviceMemory& m;
            ~Staging() { if (b) { vkDeviceWaitIdle(d); vkDestroyBuffer(d, b, nullptr); } if (m) vkFreeMemory(d, m, nullptr); }
        } staging_guard{device, staging, staging_memory};
        bool pooled=batch_texture_uploads && !texture_upload_pool_failed && source.pixels.size()<=detail::TextureUploadBatch::capacity;
        void *mapped{};
        if(pooled && !texture_upload_buffer) {
            try {
                make_buffer(detail::TextureUploadBatch::capacity,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                    texture_upload_buffer,texture_upload_memory);
                check(vkMapMemory(device,texture_upload_memory,0,detail::TextureUploadBatch::capacity,0,
                    &texture_upload_mapping),"map startup texture upload pool");
            } catch(const std::runtime_error&) {
                release_texture_upload_pool();texture_upload_pool_failed=true;pooled=false;
            }
        }
        if(pooled) {
            mapped=static_cast<std::byte*>(texture_upload_mapping)+texture_upload_batch.offset();
        } else {
            make_buffer(source.pixels.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,staging,staging_memory);
            check(vkMapMemory(device,staging_memory,0,source.pixels.size(),0,&mapped),"map diffuse upload");
        }
        std::memcpy(mapped,source.pixels.data(),source.pixels.size());
        if(!pooled)vkUnmapMemory(device,staging_memory);
        if(texture_upload_batch.empty()) {
            check(vkResetCommandBuffer(command,0),"reset texture commands");
            VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
            begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            check(vkBeginCommandBuffer(command,&begin),"begin texture upload");
        }
        const auto planned_offset=texture_upload_batch.append(source.pixels.size());
        const auto upload_offset=pooled?planned_offset:VkDeviceSize{};
        const auto upload_buffer=pooled?texture_upload_buffer:staging;
        if(!pooled) {
            texture_staging.push_back({staging,staging_memory});
            staging=VK_NULL_HANDLE;staging_memory=VK_NULL_HANDLE;
        }
        VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = texture.image;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, mip_count, 0, source.layers};
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
        std::vector<VkBufferImageCopy> copies(mip_count*source.layers);
        for (std::uint32_t layer = 0; layer < source.layers; ++layer) for (std::uint32_t level = 0; level < mip_count; ++level) {
            const auto index=layer*mip_count+level;
            auto& copy = copies[index];
            copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, layer, 1};
            copy.bufferOffset = upload_offset+(source.mips.empty() ? 0 : source.mips[index].offset);
            copy.imageExtent = {source.mips.empty() ? source.width : source.mips[index].width,
                                source.mips.empty() ? source.height : source.mips[index].height,
                                source.depth?(source.mips.empty()?source.depth:source.mips[index].depth):1};
        }
        vkCmdCopyBufferToImage(command, upload_buffer, texture.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast<unsigned>(copies.size()), copies.data());
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
        if(!batch_texture_uploads)flush_texture_uploads();
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = texture.image;
        view.viewType = source.depth?VK_IMAGE_VIEW_TYPE_3D:VK_IMAGE_VIEW_TYPE_2D;
        view.format = texture_format;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, mip_count, 0, 1};
        check(vkCreateImageView(device, &view, nullptr, &texture.view), "create diffuse view");
        if (source.layers == 6) {
            view.viewType=VK_IMAGE_VIEW_TYPE_CUBE;
            view.subresourceRange.layerCount=6;
            check(vkCreateImageView(device,&view,nullptr,&texture.cube_view),"create cube view");
        }
        texture.source_pixel_fingerprint=startup_fingerprints?
            startup_fingerprints->get({source.pixels.data(),source.pixels.size()}):texture_pixel_fingerprint(source);
        observe_texture_views(texture,texture_format);
    }

    void update_image(unsigned material, const Texture& source) {
        finish_presentation();

        if(material>=textures.size()) throw std::runtime_error("movie material outside renderer");
        auto& texture=textures[material];
        if(source.format!=11 || texture.format!=11 || texture.mip_count!=1 ||
           source.depth || texture.depth || source.layers!=1 || texture.source_shape.layers!=1 ||
           !source.width || !source.height ||
           !source.mips.empty() || source.pixels.size()!=std::size_t(source.width)*source.height*4)
            throw std::runtime_error("invalid dynamic image update");
        texture.source_mutated=true;
        if(texture.shared_image || source.width!=texture.width || source.height!=texture.height) {
            // A mutable material image becomes private before upload. Other
            // hands/views and animated frames retain the resident artwork.
            check(vkQueueWaitIdle(queue),"retire shared material image before update");
            auto previous=std::move(texture.shared_image);
            if(!previous) {
                previous=std::make_shared<SharedImage>();
                previous->device=device;previous->image=texture.image;previous->memory=texture.memory;
                previous->view=texture.view;previous->cube_view=texture.cube_view;
            }
            // A queued frame for the old extent must not overwrite the new one.
            std::erase(pending_images,material);
            dynamic_images.erase(material);
            const auto descriptor=texture.descriptor;
            texture={};upload_texture(source,texture);texture.descriptor=descriptor;
            VkDescriptorImageInfo image{stage_samplers.at(material)[0],texture.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet=descriptor;write.dstBinding=0;write.descriptorCount=1;
            write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
            {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
            return;
        }
        const auto *serial=std::getenv("HALO2_REFERENCE_SERIAL_IMAGE_UPLOADS");
        if(!serial || !*serial) {
            auto &update=dynamic_images[material];
            if(!update.pending) {pending_images.push_back(material);update.pending=true;}
            update.pixels=source.pixels;
            return;
        }
        check(vkQueueWaitIdle(queue), "wait before movie upload");
        VkBuffer staging{}; VkDeviceMemory memory{};
        struct Staging { VkDevice device; VkBuffer& buffer; VkDeviceMemory& memory;
            ~Staging(){if(buffer) {vkDeviceWaitIdle(device);vkDestroyBuffer(device,buffer,nullptr);} if(memory) vkFreeMemory(device,memory,nullptr);}
        } guard{device,staging,memory};
        make_buffer(source.pixels.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,staging,memory);
        void* pixels;
        check(vkMapMemory(device,memory,0,source.pixels.size(),0,&pixels),"map movie frame");
        std::memcpy(pixels,source.pixels.data(),source.pixels.size());
        vkUnmapMemory(device,memory);
        check(vkResetCommandBuffer(command,0),"reset movie upload");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(command,&begin),"begin movie upload");
        VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        barrier.srcAccessMask=VK_ACCESS_SHADER_READ_BIT;barrier.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.oldLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        barrier.image=texture.image;barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
        VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        copy.imageExtent={source.width,source.height,1};
        vkCmdCopyBufferToImage(command,staging,texture.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
        check(vkEndCommandBuffer(command),"end movie upload");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&command;
        check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE),"submit movie frame");
        check(vkQueueWaitIdle(queue),"wait for movie frame");
    }

    void record_dynamic_images() {
        if(pending_images.empty())return;
        VkDeviceSize bytes{};
        for(const auto material:pending_images)bytes+=dynamic_images.at(material).pixels.size();
        // draw already waited for its previous frame fence, so its retained
        // transfer storage is no longer in use by the GPU.
        if(bytes>dynamic_image_capacity) {
            if(dynamic_image_buffer)vkDestroyBuffer(device,dynamic_image_buffer,nullptr);
            if(dynamic_image_memory)vkFreeMemory(device,dynamic_image_memory,nullptr);
            dynamic_image_buffer={};dynamic_image_memory={};dynamic_image_capacity=0;
            make_buffer(bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,dynamic_image_buffer,dynamic_image_memory);
            dynamic_image_capacity=bytes;
        }
        void *mapped{};
        check(vkMapMemory(device,dynamic_image_memory,0,bytes,0,&mapped),"map dynamic image updates");
        std::vector<VkImageMemoryBarrier> barriers;
        std::vector<VkBufferImageCopy> copies;
        barriers.reserve(pending_images.size());copies.reserve(pending_images.size());
        VkDeviceSize offset{};
        for(const auto material:pending_images) {
            const auto &texture=textures[material];const auto &pixels=dynamic_images.at(material).pixels;
            std::memcpy(static_cast<std::byte*>(mapped)+offset,pixels.data(),pixels.size());
            VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            barrier.srcAccessMask=VK_ACCESS_SHADER_READ_BIT;barrier.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.oldLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            barrier.image=texture.image;barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            barriers.push_back(barrier);
            VkBufferImageCopy copy{};copy.bufferOffset=offset;copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            copy.imageExtent={texture.width,texture.height,1};copies.push_back(copy);offset+=pixels.size();
        }
        vkUnmapMemory(device,dynamic_image_memory);
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
            0,0,nullptr,0,nullptr,unsigned(barriers.size()),barriers.data());
        for(std::size_t i=0;i<pending_images.size();++i)
            vkCmdCopyBufferToImage(command,dynamic_image_buffer,textures[pending_images[i]].image,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copies[i]);
        for(auto &barrier:barriers) {
            barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
            barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            0,0,nullptr,0,nullptr,unsigned(barriers.size()),barriers.data());
        for(const auto material:pending_images)dynamic_images.at(material).pending=false;
        pending_images.clear();
    }

    void make_textures(const Mesh& mesh,std::size_t persistent_root_count=0) {
        // Resident source shader alternatives share the original geometry.
        // All descriptor/resource tables below are sized from the actual bank;
        // a fixed2048 root-slot cap rejects legitimate four-player maps.
        if (mesh.materials.empty() || mesh.materials.size() >= std::numeric_limits<unsigned>::max())
            throw std::runtime_error("invalid native material count: "+std::to_string(mesh.materials.size()));
        const std::size_t prev_material_count=material_count;
        const bool reusing=persistent_root_count>0 && persistent_root_count<=prev_material_count &&
            persistent_root_count<=mesh.materials.size() && texture_pool!=VK_NULL_HANDLE;
        struct PrevMaterials {
            std::vector<GpuTexture> textures,detail_textures,bump_textures,auxiliary_textures,lightmap_textures;
            std::vector<std::array<std::vector<GpuTexture>,4>> animated_textures;
            std::vector<unsigned> environment_materials,pstencil_environment_companions,planar_materials;
            std::vector<std::vector<unsigned>> world_before,world_after,world_bloom;
            std::vector<std::array<unsigned,3>> world_planar_materials;
            std::vector<unsigned> native_world_kernel_indices,forward_pipeline_indices;
            std::vector<std::optional<unsigned>> source_material_layers;
            std::map<unsigned,MaterialPass> fog_material_passes;
            std::map<unsigned,ShaderAnimation> owner_material_animations;
            std::map<unsigned,std::vector<BitmapFrameAnimation>> owner_bitmap_animations;
            std::map<unsigned,std::array<std::int32_t,8>> fog_material_switches;
            std::vector<std::vector<ShaderRemap>> view_direction_remaps,view_fog_remaps;
            std::vector<bool> pstencil_environment_materials,pstencil_combined_visors;
            std::vector<std::optional<unsigned>> pstencil_neutral_detail_stages;
            std::vector<bool> pstencil_combined_environment_strengths,pstencil_polished_armor;
            std::vector<const pstencil::EnvironmentParameters*> pstencil_environment_parameters;
            std::vector<unsigned> pstencil_response_phases,effect_light_blends;
            std::vector<std::uint8_t> shadow_stage_masks;
            std::vector<bool> emissive_forward_materials,effect_light_materials,water_edge_materials,extended_vertex_banks;
            std::vector<std::array<std::uint8_t,8>> material_fragment_offsets;
            std::vector<std::uint8_t> material_bank0_mutated,vertex_bank_mutated;
            std::vector<MaterialUniform> child_material_uniforms;
            std::vector<VertexBankUniform> child_vertex_bank_uniforms;
            bool had_visor_carrier{};
        } prev;
        if(texture_pool) {
            prev.textures=std::move(textures);
            prev.detail_textures=std::move(detail_textures);
            prev.bump_textures=std::move(bump_textures);
            prev.auxiliary_textures=std::move(auxiliary_textures);
            prev.animated_textures=std::move(animated_textures);
            prev.lightmap_textures=std::move(lightmap_textures);
            if(reusing) {
                prev.environment_materials=std::move(environment_materials);
                prev.pstencil_environment_companions=std::move(pstencil_environment_companions);
                prev.planar_materials=std::move(planar_materials);
                prev.world_before=std::move(world_before);
                prev.world_after=std::move(world_after);
                prev.world_bloom=std::move(world_bloom);
                prev.world_planar_materials=std::move(world_planar_materials);
                prev.native_world_kernel_indices=std::move(native_world_kernel_indices);
                prev.forward_pipeline_indices=std::move(forward_pipeline_indices);
                prev.source_material_layers=std::move(source_material_layers);
                prev.fog_material_passes=std::move(fog_material_passes);
                prev.owner_material_animations=std::move(owner_material_animations);
                prev.owner_bitmap_animations=std::move(owner_bitmap_animations);
                prev.fog_material_switches=std::move(fog_material_switches);
                prev.view_direction_remaps=std::move(view_direction_remaps);
                prev.view_fog_remaps=std::move(view_fog_remaps);
                prev.pstencil_environment_materials=std::move(pstencil_environment_materials);
                prev.pstencil_combined_visors=std::move(pstencil_combined_visors);
                prev.pstencil_neutral_detail_stages=std::move(pstencil_neutral_detail_stages);
                prev.pstencil_combined_environment_strengths=std::move(pstencil_combined_environment_strengths);
                prev.pstencil_polished_armor=std::move(pstencil_polished_armor);
                prev.pstencil_environment_parameters=std::move(pstencil_environment_parameters);
                prev.pstencil_response_phases=std::move(pstencil_response_phases);
                prev.shadow_stage_masks=std::move(shadow_stage_masks);
                prev.effect_light_blends=std::move(effect_light_blends);
                prev.emissive_forward_materials=std::move(emissive_forward_materials);
                prev.effect_light_materials=std::move(effect_light_materials);
                prev.water_edge_materials=std::move(water_edge_materials);
                prev.extended_vertex_banks=std::move(extended_vertex_banks);
                prev.material_fragment_offsets=std::move(material_fragment_offsets);
                prev.material_bank0_mutated=std::move(material_bank0_mutated);
                prev.vertex_bank_mutated=std::move(vertex_bank_mutated);
                if(material_uniforms.size()>prev_material_count)
                    prev.child_material_uniforms.assign(material_uniforms.begin()+std::ptrdiff_t(prev_material_count),material_uniforms.end());
                if(vertex_bank_uniforms.size()>prev_material_count)
                    prev.child_vertex_bank_uniforms.assign(vertex_bank_uniforms.begin()+std::ptrdiff_t(prev_material_count),vertex_bank_uniforms.end());
                prev.had_visor_carrier=pstencil_environment_carrier_layer.has_value();
            }
            vkDestroyDescriptorPool(device,texture_pool,nullptr);texture_pool=VK_NULL_HANDLE;
            for(auto &lm:prev.lightmap_textures)destroy_gpu_texture(lm);
            prev.lightmap_textures.clear();
        }
        material_count=mesh.materials.size();
        std::vector<const Material*> materials;
        materials.reserve(material_count+material_count/8+64);
        for(const auto &m:mesh.materials) materials.push_back(&m);
        environment_materials.assign(material_count,~0u);
        pstencil_texture_mask_materials=pstencil::texture_mask_materials(mesh.materials);
        for(std::size_t i=0;i<material_count;++i) if(mesh.materials[i].environment_pass) {
            environment_materials[i]=unsigned(materials.size());
            materials.push_back(mesh.materials[i].environment_pass.get());
        }
        world_before.assign(material_count,{});world_after.assign(material_count,{});
        world_bloom.assign(material_count,{});
        for(std::size_t i=0;i<material_count;++i) {
            for(const auto &pass:mesh.materials[i].world_overlays_before) {
                world_before[i].push_back(unsigned(materials.size()));materials.push_back(pass.get());
            }
            for(const auto &pass:mesh.materials[i].world_overlays_after) {
                world_after[i].push_back(unsigned(materials.size()));materials.push_back(pass.get());
            }
            for(const auto &pass:mesh.materials[i].world_bloom_passes) {
                world_bloom[i].push_back(unsigned(materials.size()));materials.push_back(pass.get());
            }
        }
        pstencil_environment_companions.assign(material_count,~0u);
        pstencil_environment_owned.clear();pstencil_environment_companion_slots.clear();
        const auto carrier=std::find_if(materials.begin(),materials.end(),[](const auto* m) {
            return (m->name=="objects\\characters\\masterchief\\shaders\\masterchief" ||
                    m->name=="objects\\characters\\masterchief_mp\\shaders\\masterchief_mp") &&
                pstencil::supports_environment_response(*m);
        });
        const Material* visor_carrier=carrier==materials.end()?nullptr:*carrier;
        pstencil_environment_carrier_layer=visor_carrier?source_material_layer(*visor_carrier):std::nullopt;
        for(unsigned root=0;root<material_count;++root)if(pstencil::combined_visor_environment(mesh.materials[root])) {
            const auto* current=pstencil::combined_visor_environment(mesh.materials[root]);
            // Missing/animated interfaces retain the existing material owner.
            // Preparing optional pStencil residency must preserve Original.
            if(!visor_carrier || pstencil_texture_mask_materials[root]==~0u ||
               mesh.materials[root].world_vertex_input_transform!=visor_carrier->world_vertex_input_transform ||
               current->bump.layers!=1 || current->detail.layers!=6 || current->auxiliary.layers!=6 ||
               !current->animation.overlays.empty())continue;
            auto extra=std::make_unique<Material>(pstencil::separate_visor_environment(
                mesh.materials[root],*visor_carrier,pstencil_visor_cube?&*pstencil_visor_cube:nullptr));
            const auto slot=unsigned(materials.size());
            pstencil_environment_companions[root]=slot;pstencil_environment_companion_slots.insert(slot);
            materials.push_back(extra.get());pstencil_environment_owned.push_back(std::move(extra));
        }
        planar_materials.assign(material_count,~0u);
        planar_passes.clear();
        for(std::size_t i=0;i<material_count;++i) if(mesh.materials[i].planar_fog_pass) {
            const auto &pass=*mesh.materials[i].planar_fog_pass;
            const auto index=unsigned(materials.size());
            planar_materials[i]=index;planar_passes.emplace(index,pass.passes.at(0));
            materials.push_back(&pass);
        }
        world_planar_materials.assign(material_count,{~0u,~0u,~0u});
        for(std::size_t i=0;i<material_count;++i)for(unsigned p=0;p<3;++p)
            if(const auto &pass=mesh.materials[i].world_planar_passes[p]) {
                world_planar_materials[i][p]=unsigned(materials.size());
                materials.push_back(pass.get());
            }
        std::vector<unsigned> reused_old_slot(materials.size(),~0u);
        if(reusing) {
            const auto bind_reuse=[&](unsigned next_slot,unsigned old_slot) {
                if(next_slot<reused_old_slot.size() && old_slot<prev.textures.size())
                    reused_old_slot[next_slot]=old_slot;
            };
            for(unsigned r=0;r<persistent_root_count;++r) {
                bind_reuse(r,r);
                if(environment_materials[r]!=~0u && prev.environment_materials[r]!=~0u)
                    bind_reuse(environment_materials[r],prev.environment_materials[r]);
                if(world_before[r].size()==prev.world_before[r].size())
                    for(std::size_t k=0;k<world_before[r].size();++k)bind_reuse(world_before[r][k],prev.world_before[r][k]);
                if(world_after[r].size()==prev.world_after[r].size())
                    for(std::size_t k=0;k<world_after[r].size();++k)bind_reuse(world_after[r][k],prev.world_after[r][k]);
                if(world_bloom[r].size()==prev.world_bloom[r].size())
                    for(std::size_t k=0;k<world_bloom[r].size();++k)bind_reuse(world_bloom[r][k],prev.world_bloom[r][k]);
                if(prev.had_visor_carrier==pstencil_environment_carrier_layer.has_value() &&
                   pstencil_environment_companions[r]!=~0u && prev.pstencil_environment_companions[r]!=~0u)
                    bind_reuse(pstencil_environment_companions[r],prev.pstencil_environment_companions[r]);
                if(planar_materials[r]!=~0u && prev.planar_materials[r]!=~0u)
                    bind_reuse(planar_materials[r],prev.planar_materials[r]);
                for(unsigned p=0;p<3;++p)
                    if(world_planar_materials[r][p]!=~0u && prev.world_planar_materials[r][p]!=~0u)
                        bind_reuse(world_planar_materials[r][p],prev.world_planar_materials[r][p]);
            }
        }
        light_volume_materials=false;
        light_volume_slots.clear();
        for(const auto *material:materials) {
            light_volume_materials|=material->light_volume_pass;
            light_volume_slots.push_back(material->light_volume_pass);
        }
        source_material_layers.clear();
        source_material_layers.reserve(materials.size());
        hologram_scene_required=false;
        for(std::size_t i=0;i<materials.size();++i) {
            const auto old_slot=reusing?reused_old_slot[i]:~0u;
            std::optional<unsigned> layer;
            if(old_slot!=~0u) {
                layer=prev.source_material_layers[old_slot];
            } else {
                const auto *material=materials[i];
                layer=source_material_layer(*material);
                if(pstencil_environment_companion_slots.contains(unsigned(i)))
                    layer=pstencil_environment_carrier_layer;
                // Combined texture producers use the base pass's stipple
                // coverage even when their color comes from authored layer 14.
                if(material->forward_vertex==6 && pstencil::texture_accumulation_material_2003(*material))
                    layer=3;
            }
            if(layer==21)hologram_scene_required=true;
            source_material_layers.push_back(layer);
        }
        source_material_identities.clear();
        source_material_identities.reserve(materials.size());
        for(const auto *material:materials)
            source_material_identities.push_back({material->source_shader_datum,material->selected_shader_lod});
        camouflage_variants.assign(material_count,{~0u,~0u,~0u,~0u,~0u});
        camouflage_original_layers.assign(material_count,0);
        for(unsigned root=0;root<material_count;++root) {
            const auto &m=mesh.materials[root];
            if(m.selected_shader_lod<m.lods.size())
                camouflage_original_layers[root]=m.lods[m.selected_shader_lod].available_layers;
            for(const auto child:world_after[root]) {
                const auto layer=source_material_layers[child];
                if(!materials[child]->camouflage_group_pass)continue;
                const auto implementation=materials[child]->passes.at(materials[child]->forward_pass_index).implementation;
                const auto slot=layer==1?4u:layer==19?3u:implementation;
                if(slot>=5 || camouflage_variants[root][slot]!=~0u)
                    throw FormatError("Camouflage root has duplicate or invalid authored variants");
                camouflage_variants[root][slot]=child;
                if(layer==18) {
                    const auto &selected=*materials[child];
                    camouflage_original_layers[root]=selected.lods.at(selected.selected_shader_lod).available_layers;
                }
            }
        }
        camouflage_scene_materials.clear();camouflage_group_materials.clear();
        camouflage_scene_materials.reserve(materials.size());camouflage_group_materials.reserve(materials.size());
        for(const auto *material:materials) {
            camouflage_scene_materials.push_back(material->camouflage_scene_texture);
            camouflage_group_materials.push_back(material->camouflage_group_pass);
        }
        pstencil_caster_materials.clear();
        pstencil_caster_materials.reserve(materials.size());
        for(const auto* material:materials) {
            const auto lod=material->selected_shader_lod;
            pstencil_caster_materials.push_back(lod<material->lods.size() &&
                (material->lods[lod].available_layers&(1u<<10))!=0);
        }
        source_layer15_passes.assign(materials.size(),{});
        for(unsigned root=0;root<materials.size();++root) {
            auto &passes=source_layer15_passes[root];
            const auto add=[&](unsigned m) {
                const auto &material=*materials[m];
                if(source_material_layers[m]!=15 || material.selected_shader_lod!=0)return;
                if(material.source_shader_datum!=materials[root]->source_shader_datum ||
                   material.forward_pass_index>=material.passes.size() ||
                   material.passes[material.forward_pass_index].implementation!=0)
                    return;
                passes.push_back(m);
            };
            add(root);
            if(root<world_before.size())for(auto m:world_before[root])add(m);
            if(root<world_after.size())for(auto m:world_after[root])add(m);
            std::sort(passes.begin(),passes.end(),[&](auto a,auto b) {
                return materials[a]->forward_pass_index<materials[b]->forward_pass_index;
            });
        }
        fog_material_passes.clear();owner_material_animations.clear();
        owner_bitmap_animations.clear();fog_material_switches.clear();
        // These authored mappings never change when animation updates the
        // live program words. Retain their exact order once per material.
        view_direction_remaps.assign(materials.size(),{});view_fog_remaps.assign(materials.size(),{});
        view_direction_materials.clear();
        for(unsigned i=0;i<materials.size();++i) {
            const auto old_slot=reusing?reused_old_slot[i]:~0u;
            if(old_slot!=~0u) {
                if(auto node=prev.fog_material_passes.extract(old_slot);!node.empty()) {
                    node.key()=i;
                    fog_material_passes.insert(fog_material_passes.end(),std::move(node));
                }
                if(auto node=prev.owner_material_animations.extract(old_slot);!node.empty()) {
                    node.key()=i;
                    owner_material_animations.insert(owner_material_animations.end(),std::move(node));
                }
                if(auto node=prev.owner_bitmap_animations.extract(old_slot);!node.empty()) {
                    node.key()=i;
                    owner_bitmap_animations.insert(owner_bitmap_animations.end(),std::move(node));
                }
                if(auto node=prev.fog_material_switches.extract(old_slot);!node.empty()) {
                    node.key()=i;
                    fog_material_switches.insert(fog_material_switches.end(),std::move(node));
                }
                view_direction_remaps[i]=std::move(prev.view_direction_remaps[old_slot]);
                view_fog_remaps[i]=std::move(prev.view_fog_remaps[old_slot]);
                continue;
            }
            if(materials[i]->forward_pass && !materials[i]->hud_pass && !materials[i]->light_volume_pass &&
               materials[i]->forward_vertex!=11) {
                // Projected decals have their own procedural texture/fade pass;
                // they do not own a shader-template pass or its fog extern bank.
                const auto &pass=fog_material_passes.emplace_hint(fog_material_passes.end(),i,
                    materials[i]->passes.at(materials[i]->forward_pass_index))->second;
                if(!materials[i]->animation.overlays.empty())
                    owner_material_animations.emplace_hint(owner_material_animations.end(),i,materials[i]->animation);
                auto bitmap_animations=bitmap_frame_animations(*materials[i]);
                if(!bitmap_animations.empty())
                    owner_bitmap_animations.emplace_hint(owner_bitmap_animations.end(),i,std::move(bitmap_animations));
                fog_material_switches.emplace_hint(fog_material_switches.end(),i,materials[i]->shader_switches);
                for(const auto &mapping:pass.pixel_externs) {
                    const auto component=mapping.component&7;
                    if(component==4 && mapping.source==0)
                        view_direction_remaps[i].push_back(mapping);
                    // Same admission as apply_bsp_fog_pixel_externs; retain the
                    // authored mapping order and the original remap implementation.
                    const bool scalar=component<4 && (mapping.source==3 ||
                        (mapping.source>=24 && mapping.source<=36));
                    const bool color=component==4 && mapping.source>=25 && mapping.source<=32;
                    if(scalar || color)view_fog_remaps[i].push_back(mapping);
                }
            }
        }
        material_bindings.assign(materials.size(),{});
        for(const auto &[index,pass]:fog_material_passes) {
            material_bindings.at(index).pass=&pass;
            if(!view_direction_remaps[index].empty())
                view_direction_materials.emplace_back(index,&pass);
        }
        for(const auto& [index,switches]:fog_material_switches)material_bindings.at(index).switches=&switches;
        for(const auto& [index,animation]:owner_material_animations)material_bindings.at(index).animation=&animation;
        for(const auto& [index,frames]:owner_bitmap_animations)material_bindings.at(index).bitmaps=&frames;
        material_roots.assign(materials.size(),0);
        material_lighting_brightness.assign(materials.size(),{});
        for(unsigned i=0;i<material_count;++i) {
            material_roots[i]=i;
            if(environment_materials[i]!=~0u)material_roots[environment_materials[i]]=i;
            if(pstencil_environment_companions[i]!=~0u)material_roots[pstencil_environment_companions[i]]=i;
            for(const auto m:world_before[i])material_roots[m]=i;
            for(const auto m:world_after[i])material_roots[m]=i;
            for(const auto m:world_bloom[i])material_roots[m]=i;
            if(planar_materials[i]!=~0u)material_roots[planar_materials[i]]=i;
            for(const auto m:world_planar_materials[i])if(m!=~0u)material_roots[m]=i;
        }
        for(unsigned i=0;i<materials.size();++i)
            material_lighting_brightness[i]={materials[i]->specular_brightness,materials[i]->ambient_brightness};
        if(!sampler) {
            VkSamplerCreateInfo sampler_info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
            sampler_info.magFilter = sampler_info.minFilter = VK_FILTER_LINEAR;
            sampler_info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
            sampler_info.maxLod = VK_LOD_CLAMP_NONE;
            sampler_info.addressModeU = sampler_info.addressModeV = sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
            check(vkCreateSampler(device, &sampler_info, nullptr, &sampler), "create material sampler");
            sampler_info.addressModeU = sampler_info.addressModeV = sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            check(vkCreateSampler(device, &sampler_info, nullptr, &lightmap_sampler), "create lightmap sampler");
        }
        source_depth_constructor_materials=materials;
        source_world_depth_identities.assign(materials.size(),{});
        for(unsigned root=0;root<material_count;++root) {
            source_world_depth_identities[root]={root,"root"};
            const auto identify=[&](unsigned slot,const std::string& path) {
                if(slot!=~0u)source_world_depth_identities.at(slot)={root,path};
            };
            identify(environment_materials[root],"environment");
            for(unsigned n=0;n<world_before[root].size();++n)identify(world_before[root][n],"before"+std::to_string(n));
            for(unsigned n=0;n<world_after[root].size();++n)identify(world_after[root][n],"after"+std::to_string(n));
            for(unsigned n=0;n<world_bloom[root].size();++n)identify(world_bloom[root][n],"bloom"+std::to_string(n));
            identify(planar_materials[root],"planar");
            for(unsigned n=0;n<3;++n)identify(world_planar_materials[root][n],"world_planar"+std::to_string(n));
        }
        const auto count = static_cast<std::uint32_t>(materials.size());
        geometry_descriptors.clear();
        std::set<std::pair<unsigned,unsigned>> geometry_pairs;
        const auto add_geometry_pair=[&](unsigned root,unsigned lightmap) {
            if(root>=material_count || lightmap>mesh.lightmaps.size())
                throw FormatError("resident geometry material/lightmap outside source bank");
            const auto add=[&](unsigned material) {
                if(lightmap && (!materials[material]->forward_pass || materials[material]->baked_lightmap_texture))
                    geometry_pairs.emplace(material,lightmap);
            };
            add(root);
            if(pstencil_texture_mask_materials[root]!=~0u)add(pstencil_texture_mask_materials[root]);
            if(environment_materials[root]!=~0u)add(environment_materials[root]);
            for(const auto material:world_before[root])add(material);
            for(const auto material:world_after[root])add(material);
        };
        for(const auto &draw:draws)add_geometry_pair(draw.material,draw.lightmap);
        for(const auto &binding:mesh.resident_material_lightmaps)
            add_geometry_pair(binding[0],binding[1]);
        const auto scope_count=std::count_if(materials.begin(),materials.end(),[](const auto *m){return m->scope_texture;});
        const auto camouflage_count=std::count(camouflage_scene_materials.begin(),camouflage_scene_materials.end(),true);
        const auto camera_count=std::count_if(materials.begin(),materials.end(),[](const auto *m){return m->texture_camera_texture;});
        const auto resident_sets=std::uint64_t(count)+geometry_pairs.size()+std::uint64_t(scope_count)+4ull*camouflage_count+2ull*camera_count;
        if(resident_sets>std::numeric_limits<std::uint32_t>::max()/12u)
            throw FormatError("resident material descriptors exceed Vulkan count range");
        const auto sets = static_cast<std::uint32_t>(resident_sets);
        VkDescriptorPoolSize pool_sizes[]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, sets*12},
                                          {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,sets},
                                          {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,sets}};
        VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool.maxSets = sets; pool.poolSizeCount = 3; pool.pPoolSizes = pool_sizes;
        check(vkCreateDescriptorPool(device, &pool, nullptr, &texture_pool), "create material descriptor pool");
        textures.assign(count,{}); detail_textures.assign(count,{}); bump_textures.assign(count,{});
        auxiliary_textures.assign(count,{});
        after_fog.clear();after_fog.reserve(count);
        projected_decal_layers.clear();projected_decal_layers.reserve(count);
        animated_textures.assign(count,{});wanted_frames.assign(count,{});bound_frames.assign(count,{});
        frame_dirty.assign(count,0);frame_dirty_materials.clear();
        stage_samplers.assign(count,{});stage_sampler_states.assign(count,{});
        scope_materials.assign(count,false);scope_descriptors.assign(count,VK_NULL_HANDLE);
        texture_camera_materials.assign(count,false);
        lightmap_textures.assign(mesh.lightmaps.size()+1,{});
        const Texture white{1,1,11,{std::byte{255},std::byte{255},std::byte{255},std::byte{255}}, {}};
        const Texture flat_normal{1,1,11,{std::byte{128},std::byte{128},std::byte{255},std::byte{255}}, {}};
        Texture white_cube{1,1,11,std::vector<std::byte>(24,std::byte{255}),{},6};
        for(unsigned face=0;face<6;++face) white_cube.mips.push_back({1,1,face*4,4});
        auto white_volume=white;white_volume.depth=1;
        std::vector<std::span<const std::byte>> fingerprint_inputs;
        const auto fingerprint_input=[&](const Texture& image) {
            fingerprint_inputs.emplace_back(image.pixels.data(),image.pixels.size());
        };
        if(!cube_fallback.image) {
            fingerprint_input(white_cube);fingerprint_input(white);fingerprint_input(white_volume);fingerprint_input(flat_normal);
        } else {
            fingerprint_input(white);
        }
        for(const auto& image:mesh.lightmaps)fingerprint_input(image);
        for(std::size_t i=0;i<count;++i) {
            if(reusing && reused_old_slot[i]!=~0u && !prev.textures[reused_old_slot[i]].source_mutated)continue;
            const auto* material=materials[i];
            fingerprint_input(material->diffuse);fingerprint_input(material->detail);
            fingerprint_input(material->bump);fingerprint_input(material->auxiliary);
            for(const auto& stage:material->animated_textures)for(const auto& image:stage)fingerprint_input(image);
        }
        std::unique_ptr<detail::StartupTextureFingerprints> fingerprints;
        if(!std::getenv("HALO2_REFERENCE_SERIAL_TEXTURE_FINGERPRINTS")) {
            try{fingerprints=std::make_unique<detail::StartupTextureFingerprints>(fingerprint_inputs);}
            catch(const std::system_error&){} // Serial identity calculation remains available.
            catch(const std::bad_alloc&){}
        }
        startup_fingerprints=fingerprints.get();
        struct FingerprintScope {Impl& owner;~FingerprintScope(){owner.startup_fingerprints=nullptr;}} fingerprint_scope{*this};
        batch_texture_uploads=true;
        if(!cube_fallback.image) {
            upload_texture(white_cube,cube_fallback);
            upload_texture(white,image_fallback);
            upload_texture(white_volume,volume_fallback);
        } else if(capture_bsp_draw_bindings) {
            observe_texture_views(cube_fallback,vulkan_texture_format(cube_fallback.format));
            observe_texture_views(image_fallback,vulkan_texture_format(image_fallback.format));
            observe_texture_views(volume_fallback,vulkan_texture_format(volume_fallback.format));
        }
        upload_texture(white,lightmap_textures[0]);
        for(std::size_t i=0;i<mesh.lightmaps.size();++i) upload_texture(mesh.lightmaps[i],lightmap_textures[i+1]);
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(physical,&properties);
        const auto alignment=properties.limits.minUniformBufferOffsetAlignment;
        const VkDeviceSize stride=(sizeof(MaterialUniform)+alignment-1)/alignment*alignment;
        material_stride=stride;
        vertex_bank_stride=(sizeof(VertexBankUniform)+alignment-1)/alignment*alignment;
        if(reusing) {
            material_uniforms.resize(count);
            vertex_bank_uniforms.resize(count);
        } else {
            material_uniforms.assign(count,{});
            vertex_bank_uniforms.assign(count,{});
        }
        native_world_kernel_indices.assign(count,~0u);
        pstencil_response_phases.assign(count,0);
        pstencil_environment_materials.assign(count,false);
        pstencil_combined_visors.assign(count,false);
        pstencil_neutral_detail_stages.assign(count,std::nullopt);
        pstencil_combined_environment_strengths.assign(count,false);pstencil_polished_armor.assign(count,false);
        pstencil_environment_parameters.assign(count,nullptr);
        material_blend_colors.assign(count,0);
        material_object_render_colors.assign(count,std::nullopt);
        material_pending.assign(count,0);vertex_bank_pending.assign(count,0);
        material_bank0_mutated.assign(count,0);vertex_bank_mutated.assign(count,0);
        extended_vertex_banks.assign(count,false);
        required_owner_prt_banks.assign(count,false);
        effect_light_materials.assign(count,false);
        effect_light_blends.assign(count,0);
        material_forward_states.assign(count,{});
        material_forward_blends.assign(count,0);
        accumulation_materials.assign(count,false);
        emissive_forward_materials.assign(count,false);
        shadow_stage_masks.assign(count,0);
        material_fragment_offsets.assign(count,{});
        baked_materials.assign(count,false);
        water_material_definitions.assign(count,-1);water_materials.assign(count,false);water_texture_bindings.assign(count,{false,false});
        water_edge_materials.assign(count,false);
        hud_materials.clear();hud_materials.reserve(count);
        ui_emblem_materials.clear();ui_emblem_materials.reserve(count);
        ui_full_surfaces.clear();ui_full_surfaces.reserve(count);
        vista_loading_materials.clear();vista_loading_materials.reserve(count);
        source_loading_wait_materials.clear();source_loading_wait_materials.reserve(count);
        network_transition_materials.clear();network_transition_materials.reserve(count);
        ui_widescreen_backgrounds.clear();ui_widescreen_backgrounds.reserve(count);
        ui_frame_extensions.clear();ui_frame_extensions.reserve(count);
        ui_frame_widths.clear();ui_frame_widths.reserve(count);
        forward_pipeline_indices.clear();forward_pipeline_indices.reserve(count);
        material_families.reset(material_count,material_roots);
        for(auto& updates:view_material_updates)updates.clear();
        active_forward_pipeline_indices.clear();
        for(auto& slots:view_native_pipeline_indices)slots.clear();
        for(auto& slots:source_depth_pipelines)slots.clear();
        // Bank zero belongs to the main scene/UI. Each local player's bank
        // retains its own original fog constants and planar pass program.
        const bool buffer_reallocated=!material_buffer || count>material_buffer_capacity;
        if(buffer_reallocated) {
            if(material_mapping){vkUnmapMemory(device,material_memory);material_mapping=nullptr;}
            if(material_buffer){vkDestroyBuffer(device,material_buffer,nullptr);material_buffer=VK_NULL_HANDLE;}
            if(material_memory){vkFreeMemory(device,material_memory,nullptr);material_memory=VK_NULL_HANDLE;}
            if(vertex_bank_buffer){vkDestroyBuffer(device,vertex_bank_buffer,nullptr);vertex_bank_buffer=VK_NULL_HANDLE;}
            if(vertex_bank_memory){vkFreeMemory(device,vertex_bank_memory,nullptr);vertex_bank_memory=VK_NULL_HANDLE;}
            material_buffer_capacity=0;
            const std::size_t next_capacity=count>=2048?std::size_t(count)+std::max<std::size_t>(8192,std::size_t(count)/8):std::size_t(count);
            make_buffer(stride*next_capacity*5,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,material_buffer,material_memory);
            make_buffer(vertex_bank_stride*next_capacity,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,vertex_bank_buffer,vertex_bank_memory);
            material_buffer_capacity=next_capacity;
            // This fixed-size HOST_COHERENT allocation remains mapped. Writes still
            // occur only after the frame fence; mapping is not synchronization.
            check(vkMapMemory(device,material_memory,0,VK_WHOLE_SIZE,0,&material_mapping),"map material constants");
        }
        void* mapped=material_mapping;
        void* bank_mapped{};
        check(vkMapMemory(device,vertex_bank_memory,0,VK_WHOLE_SIZE,0,&bank_mapped),"map draw vertex globals");
        for(std::size_t i=0;i<count;++i) {
            const auto& material=*materials[i];
            const auto old_slot=reusing?reused_old_slot[i]:~0u;
            material_blend_colors[i]=material.forward_blend_color;
            material_object_render_colors[i]=material.object_render_colors;
            material_forward_states[i]=material.forward_raster;
            material_forward_blends[i]=material.forward_blend;
            accumulation_materials[i]=material.accumulation_texture;
            scope_materials[i]=material.scope_texture;
            texture_camera_materials[i]=material.texture_camera_texture;
            water_material_definitions[i]=material.water_definition;
            water_materials[i]=material.water_pass && material.forward_vertex>=7;
            water_texture_bindings[i]={material.water_reflection_texture,material.water_refraction_texture};
            baked_materials[i]=!material.forward_pass || material.baked_lightmap_texture;
            if(old_slot!=~0u) {
                pstencil_environment_materials[i]=prev.pstencil_environment_materials[old_slot] ||
                    pstencil_environment_companion_slots.contains(unsigned(i));
                pstencil_combined_visors[i]=prev.pstencil_combined_visors[old_slot];
                pstencil_neutral_detail_stages[i]=prev.pstencil_neutral_detail_stages[old_slot];
                pstencil_combined_environment_strengths[i]=prev.pstencil_combined_environment_strengths[old_slot];
                pstencil_polished_armor[i]=prev.pstencil_polished_armor[old_slot];
                pstencil_environment_parameters[i]=prev.pstencil_environment_parameters[old_slot];
                pstencil_response_phases[i]=prev.pstencil_response_phases[old_slot];
                emissive_forward_materials[i]=prev.emissive_forward_materials[old_slot];
                shadow_stage_masks[i]=prev.shadow_stage_masks[old_slot];
                effect_light_materials[i]=prev.effect_light_materials[old_slot];
                effect_light_blends[i]=prev.effect_light_blends[old_slot];
                water_edge_materials[i]=prev.water_edge_materials[old_slot];
                native_world_kernel_indices[i]=prev.native_world_kernel_indices[old_slot];
                material_fragment_offsets[i]=prev.material_fragment_offsets[old_slot];
            } else {
                pstencil_environment_materials[i]=pstencil::supports_environment_response(material) ||
                    pstencil_environment_companion_slots.contains(unsigned(i));
                pstencil_combined_visors[i]=pstencil::supports_combined_visor_environment(material);
                pstencil_neutral_detail_stages[i]=pstencil::reference_neutral_detail_stage(material);
                pstencil_combined_environment_strengths[i]=pstencil::supports_combined_environment_strength(material);
                pstencil_polished_armor[i]=pstencil::arbiter_metal(material.name);
                if(pstencil_environment_materials[i] || pstencil_combined_environment_strengths[i])
                    pstencil_environment_parameters[i]=pstencil::reference_environment_parameters(material.name);
                pstencil_response_phases[i]=pstencil::light_utility_material_2003(material)?1u:
                    pstencil::dependent_light_material_2003(material)?2u:
                    pstencil::normal_accumulation_material_2003(material)?3u:
                    pstencil::normal_light_utility_material_2003(material)?4u:0u;
                if(material.forward_pass && !material.lods.empty() && material.selected_shader_lod<material.lods.size() &&
                   material.forward_pass_index<material.passes.size()) {
                    const auto &lod=material.lods[material.selected_shader_lod];
                    const auto selected=material.passes[material.forward_pass_index].template_pass;
                    if(lod.layers.count()>7 && (lod.available_layers&(1u<<7)) && lod.layers.first()+7<material.layers.size()) {
                        const auto range=material.layers[lod.layers.first()+7];
                        emissive_forward_materials[i]=selected>=range.first() && selected-range.first()<range.count();
                    }
                }
                const bool projected_light=material.forward_vertex==6 && material.forward_pass &&
                    material.forward_pass_index<material.passes.size() &&
                    material.passes[material.forward_pass_index].vertex_shader.find("\\lightaccum_frustum")!=std::string::npos;
                // Source layer 11 implementation 2: a projected light's
                // unblended alpha-only gel pass (validated by the light owner).
                const bool projected_light_alpha=material.forward_vertex==6 && material.forward_pass &&
                    material.forward_pass_index<material.passes.size() && material.forward_raster.color_write==0x01000000u &&
                    (material.passes[material.forward_pass_index].vertex_shader.ends_with("\\shadow_buffer_application_1tap") ||
                     material.passes[material.forward_pass_index].vertex_shader.ends_with("\\shadow_buffer_application_3tap"));
                // Source layer 10: a shadowed light's caster into its depth target.
                const bool projected_light_caster=material.forward_vertex==6 && material.forward_pass &&
                    material.forward_pass_index<material.passes.size() && material.forward_raster.color_write==0 &&
                    material.passes[material.forward_pass_index].vertex_shader.ends_with("\\shadow_buffer_generation");
                const bool projected_light_texture=material.forward_vertex==6 && source_material_layers[i]==14;
                if(material.forward_vertex==6 && material.forward_pass && material.forward_pass_index<material.passes.size())
                    for(const auto &binding:material.passes[material.forward_pass_index].textures)
                        if(binding.external==13 && binding.stage<4)shadow_stage_masks[i]|=std::uint8_t(1u<<binding.stage);
                if(material.forward_blend==10 || projected_light || projected_light_alpha || projected_light_caster || projected_light_texture) {
                    source_effect_light_draw(unsigned(i),material,{});
                    effect_light_materials[i]=true;
                    effect_light_blends[i]=material.forward_blend;
                }
                water_edge_materials[i]=material.forward_vertex==3 && source_world_depth_independent_water(material);
                if(water_edge_materials[i] && source_material_layers[i]!=6)
                    throw FormatError("Native water edge lost its original layer6 owner");
                if((material.forward_pass || material.static_lightmap_pass) &&
                   !material.hud_pass && !material.light_volume_pass && !material.vertex_program.empty()) {
                    native_world_kernel_indices[i]=lookup_native_world_kernel(material);
                    if(native_world_kernel_indices[i]==~0u)
                        throw FormatError("World material has no exact native Vulkan vertex kernel: "+material.name);
                }
                const auto &pixel_program=material.forward_pass?material.forward_program:material.lightmap_program;
                material_fragment_offsets[i]=pixel_program.fragment_offsets;
            }
            if(material.hud_pass && (material.forward_blend<1 || material.forward_blend>4))
                throw FormatError("unsupported authored HUD blend");
            hud_materials.push_back(material.hud_pass?material.forward_blend:0);
            ui_emblem_materials.push_back(material.ui_emblem_pass);
            ui_full_surfaces.push_back(material.ui_full_surface);
            if(material.vista_loading && (!material.ui_full_surface || material.forward_pass || material.hud_pass ||
               material.vista_loading->shader>3 || unsigned(material.vista_loading->blend)>2))
                throw FormatError("invalid explicit Vista loading material");
            vista_loading_materials.push_back(material.vista_loading);
            source_loading_wait_materials.push_back(material.name=="source-loading-wait/font3" &&
                material.ui_full_surface && !material.forward_pass && !material.hud_pass && !material.ui_emblem_pass &&
                material.diffuse.format==11 && !material.diffuse.pixels.empty());
            // Screen231 has one exact full-surface tint owner before its
            // ordinary canvas widgets. It never admits world/emblem passes.
            network_transition_materials.push_back(material.name.starts_with("network-transition/") &&
                (!material.ui_full_surface || material.name=="network-transition/ui/network-transition-backdrop") &&
                !material.forward_pass && !material.hud_pass && !material.ui_emblem_pass &&
                !material.vista_loading && material.ui_frame_extension==UiFrameExtension::None &&
                !material.ui_frame_center && !material.diffuse.pixels.empty());
            ui_widescreen_backgrounds.push_back(material.ui_widescreen_background);
            ui_frame_extensions.push_back(material.ui_frame_extension);
            ui_frame_widths.push_back(material.ui_frame_center?material.diffuse.width:0);
            const bool reuse_material_uniform=old_slot!=~0u && !prev.material_bank0_mutated[old_slot] &&
                (old_slot==i || (old_slot>=prev_material_count && old_slot-prev_material_count<prev.child_material_uniforms.size()));
            if(reuse_material_uniform) {
                if(old_slot!=i)material_uniforms[i]=prev.child_material_uniforms[old_slot-prev_material_count];
                if(buffer_reallocated || old_slot!=i) {
                    const auto gpu_uniform=native_material_gpu_uniform(material_uniforms[i]);
                    std::memcpy(static_cast<std::byte*>(mapped)+stride*i,&gpu_uniform,sizeof(gpu_uniform));
                }
            } else {
                MaterialUniform uniform{material.forward_pass?material.forward_program.words:material.lightmap_program.words,
                                        material.texture_transforms,
                                        {material.static_lightmap_pass?1u:0u,material.forward_pass?1u:0u,
                                         material.per_vertex_lighting?4u:material.forward_vertex,0},
                                        material.forward_transforms,material.forward_diffuse,material.forward_specular};
                uniform.alpha_test={material.forward_pass?material.forward_raster.alpha_test:source_output_state[1],
                    material.forward_pass?material.forward_raster.alpha_function:source_output_state[2],
                    material.forward_pass?material.forward_raster.alpha_reference:source_output_state[3],0};
                for(unsigned stage=0;stage<4;++stage) {
                    const auto &state=material.texture_states[stage];
                    const Texture *stage_textures[]{&material.diffuse,&material.detail,&material.bump,&material.auxiliary};
                    if(state.color_key_op || (state.color_sign && stage_textures[stage]->format!=native_rgba32f))
                        throw FormatError("authored texture state requires native texel decoding");
                    // Bit zero selects pixel coordinates; bits 1..4 preserve
                    // which channels have been signed before texture filtering.
                    uniform.texture_effects[stage]={state.alpha_kill,
                        ((stage==0 && material.accumulation_texture) || (stage==2 && material.camouflage_scene_texture)?1u:0u)|((state.color_sign>>28)<<1),stage_textures[stage]->depth?1u:0u,state.key_color};
                    if(stage==0 && pstencil::texture_masked_specular_material(material))uniform.texture_effects[stage][1]|=32u;
                    // A light's shadow buffer: texel coordinates and the depth
                    // comparison fetch (menu_world.frag sourceShadowCompare).
                    if(material.forward_vertex==6 && material.forward_pass && material.forward_pass_index<material.passes.size())
                        for(const auto &binding:material.passes[material.forward_pass_index].textures)
                            if(binding.external==13 && binding.stage==stage) {
                                uniform.texture_effects[stage][1]|=1u;uniform.texture_effects[stage][2]|=2u;
                            }
                }
                if(native_world_kernel_indices[i]!=~0u) {
                    const auto& vertex=generated_native_world_kernels::entries[native_world_kernel_indices[i]];
                    if(vertex.relative_constants &&
                       (!material.vertex_bank || material.vertex_bank->constants.empty()))
                        throw FormatError("relative vertex program has no explicit source constant bank: "+material.name);
                    uniform.alpha_test[3]=vertex.default_texture_w_mask;
                    uniform.vertex_constants=material.program_constants[1];
                    uniform.vertex_attributes=material.program_constants[0];
                    uniform.vertex_declaration=pack_source_vertex_declaration(material.vertex_declaration,material.world_vertex_input_transform);
                    if(material.vertex_declaration &&
                       std::any_of(material.vertex_declaration->semantics.begin(),material.vertex_declaration->semantics.end(),
                           [](auto semantic){return semantic==19 || semantic==20;}) &&
                       (!material.vertex_bank || !material.vertex_bank->prt_inputs))
                        throw FormatError("source PRT declaration has no explicit vertex stream bank: "+material.name);
                }
                const auto gpu_uniform=native_material_gpu_uniform(uniform);
                std::memcpy(static_cast<std::byte*>(mapped)+stride*i,&gpu_uniform,sizeof(gpu_uniform));
                material_uniforms[i]=uniform;
            }
            const bool reuse_vertex_bank=old_slot!=~0u && !prev.vertex_bank_mutated[old_slot] &&
                (old_slot==i || (old_slot>=prev_material_count && old_slot-prev_material_count<prev.child_vertex_bank_uniforms.size()));
            if(reuse_vertex_bank) {
                extended_vertex_banks[i]=prev.extended_vertex_banks[old_slot];
                if(old_slot!=i)vertex_bank_uniforms[i]=prev.child_vertex_bank_uniforms[old_slot-prev_material_count];
                if(buffer_reallocated || old_slot!=i) {
                    if(extended_vertex_banks[i])
                        std::memcpy(static_cast<std::byte*>(bank_mapped)+vertex_bank_stride*i,&vertex_bank_uniforms[i],sizeof(VertexBankUniform));
                    else
                        std::memset(static_cast<std::byte*>(bank_mapped)+vertex_bank_stride*i,0,sizeof(VertexBankUniform));
                }
            } else if(material.vertex_bank) {
                const auto bank=source_vertex_bank(material);
                std::memcpy(static_cast<std::byte*>(bank_mapped)+vertex_bank_stride*i,&bank,sizeof(bank));
                vertex_bank_uniforms[i]=bank;
                extended_vertex_banks[i]=true;
            } else {
                if(reusing)vertex_bank_uniforms[i]={};
                std::memset(static_cast<std::byte*>(bank_mapped)+vertex_bank_stride*i,0,sizeof(VertexBankUniform));
                extended_vertex_banks[i]=false;
            }
            required_owner_prt_banks[i]=material.requires_owner_prt_bank;
        }
        vkUnmapMemory(device,vertex_bank_memory);
        // Action/frame constants and samplers remain per material. Identical
        // immutable image snapshots share allocations across hands, players,
        // stages and animated frames. update_image detaches mutable owners.
        std::map<std::uint64_t,std::vector<std::pair<const Texture*,GpuTexture>>> shared_images;
        std::unordered_set<const SharedImage*> registered_shared_owners;
        const auto register_existing_shared=[&](const Texture &source,const GpuTexture &resident) {
            if(!resident.shared_image)return;
            if(!registered_shared_owners.insert(resident.shared_image.get()).second)return;
            if(capture_bsp_draw_bindings)observe_texture_views(resident,vulkan_texture_format(resident.format));
            const auto hash=detail::image_residency_bucket({source.pixels.data(),source.pixels.size()});
            shared_images[hash].emplace_back(&source,resident);
        };
        const auto upload_shared_image=[&](const Texture &source,GpuTexture &target) {
            const auto hash=detail::image_residency_bucket({source.pixels.data(),source.pixels.size()});
            auto &candidates=shared_images[hash];
            for(const auto &[other,resident]:candidates) {
                if(!detail::same_resident_image(source,*other))continue;
                target=resident;return;
            }
            upload_texture(source,target);
            target.shared_image=std::make_shared<SharedImage>();
            auto &owner=*target.shared_image;owner.device=device;owner.image=target.image;owner.memory=target.memory;
            owner.view=target.view;owner.cube_view=target.cube_view;
            registered_shared_owners.insert(target.shared_image.get());
            candidates.emplace_back(&source,target);
        };
        for(std::size_t i=0;i<count;++i) {
            const auto& material=*materials[i];
            const auto &diffuse=material.diffuse.pixels.empty()?white:material.diffuse;
            const auto &detail=material.detail.pixels.empty()?white:material.detail;
            const auto &bump=material.bump.pixels.empty()?flat_normal:material.bump;
            const auto &auxiliary=material.auxiliary.pixels.empty()?white:material.auxiliary;
            const auto old_slot=reusing?reused_old_slot[i]:~0u;
            const auto take_gpu_texture=[](GpuTexture &src) {
                GpuTexture out=std::move(src);
                src={};
                out.descriptor=VK_NULL_HANDLE;
                return out;
            };
            if(old_slot!=~0u) {
                if(!prev.textures[old_slot].source_mutated) {
                    textures[i]=take_gpu_texture(prev.textures[old_slot]);
                    register_existing_shared(diffuse,textures[i]);
                } else upload_shared_image(diffuse,textures[i]);
                detail_textures[i]=take_gpu_texture(prev.detail_textures[old_slot]);
                register_existing_shared(detail,detail_textures[i]);
                bump_textures[i]=take_gpu_texture(prev.bump_textures[old_slot]);
                register_existing_shared(bump,bump_textures[i]);
                auxiliary_textures[i]=take_gpu_texture(prev.auxiliary_textures[old_slot]);
                register_existing_shared(auxiliary,auxiliary_textures[i]);
                animated_textures[i]=std::move(prev.animated_textures[old_slot]);
                prev.animated_textures[old_slot]={};
                for(unsigned stage=0;stage<4;++stage) {
                    const auto &frames=material.animated_textures[stage];
                    auto &images=animated_textures[i][stage];
                    if(images.size()==frames.size()) {
                        for(unsigned frame=0;frame<frames.size();++frame)
                            register_existing_shared(frames[frame],images[frame]);
                    } else {
                        for(auto &stale:images)destroy_gpu_texture(stale);
                        images.assign(frames.size(),{});
                        for(unsigned frame=0;frame<frames.size();++frame)upload_shared_image(frames[frame],images[frame]);
                    }
                }
            } else {
                upload_shared_image(diffuse,textures[i]);
                upload_shared_image(detail,detail_textures[i]);
                upload_shared_image(bump,bump_textures[i]);
                upload_shared_image(auxiliary,auxiliary_textures[i]);
                for(unsigned stage=0;stage<4;++stage) {
                    const auto &frames=material.animated_textures[stage];
                    auto &images=animated_textures[i][stage];images.resize(frames.size());
                    for(unsigned frame=0;frame<frames.size();++frame) upload_shared_image(frames[frame],images[frame]);
                }
            }
            textures[i].source_image=!material.diffuse.pixels.empty();
            detail_textures[i].source_image=!material.detail.pixels.empty();
            bump_textures[i].source_image=!material.bump.pixels.empty();
            auxiliary_textures[i].source_image=!material.auxiliary.pixels.empty();
            wanted_frames[i]=bound_frames[i]=material.texture_frames;
            // Retail 2BCD0 composites atmospheric fog before layer 15.
            // Blending alone cannot identify that layer: the carrier's
            // additive self-illumination belongs to layer 7, before fog.
            after_fog.push_back(detail::material_after_fog(material));
            projected_decal_layers.push_back(material.forward_vertex==11?material.forward_pass_index:~0u);
            if(old_slot!=~0u) {
                forward_pipeline_indices.push_back(prev.forward_pipeline_indices[old_slot]);
            } else {
                // Projected texture writes use the raw source draw and have no packed vertex program.
                const bool projected_texture_write=effect_light_materials[i] && source_material_layers[i]==14;
                if(!material.hud_pass && !material.light_volume_pass && !projected_texture_write &&
                    (material.forward_pass || material.static_lightmap_pass || material.world_pass || material.forward_blend || material.accumulation_texture || material.environment_pass ||
                     native_world_kernel_indices[i]!=~0u)) {
                    const bool emblem_w_depth=!pstencil_response_phases[i] && material.template_name.ends_with("\\emblem_overlay_simple");
                    const bool pstencil_mask=pstencil_response_phases[i]!=3 && (source_material_layers[i]==13 || pstencil_response_phases[i]!=0);
                    const bool alias=source_material_layers[i]==19;
                    const auto native=native_world_kernel_indices[i];
                    const bool base_world=!material.forward_pass;
                    const auto controls=combiner_controls(material_uniforms[i].program);
                    const auto found=std::find_if(forward_pipelines.begin(),forward_pipelines.end(),
                        [&](const auto &p){return p.blend==material.forward_blend && p.state==material.forward_raster &&
                            p.extended_vertex_bank==bool(material.vertex_bank) && p.native_kernel==native && p.base_world==base_world &&
                            p.controls==controls && p.emblem_w_depth==emblem_w_depth && p.pstencil_mask==pstencil_mask && p.camouflage_alias==alias;});
                    const auto index=unsigned(found-forward_pipelines.begin());
                    if(found==forward_pipelines.end())
                        forward_pipelines.push_back({material.forward_blend,material.forward_raster,{},{},bool(material.vertex_bank),controls,emblem_w_depth,pstencil_mask,alias,native,base_world});
                    forward_pipeline_indices.push_back(index);
                } else {
                    forward_pipeline_indices.push_back(~0u);
                }
            }
        }
        // Release any unshared GPU images left behind in prev before finishing.
        for(auto *bank:{&prev.textures,&prev.detail_textures,&prev.bump_textures,&prev.auxiliary_textures})
            for(auto &t:*bank)destroy_gpu_texture(t);
        for(auto &mat:prev.animated_textures)for(auto &stage:mat)for(auto &t:stage)destroy_gpu_texture(t);
        auto authored_sampler=[&](const ShaderTextureState &state,unsigned mip_levels=0) {
            const auto key=std::pair{state,mip_levels};
            if(const auto found=authored_samplers.find(key);found!=authored_samplers.end())return found->second;
            if(!sampler_mirror_clamp && (state.address_u==5 || state.address_v==5 || state.address_w==5))
                throw FormatError("retail mirror-once addressing requires native sampler support");
            auto description=native_sampler(state,sampler_limits,sampler_anisotropy,sampler_non_seamless_cube);
            // The captured default glow sampler explicitly limits LOD to the
            // image's final level (6 for its seven original mip levels).
            if(mip_levels)description.info.maxLod=std::min(description.info.maxLod,float(mip_levels-1));
            if(description.custom_border) {
                if(!custom_border_color)throw FormatError("authored texture border requires VK_EXT_custom_border_color");
                description.info.pNext=&description.border;
            }
            VkSampler handle{};
            check(vkCreateSampler(device,&description.info,nullptr,&handle),"create authored texture sampler");
            authored_samplers.emplace(key,handle);return handle;
        };
        // All sets belong to this fixed resident pool. Allocate together;
        // publish bounded batches only after their referenced arrays are stable.
        std::vector<VkDescriptorSetLayout> layouts(sets,texture_layout);
        std::vector<VkDescriptorSet> allocated_sets(sets);
        VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocation.descriptorPool=texture_pool;allocation.descriptorSetCount=sets;
        allocation.pSetLayouts=layouts.data();
        check(vkAllocateDescriptorSets(device,&allocation,allocated_sets.data()),"allocate resident material descriptors");
        std::size_t next_descriptor{};
        struct PendingDescriptor {
            std::array<VkDescriptorImageInfo,4> images,cubes,volumes;
            std::array<VkDescriptorBufferInfo,2> buffers;
            std::array<VkWriteDescriptorSet,8> writes;
        };
        std::vector<PendingDescriptor> pending_descriptors;pending_descriptors.reserve(256);
        const auto flush_descriptors=[&] {
            if(pending_descriptors.empty())return;
            std::vector<VkWriteDescriptorSet> writes;writes.reserve(pending_descriptors.size()*8);
            for(auto &entry:pending_descriptors) {
                for(unsigned i=0;i<4;++i)entry.writes[i].pImageInfo=&entry.images[i];
                entry.writes[4].pBufferInfo=&entry.buffers[0];
                entry.writes[5].pImageInfo=entry.cubes.data();entry.writes[6].pImageInfo=entry.volumes.data();
                entry.writes[7].pBufferInfo=&entry.buffers[1];
                writes.insert(writes.end(),entry.writes.begin(),entry.writes.end());
            }
            vkUpdateDescriptorSets(device,std::uint32_t(writes.size()),writes.data(),0,nullptr);
            observe_descriptor_writes(writes.data(),std::uint32_t(writes.size()));
            pending_descriptors.clear();
        };
        auto descriptor=[&](std::uint32_t material,std::uint32_t lightmap,VkDescriptorSet& set) {
            stage_sampler_states[material]=materials[material]->texture_states;
            set=allocated_sets.at(next_descriptor++);
            VkDescriptorImageInfo images[]{
                {authored_sampler(materials[material]->texture_states[0],
                    materials[material]->light_volume_pass?textures[material].mip_count:0),textures[material].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {authored_sampler(materials[material]->texture_states[1]),detail_textures[material].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {authored_sampler(materials[material]->texture_states[2]),bump_textures[material].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {authored_sampler(materials[material]->texture_states[3]),baked_materials[material]?lightmap_textures[lightmap].view:auxiliary_textures[material].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
            VkDescriptorBufferInfo buffer{material_buffer,stride*material,sizeof(MaterialUniform)};
            VkDescriptorBufferInfo vertex_bank{vertex_bank_buffer,vertex_bank_stride*material,sizeof(VertexBankUniform)};
            const GpuTexture* stages[]{&textures[material],&detail_textures[material],&bump_textures[material],
                baked_materials[material]?&lightmap_textures[lightmap]:&auxiliary_textures[material]};
            for(unsigned i=0;i<4;++i) {
                stage_samplers[material][i]=images[i].sampler;
                const auto &frames=animated_textures[material][i];
                if(!frames.empty()) {
                    if(bound_frames[material][i]>=frames.size()) throw FormatError("animated texture frame outside GPU images");
                    stages[i]=&frames[bound_frames[material][i]];images[i].imageView=stages[i]->view;
                }
            }
            VkDescriptorImageInfo cubes[4]{},volumes[4]{};
            for(unsigned i=0;i<4;++i) {
                if(stages[i]->cube_view && !sampler_non_seamless_cube)
                    throw FormatError("original cube face filtering requires VK_EXT_non_seamless_cube_map");
                cubes[i]={images[i].sampler,stages[i]->cube_view?stages[i]->cube_view:cube_fallback.cube_view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                volumes[i]={images[i].sampler,stages[i]->depth?stages[i]->view:volume_fallback.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                if(stages[i]->depth)images[i].imageView=image_fallback.view;
            }
            VkWriteDescriptorSet writes[8]{};
            for(unsigned i=0;i<5;++i) {
                writes[i]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; writes[i].dstSet=set;
                writes[i].dstBinding=i; writes[i].descriptorCount=1;
                writes[i].descriptorType=i==4?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC:VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                if(i==4) writes[i].pBufferInfo=&buffer; else writes[i].pImageInfo=&images[i];
            }
            writes[5]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};writes[5].dstSet=set;writes[5].dstBinding=5;
            writes[5].descriptorCount=4;writes[5].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[5].pImageInfo=cubes;
            writes[6]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};writes[6].dstSet=set;writes[6].dstBinding=6;
            writes[6].descriptorCount=4;writes[6].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[6].pImageInfo=volumes;
            writes[7]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};writes[7].dstSet=set;writes[7].dstBinding=7;
            writes[7].descriptorCount=1;writes[7].descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;writes[7].pBufferInfo=&vertex_bank;
            if(pending_descriptors.size()==256)flush_descriptors();
            pending_descriptors.emplace_back();auto &pending=pending_descriptors.back();
            std::copy_n(images,4,pending.images.begin());std::copy_n(cubes,4,pending.cubes.begin());
            std::copy_n(volumes,4,pending.volumes.begin());pending.buffers={buffer,vertex_bank};
            std::copy_n(writes,8,pending.writes.begin());
        };
        for(std::uint32_t i=0;i<count;++i) {
            descriptor(i,0,textures[i].descriptor);
            if(scope_materials[i])descriptor(i,0,scope_descriptors[i]);
        }
        for(auto &view:camouflage_descriptors) {
            view.assign(count,VK_NULL_HANDLE);
            for(unsigned m=0;m<count;++m)if(camouflage_scene_materials[m])descriptor(m,0,view[m]);
        }
        for(auto &target:texture_camera_descriptors) {
            target.assign(count,VK_NULL_HANDLE);
            for(unsigned m=0;m<count;++m)if(texture_camera_materials[m])descriptor(m,0,target[m]);
        }
        for(const auto &[material,lightmap]:geometry_pairs)
            descriptor(material,lightmap,geometry_descriptors[{material,lightmap}]);
        flush_descriptors();
        if(next_descriptor!=allocated_sets.size())throw FormatError("resident descriptor count differs from pool plan");
        for(auto& draw:draws)draw.descriptor=geometry_descriptor(draw.material,draw.lightmap);
        flush_texture_uploads();
        batch_texture_uploads=false;
        release_texture_upload_pool();
    }

    void rebind_render_target_descriptors() {
        std::vector<VkDescriptorImageInfo> batch_images;
        std::vector<VkWriteDescriptorSet> batch_writes;
        batch_images.reserve(1024);
        batch_writes.reserve(1024);
        const auto flush_writes=[&] {
            if(batch_writes.empty())return;
            for(std::size_t i=0;i<batch_writes.size();++i)
                batch_writes[i].pImageInfo=&batch_images[i];
            vkUpdateDescriptorSets(device,std::uint32_t(batch_writes.size()),batch_writes.data(),0,nullptr);
            observe_descriptor_writes(batch_writes.data(),std::uint32_t(batch_writes.size()));
            batch_images.clear();
            batch_writes.clear();
        };
        const auto queue_image=[&](VkDescriptorSet set,std::uint32_t binding,VkSampler image_sampler,VkImageView view) {
            if(batch_writes.size()==1024)flush_writes();
            batch_images.push_back({image_sampler,view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL});
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet=set;write.dstBinding=binding;write.descriptorCount=1;
            write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            batch_writes.push_back(write);
        };
        if(scope_render) {
            for(unsigned m=0;m<scope_materials.size();++m)if(scope_materials[m])
                queue_image(scope_descriptors[m],0,stage_samplers[m][0],scope_render->target_view());
        }
        if(accumulation_view) {
            if(capture_bsp_draw_bindings) {
                RendererObservedImageBinding image;image.image=observed_handle(accumulation_image);image.view=observed_handle(accumulation_view);
                image.width=extent.width;image.height=extent.height;image.layers=1;image.mip_count=1;image.format=format;image.image_owner_known=true;
                observed_image_views[image.view]=image;
            }
            for(unsigned material=0;material<accumulation_materials.size();++material)if(accumulation_materials[material]) {
                queue_image(textures[material].descriptor,0,stage_samplers[material][0],accumulation_view);
                for(const auto &[key,descriptor]:material_descriptor_range(geometry_descriptors,material))
                    queue_image(descriptor,0,stage_samplers[material][0],accumulation_view);
            }
            for(const auto material:pstencil_environment_companion_slots)
                queue_image(textures[material].descriptor,1,stage_samplers[material][1],accumulation_view);
        }
        if(water_reflection.view && water_refraction.view) {
            for(unsigned m=0;m<water_texture_bindings.size();++m)for(unsigned target=0;target<2;++target)
                if(water_texture_bindings[m][target]) {
                    const auto view=target?water_refraction.view:water_reflection.view;
                    queue_image(textures[m].descriptor,target+1,stage_samplers[m][target+1],view);
                    for(const auto &[key,descriptor]:material_descriptor_range(geometry_descriptors,m))
                        queue_image(descriptor,target+1,stage_samplers[m][target+1],view);
                }
        }
        if(pstencil_render) {
            for(unsigned material=0;material<pstencil_response_phases.size();++material)
                if(pstencil_response_phases[material]==2 || pstencil_response_phases[material]==4) {
                    const bool normals=pstencil_response_phases[material]==4;
                    const unsigned binding=normals?0u:1u;
                    const auto view=normals?pstencil_render->normal_view():pstencil_render->utility_view();
                    queue_image(textures[material].descriptor,binding,stage_samplers[material][binding],view);
                    for(const auto& [key,descriptor]:material_descriptor_range(geometry_descriptors,material))
                        queue_image(descriptor,binding,stage_samplers[material][binding],view);
                }
        }
        flush_writes();
    }

    void reload_bsp_scene(const Mesh& mesh,const SourceBspResidentPlan *next_bsp_plan,
        std::size_t persistent_root_count,const Cache *scene_cache) {
        if(!device)throw FormatError("In-place BSP reload requires an initialized Vulkan device");
        pending_drawable.store(0);
        finish_presentation();
        check(vkDeviceWaitIdle(device),"wait before in-place BSP scene reload");
        touch_lens_queries();lens_queries.reset();lens_query_results.clear();
        retire_weather_aliases();
        release_texture_staging();
        release_texture_upload_pool();
        if(scene_cache && !pstencil_visor_cube && std::ranges::any_of(mesh.materials,[](const auto& material) {
            return pstencil::combined_visor_environment(material)!=nullptr;
        }))pstencil_visor_cube=pstencil::load_reference_visor_cube(*scene_cache);
        const bool had_offscreen=scene_layout==VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        bsp_resident_plan=next_bsp_plan;
        compared_depth_atlas={};
        source_depth_constructor_atlas.clear();source_depth_constructor_materials.clear();
        for(auto &plan:bsp_frame_plans)plan={};
        dynamic_images.clear();pending_images.clear();
        changed_materials.clear();changed_vertex_banks.clear();
        base_camera_initialized=false;base_camera.reset();
        object_motion_views.clear();object_motion_time={};
        object_motion_blur.reset();
        menu_world_native.reset();menu_world_reported=false;
        effect_light_native.reset();hologram_native.reset();raw_shadow_native={};
        raw_shadow_storage.reset();
        object_draw_storage.reset();effect_light_storage.reset();hologram_storage.reset();
        hologram_copies.clear();
        for(auto &copy:camouflage_copies)copy.reset();
        camouflage_copy_pending={};
        for(auto &copy:texture_camera_copies)copy.reset();
        texture_camera_pending={};texture_camera_produced={};texture_camera_before_produced={};
        texture_camera_bindings={};texture_camera_copy_contexts={};
        ++texture_camera_epoch;
        cinematic_crossfade.reset();campaign_crossfade={};campaign_capture_completed=false;
        bsp_postprocess.reset();bsp_postprocess_state.reset();
        for(auto &texture:bsp_postprocess_textures)destroy_gpu_texture(texture);
        bsp_postprocess_textures.clear();
        destroy_gpu_texture(fog_gradient);
        bsp_atmosphere=false;bsp_bank=nullptr;scene_clear.reset();
        if(capture_bsp_draw_bindings){observed_image_views.clear();observed_descriptors.clear();}
        path_tracing_source_mesh=&mesh;
        if(path_tracing_state) {
            for(std::size_t slot=0;slot<path_tracing_state->scenes.size();++slot) {
                path_tracing_state->scenes[slot].reset();
                path_tracing_state->static_world[slot]={};
                path_tracing_state->sky_storage[slot].reset();
                if(path_tracing_state->renderers[slot])path_tracing_state->renderers[slot]->reset_scene_history();
            }
            for(auto &ambient:path_tracing_state->ambient_storage)ambient.reset();
        }
        const std::size_t prev_forward_pipelines=forward_pipelines.size();
        upload_static_vertices(mesh);
        make_textures(mesh,persistent_root_count);
        const bool next_offscreen=active_upscaler!=Upscaler::Off || source_double_buffer || texture_camera_scene_required || hologram_scene_required ||
            std::any_of(camouflage_scene_materials.begin(),camouflage_scene_materials.end(),[](bool x){return x;}) ||
            std::any_of(texture_camera_materials.begin(),texture_camera_materials.end(),[](bool x){return x;}) ||
            extent.width!=presentation_extent.width || extent.height!=presentation_extent.height;
        const bool needs_accumulation=!pstencil_environment_companion_slots.empty() ||
            std::any_of(camouflage_group_materials.begin(),camouflage_group_materials.end(),[](bool present){return present;}) ||
            std::any_of(accumulation_materials.begin(),accumulation_materials.end(),[](bool present){return present;});
        const bool needs_scope=std::any_of(scope_materials.begin(),scope_materials.end(),[](bool value){return value;});
        const bool needs_water=std::any_of(water_texture_bindings.begin(),water_texture_bindings.end(),[](const auto &b){return b[0]||b[1];});
        const bool needs_pstencil=std::any_of(pstencil_response_phases.begin(),pstencil_response_phases.end(),[](auto phase){return phase!=0;});
        const bool needs_swapchain=!swapchain || dirty || capture_bsp_draw_bindings ||
            next_offscreen!=had_offscreen ||
            (needs_accumulation && !accumulation_view) ||
            (needs_scope && !scope_render) ||
            (needs_water && (!water_reflection.view || !water_refraction.view)) ||
            (needs_pstencil && !pstencil_render) ||
            (light_volume_materials && !light_volume_pipeline);
        if(needs_swapchain) {
            create_swapchain();
        } else {
            for(std::size_t i=prev_forward_pipelines;i<forward_pipelines.size();++i)
                make_native_forward_pipeline(forward_pipelines[i]);
            rebind_render_target_descriptors();
        }
    }

    VkDescriptorSet geometry_descriptor(unsigned material,unsigned lightmap) const {
        if(!lightmap || !baked_materials.at(material))return textures.at(material).descriptor;
        const auto found=geometry_descriptors.find({material,lightmap});
        if(found==geometry_descriptors.end())throw FormatError("dynamic geometry has an unbound baked-lightmap pair");
        return found->second;
    }

    void retire_weather_aliases() {
        for(auto &copy:hologram_copies)if(copy.pending) {
            if(!copy.image->retire())throw FormatError("Hologram scene copy outlived its completed frame fence");
            copy.pending=false;
        }
        for(unsigned i=0;i<2;++i)if(texture_camera_pending[i]) {
            if(!texture_camera_copies[i]->retire())
                throw FormatError("Texture camera image outlived its completed frame fence");
            texture_camera_pending[i]=false;
        }
        for(std::size_t i=0;i<weather_aliases.size();++i)if(weather_alias_pending[i]) {
            weather_aliases[i]->retire(fence);weather_alias_pending[i]=false;
        }
        for(unsigned i=0;i<camouflage_copies.size();++i)if(camouflage_copy_pending[i]) {
            if(!camouflage_copies[i]->retire())throw FormatError("Camouflage scene copy outlived the completed frame fence");
            camouflage_copy_pending[i]=false;
        }
        if(camouflage_alias_pending) {
            camouflage_alias->retire(fence);camouflage_alias_pending=false;
        }
    }
    void swap_native_ui_targets() {
        std::swap(extent,native_ui_extent);images.swap(native_ui_images);
        framebuffers.swap(native_ui_framebuffers);fog_framebuffers.swap(native_ui_fog_framebuffers);
        std::swap(bloom_scene,native_ui_scene);std::swap(bloom_scene_initialized,native_ui_scene_initialized);
        bloom_descriptors.swap(native_ui_descriptors);
    }
    void make_native_ui_targets() {
        if(!temporal_upscaler)return;
        native_ui_extent=presentation_extent;
        make_post_image(native_ui_depth,native_ui_extent,depth_format,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
        make_post_image(native_ui_scene,native_ui_extent,format,VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        // The renderer retires its one frame fence before recording again;
        // one full-resolution composite is sufficient for every source slot.
        native_ui_colors.resize(1);native_ui_images.resize(images.size());
        make_post_image(native_ui_colors.front(),native_ui_extent,format,
            VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
        native_ui_framebuffers.resize(images.size());native_ui_fog_framebuffers.resize(images.size());
        for(std::size_t i=0;i<images.size();++i) {
            native_ui_images[i]=native_ui_colors.front().image;
            const VkImageView attachments[]{native_ui_colors.front().view,native_ui_depth.view};
            VkFramebufferCreateInfo frame{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            frame.renderPass=native_ui_pass;frame.attachmentCount=2;frame.pAttachments=attachments;
            frame.width=native_ui_extent.width;frame.height=native_ui_extent.height;frame.layers=1;
            check(vkCreateFramebuffer(device,&frame,nullptr,&native_ui_framebuffers[i]),"create native interface framebuffer");
            frame.renderPass=fog_pass;frame.attachmentCount=1;
            check(vkCreateFramebuffer(device,&frame,nullptr,&native_ui_fog_framebuffers[i]),"create native interface filter framebuffer");
        }
        constexpr unsigned count=postprocess_count-6;
        const VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,count},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,count}};
        VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};pool.maxSets=count;pool.poolSizeCount=2;pool.pPoolSizes=sizes;
        check(vkCreateDescriptorPool(device,&pool,nullptr,&native_ui_pool),"create native interface descriptors");
        for(unsigned i=6;i<postprocess_count;++i) {
            VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            allocation.descriptorPool=native_ui_pool;allocation.descriptorSetCount=1;allocation.pSetLayouts=&bloom_texture_layout;
            check(vkAllocateDescriptorSets(device,&allocation,&native_ui_descriptors[i]),"allocate native interface descriptor");
            const VkDescriptorImageInfo image{fog_gradient_sampler,native_ui_scene.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            const VkDescriptorBufferInfo buffer{bloom_buffers[i],0,272};
            VkWriteDescriptorSet writes[2]{};
            for(unsigned binding=0;binding<2;++binding) {
                writes[binding]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};writes[binding].dstSet=native_ui_descriptors[i];
                writes[binding].dstBinding=binding;writes[binding].descriptorCount=1;
            }
            writes[0].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[0].pImageInfo=&image;
            writes[1].descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;writes[1].pBufferInfo=&buffer;
            vkUpdateDescriptorSets(device,2,writes,0,nullptr);observe_descriptor_writes(writes,2);
        }
    }
    void destroy_native_ui_targets() {
        for(auto frame:native_ui_framebuffers)if(frame)vkDestroyFramebuffer(device,frame,nullptr);
        for(auto frame:native_ui_fog_framebuffers)if(frame)vkDestroyFramebuffer(device,frame,nullptr);
        native_ui_framebuffers.clear();native_ui_fog_framebuffers.clear();native_ui_images.clear();
        if(native_ui_pool)vkDestroyDescriptorPool(device,native_ui_pool,nullptr);native_ui_pool=VK_NULL_HANDLE;
        native_ui_descriptors={};
        const auto release=[&](GpuTexture& texture) {
            if(texture.view)vkDestroyImageView(device,texture.view,nullptr);
            if(texture.image)vkDestroyImage(device,texture.image,nullptr);
            if(texture.memory)vkFreeMemory(device,texture.memory,nullptr);
            texture={};
        };
        for(auto& texture:native_ui_colors)release(texture);
        native_ui_colors.clear();release(native_ui_depth);release(native_ui_scene);
        native_ui_scene_initialized=false;
        if(native_ui_pass)vkDestroyRenderPass(device,native_ui_pass,nullptr);native_ui_pass=VK_NULL_HANDLE;
    }
    void destroy_swapchain() {
        pending_drawable.store(0);
        object_motion_blur.reset();
        object_motion_views.clear();
        object_motion_time={};
        temporal_upscaler.reset();
        destroy_native_ui_targets();
        touch_lens_queries();
        if(target_generation==std::numeric_limits<std::uint64_t>::max())
            throw FormatError("Native renderer target generation exhausted");
        ++target_generation;last_submitted_color.reset();source_color_written={};
        harvest_lens_queries();lens_queries.reset();lens_reflections.reset();
        weather_point_renderers.clear();
        weather_line_renderers.clear();
        weather_plate_renderers.clear();weather_aliases.clear();weather_alias_pending.clear();
        source_framebuffer_depth_aliases.reset();
        if(camouflage_alias_framebuffer)vkDestroyFramebuffer(device,camouflage_alias_framebuffer,nullptr);
        camouflage_alias_framebuffer={};camouflage_alias.reset();camouflage_alias_pending=false;
        for(auto &copy:camouflage_copies)copy.reset();
        camouflage_copy_pending={};
        ++texture_camera_epoch; // Private camera images survive same-device target recreation.
        if(camouflage_alias_pass)vkDestroyRenderPass(device,camouflage_alias_pass,nullptr);
        camouflage_alias_pass={};
        for(auto &[source,texture]:weather_sprites) {
            if(texture.view)vkDestroyImageView(device,texture.view,nullptr);
            if(texture.image)vkDestroyImage(device,texture.image,nullptr);
            if(texture.memory)vkFreeMemory(device,texture.memory,nullptr);
        }
        weather_sprites.clear();
        if(weather_sprite_sampler)vkDestroySampler(device,weather_sprite_sampler,nullptr);
        weather_sprite_sampler={};
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
        menu_world_native.reset();menu_world_reported=false;
        effect_light_native.reset();
        hologram_native.reset();
        for(auto &service:raw_shadow_native)service.reset();
#endif
        if(display_pipeline)vkDestroyPipeline(device,display_pipeline,nullptr);
        if(display_layout)vkDestroyPipelineLayout(device,display_layout,nullptr);
        display_pipeline=VK_NULL_HANDLE;display_layout=VK_NULL_HANDLE;
        if(crt_pipeline)vkDestroyPipeline(device,crt_pipeline,nullptr);
        if(crt_layout)vkDestroyPipelineLayout(device,crt_layout,nullptr);
        crt_pipeline=VK_NULL_HANDLE;crt_layout=VK_NULL_HANDLE;
        // Their pipelines/passes refer to this swapchain's continuation;
        // the caller has retired GPU work before recreating these resources.
        shadow_storage.reset();
        raw_shadow_storage.reset();
        hologram_storage.reset();hologram_copies.clear();
        effect_light_storage.reset();
        shadow_render.reset();
        pstencil_render.reset();
        retire_path_tracing_storage();
        object_draw_storage.reset();
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
        particle_renderer.reset();
#endif
#if HALO2_SOURCE_DECALS_AVAILABLE
        decal_renderer.reset();
#if HALO2_SOURCE_CONTRAILS_AVAILABLE
        contrail_renderer.reset();
#endif
#endif
        scope_render.reset();
        if(bsp_postprocess)bsp_postprocess_state=bsp_postprocess->persistent_state();
        bsp_postprocess.reset();
        if(water_copy_pipeline)vkDestroyPipeline(device,water_copy_pipeline,nullptr);
        if(water_reflection_framebuffer)vkDestroyFramebuffer(device,water_reflection_framebuffer,nullptr);
        if(water_copy_framebuffer)vkDestroyFramebuffer(device,water_copy_framebuffer,nullptr);
        if(water_reflection_pass)vkDestroyRenderPass(device,water_reflection_pass,nullptr);
        if(water_copy_pass)vkDestroyRenderPass(device,water_copy_pass,nullptr);
        water_copy_pipeline=VK_NULL_HANDLE;water_reflection_framebuffer=water_copy_framebuffer=VK_NULL_HANDLE;
        water_reflection_pass=water_copy_pass=VK_NULL_HANDLE;water_scene_initialized=false;
        particle_scene_initialized=false;
        for(auto target:{&water_scene,&water_reflection,&water_refraction,&water_depth,&particle_scene}) {
            if(target->view)vkDestroyImageView(device,target->view,nullptr);
            if(target->image)vkDestroyImage(device,target->image,nullptr);
            if(target->memory)vkFreeMemory(device,target->memory,nullptr);
            *target={};
        }
        for(auto* bank:{&bloom_filter_pipelines,&bloom_composite_pipelines,&scene_filter_pipelines,
                        &patchy_noise_pipelines,&patchy_composite_pipelines,&fog_pipelines}) {
            for(const auto& [path,pipeline]:*bank)if(pipeline)vkDestroyPipeline(device,pipeline,nullptr);
            bank->clear();
        }
        postprocess_pipelines.fill(VK_NULL_HANDLE);
        for(auto fb:bloom_framebuffers)if(fb)vkDestroyFramebuffer(device,fb,nullptr);
        bloom_framebuffers={};
        for(auto target:{&bloom_scene,&bloom_targets[0],&bloom_targets[1]}) {
            if(target->view)vkDestroyImageView(device,target->view,nullptr);
            if(target->image)vkDestroyImage(device,target->image,nullptr);
            if(target->memory)vkFreeMemory(device,target->memory,nullptr);
            *target={};
        }
        bloom_scene_initialized=false;
        if(patchy_framebuffer)vkDestroyFramebuffer(device,patchy_framebuffer,nullptr);
        if(patchy_pass)vkDestroyRenderPass(device,patchy_pass,nullptr);
        if(patchy_target.view)vkDestroyImageView(device,patchy_target.view,nullptr);
        if(patchy_target.image)vkDestroyImage(device,patchy_target.image,nullptr);
        if(patchy_target.memory)vkFreeMemory(device,patchy_target.memory,nullptr);
        patchy_noise_pipeline=patchy_composite_pipeline=VK_NULL_HANDLE;
        patchy_framebuffer=VK_NULL_HANDLE;patchy_pass=VK_NULL_HANDLE;patchy_target={};
        for(auto framebuffer:fog_framebuffers)vkDestroyFramebuffer(device,framebuffer,nullptr);
        fog_framebuffers.clear();
        if(fog_pass)vkDestroyRenderPass(device,fog_pass,nullptr);
        if(continuation_pass)vkDestroyRenderPass(device,continuation_pass,nullptr);
        if(projected_depth_read_pass)vkDestroyRenderPass(device,projected_depth_read_pass,nullptr);
        projected_depth_read_pass=VK_NULL_HANDLE;
        fog_pipeline=VK_NULL_HANDLE;fog_pass=VK_NULL_HANDLE;continuation_pass=VK_NULL_HANDLE;
        destroy_light_shadow_targets();
        if(accumulation_framebuffer) vkDestroyFramebuffer(device,accumulation_framebuffer,nullptr);
        if(world_accumulation_pass) vkDestroyRenderPass(device,world_accumulation_pass,nullptr);
        if(foreground_accumulation_pass) vkDestroyRenderPass(device,foreground_accumulation_pass,nullptr);
        if(accumulation_pass) vkDestroyRenderPass(device,accumulation_pass,nullptr);
        if(accumulation_view) vkDestroyImageView(device,accumulation_view,nullptr);
        if(accumulation_image) vkDestroyImage(device,accumulation_image,nullptr);
        if(accumulation_memory) vkFreeMemory(device,accumulation_memory,nullptr);
        accumulation_framebuffer=VK_NULL_HANDLE;accumulation_pass=VK_NULL_HANDLE;
        world_accumulation_pass=foreground_accumulation_pass=VK_NULL_HANDLE;
        accumulation_view=VK_NULL_HANDLE;accumulation_image=VK_NULL_HANDLE;accumulation_memory=VK_NULL_HANDLE;
        for (auto framebuffer : framebuffers) if (framebuffer) vkDestroyFramebuffer(device, framebuffer, nullptr);
        framebuffers.clear();
        if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
        pipeline = VK_NULL_HANDLE;
        if(sky_pipeline)vkDestroyPipeline(device,sky_pipeline,nullptr);
        sky_pipeline=VK_NULL_HANDLE;
        if(light_volume_pipeline)vkDestroyPipeline(device,light_volume_pipeline,nullptr);
        light_volume_pipeline=VK_NULL_HANDLE;
        for(auto &[path,variants]:hud_pipelines)
            for(auto hud:variants)if(hud)vkDestroyPipeline(device,hud,nullptr);
        hud_pipelines.clear();
        for(auto &loading:vista_loading_pipelines){if(loading)vkDestroyPipeline(device,loading,nullptr);loading=VK_NULL_HANDLE;}
        if (ui_pipeline) vkDestroyPipeline(device, ui_pipeline, nullptr);
        ui_pipeline = VK_NULL_HANDLE;
        if(ui_backdrop_pipeline)vkDestroyPipeline(device,ui_backdrop_pipeline,nullptr);
        ui_backdrop_pipeline=VK_NULL_HANDLE;
        for(auto *frame:{&ui_frame_pipeline,&ui_frame_backdrop_pipeline}) {
            if(*frame)vkDestroyPipeline(device,*frame,nullptr);
            *frame=VK_NULL_HANDLE;
        }
        for(auto &p:forward_pipelines) {
            if(p.handle)vkDestroyPipeline(device,p.handle,nullptr);
            if(p.sky_handle)vkDestroyPipeline(device,p.sky_handle,nullptr);
            p.handle=p.sky_handle=VK_NULL_HANDLE;
        }
        if (overlay) vkDestroyPipeline(device, overlay, nullptr);
        if(source_water_alpha_clear_pipeline)vkDestroyPipeline(device,source_water_alpha_clear_pipeline,nullptr);
        source_water_alpha_clear_pipeline=VK_NULL_HANDLE;
        if (player_flash_pipeline) vkDestroyPipeline(device, player_flash_pipeline, nullptr);
        player_flash_pipeline=VK_NULL_HANDLE;
        if(player_flash_darken_pipeline)vkDestroyPipeline(device,player_flash_darken_pipeline,nullptr);
        if(player_flash_invert_pipeline)vkDestroyPipeline(device,player_flash_invert_pipeline,nullptr);
        player_flash_darken_pipeline=player_flash_invert_pipeline=VK_NULL_HANDLE;
        overlay = VK_NULL_HANDLE;
        if(popup_tint_pipeline)vkDestroyPipeline(device,popup_tint_pipeline,nullptr);
        popup_tint_pipeline=VK_NULL_HANDLE;
        if (render_pass) vkDestroyRenderPass(device, render_pass, nullptr);
        render_pass = VK_NULL_HANDLE;
        if (depth_view) vkDestroyImageView(device, depth_view, nullptr);
        depth_view = VK_NULL_HANDLE;
        if(depth_attachment_view)vkDestroyImageView(device,depth_attachment_view,nullptr);
        depth_attachment_view=VK_NULL_HANDLE;
        if (depth) vkDestroyImage(device, depth, nullptr);
        depth = VK_NULL_HANDLE;
        if (depth_memory) vkFreeMemory(device, depth_memory, nullptr);
        depth_memory = VK_NULL_HANDLE;
        for (auto view : views) if (view) vkDestroyImageView(device, view, nullptr);
        views.clear();
        for(auto &target:scene_targets) {
            // views owns and has already released target.view.
            if(target.image)vkDestroyImage(device,target.image,nullptr);
            if(target.memory)vkFreeMemory(device,target.memory,nullptr);
        }
        scene_targets.clear();images.clear();presentation_images.clear();
        for (auto semaphore : present_ready) if (semaphore) vkDestroySemaphore(device, semaphore, nullptr);
        present_ready.clear();
        if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
        swapchain = VK_NULL_HANDLE;
    }

    std::string validate_display(const DisplaySettings &s,const DrawableSize* sampled=nullptr) const {
        if(s.graphics_mode!=pstencil::GraphicsMode::Original && s.graphics_mode!=pstencil::GraphicsMode::pStencil &&
           s.graphics_mode!=pstencil::GraphicsMode::PathTracing)
            return "Invalid graphics mode.";
        if(s.graphics_mode==pstencil::GraphicsMode::PathTracing) {
            if(!path_tracing_fragment_stores)return "Path Tracing requires fragment storage writes and atomics.";
            VkPhysicalDeviceProperties properties{};vkGetPhysicalDeviceProperties(physical,&properties);
            if(properties.limits.maxPerStageDescriptorStorageBuffers<6 || properties.limits.maxDescriptorSetStorageBuffers<6 ||
               properties.limits.maxFragmentCombinedOutputResources<7)
                return "Path Tracing requires six fragment storage buffers on this graphics device.";
            if(properties.limits.maxPerStageDescriptorSamplers<13 || properties.limits.maxDescriptorSetSamplers<13 ||
               properties.limits.maxPerStageDescriptorSampledImages<13 || properties.limits.maxDescriptorSetSampledImages<13)
                return "Path Tracing requires the native material samplers and one sky environment sampler.";
            for(const auto* name:{"world.vert.spv","world.frag.spv"})
                if(!std::filesystem::is_regular_file(shader_directory/"path_tracing"/name))
                    return "Path Tracing shaders are unavailable in this runtime.";
            if(!std::filesystem::is_regular_file(shader_directory/"path_tracing/depth.frag.spv"))
                return "Path Tracing visibility shader is unavailable in this runtime.";
            if(!std::filesystem::is_regular_file(shader_directory/"path_tracing/lighting.frag.spv"))
                return "Path Tracing HDR lighting shader is unavailable in this runtime.";
            for(const auto* name:{path_tracing_hardware_rays?"trace.rt.comp.spv":"trace.comp.spv",
                                  path_tracing_hardware_rays?"world.rt.frag.spv":"world.frag.spv","denoise.comp.spv","calibrate.comp.spv"})
                if(!std::filesystem::is_regular_file(shader_directory/"path_tracing"/name))
                    return "Path Tracing ray tracing shaders are unavailable in this runtime.";
            const auto* reflection=path_tracing_hardware_rays?"water_reflection.rt.frag.spv":"water_reflection.frag.spv";
            if(!std::filesystem::is_regular_file(shader_directory/"path_tracing"/reflection))
                return "Path Tracing water reflection shaders are unavailable in this runtime.";
            for(const auto* name:{"world.frag.spv","lighting.frag.spv"}) {
                std::error_code error;
                const auto size=std::filesystem::file_size(shader_directory/"path_tracing"/name,error);
                if(error || size<20 || size%4)
                    return "Path Tracing temporal lighting shaders are unavailable in this runtime.";
            }
            for(const auto* name:{"world.frag.spv","lighting.frag.spv","depth.frag.spv"}) {
                std::error_code error;
                const auto size=std::filesystem::file_size(shader_directory/"path_tracing"/name,error);
                if(error || size<20 || size>32u*1024u*1024u || size%4)
                    return "Path Tracing authored ambient surface shaders are unavailable in this runtime.";
            }
            VkImageFormatProperties visibility_properties{};
            if(vkGetPhysicalDeviceImageFormatProperties(physical,VK_FORMAT_D32_SFLOAT,VK_IMAGE_TYPE_2D,
                VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                0,&visibility_properties)!=VK_SUCCESS)
                return "Path Tracing requires transferable D32 visibility depth.";
        }
        if(s.graphics_mode==pstencil::GraphicsMode::pStencil &&
           (!source_world_device.depth_clamp_enabled || depth_format!=VK_FORMAT_D24_UNORM_S8_UINT))
            return "pStencil is unavailable on this graphics device.";
        if(s.object_motion_blur) {
            for(const auto* stage:{"object_motion_blur.vert.spv","object_motion_blur.frag.spv"})
                if(!std::filesystem::is_regular_file(shader_directory/stage))
                    return "Object motion blur shaders are unavailable in this runtime.";
        }
        if(s.path_tracing_samples<1 || s.path_tracing_samples>2 || s.path_tracing_bounces<1 || s.path_tracing_bounces>2 ||
           !valid_upscaling(s.upscaler,s.upscaling_quality) || s.brightness>9 || s.gamma>10 || s.detail>2 ||
           !valid_field_of_view(s.field_of_view) || !valid_field_of_view(s.vehicle_field_of_view) ||
           (s.two_player_split!=TwoPlayerSplit::Horizontal && s.two_player_split!=TwoPlayerSplit::Vertical))
            return "Invalid native video setting.";
        if(s.upscaler!=Upscaler::Off) {
            VkPhysicalDeviceFeatures features{};vkGetPhysicalDeviceFeatures(physical,&features);
            if(!features.shaderStorageImageExtendedFormats)return "Temporal upscaling requires extended storage image formats.";
            for(auto format:{VK_FORMAT_R16G16B16A16_SFLOAT,VK_FORMAT_R16G16_SFLOAT,VK_FORMAT_R32_SFLOAT,VK_FORMAT_R8_UNORM}) {
                VkFormatProperties props{};vkGetPhysicalDeviceFormatProperties(physical,format,&props);
                constexpr auto required=VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT|VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
                if((props.optimalTilingFeatures&required)!=required)return "Temporal upscaling image formats are unavailable on this GPU.";
            }
        }
        const auto [w,h]=sampled?*sampled:sample_drawable();
        if(const auto error=NativeUpscaler::availability(physical,s.upscaler);!error.empty())return error;
        const auto size=upscaling_render_size(s.upscaler==Upscaler::Off && s.internal_width?s.internal_width:std::max(1,w),
            s.upscaler==Upscaler::Off && s.internal_height?s.internal_height:std::max(1,h),s.upscaler,s.upscaling_quality);
        const auto width=std::uint64_t(size.first),height=std::uint64_t(size.second);
        VkPhysicalDeviceProperties properties{};vkGetPhysicalDeviceProperties(physical,&properties);
        if(width>properties.limits.maxImageDimension2D || height>properties.limits.maxImageDimension2D ||
           width>properties.limits.maxFramebufferWidth || height>properties.limits.maxFramebufferHeight)
            return "Internal resolution exceeds this GPU's image/framebuffer limit.";
        if(width*height>64u*1024u*1024u)
            return "Internal resolution exceeds the native 64-megapixel allocation limit.";
        VkFormatProperties features{};vkGetPhysicalDeviceFormatProperties(physical,format,&features);
        const auto needed=VK_FORMAT_FEATURE_BLIT_SRC_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        if((s.internal_width || s.upscaler!=Upscaler::Off) && (features.optimalTilingFeatures&needed)!=needed)
            return "This GPU format does not support filtered internal-resolution presentation.";
        return {};
    }
    std::string prepare_display(const DisplaySettings& settings) {
        if(auto error=validate_display(settings);!error.empty())return error;
        if(settings.graphics_mode!=pstencil::GraphicsMode::PathTracing)release_path_tracing();
        if(settings.upscaler==Upscaler::Off){prepared_upscaler.reset();return {};}
        int w{},h{};SDL_Vulkan_GetDrawableSize(window,&w,&h);
        const VkExtent2D output{unsigned(std::max(1,w)),unsigned(std::max(1,h))};
        const auto [rw,rh]=upscaling_render_size(output.width,output.height,settings.upscaler,settings.upscaling_quality);
        if(temporal_upscaler && settings.upscaler==active_upscaler && settings.upscaling_quality==active_upscaling_quality &&
            extent.width==rw && extent.height==rh && presentation_extent.width==output.width && presentation_extent.height==output.height)return {};
        if(prepared_upscaler && prepared_method==settings.upscaler && prepared_quality==settings.upscaling_quality &&
            prepared_input.width==rw && prepared_input.height==rh && prepared_output.width==output.width && prepared_output.height==output.height)return {};
        try {
            finish_presentation();
            check(vkDeviceWaitIdle(device),"wait to prepare upscaling selection");
            auto candidate=std::make_unique<NativeUpscaler>(instance,physical,device,queue,queue_family,VkExtent2D{rw,rh},output,settings.upscaler,settings.upscaling_quality);
            prepared_upscaler=std::move(candidate);prepared_method=settings.upscaler;prepared_quality=settings.upscaling_quality;
            prepared_input={rw,rh};prepared_output=output;
            return {};
        }catch(const std::exception& error){return error.what();}
    }
    VkImageLayout present_color(std::uint32_t index,std::uint32_t presentation_index,VkImage native_composite=VK_NULL_HANDLE) {
        if(native_composite) {
            VkImageMemoryBarrier barriers[2]{};
            for(auto& barrier:barriers) {
                barrier.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
                barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            }
            barriers[0].image=native_composite;barriers[0].oldLayout=scene_layout;
            barriers[0].newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barriers[0].srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;barriers[0].dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
            barriers[1].image=presentation_images[presentation_index];barriers[1].oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;
            barriers[1].newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barriers[1].dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                0,0,nullptr,0,nullptr,2,barriers);
            VkImageCopy copy{};copy.srcSubresource=copy.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            copy.extent={presentation_extent.width,presentation_extent.height,1};
            vkCmdCopyImage(command,native_composite,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                presentation_images[presentation_index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
            return VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        }
        if(temporal_upscaler) {
            temporal_upscaler->present(command,images[index],views[index],presentation_images[presentation_index],scene_layout);
            return VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        }
        VkImageLayout presentation_layout=scene_layout;
        if(!scene_targets.empty()) {
            std::array<VkImageMemoryBarrier,2> barriers{};
            for(auto &b:barriers){b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
                b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};}
            barriers[0].image=images[index];barriers[0].oldLayout=scene_layout;
            barriers[0].newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barriers[0].srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;barriers[0].dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
            barriers[1].image=presentation_images[presentation_index];barriers[1].oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;
            barriers[1].newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barriers[1].dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                0,0,nullptr,0,nullptr,2,barriers.data());
            VkImageBlit blit{};blit.srcSubresource=blit.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            blit.srcOffsets[1]={int(extent.width),int(extent.height),1};
            blit.dstOffsets[1]={int(presentation_extent.width),int(presentation_extent.height),1};
            if(extent.width==presentation_extent.width && extent.height==presentation_extent.height) {
                VkImageCopy copy{};copy.srcSubresource=copy.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
                copy.extent={extent.width,extent.height,1};
                vkCmdCopyImage(command,images[index],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                    presentation_images[presentation_index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
            } else vkCmdBlitImage(command,images[index],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                presentation_images[presentation_index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,VK_FILTER_LINEAR);
            presentation_layout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        }
        return presentation_layout;
    }
    std::vector<std::byte> source_color_pixels(std::uint32_t slot) {
        finish_presentation();
        if(!source_double_buffer || slot>=2 || images.size()!=2 || !source_color_written[slot])
            throw FormatError("Native source color readback lacks a submitted image");
        check(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"wait source color producer");
        VkBuffer buffer{};VkDeviceMemory memory{};VkCommandBuffer readback{};VkFence completed{};
        struct Cleanup {
            Impl& owner;VkBuffer& buffer;VkDeviceMemory& memory;VkCommandBuffer& command;VkFence& fence;bool submitted{};
            ~Cleanup() {
                if(submitted)vkWaitForFences(owner.device,1,&fence,VK_TRUE,UINT64_MAX);
                if(fence)vkDestroyFence(owner.device,fence,nullptr);
                if(command)vkFreeCommandBuffers(owner.device,owner.command_pool,1,&command);
                if(buffer)vkDestroyBuffer(owner.device,buffer,nullptr);
                if(memory)vkFreeMemory(owner.device,memory,nullptr);
            }
        } cleanup{*this,buffer,memory,readback,completed};
        const auto size=VkDeviceSize(extent.width)*extent.height*4;
        make_buffer(size,VK_BUFFER_USAGE_TRANSFER_DST_BIT,buffer,memory);
        VkCommandBufferAllocateInfo allocate{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        allocate.commandPool=command_pool;allocate.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;allocate.commandBufferCount=1;
        check(vkAllocateCommandBuffers(device,&allocate,&readback),"allocate source color readback");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(readback,&begin),"begin source color readback");
        VkImageMemoryBarrier image{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        image.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT;image.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
        image.oldLayout=image.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        image.srcQueueFamilyIndex=image.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        image.image=images[slot];image.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        vkCmdPipelineBarrier(readback,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
            0,0,nullptr,0,nullptr,1,&image);
        VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={extent.width,extent.height,1};
        vkCmdCopyImageToBuffer(readback,images[slot],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buffer,1,&copy);
        VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
        host.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
        host.srcQueueFamilyIndex=host.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;host.buffer=buffer;host.size=VK_WHOLE_SIZE;
        vkCmdPipelineBarrier(readback,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
            0,0,nullptr,1,&host,0,nullptr);
        check(vkEndCommandBuffer(readback),"end source color readback");
        VkFenceCreateInfo create{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};check(vkCreateFence(device,&create,nullptr,&completed),"create source color readback fence");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&readback;
        check(vkQueueSubmit(queue,1,&submit,completed),"submit source color readback");cleanup.submitted=true;
        check(vkWaitForFences(device,1,&completed,VK_TRUE,UINT64_MAX),"wait source color readback");
        void* mapped{};check(vkMapMemory(device,memory,0,size,0,&mapped),"map source color readback");
        struct Mapping {VkDevice device;VkDeviceMemory memory;~Mapping(){vkUnmapMemory(device,memory);}} mapping{device,memory};
        return {static_cast<std::byte*>(mapped),static_cast<std::byte*>(mapped)+std::size_t(size)};
    }
    bool create_swapchain(bool loading_only=false,const DrawableSize* sampled=nullptr) {
        finish_presentation();
        const auto [width,height]=sampled?*sampled:sample_drawable();
        if (width <= 0 || height <= 0) return false;
        check(vkDeviceWaitIdle(device), "wait for swapchain recreation");
        destroy_swapchain();
        VkSurfaceCapabilitiesKHR capabilities;
        check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &capabilities), "query surface capabilities");
        std::uint32_t count{};
        std::vector<VkSurfaceFormatKHR> formats;
        VkResult format_result;
        do {
            check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &count, nullptr), "query surface formats");
            formats.resize(count);
            format_result = count ? vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &count, formats.data()) : VK_SUCCESS;
            // The platform's format list may change between count and fill,
            // including while the same window changes renderer at loading.
        } while (format_result == VK_INCOMPLETE);
        check(format_result, "query surface formats");
        formats.resize(count);
        const auto chosen = presentation_format(formats);
        if (!chosen) throw std::runtime_error("surface requires an unsupported color format");
        format = chosen->format;
        extent = capabilities.currentExtent;
        if (extent.width == std::numeric_limits<std::uint32_t>::max()) {
            extent.width = std::clamp(static_cast<std::uint32_t>(width), capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
            extent.height = std::clamp(static_cast<std::uint32_t>(height), capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
        }
        if (!extent.width || !extent.height) return false;
        presentation_extent=extent;
        const auto settings=!loading_only?*shared_display:DisplaySettings{};
        const auto error=validate_display(settings,sampled);
        if(!error.empty())throw FormatError(error);
        active_internal_width=settings.internal_width;active_internal_height=settings.internal_height;
        active_upscaler=settings.upscaler;active_upscaling_quality=settings.upscaling_quality;active_detail=settings.detail;
        const bool world_frame=world_upscaling_enabled && frame_has_game_world;
        // Theater captures the actual higher-resolution color attachment
        // before the presentation blit. Keep a display-sized fallback for
        // unsupported devices and surfaces that are already above 1080p.
        theater_still_internal=false;
        if(theater_still_requested && world_frame && presentation_extent.width<=1920 &&
           presentation_extent.height<=1080 && (format==VK_FORMAT_B8G8R8A8_UNORM || format==VK_FORMAT_R8G8B8A8_UNORM) &&
           (capabilities.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT)) {
            auto photo=settings;
            photo.upscaler=Upscaler::Off;
            photo.internal_width=2*presentation_extent.width;
            photo.internal_height=2*presentation_extent.height;
            theater_still_internal=validate_display(photo,sampled).empty();
        }
        const auto method=world_frame && !theater_still_internal?settings.upscaler:Upscaler::Off;
        const auto render_size=world_frame?upscaling_render_size(method==Upscaler::Off && settings.internal_width?settings.internal_width:presentation_extent.width,
            method==Upscaler::Off && settings.internal_height?settings.internal_height:presentation_extent.height,method,settings.upscaling_quality):
            std::pair{presentation_extent.width,presentation_extent.height};
        extent={render_size.first,render_size.second};
        if(theater_still_internal)extent={2*presentation_extent.width,2*presentation_extent.height};
        const bool offscreen=active_upscaler!=Upscaler::Off || source_double_buffer || texture_camera_scene_required || hologram_scene_required ||
            std::any_of(camouflage_scene_materials.begin(),camouflage_scene_materials.end(),[](bool x){return x;}) ||
            std::any_of(texture_camera_materials.begin(),texture_camera_materials.end(),[](bool x){return x;}) ||
            extent.width!=presentation_extent.width || extent.height!=presentation_extent.height;
        scene_layout=offscreen?VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        if(offscreen && !(capabilities.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT))
            throw FormatError("Surface does not support native internal-resolution presentation.");
        std::uint32_t image_count = capabilities.minImageCount + 1;
        if (capabilities.maxImageCount) image_count = std::min(image_count, capabilities.maxImageCount);
        VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        for (const auto candidate : {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
                                    VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR})
            if (capabilities.supportedCompositeAlpha & candidate) { alpha = candidate; break; }
        can_capture = capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        info.surface = surface;
        info.minImageCount = image_count;
        info.imageFormat = format;
        info.imageColorSpace = chosen->colorSpace;
        info.imageExtent = presentation_extent;
        info.imageArrayLayers = 1;
        info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (can_capture ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0) |
            (offscreen?VK_IMAGE_USAGE_TRANSFER_DST_BIT:0);
        info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.preTransform = capabilities.currentTransform;
        info.compositeAlpha = alpha;
        info.presentMode = pstencil::capture_present_mode(physical,surface);
        info.clipped = VK_TRUE;
        check(vkCreateSwapchainKHR(device, &info, nullptr, &swapchain), "create swapchain");
        check(vkGetSwapchainImagesKHR(device, swapchain, &count, nullptr), "get swapchain images");
        images.resize(count);
        check(vkGetSwapchainImagesKHR(device, swapchain, &count, images.data()), "get swapchain images");
        presentation_images=images;
        if(offscreen) {
            const unsigned scene_count=source_double_buffer?2:count;
            images.resize(scene_count);scene_targets.resize(scene_count);
            for(unsigned i=0;i<scene_count;++i) {
                make_post_image(scene_targets[i],extent,format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|
                    VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|
                    VK_IMAGE_USAGE_SAMPLED_BIT);
                images[i]=scene_targets[i].image;
                vkDestroyImageView(device,scene_targets[i].view,nullptr);
                scene_targets[i].view=VK_NULL_HANDLE;
            }
        }
        views.resize(images.size());
        present_ready.resize(presentation_images.size());
        for (std::size_t i = 0; i < images.size(); ++i) {
            VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
            view.image = images[i];
            view.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view.format = format;
            view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            check(vkCreateImageView(device, &view, nullptr, &views[i]), "create color view");
        }
        for(std::size_t i=0;i<present_ready.size();++i) {
            VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
            check(vkCreateSemaphore(device, &semaphore, nullptr, &present_ready[i]), "create image presentation semaphore");
        }
        make_depth();
        if(prepared_upscaler && (prepared_method!=active_upscaler || prepared_quality!=active_upscaling_quality ||
            prepared_input.width!=extent.width || prepared_input.height!=extent.height ||
            prepared_output.width!=presentation_extent.width || prepared_output.height!=presentation_extent.height))prepared_upscaler.reset();
        if(method!=Upscaler::Off)temporal_upscaler=std::make_unique<TemporalUpscaler>(instance,physical,device,queue,queue_family,
            extent,presentation_extent,active_upscaler,active_upscaling_quality,shader_directory,depth,depth_view,std::move(prepared_upscaler));
        make_pipeline();
        pipeline_cache->publish();
        framebuffers.resize(images.size());
        fog_framebuffers.resize(images.size());
        for (std::size_t i = 0; i < images.size(); ++i) {
            VkImageView attachments[]{views[i], depth_attachment_view};
            VkFramebufferCreateInfo framebuffer{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            framebuffer.renderPass = render_pass;
            framebuffer.attachmentCount = 2;
            framebuffer.pAttachments = attachments;
            framebuffer.width = extent.width;
            framebuffer.height = extent.height;
            framebuffer.layers = 1;
            check(vkCreateFramebuffer(device, &framebuffer, nullptr, &framebuffers[i]), "create framebuffer");
            framebuffer.renderPass=fog_pass;framebuffer.attachmentCount=1;
            check(vkCreateFramebuffer(device,&framebuffer,nullptr,&fog_framebuffers[i]),"create fog framebuffer");
        }
        const VkDescriptorImageInfo image{fog_depth_sampler,depth_view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet=fog_descriptor;write.dstBinding=0;write.descriptorCount=1;
        write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
        {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        for(const auto descriptor:view_fog_descriptors) {
            write.dstSet=descriptor;{vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        }
        patchy_image(1,0,depth_view,fog_depth_sampler);
        if(!loading_only)make_bsp_postprocess();
        make_native_ui_targets();
        world_drawable={width,height};
        dirty = false;present_invalidated=false;
        return true;
    }

    void make_depth() {
        VkImageFormatProperties support;
        if(!source_depth_supported(physical,support) || extent.width>support.maxExtent.width ||
           extent.height>support.maxExtent.height || support.maxExtent.depth<1)
            throw FormatError("original D24S8 image does not support this drawable extent");
        VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        image.imageType = VK_IMAGE_TYPE_2D;
        image.format = depth_format;
        image.extent = {extent.width, extent.height, 1};
        image.mipLevels = 1;
        image.arrayLayers = 1;
        image.samples = VK_SAMPLE_COUNT_1_BIT;
        image.tiling = VK_IMAGE_TILING_OPTIMAL;
        image.usage = source_depth_usage;
        image.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        check(vkCreateImage(device, &image, nullptr, &depth), "create depth image");
        VkMemoryRequirements requirements;
        vkGetImageMemoryRequirements(device, depth, &requirements);
        VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        allocation.allocationSize = requirements.size;
        allocation.memoryTypeIndex = memory_type(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device, &allocation, nullptr, &depth_memory), "allocate depth memory");
        check(vkBindImageMemory(device, depth, depth_memory, 0), "bind depth memory");
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = depth;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = depth_format;
        view.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
        check(vkCreateImageView(device, &view, nullptr, &depth_view), "create depth view");
        view.subresourceRange.aspectMask|=VK_IMAGE_ASPECT_STENCIL_BIT;
        check(vkCreateImageView(device,&view,nullptr,&depth_attachment_view),"create original depth/stencil attachment view");
    }

    void make_native_forward_pipeline(ForwardPipeline& p) {
        if(!p.controls)throw FormatError("World pipeline has no complete native fragment identity");
        if(p.source_world_depth && (p.base_world || (p.extended_vertex_bank && !p.source_model_depth) || !source_world_depth_cull_admitted(p.state.cull) ||
           !source_world_device.depth_clamp_enabled))
            throw FormatError("source ordinary depth lost its admitted authored cull/vertex/device contract");
        const bool normal_producer=p.blend==pstencil::normal_accumulation_blend_2003;
        const bool normal_utility=p.blend==pstencil::normal_light_utility_blend_2003;
        const bool texture_accumulation=p.blend==pstencil::texture_accumulation_blend_2003;
        const std::string_view family=texture_accumulation?(p.source_world_depth?"pstencil-texture-source-depth":"pstencil-texture"):normal_producer?"pstencil-normal":
            normal_utility?"pstencil-normal-utility":p.blend==pstencil::light_utility_blend_2003?"pstencil-light-utility":
            p.blend==pstencil::dependent_light_blend_2003?(p.source_world_depth?"pstencil-dependent-light-source-depth":"pstencil-dependent-light"):p.source_world_depth?"world-source-depth":p.emblem_w_depth?"world-emblem":
            p.native_kernel==~0u?"world-fixed":"world";
        std::string_view vertex_path=p.extended_vertex_bank?"world_prt.vert.spv":"world.vert.spv";
        if(p.native_kernel!=~0u) {
            const auto& entry=generated_native_world_kernels::entries.at(p.native_kernel);
            vertex_path=normal_producer?entry.normal_vertex_path:normal_utility?entry.normal_utility_vertex_path:entry.vertex_path;
            if(p.source_world_depth)vertex_path=entry.source_depth_vertex_path;
        } else if(normal_producer || normal_utility) {
            throw FormatError("pStencil normal producer lacks its complete native vertex kernel identity");
        }
        std::array<VkShaderModule,3> modules{};
        struct Retire {VkDevice device;std::array<VkShaderModule,3>& values;
            ~Retire(){for(const auto value:values)if(value)vkDestroyShaderModule(device,value,nullptr);}
        } retire{device,modules};
        const auto load=[&](std::string_view path,unsigned index) {
            const auto words=shader(std::string(path).c_str());
            VkShaderModuleCreateInfo description{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
            description.codeSize=words.size()*4;description.pCode=words.data();
            check(vkCreateShaderModule(device,&description,nullptr,&modules.at(index)),"create fixed native world shader");
            observe_shader(modules[index],words);
        };
        load(vertex_path,0);load(native_fragment_kernel_path(family,*p.controls),1);
        if(p.emblem_w_depth || p.source_world_depth) {
            if(!source_world_device.geometry_shader_enabled)
                throw FormatError("original armor emblem W-depth requires geometry shader support");
            load("world_emblem.geom.spv",2);
        }
        const VkPipelineShaderStageCreateInfo stages[]{
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_VERTEX_BIT,modules[0],"main",nullptr},
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_FRAGMENT_BIT,modules[1],"main",nullptr},
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_GEOMETRY_BIT,modules[2],"main",nullptr}};
        const VkVertexInputBindingDescription binding{0,sizeof(Vertex),VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription attributes[]{
            {0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,position)},
            {1,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,color)},
            {2,0,VK_FORMAT_R32G32_SFLOAT,offsetof(Vertex,uv)},
            {3,0,VK_FORMAT_R32G32_SFLOAT,offsetof(Vertex,lightmap_uv)},
            {4,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,normal)},
            {5,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,tangent)},
            {6,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,binormal)},
            {7,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,incident)},
            {8,0,VK_FORMAT_R32_UINT,offsetof(Vertex,lightmap)},
            {11,0,VK_FORMAT_R32_UINT,offsetof(Vertex,source_stipple_level)},
            {12,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,source_local_position)},
            {13,0,VK_FORMAT_R32_SFLOAT,offsetof(Vertex,source_color_alpha)},
            {9,0,VK_FORMAT_R32_SFLOAT,offsetof(Vertex,prt_cluster)},
            {10,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Vertex,prt_weights)}};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        input.vertexBindingDescriptionCount=1;input.pVertexBindingDescriptions=&binding;
        input.vertexAttributeDescriptionCount=p.extended_vertex_bank?14:12;input.pVertexAttributeDescriptions=attributes;
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount=viewport.scissorCount=1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode=VK_POLYGON_MODE_FILL;raster.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;raster.lineWidth=1;
        raster.depthBiasEnable=source_depth_bias!=0 && source_output_state[0]!=0;
        raster.depthClampEnable=p.source_world_depth;
        if(p.state.cull!=0 && p.state.cull!=0x900 && p.state.cull!=0x901)
            throw FormatError("unsupported retail forward cull state");
        raster.cullMode=p.state.cull==0x901?VK_CULL_MODE_FRONT_BIT:p.state.cull==0x900?VK_CULL_MODE_BACK_BIT:VK_CULL_MODE_NONE;
        VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        samples.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth.depthTestEnable=p.state.depth_enable!=0;depth.depthWriteEnable=p.state.depth_write!=0;
        if(p.state.depth_function<0x200 || p.state.depth_function>0x207)
            throw FormatError("unsupported retail forward depth comparison");
        depth.depthCompareOp=VkCompareOp(p.state.depth_function-0x200);depth.stencilTestEnable=p.pstencil_mask;
        depth.front=depth.back={VK_STENCIL_OP_KEEP,VK_STENCIL_OP_KEEP,VK_STENCIL_OP_KEEP,VK_COMPARE_OP_EQUAL,255,0,128};
        VkPipelineColorBlendAttachmentState blend{};
        blend.blendEnable=p.blend!=0 && p.blend!=pstencil::light_utility_blend_2003 && !normal_producer && !normal_utility && !texture_accumulation;
        blend.colorBlendOp=blend.alphaBlendOp=p.blend==12?VK_BLEND_OP_MAX:VK_BLEND_OP_ADD;
        blend.srcColorBlendFactor=p.blend==9?VK_BLEND_FACTOR_DST_COLOR:p.blend==8?VK_BLEND_FACTOR_DST_ALPHA:p.blend==7?VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA:p.blend==6?VK_BLEND_FACTOR_DST_COLOR:(p.blend==1 || p.blend==source_alpha_add_blend)?VK_BLEND_FACTOR_SRC_ALPHA:VK_BLEND_FACTOR_ONE;
        blend.dstColorBlendFactor=p.blend==11?VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR:p.blend==9?VK_BLEND_FACTOR_ZERO:p.blend==10?VK_BLEND_FACTOR_ONE:p.blend==8?VK_BLEND_FACTOR_ONE:p.blend==7?VK_BLEND_FACTOR_DST_ALPHA:p.blend==6?VK_BLEND_FACTOR_SRC_COLOR:(p.blend==3 || p.blend==source_alpha_add_blend || p.blend==pstencil::dependent_light_blend_2003)?VK_BLEND_FACTOR_ONE:VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend.srcAlphaBlendFactor=p.blend==8?VK_BLEND_FACTOR_DST_ALPHA:p.blend==7?VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA:p.blend==6?VK_BLEND_FACTOR_DST_ALPHA:p.blend==source_alpha_add_blend?VK_BLEND_FACTOR_SRC_ALPHA:p.blend==5?VK_BLEND_FACTOR_ZERO:VK_BLEND_FACTOR_ONE;
        blend.dstAlphaBlendFactor=p.blend==11?VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA:p.blend==10?VK_BLEND_FACTOR_ZERO:p.blend==6?VK_BLEND_FACTOR_SRC_ALPHA:blend.dstColorBlendFactor;
        constexpr unsigned shifts[]{16,8,0,24};
        for(unsigned channel=0;channel<4;++channel)if((p.state.color_write>>shifts[channel])&1)blend.colorWriteMask|=1u<<channel;
        if(p.base_world) {
            blend.blendEnable=source_output_state[4]!=0;
            blend.srcColorBlendFactor=blend.srcAlphaBlendFactor=source_output_state[5]?VK_BLEND_FACTOR_ONE:VK_BLEND_FACTOR_ZERO;
            blend.dstColorBlendFactor=blend.dstAlphaBlendFactor=source_output_state[6]?VK_BLEND_FACTOR_ONE:VK_BLEND_FACTOR_ZERO;
            blend.colorBlendOp=blend.alphaBlendOp=VkBlendOp(source_output_state[7]-0x8006);
            blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
            depth.depthTestEnable=source_depth_mode!=0;depth.depthWriteEnable=source_depth_write!=0;
            depth.depthCompareOp=VkCompareOp(source_depth_function-0x200);raster.cullMode=VK_CULL_MODE_NONE;
        }
        VkPipelineColorBlendStateCreateInfo color{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        color.attachmentCount=1;color.pAttachments=&blend;
        const VkDynamicState states[]{VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR,VK_DYNAMIC_STATE_BLEND_CONSTANTS};
        VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount=3;dynamic.pDynamicStates=states;
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.stageCount=(p.emblem_w_depth || p.source_world_depth)?3:2;info.pStages=stages;info.pVertexInputState=&input;info.pInputAssemblyState=&assembly;
        info.pViewportState=&viewport;info.pRasterizationState=&raster;info.pMultisampleState=&samples;
        info.pDepthStencilState=&depth;info.pColorBlendState=&color;info.pDynamicState=&dynamic;
        info.layout=p.source_world_depth?source_world_depth_layout:pipeline_layout;
        if((normal_producer || normal_utility || p.blend==pstencil::light_utility_blend_2003) && !pstencil_render)
            throw FormatError("native pStencil pipeline lacks its admitted render target");
        info.renderPass=p.camouflage_alias?camouflage_alias_pass:normal_producer?pstencil_render->normal_pass():
            (p.blend==pstencil::light_utility_blend_2003 || normal_utility)?pstencil_render->utility_pass():render_pass;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&p.handle),"create native forward material pipeline");observe_pipeline(p.handle,info);
        try {
            raster.depthClampEnable=VK_TRUE;raster.cullMode=VK_CULL_MODE_NONE;
            check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&p.sky_handle),"create native sky material pipeline");observe_pipeline(p.sky_handle,info);
        }catch(...) {vkDestroyPipeline(device,p.handle,nullptr);p.handle=VK_NULL_HANDLE;throw;}
    }
    unsigned native_forward_pipeline(unsigned material,const MaterialUniform& uniform) {
        std::lock_guard guard(native_forward_pipeline_mutex);
        const auto base=forward_pipeline_indices.at(material);
        if(base==~0u)return base;
        const auto controls=combiner_controls(uniform.program);
        if(forward_pipelines.at(base).controls==controls)return base;
        const auto key=std::pair{base,controls};
        if(const auto found=native_forward_variants.find(key);found!=native_forward_variants.end())return found->second;
        if(forward_pipelines.size()>=65536)throw FormatError("native world pipeline variant count exceeds finite bound");
        auto candidate=forward_pipelines.at(base);candidate.handle=candidate.sky_handle=VK_NULL_HANDLE;candidate.controls=controls;
        candidate.depth_variants={~0u,~0u};
        make_native_forward_pipeline(candidate);
        const auto index=unsigned(forward_pipelines.size());
        forward_pipelines.push_back(candidate);native_forward_variants.emplace(key,index);return index;
    }
    unsigned source_depth_pipeline(unsigned base,bool model=false) {
        std::lock_guard guard(native_forward_pipeline_mutex);
        if(base==~0u || forward_pipelines.at(base).native_kernel==~0u)
            throw FormatError("source ordinary depth lacks its complete native pipeline identity");
        const auto cached=forward_pipelines[base].depth_variants[model];
        if(cached!=~0u)return cached;
        auto candidate=forward_pipelines.at(base);
        if(candidate.base_world || (candidate.extended_vertex_bank && !model) || !source_world_depth_cull_admitted(candidate.state.cull))
            throw FormatError("source ordinary depth cannot enter the procedural base-world raster override");
        if(candidate.blend==pstencil::normal_accumulation_blend_2003 ||
           candidate.blend==pstencil::normal_light_utility_blend_2003 || candidate.blend==pstencil::light_utility_blend_2003)
            throw FormatError("source ordinary depth cannot substitute a pStencil target program");
        candidate.handle=candidate.sky_handle=VK_NULL_HANDLE;
        candidate.source_world_depth=true;candidate.source_model_depth=model;candidate.emblem_w_depth=false;
        candidate.depth_variants={~0u,~0u};
        make_native_forward_pipeline(candidate);
        const auto index=unsigned(forward_pipelines.size());
        forward_pipelines.push_back(candidate);
        forward_pipelines[base].depth_variants[model]=index;
        return index;
    }
    void make_pipeline() {
        VkAttachmentDescription attachments[2]{};
        attachments[0].format = format;
        attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
        attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachments[0].finalLayout = scene_layout;
        attachments[1].format = depth_format;
        attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
        attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        // Retain the existing native frame initialization {depth1,stencil0}.
        // Original conditional stencil clears and per-draw writers are
        // separate source scheduling inputs; this is not that lifecycle.
        attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        const VkAttachmentReference color{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        const VkAttachmentReference depth_reference{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &color;
        subpass.pDepthStencilAttachment = &depth_reference;
        const auto pass_dependencies=detail::scene_pass_dependencies();
        VkRenderPassCreateInfo render{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        render.attachmentCount = 2;
        render.pAttachments = attachments;
        render.subpassCount = 1;
        render.pSubpasses = &subpass;
        render.dependencyCount = unsigned(pass_dependencies.size());
        render.pDependencies = pass_dependencies.data();
        check(vkCreateRenderPass(device, &render, nullptr, &render_pass), "create render pass");
        auto loaded=std::array{attachments[0],attachments[1]};
        loaded[0].loadOp=loaded[1].loadOp=VK_ATTACHMENT_LOAD_OP_LOAD;
        loaded[1].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_LOAD;
        loaded[0].initialLayout=scene_layout;
        loaded[1].initialLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        auto continuation=render;continuation.pAttachments=loaded.data();
        if(temporal_upscaler) {
            auto ui_attachments=std::array{loaded[0],attachments[1]};
            auto ui_render=render;ui_render.pAttachments=ui_attachments.data();
            check(vkCreateRenderPass(device,&ui_render,nullptr,&native_ui_pass),"create native interface pass");
        }
        check(vkCreateRenderPass(device,&continuation,nullptr,&continuation_pass),"create fog continuation pass");
#if defined(HALO2_NATIVE_PROJECTED_DEPTH_QUAD) && defined(HALO2_MENU_WORLD_NATIVE_AVAILABLE)
        if(projected_depth_quad_enabled && depth_format==VK_FORMAT_D24_UNORM_S8_UINT) {
            auto read_only_attachments=loaded;
            auto &retained=read_only_attachments[1];
            retained.storeOp=retained.stencilStoreOp=VK_ATTACHMENT_STORE_OP_NONE;
            retained.initialLayout=retained.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
            const VkAttachmentReference read_only_depth{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
            auto read_only_subpass=subpass;read_only_subpass.pDepthStencilAttachment=&read_only_depth;
            auto read_only=continuation;read_only.pAttachments=read_only_attachments.data();
            read_only.pSubpasses=&read_only_subpass;
            check(vkCreateRenderPass(device,&read_only,nullptr,&projected_depth_read_pass),"create projected read-only depth pass");
        }
#endif
        if(std::any_of(forward_pipelines.begin(),forward_pipelines.end(),[](const auto &p){return p.camouflage_alias;})) {
            auto alias_attachments=loaded;
            alias_attachments[0].format=VK_FORMAT_R8G8B8A8_UNORM;
            alias_attachments[0].initialLayout=alias_attachments[0].finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            auto alias=continuation;alias.pAttachments=alias_attachments.data();
            check(vkCreateRenderPass(device,&alias,nullptr,&camouflage_alias_pass),"create camouflage depth-color alias pass");
        }
        if(!shadow_materials.empty() || !raw_shadow_materials.empty()) {
            shadow_render=std::make_unique<SourceShadowRender>(SourceShadowRenderContext{
                device,physical,extent,continuation_pass,shader_directory});
        }
        if(!shadow_materials.empty()) {
            shadow_storage=std::make_unique<SourceShadowDrawStorage>(SourceShadowDrawStorageContext{
                device,physical,texture_layout,pipeline_layout,shadow_render->generation_pass(),
                continuation_pass,shader_directory,sizeof(MaterialUniform)});
        }
        if(std::any_of(scope_materials.begin(),scope_materials.end(),[](bool value){return value;})) {
            if(!can_capture)throw FormatError("original scope copy requires a readable scene target");
            scope_render=std::make_unique<ScopeRender>(ScopeRenderContext{
                device,physical,extent,format,continuation_pass,shader_directory,scene_layout});
        }
        VkSubpassDescription fog_subpass{};fog_subpass.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
        fog_subpass.colorAttachmentCount=1;fog_subpass.pColorAttachments=&color;
        auto fog_render=render;fog_render.attachmentCount=1;fog_render.pAttachments=loaded.data();
        fog_render.pSubpasses=&fog_subpass;
        check(vkCreateRenderPass(device,&fog_render,nullptr,&fog_pass),"create fog composite pass");
        auto patchy_attachment=attachments[0];
        patchy_attachment.format=VK_FORMAT_R8G8B8A8_UNORM;
        patchy_attachment.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
        patchy_attachment.finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        auto patchy_render=fog_render;patchy_render.pAttachments=&patchy_attachment;
        check(vkCreateRenderPass(device,&patchy_render,nullptr,&patchy_pass),"create patchy noise pass");
        // 1D770's retail target19 is320x240. Native aspect extension adds
        // samples outside the centered raster instead of stretching those
        // samples across a wider or taller frame. Retail4:3 stays320x240.
        const auto haze_raster=frontend_post_raster(extent.width,extent.height,320,240);
        patchy_extent={haze_raster.width,haze_raster.height};
        VkImageCreateInfo patchy_image_info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        patchy_image_info.imageType=VK_IMAGE_TYPE_2D;patchy_image_info.format=patchy_attachment.format;
        patchy_image_info.extent={patchy_extent.width,patchy_extent.height,1};
        patchy_image_info.mipLevels=patchy_image_info.arrayLayers=1;
        patchy_image_info.samples=VK_SAMPLE_COUNT_1_BIT;patchy_image_info.tiling=VK_IMAGE_TILING_OPTIMAL;
        patchy_image_info.usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
        check(vkCreateImage(device,&patchy_image_info,nullptr,&patchy_target.image),"create patchy noise target");
        VkMemoryRequirements patchy_requirements{};vkGetImageMemoryRequirements(device,patchy_target.image,&patchy_requirements);
        VkMemoryAllocateInfo patchy_allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        patchy_allocation.allocationSize=patchy_requirements.size;
        patchy_allocation.memoryTypeIndex=memory_type(patchy_requirements.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device,&patchy_allocation,nullptr,&patchy_target.memory),"allocate patchy noise target");
        check(vkBindImageMemory(device,patchy_target.image,patchy_target.memory,0),"bind patchy noise target");
        VkImageViewCreateInfo patchy_view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        patchy_view.image=patchy_target.image;patchy_view.viewType=VK_IMAGE_VIEW_TYPE_2D;patchy_view.format=patchy_attachment.format;
        patchy_view.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        check(vkCreateImageView(device,&patchy_view,nullptr,&patchy_target.view),"create patchy noise target view");
        VkFramebufferCreateInfo patchy_fb{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        patchy_fb.renderPass=patchy_pass;patchy_fb.attachmentCount=1;patchy_fb.pAttachments=&patchy_target.view;
        patchy_fb.width=patchy_extent.width;patchy_fb.height=patchy_extent.height;patchy_fb.layers=1;
        check(vkCreateFramebuffer(device,&patchy_fb,nullptr,&patchy_framebuffer),"create patchy noise framebuffer");
        patchy_image(1,2,patchy_target.view,fog_gradient_sampler);
        // Retail ping-pong targets 7/8 are fixed 160x120 images (1D770).
        const auto bloom_raster=frontend_post_raster(extent.width,extent.height,active_detail?80:160,active_detail?60:120);
        bloom_extent={bloom_raster.width,bloom_raster.height};
        make_post_image(bloom_scene,extent,format,VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        for(unsigned i=0;i<2;++i) {
            make_post_image(bloom_targets[i],bloom_extent,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
            auto fb=patchy_fb;fb.pAttachments=&bloom_targets[i].view;fb.width=bloom_extent.width;fb.height=bloom_extent.height;
            check(vkCreateFramebuffer(device,&fb,nullptr,&bloom_framebuffers[i]),"create bloom framebuffer");
        }
        for(unsigned i=0;i<bloom_descriptors.size();++i) {
            const auto view=i && i<6?bloom_targets[(i-1)%2].view:bloom_scene.view;
            const VkDescriptorImageInfo image{fog_gradient_sampler,view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet=bloom_descriptors[i];write.dstBinding=0;write.descriptorCount=1;
            write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
            {vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
        }
        if(!pstencil_environment_companion_slots.empty() ||
           std::any_of(camouflage_group_materials.begin(),camouflage_group_materials.end(),[](bool present){return present;}) ||
           std::any_of(accumulation_materials.begin(),accumulation_materials.end(),[](bool present){return present;})) {
            auto accumulation_attachments=std::array{attachments[0],attachments[1]};
            accumulation_attachments[0].finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            auto target_pass=render;target_pass.pAttachments=accumulation_attachments.data();
            check(vkCreateRenderPass(device,&target_pass,nullptr,&accumulation_pass),"create base accumulation pass");
            // The full-surface W-depth path has already initialized the shared
            // depth/stencil in the main pass. Target 1 clears only color here;
            // first person also retains that view's accumulated color. These
            // compatible passes do not change legacy/clipped initialization.
            auto world_accumulation_attachments=accumulation_attachments;
            world_accumulation_attachments[1]=loaded[1];
            target_pass.pAttachments=world_accumulation_attachments.data();
            check(vkCreateRenderPass(device,&target_pass,nullptr,&world_accumulation_pass),"create retained world accumulation pass");
            auto foreground_accumulation_attachments=world_accumulation_attachments;
            foreground_accumulation_attachments[0].loadOp=VK_ATTACHMENT_LOAD_OP_LOAD;
            foreground_accumulation_attachments[0].initialLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            target_pass.pAttachments=foreground_accumulation_attachments.data();
            check(vkCreateRenderPass(device,&target_pass,nullptr,&foreground_accumulation_pass),"create retained foreground accumulation pass");
            VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
            image.imageType=VK_IMAGE_TYPE_2D;image.format=format;
            image.extent={extent.width,extent.height,1};image.mipLevels=image.arrayLayers=1;
            image.samples=VK_SAMPLE_COUNT_1_BIT;image.tiling=VK_IMAGE_TILING_OPTIMAL;
            image.usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
            check(vkCreateImage(device,&image,nullptr,&accumulation_image),"create base accumulation image");
            VkMemoryRequirements requirements;vkGetImageMemoryRequirements(device,accumulation_image,&requirements);
            VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
            allocation.allocationSize=requirements.size;
            allocation.memoryTypeIndex=memory_type(requirements.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            check(vkAllocateMemory(device,&allocation,nullptr,&accumulation_memory),"allocate base accumulation image");
            check(vkBindImageMemory(device,accumulation_image,accumulation_memory,0),"bind base accumulation image");
            VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
            view.image=accumulation_image;view.viewType=VK_IMAGE_VIEW_TYPE_2D;view.format=format;
        view.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            check(vkCreateImageView(device,&view,nullptr,&accumulation_view),"create base accumulation view");
            if(capture_bsp_draw_bindings) {
                RendererObservedImageBinding image;image.image=observed_handle(accumulation_image);image.view=observed_handle(accumulation_view);
                image.width=extent.width;image.height=extent.height;image.layers=1;image.mip_count=1;image.format=format;image.image_owner_known=true;
                observed_image_views[image.view]=image;
            }
            VkImageView target_views[]{accumulation_view,depth_attachment_view};
            VkFramebufferCreateInfo framebuffer{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            framebuffer.renderPass=accumulation_pass;framebuffer.attachmentCount=2;framebuffer.pAttachments=target_views;
            framebuffer.width=extent.width;framebuffer.height=extent.height;framebuffer.layers=1;
            check(vkCreateFramebuffer(device,&framebuffer,nullptr,&accumulation_framebuffer),"create base accumulation framebuffer");
        }
        if(std::any_of(water_texture_bindings.begin(),water_texture_bindings.end(),[](const auto &b){return b[0]||b[1];})) {
            if(!can_capture)throw FormatError("water refraction requires a readable color surface");
            constexpr VkExtent2D water_extent{512,256}; // 1D770 targets 21/22.
            make_post_image(water_scene,extent,format,VK_IMAGE_USAGE_TRANSFER_DST_BIT);
            make_post_image(water_reflection,water_extent,format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
            make_post_image(water_refraction,water_extent,format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
            make_post_image(water_depth,water_extent,depth_format,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
            auto water_attachments=std::array{attachments[0],attachments[1]};
            water_attachments[0].finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            auto water_render=render;water_render.pAttachments=water_attachments.data();
            check(vkCreateRenderPass(device,&water_render,nullptr,&water_reflection_pass),"create water sky reflection pass");
            VkImageView reflection_views[]{water_reflection.view,water_depth.view};
            VkFramebufferCreateInfo fb{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            fb.renderPass=water_reflection_pass;fb.attachmentCount=2;fb.pAttachments=reflection_views;
            fb.width=water_extent.width;fb.height=water_extent.height;fb.layers=1;
            check(vkCreateFramebuffer(device,&fb,nullptr,&water_reflection_framebuffer),"create water reflection framebuffer");
            water_render.attachmentCount=1;water_render.pSubpasses=&fog_subpass;
            check(vkCreateRenderPass(device,&water_render,nullptr,&water_copy_pass),"create water color downsample pass");
            fb.renderPass=water_copy_pass;fb.attachmentCount=1;fb.pAttachments=&water_refraction.view;
            check(vkCreateFramebuffer(device,&fb,nullptr,&water_copy_framebuffer),"create water refraction framebuffer");
            const VkDescriptorImageInfo source{fog_gradient_sampler,water_scene.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.descriptorCount=1;
            write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&source;
            for(const auto descriptor:water_copy_descriptors)for(unsigned binding=0;binding<2;++binding) {
                write.dstSet=descriptor;write.dstBinding=binding;{vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);}
            }
        }
        if(std::any_of(pstencil_response_phases.begin(),pstencil_response_phases.end(),[](auto phase){return phase!=0;})) {
            if(depth_format!=VK_FORMAT_D24_UNORM_S8_UINT)
                throw FormatError("pStencil utility requires the native D24S8 depth/stencil");
            if(!pstencil_render)pstencil_render=std::make_unique<pstencil::Render>(pstencil::RenderContext{
                device,physical,extent,continuation_pass,depth,this->views,shader_directory});
        }
        rebind_render_target_descriptors();
        const std::array<std::uint32_t,60> fixed_world_program{};
        const std::string fixed_world_fragment(native_fragment_kernel_path("world-fixed",fixed_world_program));
        const auto vertex = shader("world.vert.spv"), fragment = shader(fixed_world_fragment.c_str());
        VkShaderModule vert{}, frag{};
        struct Modules { VkDevice device; VkShaderModule& a; VkShaderModule& b;
            ~Modules() { if (a) vkDestroyShaderModule(device, a, nullptr); if (b) vkDestroyShaderModule(device, b, nullptr); }
        } modules{device, vert, frag};
        VkShaderModuleCreateInfo module{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        module.codeSize = vertex.size() * 4;
        module.pCode = vertex.data();
        check(vkCreateShaderModule(device, &module, nullptr, &vert), "create vertex shader");observe_shader(vert,vertex);
        module.codeSize = fragment.size() * 4;
        module.pCode = fragment.data();
        check(vkCreateShaderModule(device, &module, nullptr, &frag), "create fragment shader");observe_shader(frag,fragment);
        VkPipelineShaderStageCreateInfo stages[3]{};
        stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vert, "main", nullptr};
        stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, frag, "main", nullptr};
        VkVertexInputBindingDescription binding{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription attributes[]{{0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)},
                                                      {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, color)},
                                                      {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)},
                                                      {3,0,VK_FORMAT_R32G32_SFLOAT,offsetof(Vertex,lightmap_uv)},
                                                      {4,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,normal)},
                                                      {5,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,tangent)},
                                                      {6,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,binormal)},
                                                      {7,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,incident)},
                                                      {8,0,VK_FORMAT_R32_UINT,offsetof(Vertex,lightmap)},
                                                      {11,0,VK_FORMAT_R32_UINT,offsetof(Vertex,source_stipple_level)},
                                                      {12,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(Vertex,source_local_position)},
                                                      {13,0,VK_FORMAT_R32_SFLOAT,offsetof(Vertex,source_color_alpha)},
                                                      {9,0,VK_FORMAT_R32_SFLOAT,offsetof(Vertex,prt_cluster)},
                                                      {10,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(Vertex,prt_weights)}};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        input.vertexBindingDescriptionCount = 1;
        input.pVertexBindingDescriptions = &binding;
        input.vertexAttributeDescriptionCount = 12;
        input.pVertexAttributeDescriptions = attributes;
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.lineWidth = 1;
        raster.depthBiasEnable=source_depth_bias!=0 && source_output_state[0]!=0;
        VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth_state{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth_state.depthTestEnable = source_depth_mode!=0;
        depth_state.depthWriteEnable = source_depth_write!=0;
        depth_state.depthCompareOp = VkCompareOp(source_depth_function-0x200);
        VkPipelineColorBlendAttachmentState blend{};
        blend.blendEnable=source_output_state[4]!=0;
        // The cold native interface admits ONE, ZERO and FUNC_ADD only.
        blend.srcColorBlendFactor=blend.srcAlphaBlendFactor=source_output_state[5]?VK_BLEND_FACTOR_ONE:VK_BLEND_FACTOR_ZERO;
        blend.dstColorBlendFactor=blend.dstAlphaBlendFactor=source_output_state[6]?VK_BLEND_FACTOR_ONE:VK_BLEND_FACTOR_ZERO;
        blend.colorBlendOp=blend.alphaBlendOp=VkBlendOp(source_output_state[7]-0x8006);
        blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo color_state{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        color_state.attachmentCount = 1;
        color_state.pAttachments = &blend;
        VkDynamicState dynamic_states[]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,VK_DYNAMIC_STATE_BLEND_CONSTANTS};
        VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount = 3;
        dynamic.pDynamicStates = dynamic_states;
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &samples;
        info.pDepthStencilState = &depth_state;
        info.pColorBlendState = &color_state;
        info.pDynamicState = &dynamic;
        info.layout = pipeline_layout;
        info.renderPass = render_pass;
        check(vkCreateGraphicsPipelines(device, pipeline_cache->get(), 1, &info, nullptr, &pipeline), "create world pipeline");observe_pipeline(pipeline,info);
        // Retail 4C690 enables NV097 ZCLAMP_EN=CLAMP and overrides sky
        // culling to NONE, then restores both states before world geometry.
        raster.depthClampEnable=VK_TRUE;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&sky_pipeline),"create original sky pipeline");observe_pipeline(sky_pipeline,info);
        raster.depthClampEnable=VK_FALSE;
        depth_state.depthWriteEnable=VK_FALSE;
        blend.blendEnable=VK_TRUE;blend.colorBlendOp=blend.alphaBlendOp=VK_BLEND_OP_ADD;
        for(auto& p:forward_pipelines)make_native_forward_pipeline(p);
        info.flags=0;
        stages[1].pSpecializationInfo=nullptr;
        info.renderPass=render_pass;
        stages[1].module=frag;
        info.stageCount=2;
        stages[0].module=vert;
        input.vertexAttributeDescriptionCount=12;
        raster.cullMode=VK_CULL_MODE_NONE;
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
        vkDestroyShaderModule(device, vert, nullptr); vert = VK_NULL_HANDLE;
        vkDestroyShaderModule(device, frag, nullptr); frag = VK_NULL_HANDLE;
        if(light_volume_materials) {
        const auto volume_program=light_volume_program();
        const std::string volume_path(native_fragment_kernel_path("light-volume",volume_program.words));
        const auto volume_vertex=shader("light_volume.vert.spv"),volume_fragment=shader(volume_path.c_str());
        module.codeSize=volume_vertex.size()*4;module.pCode=volume_vertex.data();
        check(vkCreateShaderModule(device,&module,nullptr,&vert),"create light-volume vertex shader");
        module.codeSize=volume_fragment.size()*4;module.pCode=volume_fragment.data();
        check(vkCreateShaderModule(device,&module,nullptr,&frag),"create light-volume fragment shader");
        stages[0].module=vert;stages[1].module=frag;
        depth_state.stencilTestEnable=VK_FALSE;
        const VkVertexInputBindingDescription volume_binding{0,sizeof(LightVolumeVertex),VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription volume_attributes[]{
            {0,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(LightVolumeVertex,screen)},
            {1,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(LightVolumeVertex,color)},
            {2,0,VK_FORMAT_R32G32_SFLOAT,offsetof(LightVolumeVertex,uv)}};
        input.vertexBindingDescriptionCount=1;input.pVertexBindingDescriptions=&volume_binding;
        input.vertexAttributeDescriptionCount=3;input.pVertexAttributeDescriptions=volume_attributes;
        depth_state.depthTestEnable=VK_TRUE;depth_state.depthWriteEnable=VK_FALSE;
        depth_state.depthCompareOp=VK_COMPARE_OP_LESS_OR_EQUAL;
        blend.blendEnable=VK_TRUE;blend.srcColorBlendFactor=VK_BLEND_FACTOR_ONE;
        blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;blend.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&light_volume_pipeline),"create light-volume pipeline");
        input.pVertexBindingDescriptions=&binding;input.pVertexAttributeDescriptions=attributes;
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
        vkDestroyShaderModule(device,vert,nullptr);vert=VK_NULL_HANDLE;
        vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
        }
        const auto overlay_vertex = shader("overlay.vert.spv"), overlay_fragment = shader("overlay.frag.spv");
        module.codeSize = overlay_vertex.size() * 4; module.pCode = overlay_vertex.data();
        check(vkCreateShaderModule(device, &module, nullptr, &vert), "create overlay vertex shader");
        module.codeSize = overlay_fragment.size() * 4; module.pCode = overlay_fragment.data();
        check(vkCreateShaderModule(device, &module, nullptr, &frag), "create overlay fragment shader");
        stages[0].module = vert; stages[1].module = frag;
        input.vertexBindingDescriptionCount = input.vertexAttributeDescriptionCount = 0;
        input.pVertexBindingDescriptions = nullptr; input.pVertexAttributeDescriptions = nullptr;
        depth_state.depthTestEnable = depth_state.depthWriteEnable = VK_FALSE;
        blend.blendEnable = VK_TRUE;
        blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend.colorBlendOp = VK_BLEND_OP_ADD;
        blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        blend.alphaBlendOp = VK_BLEND_OP_ADD;
        info.layout = overlay_layout;
        check(vkCreateGraphicsPipelines(device, pipeline_cache->get(), 1, &info, nullptr, &overlay), "create overlay pipeline");
        // 44370 layer6 and3C3B0's no-layer6 branch clear alpha alone.
        // A masked fixed GPU draw implements that clear without touching RGB,
        // shared depth or stencil; Vulkan attachment clears have no channel mask.
        const auto saved_water_blend=blend;
        const auto saved_water_depth=depth_state;
        const auto saved_water_raster=raster;
        blend.blendEnable=VK_FALSE;blend.colorWriteMask=VK_COLOR_COMPONENT_A_BIT;
        depth_state.depthTestEnable=depth_state.depthWriteEnable=depth_state.stencilTestEnable=VK_FALSE;
        depth_state.depthBoundsTestEnable=VK_FALSE;raster.cullMode=VK_CULL_MODE_NONE;
        raster.depthBiasEnable=raster.rasterizerDiscardEnable=VK_FALSE;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&source_water_alpha_clear_pipeline),
            "create native water alpha-only clear pipeline");
        blend=saved_water_blend;depth_state=saved_water_depth;raster=saved_water_raster;
        // Original UI title and 147CDB tint draws preserve the lower scene's
        // alpha. The popup combiner consumes that alpha in its blur stages.
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&popup_tint_pipeline),"create original popup tint pipeline");
        // TU1.5 40880's LIGHTEN branch: quantized premultiplied RGB,
        // ONE/INVSRCALPHA, RGB writes only. It follows the player's HUD.
        blend.srcColorBlendFactor=VK_BLEND_FACTOR_ONE;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&player_flash_pipeline),"create original player flash pipeline");
        //409DE: the original DARKEN branch uses ONE/ONE/REVERSE_SUBTRACT.
        blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE;blend.colorBlendOp=VK_BLEND_OP_REVERSE_SUBTRACT;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&player_flash_darken_pipeline),"create original darken flash pipeline");
        //40B32: INVERT uses its literal native combiner, ONE_MINUS_DST_COLOR,
        //CONSTANT_COLOR and ADD. Overshield151540 requests this type5 branch.
        const auto invert_fragment=shader("player_flash_invert.frag.spv");
        vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
        module.codeSize=invert_fragment.size()*4;module.pCode=invert_fragment.data();
        check(vkCreateShaderModule(device,&module,nullptr,&frag),"create original invert flash shader");stages[1].module=frag;
        blend.srcColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
        blend.dstColorBlendFactor=VK_BLEND_FACTOR_CONSTANT_COLOR;blend.colorBlendOp=VK_BLEND_OP_ADD;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&player_flash_invert_pipeline),"create original invert flash pipeline");
        blend.srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA;
        blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
        vkDestroyShaderModule(device,vert,nullptr);vert=VK_NULL_HANDLE;
        vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
        const auto make_native_fragments=[&](std::string_view family,auto& pipelines) {
            for(const auto path:native_fragment_kernel_paths(family)) {
                const auto words=shader(std::string(path).c_str());
                module.codeSize=words.size()*4;module.pCode=words.data();
                check(vkCreateShaderModule(device,&module,nullptr,&frag),"create compiled native fragment shader");
                stages[1].module=frag;VkPipeline pipeline{};
                check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&pipeline),"create compiled native fragment pipeline");
                pipelines.emplace(path,pipeline);
                vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
            }
        };
        const auto fog_vertex=shader("fog.vert.spv");
        module.codeSize=fog_vertex.size()*4;module.pCode=fog_vertex.data();
        check(vkCreateShaderModule(device,&module,nullptr,&vert),"create fog vertex shader");
        stages[0].module=vert;
        blend.srcColorBlendFactor=VK_BLEND_FACTOR_ONE;
        blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_ZERO;
        blend.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        info.layout=fog_layout;info.renderPass=fog_pass;
        make_native_fragments("fog",fog_pipelines);
        if(water_copy_pass) {
            vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
            const auto copy=shader("water_copy.frag.spv");
            module.codeSize=copy.size()*4;module.pCode=copy.data();
            check(vkCreateShaderModule(device,&module,nullptr,&frag),"create water downsample shader");
            stages[1].module=frag;blend.blendEnable=VK_FALSE;info.renderPass=water_copy_pass;
            check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&water_copy_pipeline),"create original water downsample pipeline");
            blend.blendEnable=VK_TRUE;info.renderPass=fog_pass;
        }
        vkDestroyShaderModule(device,vert,nullptr);vert=VK_NULL_HANDLE;
        vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
        // Patchy and bloom lookups are relative to the active scene rectangle,
        // even when the presentation surface has black borders around it.
        const auto patchy_vertex=shader("patchy_noise.vert.spv");
        module.codeSize=patchy_vertex.size()*4;module.pCode=patchy_vertex.data();
        check(vkCreateShaderModule(device,&module,nullptr,&vert),"create original haze quad vertex shader");
        stages[0].module=vert;
        blend.blendEnable=VK_FALSE;
        info.layout=patchy_layout;info.renderPass=patchy_pass;
        make_native_fragments("patchy-noise",patchy_noise_pipelines);
        blend.blendEnable=VK_TRUE;info.renderPass=fog_pass;
        make_native_fragments("patchy-composite",patchy_composite_pipelines);
        vkDestroyShaderModule(device,vert,nullptr);vert=VK_NULL_HANDLE;
        const auto bloom_vertex=shader("bloom.vert.spv");
        module.codeSize=bloom_vertex.size()*4;module.pCode=bloom_vertex.data();
        check(vkCreateShaderModule(device,&module,nullptr,&vert),"create postprocess vertex shader");
        stages[0].module=vert;blend.blendEnable=VK_FALSE;
        info.layout=bloom_layout;info.renderPass=patchy_pass;
        make_native_fragments("bloom",bloom_filter_pipelines);
        blend.blendEnable=VK_TRUE;blend.srcColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
        blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE;blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
        blend.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE;info.renderPass=fog_pass;
        make_native_fragments("bloom",bloom_composite_pipelines);
        blend.blendEnable=VK_FALSE;
        make_native_fragments("bloom",scene_filter_pipelines);
        info.layout=overlay_layout;info.renderPass=render_pass;blend.blendEnable=VK_TRUE;
        blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend.srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA;
        blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;blend.dstAlphaBlendFactor=VK_BLEND_FACTOR_ZERO;
        vkDestroyShaderModule(device, vert, nullptr); vert = VK_NULL_HANDLE;
        vkDestroyShaderModule(device, frag, nullptr); frag = VK_NULL_HANDLE;
        const auto ui_vertex = shader("ui.vert.spv"), ui_fragment = shader("ui.frag.spv");
        module.codeSize = ui_vertex.size() * 4; module.pCode = ui_vertex.data();
        check(vkCreateShaderModule(device, &module, nullptr, &vert), "create UI vertex shader");
        module.codeSize = ui_fragment.size() * 4; module.pCode = ui_fragment.data();
        check(vkCreateShaderModule(device, &module, nullptr, &frag), "create UI fragment shader");
        stages[0].module = vert; stages[1].module = frag;
        input.vertexBindingDescriptionCount = 1; input.pVertexBindingDescriptions = &binding;
        input.vertexAttributeDescriptionCount = 3; input.pVertexAttributeDescriptions = attributes;
        info.layout = pipeline_layout;
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&ui_backdrop_pipeline),"create original lower UI channel pipeline");
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
        check(vkCreateGraphicsPipelines(device, pipeline_cache->get(), 1, &info, nullptr, &ui_pipeline), "create UI pipeline");
        vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
        const auto frame_fragment=shader("ui_frame.frag.spv");
        module.codeSize=frame_fragment.size()*4;module.pCode=frame_fragment.data();
        check(vkCreateShaderModule(device,&module,nullptr,&frag),"create frame boundary shader");
        stages[1].module=frag;info.layout=ui_frame_layout;
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&ui_frame_backdrop_pipeline),"create lower frame sampling pipeline");
        blend.colorWriteMask|=VK_COLOR_COMPONENT_A_BIT;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&ui_frame_pipeline),"create frame sampling pipeline");
        vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
        info.layout=pipeline_layout;
        for(unsigned material=0;material<hud_materials.size();++material)if(hud_materials[material]) {
            const auto path=native_fragment_kernel_path("hud",material_uniforms.at(material).program);
            if(hud_pipelines.contains(path))continue;
            const auto hud_fragment=shader(std::string(path).c_str());
            module.codeSize=hud_fragment.size()*4;module.pCode=hud_fragment.data();
            check(vkCreateShaderModule(device,&module,nullptr,&frag),"create native HUD fragment kernel");stages[1].module=frag;
            auto &variants=hud_pipelines[path];
            for(unsigned i=1;i<variants.size();++i){
                blend.srcColorBlendFactor=i==1?VK_BLEND_FACTOR_SRC_ALPHA:VK_BLEND_FACTOR_ONE;
                blend.dstColorBlendFactor=i==4?VK_BLEND_FACTOR_SRC_ALPHA:i==3?VK_BLEND_FACTOR_ONE:VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
                blend.srcAlphaBlendFactor=blend.srcColorBlendFactor;blend.dstAlphaBlendFactor=blend.dstColorBlendFactor;
                check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&variants[i]),"create compiled authored HUD blend pipeline");
            }
            vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
        }
        vkDestroyShaderModule(device,vert,nullptr);vert=VK_NULL_HANDLE;
        vkDestroyShaderModule(device,frag,nullptr);frag=VK_NULL_HANDLE;
        const auto loading_vertex=shader("vista_loading.vert.spv"),loading_fragment=shader("vista_loading.frag.spv");
        module.codeSize=loading_vertex.size()*4;module.pCode=loading_vertex.data();
        check(vkCreateShaderModule(device,&module,nullptr,&vert),"create original Vista loading vertex shader");
        module.codeSize=loading_fragment.size()*4;module.pCode=loading_fragment.data();
        check(vkCreateShaderModule(device,&module,nullptr,&frag),"create original Vista loading pixel shaders");
        stages[0].module=vert;stages[1].module=frag;info.layout=vista_loading_layout;
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT;
        for(unsigned i=0;i<vista_loading_pipelines.size();++i) {
            blend.srcColorBlendFactor=i==0?VK_BLEND_FACTOR_ONE:i==1?VK_BLEND_FACTOR_DST_COLOR:VK_BLEND_FACTOR_SRC_ALPHA;
            blend.dstColorBlendFactor=i==0?VK_BLEND_FACTOR_ONE:i==1?VK_BLEND_FACTOR_ZERO:VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            blend.srcAlphaBlendFactor=blend.srcColorBlendFactor;blend.dstAlphaBlendFactor=blend.dstColorBlendFactor;
            check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&info,nullptr,&vista_loading_pipelines[i]),"create original Vista loading blend pipeline");
        }
    }

    void update_material_constants(std::span<const Material> materials,
        std::optional<std::span<const unsigned>> active = {}) {
        if(materials.size()!=material_count) throw FormatError("animated material table size changed");

        auto update=[&](std::size_t i,const Material &m) {
            const auto kernel=native_world_kernel_indices[i];
            const auto* entry=kernel==~0u?nullptr:&generated_native_world_kernels::entries[kernel];
            if(entry && !native_kernel_matches(*entry,m))
                throw FormatError("Animated material changed its complete native world kernel identity");
            if(bool(m.vista_loading)!=bool(vista_loading_materials[i]))
                throw FormatError("animated draw changed its Vista loading category");
            if(m.vista_loading) {
                if(m.vista_loading->shader>3 || unsigned(m.vista_loading->blend)>2)
                    throw FormatError("unsupported Vista loading material program/blend");
                vista_loading_materials[i]=m.vista_loading;
            }
            // Combined LODs can leave their own constants unchanged while
            // their shared texture pass still needs a new player color bank.
            material_object_render_colors[i]=m.object_render_colors;
            if(!m.forward_pass)return;
            material_blend_colors[i]=m.forward_blend_color;
            if(bool(m.vertex_bank)!=extended_vertex_banks[i])
                throw FormatError("animated draw changed its source vertex-bank category");
            // An absent extended bank is the immutable zero bank established
            // at construction. Category changes were rejected above.
            if(m.vertex_bank) {
                const auto bank=source_vertex_bank(m);
                if(bank!=vertex_bank_uniforms[i]) {
                    vertex_bank_uniforms[i]=bank;
                    mark_vertex_bank_changed(i);
                }
            }
            if(wanted_frames[i]!=m.texture_frames) {
                wanted_frames[i]=m.texture_frames;
                if(!frame_dirty[i]){frame_dirty[i]=1;frame_dirty_materials.push_back(std::uint32_t(i));}
            }
            material_fragment_offsets[i]=m.forward_program.fragment_offsets;
            auto &u=material_uniforms[i];
            // native_kernel_matches just validated the packed declaration of
            // this material. Still check the resident uniform independently.
            if(entry && u.vertex_declaration!=entry->declaration)
                throw FormatError("animated draw changed its source vertex declaration");
            if(u.program==m.forward_program.words && shader_constants_equal(u.vertex_constants,m.program_constants[1]) &&
               shader_constants_equal(u.vertex_attributes,m.program_constants[0])) return;
            u.program=m.forward_program.words;
            u.vertex_constants=m.program_constants[1];u.vertex_attributes=m.program_constants[0];
            u.forward_transforms=m.forward_transforms;u.diffuse=m.forward_diffuse;u.specular=m.forward_specular;
            mark_material_changed(i);
        };
        const auto update_root=[&](std::size_t i) {
            const auto &m=materials[i];update(i,m);
            if(m.environment_pass)update(environment_materials[i],*m.environment_pass);
            for(std::size_t p=0;p<m.world_overlays_before.size();++p)
                update(world_before[i].at(p),*m.world_overlays_before[p]);
            for(std::size_t p=0;p<m.world_overlays_after.size();++p)
                update(world_after[i].at(p),*m.world_overlays_after[p]);
            for(std::size_t p=0;p<m.world_bloom_passes.size();++p)
                update(world_bloom[i].at(p),*m.world_bloom_passes[p]);
            if(m.planar_fog_pass)update(planar_materials[i],*m.planar_fog_pass);
            for(unsigned p=0;p<3;++p)if(m.world_planar_passes[p])
                update(world_planar_materials[i][p],*m.world_planar_passes[p]);
        };
        if(active) {
            unsigned previous{};bool first=true;
            for(const auto i:*active) {
                if(i>=materials.size() || (!first && i<=previous))
                    throw FormatError("active material roots must be ordered unique resident slots");
                update_root(i);previous=i;first=false;
            }
        } else for(std::size_t i=0;i<materials.size();++i)update_root(i);
    }
    void make_crt_pipeline() {
        if(crt_pipeline)return;
        if(!can_capture)throw FormatError("CRT filter requires a readable color target");
        const VkPushConstantRange constants{VK_SHADER_STAGE_FRAGMENT_BIT,0,4*sizeof(float)};
        VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        // Reuse the existing full-resolution scene copy and linear-clamp sampler.
        layout.setLayoutCount=1;layout.pSetLayouts=&bloom_texture_layout;
        layout.pushConstantRangeCount=1;layout.pPushConstantRanges=&constants;
        check(vkCreatePipelineLayout(device,&layout,nullptr,&crt_layout),"create CRT pipeline layout");
        struct Modules {
            VkDevice device;
            VkShaderModule vert{},frag{};
            ~Modules() {
                if(vert)vkDestroyShaderModule(device,vert,nullptr);
                if(frag)vkDestroyShaderModule(device,frag,nullptr);
            }
        } modules{device};
        const auto vertex=shader("bloom.vert.spv"),fragment=shader("crt_oled.frag.spv");
        VkShaderModuleCreateInfo module{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        module.codeSize=vertex.size()*4;module.pCode=vertex.data();
        check(vkCreateShaderModule(device,&module,nullptr,&modules.vert),"create CRT vertex shader");
        module.codeSize=fragment.size()*4;module.pCode=fragment.data();
        check(vkCreateShaderModule(device,&module,nullptr,&modules.frag),"create CRT fragment shader");
        const VkPipelineShaderStageCreateInfo stages[]{
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_VERTEX_BIT,modules.vert,"main",nullptr},
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_FRAGMENT_BIT,modules.frag,"main",nullptr}};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount=viewport.scissorCount=1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;raster.lineWidth=1;
        VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        samples.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo color{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        color.attachmentCount=1;color.pAttachments=&blend;
        const VkDynamicState states[]{VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount=2;dynamic.pDynamicStates=states;
        VkGraphicsPipelineCreateInfo pipeline{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pipeline.stageCount=2;pipeline.pStages=stages;pipeline.pVertexInputState=&input;
        pipeline.pInputAssemblyState=&assembly;pipeline.pViewportState=&viewport;
        pipeline.pRasterizationState=&raster;pipeline.pMultisampleState=&samples;
        pipeline.pColorBlendState=&color;pipeline.pDynamicState=&dynamic;
        pipeline.layout=crt_layout;pipeline.renderPass=fog_pass;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&pipeline,nullptr,&crt_pipeline),"create CRT filter pipeline");
    }
    void make_display_pipeline() {
        if(display_pipeline)return;
        if(!can_capture)throw FormatError("display correction filter requires a readable color target");
        const VkPushConstantRange constants{VK_SHADER_STAGE_FRAGMENT_BIT,0,4*sizeof(float)};
        VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        // Reuse the existing full-resolution scene copy and linear-clamp sampler.
        layout.setLayoutCount=1;layout.pSetLayouts=&bloom_texture_layout;
        layout.pushConstantRangeCount=1;layout.pPushConstantRanges=&constants;
        check(vkCreatePipelineLayout(device,&layout,nullptr,&display_layout),"create display correction pipeline layout");
        struct Modules {
            VkDevice device;
            VkShaderModule vert{},frag{};
            ~Modules() {
                if(vert)vkDestroyShaderModule(device,vert,nullptr);
                if(frag)vkDestroyShaderModule(device,frag,nullptr);
            }
        } modules{device};
        const auto vertex=shader("bloom.vert.spv"),fragment=shader("display.frag.spv");
        VkShaderModuleCreateInfo module{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        module.codeSize=vertex.size()*4;module.pCode=vertex.data();
        check(vkCreateShaderModule(device,&module,nullptr,&modules.vert),"create display correction vertex shader");
        module.codeSize=fragment.size()*4;module.pCode=fragment.data();
        check(vkCreateShaderModule(device,&module,nullptr,&modules.frag),"create display correction fragment shader");
        const VkPipelineShaderStageCreateInfo stages[]{
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_VERTEX_BIT,modules.vert,"main",nullptr},
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_FRAGMENT_BIT,modules.frag,"main",nullptr}};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount=viewport.scissorCount=1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;raster.lineWidth=1;
        VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        samples.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo color{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        color.attachmentCount=1;color.pAttachments=&blend;
        const VkDynamicState states[]{VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount=2;dynamic.pDynamicStates=states;
        VkGraphicsPipelineCreateInfo pipeline{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pipeline.stageCount=2;pipeline.pStages=stages;pipeline.pVertexInputState=&input;
        pipeline.pInputAssemblyState=&assembly;pipeline.pViewportState=&viewport;
        pipeline.pRasterizationState=&raster;pipeline.pMultisampleState=&samples;
        pipeline.pColorBlendState=&color;pipeline.pDynamicState=&dynamic;
        pipeline.layout=display_layout;pipeline.renderPass=fog_pass;
        check(vkCreateGraphicsPipelines(device,pipeline_cache->get(),1,&pipeline,nullptr,&display_pipeline),"create display correction filter pipeline");
    }
    void copy_scene_for_post(unsigned index,std::optional<VkRect2D> clip={}) {
        vkCmdEndRenderPass(command);
        std::array<VkImageMemoryBarrier,2> copy_barriers{};
        for(auto &b:copy_barriers) {
            b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        }
        auto &color=copy_barriers[0],&target=copy_barriers[1];
        color.image=images[index];color.oldLayout=scene_layout;
        color.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        color.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;color.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
        target.image=bloom_scene.image;
        target.oldLayout=bloom_scene_initialized?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED;
        target.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        target.srcAccessMask=bloom_scene_initialized?VK_ACCESS_SHADER_READ_BIT:0;target.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,2,copy_barriers.data());
        VkImageCopy region{};region.srcSubresource=region.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        if(clip) {
            region.srcOffset=region.dstOffset={clip->offset.x,clip->offset.y,0};
            region.extent={clip->extent.width,clip->extent.height,1};
        } else region.extent={extent.width,extent.height,1};
        vkCmdCopyImage(command,images[index],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            bloom_scene.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
        color.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;color.newLayout=scene_layout;
        color.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;color.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        target.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;target.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        target.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;target.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            0,0,nullptr,0,nullptr,2,copy_barriers.data());
        bloom_scene_initialized=true;
    }
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
    void prepare_native_world(MenuWorldNativeDraw &native,
        std::span<const MenuWorldNativeDrawInput> inputs,std::size_t &role_draws,
        const MenuWorldProjectedDepthSource *projected_depth=nullptr) {
        ++frame_timing.world_native_prepare_calls;
        using Clock=std::chrono::steady_clock;
        const auto begin=measure_frames?Clock::now():Clock::time_point{};
        const auto finish=[&] {
            if(measure_frames)frame_timing.world_native_prepare_ms+=
                std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        };
        try {
            if(projected_depth)native.prepare(inputs,*projected_depth);
            else native.prepare(inputs);
        }
        catch(...) { finish();throw; }
        finish();
        ++frame_timing.world_native_prepare_completed_calls;
        const auto draws=native.size();
        if(draws)++frame_timing.world_native_prepare_nonempty_calls;
        frame_timing.world_native_prepared_draws+=draws;role_draws+=draws;
    }
#endif
    std::span<const VkDescriptorSet> upload_source_world(SourceWorldDrawStorage &storage,
        std::vector<SourceWorldDrawUpload> inputs) {
        ++frame_timing.world_storage_upload_calls;
        using Clock=std::chrono::steady_clock;
        const auto begin=measure_frames?Clock::now():Clock::time_point{};
        const auto finish=[&] {
            if(measure_frames)frame_timing.world_storage_upload_ms+=
                std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        };
        std::span<const VkDescriptorSet> result;
        // Every queued upload vector has a single consumer. Rebind the
        // material span in place and keep each source uniform intact for
        // the later packet assembly. No upload owner leaves this call.
        std::vector<detail::NativeMaterialSlot> native_uniforms;native_uniforms.reserve(inputs.size());
        for(auto &input:inputs) {
            if(input.material_uniform.size()!=sizeof(MaterialUniform))
                throw FormatError("Native queued world upload has a different material ABI");
            const auto& gpu=native_uniforms.emplace_back().complete_bytes(
                input.material_uniform.first<sizeof(MaterialUniform)>(),[](MaterialUniform&){});
            input.material_uniform=std::as_bytes(std::span{&gpu,1});
        }
        try { result=storage.upload(inputs); }
        catch(...) { finish();throw; }
        finish();
        ++frame_timing.world_storage_upload_completed_calls;
        frame_timing.world_storage_uploaded_draws+=result.size();
        return result;
    }
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
    void ensure_light_shadow_targets(unsigned count) {
        if(!light_shadow_pass) {
            std::array<VkAttachmentDescription,2> attachments{};
            attachments[0].format=format;attachments[0].samples=VK_SAMPLE_COUNT_1_BIT;
            attachments[0].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachments[0].storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
            attachments[0].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;attachments[0].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
            attachments[0].initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;attachments[0].finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachments[1]=attachments[0];attachments[1].format=depth_format;
            attachments[1].storeOp=VK_ATTACHMENT_STORE_OP_STORE;attachments[1].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
            attachments[1].finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            const VkAttachmentReference color{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
                depth_reference{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
            VkSubpassDescription subpass{};subpass.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
            subpass.colorAttachmentCount=1;subpass.pColorAttachments=&color;subpass.pDepthStencilAttachment=&depth_reference;
            VkRenderPassCreateInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
            pass.attachmentCount=unsigned(attachments.size());pass.pAttachments=attachments.data();
            pass.subpassCount=1;pass.pSubpasses=&subpass;
            const auto dependencies=detail::scene_pass_dependencies();
            pass.dependencyCount=unsigned(dependencies.size());pass.pDependencies=dependencies.data();
            check(vkCreateRenderPass(device,&pass,nullptr,&light_shadow_pass),"create light shadow pass");
        }
        while(light_shadow_targets.size()<count) {
            LightShadowTarget target;
            const auto create=[&](VkFormat image_format,VkImageUsageFlags usage,VkImage &image,VkDeviceMemory &memory) {
                VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
                info.imageType=VK_IMAGE_TYPE_2D;info.format=image_format;
                info.extent={light_shadow_size,light_shadow_size,1};info.mipLevels=info.arrayLayers=1;
                info.samples=VK_SAMPLE_COUNT_1_BIT;info.tiling=VK_IMAGE_TILING_OPTIMAL;info.usage=usage;
                check(vkCreateImage(device,&info,nullptr,&image),"create light shadow image");
                VkMemoryRequirements requirements;vkGetImageMemoryRequirements(device,image,&requirements);
                VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
                allocation.allocationSize=requirements.size;
                allocation.memoryTypeIndex=memory_type(requirements.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
                check(vkAllocateMemory(device,&allocation,nullptr,&memory),"allocate light shadow image");
                check(vkBindImageMemory(device,image,memory,0),"bind light shadow image");
            };
            const auto view=[&](VkImage image,VkFormat image_format,VkImageAspectFlags aspect,VkImageView &result) {
                VkImageViewCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
                info.image=image;info.viewType=VK_IMAGE_VIEW_TYPE_2D;info.format=image_format;
                info.subresourceRange={aspect,0,1,0,1};
                check(vkCreateImageView(device,&info,nullptr,&result),"create light shadow view");
            };
            create(format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,target.color,target.color_memory);
            create(depth_format,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,target.depth,target.depth_memory);
            view(target.color,format,VK_IMAGE_ASPECT_COLOR_BIT,target.color_view);
            const bool stencil=depth_format==VK_FORMAT_D24_UNORM_S8_UINT || depth_format==VK_FORMAT_D32_SFLOAT_S8_UINT;
            view(target.depth,depth_format,VK_IMAGE_ASPECT_DEPTH_BIT|(stencil?VK_IMAGE_ASPECT_STENCIL_BIT:VkImageAspectFlags{}),target.attachment_view);
            view(target.depth,depth_format,VK_IMAGE_ASPECT_DEPTH_BIT,target.sample_view);
            const VkImageView views[]{target.color_view,target.attachment_view};
            VkFramebufferCreateInfo framebuffer{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            framebuffer.renderPass=light_shadow_pass;framebuffer.attachmentCount=2;framebuffer.pAttachments=views;
            framebuffer.width=framebuffer.height=light_shadow_size;framebuffer.layers=1;
            check(vkCreateFramebuffer(device,&framebuffer,nullptr,&target.framebuffer),"create light shadow framebuffer");
            light_shadow_targets.push_back(target);
        }
    }
    void destroy_light_shadow_targets() {
        for(const auto &target:light_shadow_targets) {
            if(target.framebuffer)vkDestroyFramebuffer(device,target.framebuffer,nullptr);
            for(const auto view:{target.color_view,target.attachment_view,target.sample_view})if(view)vkDestroyImageView(device,view,nullptr);
            for(const auto image:{target.color,target.depth})if(image)vkDestroyImage(device,image,nullptr);
            for(const auto memory:{target.color_memory,target.depth_memory})if(memory)vkFreeMemory(device,memory,nullptr);
        }
        light_shadow_targets.clear();
        if(light_shadow_pass)vkDestroyRenderPass(device,light_shadow_pass,nullptr);
        light_shadow_pass=VK_NULL_HANDLE;
    }
    void record_native_world(const MenuWorldNativeDraw &native,VkCommandBuffer buffer,std::size_t index) {
        native.record(buffer,index);
        ++frame_timing.world_native_record_calls;
    }
    static DrawKey draw_key(const Draw &draw) {
        return {draw.material,draw.lightmap,draw.cluster,draw.source_section,draw.source_part};
    }
    MenuWorldDrawMap prepare_menu_world(const MainmenuWorldDraw *world,
        const Camera &camera,const VkViewport &viewport,bool title_scene,
        std::span<const ModelView> views) {
        MenuWorldDrawMap selected;
        // Retire the previous per-frame descriptors/UBOs only after draw's
        // fence wait. A wider frame needs its own source visibility producer.
        if(menu_world_native)prepare_native_world(*menu_world_native,{},frame_timing.world_native_title_prepared_draws);
        if(!world || !title_scene || extent.width*3ull!=extent.height*4ull ||
            extent.width>4095 || extent.height>4095 ||
            std::any_of(views.begin(),views.end(),[](const auto &view){return view.full_surface;}))return selected;
        const auto &enabled=source_world_device;
        if(enabled.instance_api_version<VK_API_VERSION_1_3 ||
            enabled.physical_api_version<VK_API_VERSION_1_3 ||
            !enabled.geometry_shader_enabled || !enabled.geometry_point_size_enabled ||
            !enabled.depth_clamp_enabled || !enabled.demote_to_helper_enabled ||
            depth_format!=VK_FORMAT_D24_UNORM_S8_UINT)return selected;
        if(world->materials.size()!=material_count)
            throw FormatError("mainmenu raw animated material bank differs from resident GPU roots");
        MenuWorldSourceConstants constants;
        for(auto &row:constants)row.fill(std::numeric_limits<float>::quiet_NaN());
        const auto view=source_view_shader_bank(world->frame.render_camera,1024.f,camera.position,
            full_surface_viewport({0,0,640,480,1,false,false,0},extent.width,extent.height),false);
        std::copy(view.begin(),view.end(),constants.begin());
        const auto forward=camera.oriented?camera.forward:direction(camera.yaw,camera.pitch);
        const auto fog=bsp_fog_constants(world->frame.fog,camera.position,forward);
        std::copy(fog.begin(),fog.end(),constants.begin()+12);
        const auto frame=world->source.prepare(world->frame,world->materials,constants);
        MenuWorldRasterContext raster;
        raster.viewport_reset({extent.width,extent.height});raster.game_initialize_offset();
        const auto clip=menu_world_depth_clip_planes({.015625f,1024.f,
            MenuWorldDepthBoundary::none,0,false});
        const std::array<float,4> clip_range{0,16777215.f,clip.minimum_w,clip.maximum_w};
        const MenuWorldFragmentSamplerLimits limits{enabled.maximum_lod_bias,
            enabled.maximum_anisotropy,enabled.anisotropy_enabled,enabled.custom_border_colors_enabled};
        std::map<DrawKey,const Draw *> physical_draws;
        for(const auto &draw:draws)if(!physical_draws.emplace(draw_key(draw),&draw).second)
            throw FormatError("duplicate complete title-world physical draw key");
        std::vector<MenuWorldNativeDrawInput> inputs;
        std::vector<unsigned> input_slots;
        std::map<std::string,std::size_t> rejected;
        for(const auto &[reason,count]:frame.rejected)
            rejected[std::string(mainmenu_world_source_reject_name(reason))]+=count;
        const auto packet=[&](const MenuWorldSourceBinding &binding,const Material &material,
            unsigned slot,unsigned lightmap,MenuWorldRasterLayer layer,int geometry) {
            raster.layer_begin(layer);
            raster.entry_begin({menu_world_bsp_entry_stencil_marked(world->frame.admission,geometry),false,false});
            const auto state=raster.snapshot({MenuWorldRasterPrimitive::ordinary_triangles,
                MenuWorldRasterPolygon::fill,std::array<std::int32_t,2>{1,1},true});
            raster.entry_end();
            MenuWorldNativePacketInput input{binding,generated_menu_world_vertex_catalog::entries,
                material_uniforms.at(slot)};
            input.fragment_offsets=material_fragment_offsets.at(slot);
            input.forward=material.forward_raster;input.forward_blend=material.forward_blend;
            input.texture_states=stage_sampler_states.at(slot);input.sampler_limits=limits;
            input.raster=state;input.clip_range=clip_range;input.fog_parameters={1,1};
            input.surface_size={viewport.width,viewport.height};
            input.demote_to_helper_enabled=enabled.demote_to_helper_enabled;
            input.material_set=geometry_descriptor(slot,lightmap);input.material_offset=0;
            const GpuTexture *stages[]{&textures.at(slot),&detail_textures.at(slot),
                &bump_textures.at(slot),baked_materials.at(slot)?
                    &lightmap_textures.at(lightmap):&auxiliary_textures.at(slot)};
            for(unsigned stage=0;stage<4;++stage) {
                const auto &animated=animated_textures.at(slot)[stage];
                if(!animated.empty())stages[stage]=&animated.at(bound_frames.at(slot)[stage]);
                const auto &image=*stages[stage];
                const auto mode=(input.material.program[54]>>(5*stage))&31u;
                if(image.source_image && image.source_shape.format==11 && !image.depth &&
                    ((mode==1 && image.view && image.source_shape.layers==1) ||
                     (mode==3 && image.cube_view && image.source_shape.layers==6)))
                    input.images[stage]=&image.source_shape;
            }
            return menu_world_native_packet(input);
        };
        for(const auto &candidate:frame.candidates) {
            const auto &key=candidate.original;
            const DrawKey identity{candidate.selected_material,key.lightmap,key.geometry,key.section,key.part};
            // Until selected LOD bindings are also applied to the packed
            // title token, preserve its complete base/fog pair as fallback.
            if(candidate.selected_material!=key.material) {++rejected["packed_lod_binding"];continue;}
            const auto found=physical_draws.find(identity);
            const auto &part=world->resident.parts().at(candidate.catalogue_index);
            if(found==physical_draws.end() || found->second->first!=part.first || found->second->count!=part.count) {
                ++rejected["packed_physical_range"];continue;
            }
            const auto &material=world->materials[candidate.selected_material];
            if(after_fog[candidate.selected_material] || water_materials[candidate.selected_material] ||
                environment_materials[candidate.selected_material]!=~0u ||
                !world_before[candidate.selected_material].empty() || !world_after[candidate.selected_material].empty()) {
                ++rejected["additional_material_passes"];continue;
            }
            try {
                if(selected.contains(identity))
                    throw FormatError("raw title ranges collide with an admitted complete draw key");
                // Validate the complete source-ordered range list before
                // claiming its packed whole-part base/fog fallback. A failure
                // in any partner leaves no orphan input or partial claim.
                std::vector<MenuWorldNativeDrawInput> candidate_inputs;
                std::vector<unsigned> candidate_slots;
                std::vector<MenuWorldDrawPair> pairs;
                pairs.reserve(candidate.ranges.size());
                for(const auto &range:candidate.ranges) {
                    auto base=packet(range.base,material,candidate.selected_material,key.lightmap,
                        MenuWorldRasterLayer::base_3,key.geometry);
                    std::optional<MenuWorldNativeDrawInput> fog_packet;
                    unsigned fog_slot=~0u;
                    if(range.fog) {
                        const auto &child=*range.fog;
                        const auto slot=material.world_planar_passes[child.implementation]?
                            world_planar_materials[candidate.selected_material][child.implementation]:
                            planar_materials[candidate.selected_material];
                        if(slot==~0u)throw FormatError("source-selected planar fog has no resident descriptor");
                        fog_slot=slot;
                        fog_packet=packet(child.binding,*child.material,slot,0,
                            MenuWorldRasterLayer::planar_fog_16,key.geometry);
                    }
                    const auto base_index=inputs.size()+candidate_inputs.size();
                    candidate_inputs.push_back(std::move(base));
                    candidate_slots.push_back(candidate.selected_material);
                    std::optional<std::size_t> fog_index;
                    if(fog_packet) {
                        fog_index=inputs.size()+candidate_inputs.size();
                        candidate_inputs.push_back(std::move(*fog_packet));
                        candidate_slots.push_back(fog_slot);
                    }
                    pairs.emplace_back(base_index,fog_index);
                }
                for(auto &input:candidate_inputs)inputs.push_back(std::move(input));
                input_slots.insert(input_slots.end(),candidate_slots.begin(),candidate_slots.end());
                // Empty is a successful complete source claim: suppress both
                // packed fallbacks without preparing or recording GPU draws.
                selected.emplace(identity,std::move(pairs));
            } catch(const FormatError &error) {++rejected[error.what()];}
        }
        try {
            if(!menu_world_native && !inputs.empty())menu_world_native=std::make_unique<MenuWorldNativeDraw>(
                MenuWorldNativeDrawContext{device,physical,render_pass,texture_layout,
                    enabled.instance_api_version,enabled.geometry_shader_enabled,
                    enabled.geometry_point_size_enabled,enabled.depth_clamp_enabled,enabled.demote_to_helper_enabled,shader_directory});
            if(menu_world_native)prepare_native_world(*menu_world_native,inputs,frame_timing.world_native_title_prepared_draws);
        } catch(const FormatError &error) {
            // Storage/pipeline admission is also atomic. A failed preparation
            // invalidates the service's frame, so retain every whole CPU pair.
            ++rejected[error.what()];
            selected.clear();inputs.clear();input_slots.clear();
        }
        if(!menu_world_reported) {
            // Diagnostic export of actual live inputs, never an admission
            // selector or a source of rendering constants.
            if(const auto *directory=std::getenv("HALO2_MENU_WORLD_TRACE");directory && *directory) {
                const std::filesystem::path root(directory);
                std::filesystem::create_directories(root);
                std::ofstream manifest(root/"draws.tsv");
                manifest<<"draw\towner\tpart\tvertex_shader\tmaterial\tindex_count\tsource_index_first\tsource_index_count\n";
                const auto write=[&](const std::filesystem::path &path,const void *data,std::size_t bytes) {
                    std::ofstream file(path,std::ios::binary);
                    if(!file.write(static_cast<const char *>(data),bytes))
                        throw FormatError("cannot write actual source title diagnostic packet");
                };
                for(std::size_t i=0;i<inputs.size();++i) {
                    const auto &input=inputs[i];const auto prefix=root/std::to_string(i);
                    const auto indices=input.source.draw().indices();
                    const auto range=input.source.draw().index_range();
                    manifest<<i<<'\t'<<input.source.owner().ordinal<<'\t'<<input.source.draw().part<<'\t'
                        <<input.source.vertex_shader()<<'\t'<<input_slots[i]<<'\t'<<indices.size()<<'\t'
                        <<range.first<<'\t'<<range.count<<'\n';
                    write(prefix.string()+".vs.bin",&input.vertex,sizeof(input.vertex));
                    write(prefix.string()+".fs.bin",&input.fragment,sizeof(input.fragment));
                    write(prefix.string()+".material.bin",&material_uniforms[input_slots[i]],sizeof(MaterialUniform));
                    write(prefix.string()+".indices.bin",indices.data(),indices.size()*sizeof(indices[0]));
                    write(prefix.string()+".program.bin",input.source.program_bytes().data(),input.source.program_bytes().size());
                }
                if(!manifest)throw FormatError("cannot write actual source title diagnostic manifest");
            }
            std::size_t base_count{},fog_count{};
            for(const auto &[identity,pairs]:selected) {
                base_count+=pairs.size();
                fog_count+=std::count_if(pairs.begin(),pairs.end(),[](const auto &pair){return bool(pair.second);});
            }
            std::cout<<"Source title world: raw_base="<<base_count<<" raw_fog="<<fog_count
                <<" paired_cpu_suppressed="<<selected.size()<<" candidates="<<frame.candidates.size()<<'\n';
            for(const auto &[reason,count]:rejected)
                std::cout<<"Source title world excluded: "<<reason<<" count="<<count<<'\n';
            menu_world_reported=true;
        }
        return selected;
    }
#endif
    void prepare_loading() {
        pending_drawable.store(0);
        finish_presentation();
        check(vkDeviceWaitIdle(device),"retire ordinary frame before loading");
        release_path_tracing();
    }
    bool draw_loading(unsigned base,std::span<const Material> materials,
                      std::span<const Vertex> vertices,const std::filesystem::path& screenshot,bool source_wait=false,
                      unsigned transition_materials=0) {
        pending_drawable.store(0);
        finish_presentation();
        release_path_tracing();
        touch_lens_queries();
        const std::size_t count=transition_materials?transition_materials:source_wait?1:materials.size();
        if(!count || base>textures.size() || count>textures.size()-base ||
           vertices.empty() || vertices.size()%6 || vertices.size()>debug_capacity)
            throw FormatError("invalid resident loading submission");
        if(source_wait && !transition_materials && !source_loading_wait_materials.at(base))
            throw FormatError("Source loading wait lacks its admitted resident font3");
        for(unsigned i=0;i<transition_materials;++i)
            if(!network_transition_materials.at(base+i))
                throw FormatError("Network transition submission lacks an admitted resident slot");
        for(unsigned i=0;i<materials.size();++i)
            if(!materials[i].vista_loading || !vista_loading_materials.at(base+i) ||
               materials[i].vista_loading->shader>3 || unsigned(materials[i].vista_loading->blend)>2)
                throw FormatError("Vista loading submission lacks an admitted resident slot");
        for(const auto& v:vertices)if(v.material>=count)
            throw FormatError("Loading triangle addresses an absent resident slot");
        if(SDL_GetWindowFlags(window)&SDL_WINDOW_MINIMIZED)return false;
        int width{},height{};SDL_Vulkan_GetDrawableSize(window,&width,&height);
        if(width<=0 || height<=0)return false;
        if(unsigned(width)!=presentation_extent.width || unsigned(height)!=presentation_extent.height ||
           active_internal_width || active_internal_height || active_upscaler!=Upscaler::Off)dirty=true;
        // A departed renderer may outlive its CPU scene. The loading resize
        // path skips BSP postprocess reconstruction and every borrowed bank.
        if((dirty || !swapchain) && !create_swapchain(true))return false;
        check(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"wait loading frame fence");
        retire_weather_aliases();
        void *mapped{};
        check(vkMapMemory(device,debug_memory,0,vertices.size_bytes(),0,&mapped),"map loading triangles");
        if(presentation_copy_worker)presentation_copy_worker->invalidate();
        std::memcpy(mapped,vertices.data(),vertices.size_bytes());vkUnmapMemory(device,debug_memory);
        std::uint32_t presentation_index{};
        const auto acquired_status=vkAcquireNextImageKHR(device,swapchain,UINT64_MAX,acquired,VK_NULL_HANDLE,&presentation_index);
        const auto index=source_double_buffer?std::uint32_t(source_frames_submitted&1u):presentation_index;
        if(acquired_status==VK_ERROR_OUT_OF_DATE_KHR){dirty=true;return false;}
        if(acquired_status==VK_SUBOPTIMAL_KHR)dirty=true;
        else check(acquired_status,"acquire loading surface");
        VkBuffer capture{};VkDeviceMemory capture_memory{};
        struct Readback {
            Impl& owner;VkBuffer& buffer;VkDeviceMemory& memory;
            ~Readback(){if(buffer){vkDeviceWaitIdle(owner.device);vkDestroyBuffer(owner.device,buffer,nullptr);}
                if(memory)vkFreeMemory(owner.device,memory,nullptr);}
        } readback{*this,capture,capture_memory};
        const VkDeviceSize capture_size=VkDeviceSize(extent.width)*extent.height*4;
        if(!screenshot.empty()) {
            if(!can_capture)throw FormatError("loading surface is not readable");
            make_buffer(capture_size,VK_BUFFER_USAGE_TRANSFER_DST_BIT,capture,capture_memory);
        }
        check(vkResetCommandBuffer(command,0),"reset loading commands");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(command,&begin),"begin loading commands");
        const VkClearValue clears[]{VkClearValue{.color={{0,0,0,1}}},
                                    VkClearValue{.depthStencil={1,0}}};
        VkRenderPassBeginInfo render{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        render.renderPass=render_pass;render.framebuffer=framebuffers.at(index);
        render.renderArea={{0,0},extent};render.clearValueCount=2;render.pClearValues=clears;
        vkCmdBeginRenderPass(command,&render,VK_SUBPASS_CONTENTS_INLINE);
        const VkDeviceSize offset=0;vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
        const VkRect2D scissor{{0,0},extent};vkCmdSetScissor(command,0,1,&scissor);
        const std::uint32_t bank=0;
        for(std::size_t first=0;first<vertices.size();) {
            const auto slot=vertices[first].material;std::size_t end=first+1;
            while(end<vertices.size() && vertices[end].material==slot)++end;
            if(source_wait) {
                const auto canvas=frontend_canvas(extent.width,extent.height);
                const bool backdrop=transition_materials && ui_full_surfaces.at(base+slot);
                const VkViewport viewport=backdrop?VkViewport{0,0,float(extent.width),float(extent.height),0,1}:
                    VkViewport{canvas.left,canvas.top,canvas.width,canvas.height,0,1};
                vkCmdSetViewport(command,0,1,&viewport);
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,ui_pipeline);
                vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,
                    &textures.at(base+slot).descriptor,1,&bank);
                vkCmdDraw(command,std::uint32_t(end-first),1,std::uint32_t(first),0);first=end;continue;
            }
            const auto& material=*materials[slot].vista_loading;
            struct Push {ShaderVector constant0;Vec2 reserved_offset;std::uint32_t program,reserved;};
            static_assert(sizeof(Push)==32);
            const Push push{material.constant0,{},material.shader,0};
            const VkViewport viewport{material.raster_offset_pixels.x,material.raster_offset_pixels.y,
                float(extent.width),float(extent.height),0,1};
            vkCmdSetViewport(command,0,1,&viewport);
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,vista_loading_pipelines.at(unsigned(material.blend)));
            vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,vista_loading_layout,0,1,
                &textures.at(base+slot).descriptor,1,&bank);
            vkCmdPushConstants(command,vista_loading_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,
                0,sizeof(push),&push);
            vkCmdDraw(command,std::uint32_t(end-first),1,std::uint32_t(first),0);first=end;
        }
        vkCmdEndRenderPass(command);
        const auto presentation_layout=present_color(index,presentation_index);
        if(capture) {
            VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            barrier.srcAccessMask=scene_targets.empty()?VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT:VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
            barrier.oldLayout=presentation_layout;barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            barrier.image=presentation_images.at(presentation_index);barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                0,0,nullptr,0,nullptr,1,&barrier);
            VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            copy.imageExtent={extent.width,extent.height,1};
            vkCmdCopyImageToBuffer(command,presentation_images[presentation_index],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,capture,1,&copy);
            barrier.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;barrier.dstAccessMask=0;
            barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                0,0,nullptr,0,nullptr,1,&barrier);
            VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
            host.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
            host.srcQueueFamilyIndex=host.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;host.buffer=capture;host.size=VK_WHOLE_SIZE;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                0,0,nullptr,1,&host,0,nullptr);
        }
        if(!capture && presentation_layout!=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
            VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.oldLayout=presentation_layout;
            barrier.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            barrier.image=presentation_images[presentation_index];barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                0,0,nullptr,0,nullptr,1,&barrier);
        }
        check(vkEndCommandBuffer(command),"end loading commands");
        check(vkResetFences(device,1,&fence),"reset loading frame fence");
        const VkPipelineStageFlags stage=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.waitSemaphoreCount=1;submit.pWaitSemaphores=&acquired;submit.pWaitDstStageMask=&stage;
        submit.commandBufferCount=1;submit.pCommandBuffers=&command;
        submit.signalSemaphoreCount=1;submit.pSignalSemaphores=&present_ready[presentation_index];
        check(vkQueueSubmit(queue,1,&submit,fence),"submit loading frame");
        ++texture_camera_submit_serial;
        last_submitted_color=index;if(source_double_buffer){source_color_written[index]=true;++source_frames_submitted;}
        VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        present.waitSemaphoreCount=1;present.pWaitSemaphores=&present_ready[presentation_index];
        present.swapchainCount=1;present.pSwapchains=&swapchain;present.pImageIndices=&presentation_index;
        const auto status=vkQueuePresentKHR(queue,&present);
        if(status==VK_ERROR_OUT_OF_DATE_KHR || status==VK_SUBOPTIMAL_KHR)dirty=true;
        else check(status,"present loading frame");
        if(capture) {
            check(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"wait loading readback");
            check(vkMapMemory(device,capture_memory,0,capture_size,0,&mapped),"map loading readback");
            struct Mapping {VkDevice device;VkDeviceMemory memory;~Mapping(){vkUnmapMemory(device,memory);}} mapping{device,capture_memory};
            if(!screenshot.parent_path().empty())std::filesystem::create_directories(screenshot.parent_path());
            std::ofstream file(screenshot,std::ios::binary);
            if(!file)throw FormatError("cannot write loading screenshot");
            file<<"P6\n"<<extent.width<<' '<<extent.height<<"\n255\n";
            const auto *pixels=static_cast<const unsigned char*>(mapped);
            const bool bgra=format==VK_FORMAT_B8G8R8A8_SRGB || format==VK_FORMAT_B8G8R8A8_UNORM;
            std::vector<char> rgb(std::size_t(extent.width)*extent.height*3);
            for(std::size_t i=0;i<std::size_t(extent.width)*extent.height;++i) {
                rgb[i*3]=char(pixels[i*4+(bgra?2:0)]);
                rgb[i*3+1]=char(pixels[i*4+1]);
                rgb[i*3+2]=char(pixels[i*4+(bgra?0:2)]);
            }
            file.write(rgb.data(),std::streamsize(rgb.size()));
            if(!file)throw FormatError("failed writing loading screenshot");
        }
        return true;
    }
    bool draw(const Camera& camera, const std::filesystem::path& screenshot, std::span<const Vertex> debug, bool reticle, std::span<const Vertex> first_person, ScreenEffects effects, std::span<const Vertex> ui, std::span<const ModelView> views, std::span<const Vertex> background, std::span<const UiBackdrop> backdrops, const BspFogSample *mainmenu_fog, const MainmenuWorldDraw *mainmenu_world, bool ui_full_surface_bounds, const RendererHostPreparationTiming *host_preparation,
        const RendererTextureCameraSubmissionTu15 *texture_camera=nullptr,bool overlap_presentation=false,
        const WorldDrawable *prepared_drawable=nullptr) {
        finish_presentation();
        // A late result from the last image cannot tell us whether this
        // view can acquire its own image. A leased local view gets one
        // normal acquire on the existing, non-retired swapchain. Rebuild
        // at the next unleased boundary even if that acquire succeeds.
        if(present_invalidated && !overlap_presentation && !prepared_drawable)dirty=true;
        std::vector<ModelView> camera_views;
        const bool camera_scene=texture_camera && texture_camera->source && texture_camera->source->scene_view().has_value();
        if(texture_camera) {
            if(!texture_camera->source || bool(texture_camera->scene)!=camera_scene)
                throw FormatError("Texture camera submission lost its exact native scene request");
            texture_camera->source->targets().require_current();
            if(camera_scene) {
                if(texture_camera->source->before().copy_complete)
                    throw FormatError("Positive texture-camera copy_complete has no admitted native target-routing owner");
                if(texture_camera->scene->before_ui_vertex)
                    throw FormatError("Texture camera scene must precede the ordinary world/UI");
                if(!texture_camera->source->completed_scene_view() || !texture_camera->source->completed_scene_prefix())
                    throw FormatError("Texture camera scene lacks its actual source CPU-prefix completion");
                const auto &completed=*texture_camera->source->completed_scene_prefix();
                const Bytes original(completed.packet);
                const auto &native=texture_camera->scene->camera;
                const auto same_vector=[&](Vec3 v,unsigned p) {
                    return std::bit_cast<std::uint32_t>(v.x)==original.u32(p) &&
                        std::bit_cast<std::uint32_t>(v.y)==original.u32(p+4u) &&
                        std::bit_cast<std::uint32_t>(v.z)==original.u32(p+8u);
                };
                if(!native.oriented || !same_vector(native.position,0x18u) ||
                   !same_vector(native.forward,0x24u) || !same_vector(native.up,0x30u) ||
                   !native.projection_vertical_angle ||
                   std::bit_cast<std::uint32_t>(*native.projection_vertical_angle)!=original.u32(0x40u))
                    throw FormatError("Texture camera ModelView differs from its actual source submitting camera2");
                const auto &view=*texture_camera->scene;
                if(!view.projection_clip_planes ||
                   std::bit_cast<std::uint32_t>(view.projection_clip_planes->x)!=original.u32(0x58u) ||
                   std::bit_cast<std::uint32_t>(view.projection_clip_planes->y)!=original.u32(0x5cu))
                    throw FormatError("Texture camera ModelView lost its distinct packetcamera2 clip planes");
                SourceViewProjectionBank submitting;
                std::memcpy(&submitting,completed.packet.data()+0x8cu,sizeof(submitting));
                const auto constants=source_view_shader_constants(submitting,original.f32(0x5cu),false);
                if(!view.source_view_shader_constants ||
                   std::memcmp(view.source_view_shader_constants->world.data(),constants.data(),sizeof(constants)))
                    throw FormatError("Texture camera world constants differ from actual12D30 packetprojection/W inputs");
                if(const auto target=texture_camera->source->copy_target()) {
                    const auto &copy=texture_camera_copy_contexts[*target==18?0u:1u];
                    if(!copy || std::bit_cast<std::uint32_t>(copy->near_plane)!=completed.copy_depth_bits[0] ||
                       std::bit_cast<std::uint32_t>(copy->far_plane)!=completed.copy_depth_bits[1] ||
                       copy->camera_rectangle!=completed.copy_rectangle)
                        throw FormatError("Texture camera resolve lost actual globalcamera1 rectangle/configured depth operands");
                }
                auto &producer=camera_views.emplace_back(*texture_camera->scene);
                producer.full_surface=true;
                const auto source_rectangle=source_texture_camera_viewport_tu15(*texture_camera->source);
                if(texture_camera_coordinate_extent[0]<=0 || texture_camera_coordinate_extent[1]<=0 ||
                   !extent.width || !extent.height)
                    throw FormatError("Texture camera lacks its logical-source and actual native image extents");
                // Original14BA0 arithmetic is complete in source coordinates.
                // This explicit native-resolution conversion uses this real
                // attachment, independently of the caller's drawable space.
                std::array<std::int32_t,4> physical;
                for(unsigned n=0;n<4;++n) {
                    const auto native_extent=n%2?extent.width:extent.height;
                    const auto source_extent=texture_camera_coordinate_extent[n%2?0u:1u];
                    const auto value=static_cast<long double>(source_rectangle[n])*native_extent/source_extent;
                    if(value<std::numeric_limits<std::int32_t>::min() || value>std::numeric_limits<std::int32_t>::max())
                        throw FormatError("Texture camera native viewport conversion overflows");
                    physical[n]=std::int32_t(value);
                }
                // The actual target/SDK viewport owner clips far edges to
                // its attachment while preserving a signed source origin.
                physical[2]=std::min(physical[2],std::int32_t(extent.height));
                physical[3]=std::min(physical[3],std::int32_t(extent.width));
                if(physical[3]<=physical[1] || physical[2]<=physical[0])
                    throw FormatError("Texture camera native viewport is empty or reversed");
                producer.source_ui_viewport=physical;
                producer.left=float(physical[1])*640.f/extent.width;
                producer.top=float(physical[0])*480.f/extent.height;
                producer.width=float(physical[3]-physical[1])*640.f/extent.width;
                producer.height=float(physical[2]-physical[0])*480.f/extent.height;
            }
            if(!texture_camera->source->suppress_ordinary_view())camera_views.insert(camera_views.end(),views.begin(),views.end());
            views=camera_views;
        } else if(std::any_of(texture_camera_materials.begin(),texture_camera_materials.end(),[](bool v){return v;}))
            throw FormatError("Live texture-camera materials lack their native frame capability");
        touch_lens_queries();
        // Reject unsupported captured resource/history states before recording
        // commands or resizing any attachments. Admitted plans have no
        // viewport mutation, so their operands do not depend on native scale.
        std::vector<std::vector<SourceClearEvent>> source_initializations(views.size());
        for(std::size_t i=0;i<views.size();++i)if(views[i].source_view_clear) {
            const auto &source=*views[i].source_view_clear;
            auto &events=source_initializations[i];
            events=source_view_initialization_plan(source.header,source.transition_byte,
                source.x87_control_word,{0,0,640,480,0,0x3f800000});
            if(!views[i].full_surface || events.size()!=2 ||
               events[0].words!=std::array<std::uint32_t,6>{0,1,0,0,0,0} ||
               events[1].kind!=SourceClearEvent::Kind::clear || events[1].words[0]!=0xf3)
                throw FormatError("Captured source initialization needs unsupported resource/history admission");
        }
        if(mainmenu_fog && !atmosphere)
            throw FormatError("current mainmenu fog requires the bound title atmosphere");
        if(mainmenu_world && mainmenu_fog!=&mainmenu_world->frame.fog)
            throw FormatError("title source world and fog do not share the current retained frame");
        std::optional<std::filesystem::path> haze_trace_path;
        frame_timing={};campaign_capture_completed=false;
        const auto display=*shared_display;
        const bool minimized = !prepared_drawable && (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED);
        if (!display.framerate_counter || minimized)
            framerate_counter = {};
        const bool path_tracing_enabled=display.graphics_mode==pstencil::GraphicsMode::PathTracing && !mainmenu_world &&
            (vertex_count || !debug.empty() || !first_person.empty() ||
             std::any_of(views.begin(),views.end(),[](const auto& view){return view.full_surface;}));
        struct PathTracingCaptureView {
            std::uint64_t draws{},vertices{},sky_draws{},sky_vertices{},
                native_player_occluder_vertices{},native_player_occluder_triangles{};
            std::uint64_t native_body_occluder_triangles{};
            std::vector<path_tracing::SecondaryBodyCount> native_body_roots;
        };
        std::optional<std::array<PathTracingCaptureView,5>> path_tracing_capture;
        if(path_tracing_enabled && !screenshot.empty())path_tracing_capture.emplace();
        if(!path_tracing_enabled)release_path_tracing();
        if (minimized) {
            release_path_tracing();return false;
        }
        const bool game_world=std::all_of(views.begin(),views.end(),[](const auto& view){return view.full_surface;});
        if(frame_has_game_world!=game_world){frame_has_game_world=game_world;dirty=true;}
        const bool pstencil_enabled=display.graphics_mode==pstencil::GraphicsMode::pStencil;
        if(display.internal_width!=active_internal_width || display.internal_height!=active_internal_height ||
           display.upscaler!=active_upscaler || display.upscaling_quality!=active_upscaling_quality || display.detail!=active_detail)dirty=true;
        if(prepared_drawable) {
            // Only the command owner may sample the window or replace the
            // attachments used to prepare this frame's world and shadows.
            if(dirty || !swapchain)
                throw FormatError("Prepared world draw lost its current target settings");
        } else if ((dirty || !swapchain) && !create_swapchain()) return false;
        using TimingClock=std::chrono::steady_clock;
        TimingClock::time_point timing_phase, timing_start;
        double timing_interval{};
        if(measure_frames) {
            timing_phase=TimingClock::now();timing_start=timing_phase;frame_timing.measured=true;
            if(timing_report.is_open()) {
                if(timing_frame)timing_interval=std::chrono::duration<double,std::milli>(timing_start-timing_previous).count();
                timing_previous=timing_start;
            }
            frame_timing.materials=material_uniforms.size();frame_timing.views=views.size();
            frame_timing.width=extent.width;frame_timing.height=extent.height;
        }
        const auto measure=[&](double &elapsed) {
            if(!measure_frames)return;
            const auto now=TimingClock::now();
            elapsed=std::chrono::duration<double,std::milli>(now-timing_phase).count();
            timing_phase=now;
        };
        const auto *serial_geometry=std::getenv("HALO2_REFERENCE_SERIAL_GEOMETRY");
        const bool overlap_geometry=!(serial_geometry && *serial_geometry);
        if(!overlap_geometry) {
            check(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"wait reference frame fence");
            measure(frame_timing.fence_ms);
        }
        // CPU-owned planning/staging may overlap the previous submission.
        // Descriptor writes, mapped GPU writes and resource lifetimes remain
        // protected by the frame fence below.
        if(views.size()>4)throw FormatError("too many simultaneous model viewports");
        std::vector<SourceShadowPlanStats> shadow_stats(views.size());
        std::vector<SourceShadowRawPlanStats> raw_shadow_stats(views.size());
        std::size_t shadow_draw_count=0;
        std::size_t raw_shadow_draw_count=0,raw_shadow_root_count=0;
        for(const auto &view:views)if(view.source_shadows && view.raw_source_shadows)
            throw FormatError("source shadow view mixes two geometry representations");
        for(std::size_t i=0;i<views.size();++i)if(views[i].source_shadows) {
            shadow_stats[i]=validate_source_shadow_plan(*views[i].source_shadows,shadow_materials);
            if(shadow_stats[i].roots && (!shadow_render || !shadow_storage))
                throw FormatError("source shadow plan has no resident render service");
            if(shadow_stats[i].roots) {
                if(!views[i].atmosphere || !views[i].source_view_shader_constants)
                    throw FormatError("source shadow receiver requires actual world W-depth camera context");
                const auto &world=views[i].source_view_shader_constants->world;
                if(std::memcmp(world.data(),views[i].source_shadows->camera.data(),sizeof(world))!=0)
                    throw FormatError("source shadow camera differs from submitted world W-depth bank");
            }
            shadow_draw_count+=shadow_stats[i].caster_draws+shadow_stats[i].receiver_draws;
        }

        for(const auto& view:views)if((view.source_model_depth || std::any_of(view.objects.begin(),view.objects.end(),
            [](const auto& object){return object.source_model_depth!=nullptr;})) && !view.source_world_depth)
            throw FormatError("source model depth requires its completed ordinary camera owner");
        for(const auto& view:views)if(view.source_world_depth) {
            if(!view.source_world_depth_targets || !view.full_surface || view.left || view.top ||
               !std::isfinite(view.width) || !std::isfinite(view.height) ||
               view.width<=0 || view.height<=0 || !view.atmosphere || path_tracing_enabled)
                throw FormatError("source world depth requires its explicit ordinary full world/target context");
            const auto& use=*view.source_world_depth_targets;
            if(!use.valid() || use.bank().generation!=target_generation ||
               use.device_address()!=NativeRuntimeAddress{reinterpret_cast<std::uintptr_t>(device)} ||
               use.bank().depth_stencil.width!=extent.width || use.bank().depth_stencil.height!=extent.height)
                throw FormatError("source world depth lost THIS Renderer attachment lease");
            if(!view.camera.oriented)throw FormatError("source world depth requires the actual oriented camera owner");
            view.source_world_depth->validate_camera(use,
                {view.camera.position.x,view.camera.position.y,view.camera.position.z},
                {view.camera.forward.x,view.camera.forward.y,view.camera.forward.z},
                {view.camera.up.x,view.camera.up.y,view.camera.up.z});
            view.source_world_depth->validate_source_owners(use);
            if(view.source_model_depth) {
                if(!view.raw_source_shadows)throw FormatError("source model depth lost its actual raw Apply plan");
                view.source_model_depth->validate_receivers(*view.raw_source_shadows);
                view.source_model_depth->validate_vertices(use,view.vertices);
                // Its exact native prefix has already materialized WORLD xyz.
                // A later generic GPU skin submission would destroy that owner.
                if(!view.deferred_skins.empty())throw FormatError("source model depth cannot reskin its native WORLD bank");
            }
            for(const auto& object:view.objects)if(object.source_model_depth) {
                if(!view.raw_source_shadows)throw FormatError("source model depth object lost its actual raw Apply plan");
                object.source_model_depth->validate_receivers(*view.raw_source_shadows);
                object.source_model_depth->validate_vertices(use,object.vertices);
                if(!object.deferred_skins.empty())throw FormatError("source model depth object cannot reskin its native WORLD bank");
            }
            if(view.source_bsp_resident_plan) {
                if(view.source_bsp_resident_plan!=bsp_resident_plan)throw FormatError("source world depth lost actual resident upload owner");
                static const bool atlas_every_frame=[]{const auto *p=std::getenv("HALO2_REFERENCE_DEPTH_ATLAS_EVERY_FRAME");return p && *p;}();
                const auto atlas=view.source_world_depth->resident_atlas();
                if(!atlas_every_frame && atlas.data()==compared_depth_atlas.data() && atlas.size()==compared_depth_atlas.size())
                    view.source_world_depth->validate_resident_atlas_owner(*view.source_world_depth_targets,*bsp_resident_plan,source_depth_constructor_atlas);
                else {
                    view.source_world_depth->validate_resident_atlas(*view.source_world_depth_targets,*bsp_resident_plan,source_depth_constructor_atlas);
                    compared_depth_atlas=atlas;
                }
            } else view.source_world_depth->validate_geometry(*view.source_world_depth_targets,view.vertices);
        }
        for(const auto& view:views)if(view.raw_source_shadow_targets) {
            const auto& use=*view.raw_source_shadow_targets;
            if(!view.raw_source_shadows || !use.valid() ||
               use.bank().generation!=target_generation ||
               use.device_address()!=NativeRuntimeAddress{reinterpret_cast<std::uintptr_t>(device)} ||
               use.bank().depth_stencil.width!=extent.width || use.bank().depth_stencil.height!=extent.height)
                throw FormatError("raw shadow reference plan lost its actual Renderer attachment lease");
        }
        for(std::size_t i=0;i<views.size();++i)if(views[i].raw_source_shadows) {
            const auto &plan=*views[i].raw_source_shadows;
            auto &stats=raw_shadow_stats[i];
            stats=validate_source_shadow_raw_plan(plan,raw_shadow_materials);
            for(const auto &root:plan.roots)if(source_shadow_raw_phases_present(root.command_masks))
                for(unsigned phase=0;phase<2;++phase)for(const auto &draw:phase?root.receivers:root.casters) {
                    const auto target=phase && temporal_upscaler?
                        VkExtent2D{std::uint32_t(draw.surface_size[0]),std::uint32_t(draw.surface_size[1])}:
                        phase?extent:VkExtent2D{SourceShadowRender::target_width,SourceShadowRender::target_height};
                    const auto &surface_clip=draw.controls.surface_clip;
                    if(std::uint64_t(surface_clip[0])+surface_clip[2]>target.width ||
                       std::uint64_t(surface_clip[1])+surface_clip[3]>target.height)
                        throw FormatError("raw shadow SURFACE_CLIP lies outside its actual phase target");
                }
            if(stats.roots) {
                if(!views[i].atmosphere || !views[i].source_view_shader_constants)
                    throw FormatError("raw source shadow receiver requires actual world W-depth camera context");
                const auto &world=views[i].source_view_shader_constants->world;
                if(std::memcmp(world.data(),plan.camera.data(),sizeof(world)))
                    throw FormatError("raw source shadow camera differs from submitted world W-depth bank");
                const auto &enabled=source_world_device;
                if(enabled.instance_api_version<VK_API_VERSION_1_3 ||
                   enabled.physical_api_version<VK_API_VERSION_1_3 || !enabled.geometry_shader_enabled ||
                   !enabled.geometry_point_size_enabled || !enabled.depth_clamp_enabled ||
                   !enabled.demote_to_helper_enabled || depth_format!=VK_FORMAT_D24_UNORM_S8_UINT)
                    throw FormatError("raw source shadows require enabled Vulkan source-world features and D24S8");
#ifndef HALO2_MENU_WORLD_NATIVE_AVAILABLE
                throw FormatError("raw source shadow catalog was not built");
#endif
            }
            if(!views[i].raw_source_shadow_gpu_disabled) {
                raw_shadow_draw_count+=stats.caster_draws+stats.receiver_draws;
                raw_shadow_root_count+=stats.roots;
            }
        }
        std::size_t effect_light_draw_count=0;
        std::size_t raw_effect_light_draw_count=0;
        for(const auto &view:views) {
            if((!view.effect_lights.empty() || !view.raw_effect_lights.empty()) &&
                (!view.atmosphere || !view.source_view_shader_constants))
                throw FormatError("Sphere diffuse draw requires actual world W-depth camera context");
            if(!view.effect_lights.empty() && !view.raw_effect_lights.empty())
                throw FormatError("Sphere diffuse view mixes two unordered geometry representations");
            for(const auto &draw:view.raw_effect_lights) {
                if(draw.material_slot>=effect_light_materials.size() || !effect_light_materials[draw.material_slot] ||
                   std::memcmp(draw.source.constants().data(),view.source_view_shader_constants->world.data(),
                       sizeof(view.source_view_shader_constants->world)))
                    throw FormatError("Raw sphere diffuse draw differs from its world camera/material binding");
                ++raw_effect_light_draw_count;
            }
            for(const auto &draw:view.effect_lights) {
                if(draw.material_slot>=effect_light_materials.size() || !effect_light_materials[draw.material_slot] ||
                   draw.vertices.size()%3 || draw.vertex_bank.range!=std::array<std::uint32_t,4>{34,6,0,0})
                    throw FormatError("Invalid explicit sphere diffuse draw binding");
                for(const auto &vertex:draw.vertices)if(vertex.material!=draw.material_slot)
                    throw FormatError("Sphere diffuse draw changed resident material identity");
                ++effect_light_draw_count;
            }
        }
        static const bool fresh_skin_plans=[]{const auto *p=std::getenv("HALO2_REFERENCE_SKIN_PLAN_SCRATCH");return p&&*p;}();
        FrameModelSkinPlan fresh_skin_plan;
        auto &skin_plan=fresh_skin_plans?fresh_skin_plan:skin_plan_scratch;
        const auto skin_frame=skin_plan.frame_scope();
        std::array<std::span<const detail::FrameGeometryRun>,4> foreground_runs{};
        for(unsigned view_index=0;view_index<views.size();++view_index) {
            const auto &view=views[view_index];
            skin_plan.add_bank(view.vertices,view.deferred_skins,view_index);
            if(reference_foreground_layout)
                skin_plan.add_bank(view.foreground,view.deferred_foreground_skins,view_index);
            else foreground_runs[view_index]=skin_plan.add_foreground_bank(
                view.foreground,view.deferred_foreground_skins,view_index);
            for(const auto &object:view.objects) {
                skin_plan.add_bank(object.vertices,object.deferred_skins,view_index);
            }
        }
        if(skin_plan.expected_vertices() && !model_skin_gpu)
            throw FormatError("deferred model skin has no admitted renderer compute service");
        auto required = debug.size() + first_person.size() + ui.size() + background.size();
        std::array<std::optional<SourceBspMergedDrawPlan>,4> fresh_bsp_plans;
        std::array<const SourceBspMergedDrawPlan *,4> bsp_plans{};
        std::array<bool,4> bsp_plan_reused{};
        const auto *fresh_plans=std::getenv("HALO2_REFERENCE_FRESH_BSP_PLANS");
        const auto *map_grouping=std::getenv("HALO2_REFERENCE_MAP_BSP_GROUPING");
        const bool rebuild_bsp=(fresh_plans && *fresh_plans) || (map_grouping && *map_grouping);
        const auto *copy_bsp_objects=std::getenv("HALO2_REFERENCE_COPY_BSP_OBJECTS");
        const bool borrow_bsp_objects=skin_plan.expected_vertices() || !(copy_bsp_objects && *copy_bsp_objects);
        // Each view's BSP merge reads only the immutable resident atlas and
        // writes its own plan, so the views merge together. The ordered loop
        // below keeps every check and rethrows a merge failure at its view.
        std::array<std::exception_ptr,4> merge_errors{};
        native_parallel_for(views.size(),[&](std::size_t i) {
            const auto &view=views[i];
            if(!view.source_bsp_resident_plan || view.source_bsp_resident_plan!=bsp_resident_plan)return;
            try {
                if(rebuild_bsp) {
                    auto& plan=fresh_bsp_plans[i].emplace();
                    bsp_resident_plan->merge_into(plan,view.source_bsp_bindings,view.vertices,
                        unsigned(material_count),unsigned(lightmap_textures.size()),0,0,borrow_bsp_objects);
                    bsp_plans[i]=&plan;
                } else {
                    auto& plan=bsp_frame_plans[i];
                    bsp_plan_reused[i]=plan.prepare(*bsp_resident_plan,view.source_bsp_bindings,view.vertices,
                        unsigned(material_count),unsigned(lightmap_textures.size()),borrow_bsp_objects);
                    bsp_plans[i]=&plan.plan();
                }
            } catch(...){merge_errors[i]=std::current_exception();}
        });
        std::size_t previous_ui = 0;
        // Scan the immutable object banks just once. Preserve the original
        // validation order before the capacity check and grouping diagnostics.
        std::vector<detail::FrameGeometryRun> depth_owner_runs;
        std::array<std::vector<std::size_t>,4> depth_owner_offsets;
        const auto append_layout=[&](const ModelObjectDraw& object,
                                     std::vector<detail::FrameGeometryRun>& runs,bool depth) {
            const auto first=runs.size();
            if(reference_model_layout || !object.material_runs ||
               !object.material_runs->append_geometry(object.vertices,runs,depth))return false;
            if(collect_model_layout_stats) {
                ++model_layout_banks;
                model_layout_vertices+=object.vertices.size();
                model_layout_runs+=runs.size()-first;
            }
            return true;
        };
        for(std::size_t i=0;i<views.size();++i) {
            const auto &view=views[i];
            if(view.before_ui_vertex < previous_ui || view.before_ui_vertex > ui.size() || view.before_ui_vertex % 3 || view.vertices.size()%3)
                throw std::runtime_error("invalid UI model view ordering");
            previous_ui=view.before_ui_vertex;
            if(view.source_bsp_resident_plan) {
                if(view.source_bsp_resident_plan!=bsp_resident_plan)
                    throw FormatError("view BSP resident plan is not the validated renderer atlas");
                if(merge_errors[i])std::rethrow_exception(merge_errors[i]);
                required+=bsp_plans[i]->dynamic_vertices.size()+bsp_plans[i]->borrowed_object_vertices;
            } else {
                if(!view.source_bsp_bindings.empty())throw FormatError("view BSP bindings have no resident owner");
                required+=view.vertices.size();
            }
            if(view.source_world_depth && bsp_plans[i]) {
                if(!view.source_bsp_admission)throw FormatError("source world depth resident path lacks actual BSP admission");
                view.source_world_depth->validate_resident_view(*view.source_world_depth_targets,
                    *bsp_resident_plan,view.source_bsp_bindings,*bsp_plans[i]);
                view.source_world_depth->validate_resident_visibility(*view.source_world_depth_targets,*view.source_bsp_admission);
            }
            if(view.source_world_depth && !view.objects.empty()) {
                auto& offsets=depth_owner_offsets[i];
                offsets.reserve(view.objects.size()+1);
                offsets.push_back(depth_owner_runs.size());
                auto budget=dynamic_limit-std::min(required,dynamic_limit);
                for(const auto& object:view.objects) {
                    if(object.vertices.size()<=budget) {
                        if(!append_layout(object,depth_owner_runs,true))
                            detail::append_geometry_runs(depth_owner_runs,object.vertices,true);
                        budget-=object.vertices.size();
                    } else {
                        // Oversized submissions still validate the source
                        // identity, but must not allocate more run records.
                        budget=0;
                        for(const auto& vertex:object.vertices)if(vertex.bsp_cluster!=-1)
                            throw FormatError("source world depth owner object collides with BSP identity");
                    }
                    offsets.push_back(depth_owner_runs.size());
                }
            }
            for(const auto &object:view.objects) {
                if(object.vertices.size()%3)throw FormatError("incomplete owner draw triangles");
                required+=object.vertices.size();
            }
            const auto transparent_size=[&](const auto &bank,std::span<const ParticleDraw> particles) {
                if(!bank)return;
                if(bank->commands.size()>1024 || bank->first>bank->commands.size() ||
                   bank->bindings.size()!=bank->commands.size())
                    throw FormatError("source transparent drain has invalid command/binding range");
                for(unsigned j=bank->first;j<bank->commands.size();++j) {
                    const auto &command=bank->commands[j];if(!command.callback)continue;
                    std::array<std::uint32_t,2> payload;
                    std::memcpy(payload.data(),command.payload.data(),8);
                    const auto *shader_geometry=std::get_if<SourceTransparentShaderGeometryDraw>(&bank->bindings[j]);
                    if(command.callback==0x41020 || shader_geometry) {
                        const auto *geometry=shader_geometry?&shader_geometry->geometry:
                            std::get_if<SourceTransparentGeometryDraw>(&bank->bindings[j]);
                        if(shader_geometry && shader_geometry->callback!=command.callback)
                            throw FormatError("source sorted shader callback lost its actual adapter identity");
                        if(!geometry || geometry->shader!=payload[0] || geometry->draw_token!=payload[1] ||
                           geometry->vertices.size()%3)
                            throw FormatError("source transparent geometry callback lost its actual payload/triangles");
                        for(const auto &vertex:geometry->vertices) {
                            if(vertex.material>=material_count ||
                               source_material_identities[vertex.material]!=std::array<unsigned,2>{geometry->shader,0} ||
                               source_layer15_passes[vertex.material].empty())
                                throw FormatError("source transparent callback requires resident shader LOD0/layer15/implementation0");
                        }
                        required+=geometry->vertices.size();
                    } else if(const auto *binding=std::get_if<SourceTransparentContrailDraw>(&bank->bindings[j])) {
                        if(!binding->draw || std::memcmp(&command,&binding->draw->command,sizeof(command)))
                            throw FormatError("Source contrail callback lost its actual record owner");
                    } else if(command.callback==source_light_volume_callback) {
                        const auto *binding=std::get_if<SourceTransparentLightVolumeDraw>(&bank->bindings[j]);
                        if(!binding || !binding->draw || binding->draw->object!=payload[0] || binding->draw->definition!=payload[1] ||
                           binding->draw->material>=light_volume_slots.size() || !light_volume_slots[binding->draw->material] ||
                           std::memcmp(&command,&binding->draw->command,sizeof(command)))
                            throw FormatError("Source light-volume callback lost its actual record/material owner");
                    } else if(command.callback==0x173c90) {
                        const auto *range=std::get_if<SourceTransparentParticleRange>(&bank->bindings[j]);
                        if(!range || range->system!=payload[0] || range->location!=payload[1] ||
                           range->first>particles.size() || range->count>particles.size()-range->first)
                            throw FormatError("source transparent particle callback lost its actual location/range");
#ifndef HALO2_PARTICLE_GRAPHICS_AVAILABLE
                        if(range->count)throw FormatError("source transparent particle graphics unavailable");
#endif
                    } else throw FormatError("source transparent callback service is unresolved");
                }
            };
            for(const auto &draw:view.light_volumes) {
                if(draw.bitmap_materials.empty())throw FormatError("View light-volume submission has no actual bitmap bindings");
                for(const auto &binding:draw.bitmap_materials)
                    if(binding.material>=light_volume_slots.size() || !light_volume_slots[binding.material])
                        throw FormatError("View light-volume bitmap lost its resident original program");
                if(draw.material>=light_volume_slots.size() || !light_volume_slots[draw.material] ||
                   draw.command.callback!=source_light_volume_callback || draw.object==0xffffffffu || draw.definition==0xffffffffu)
                    throw FormatError("View light-volume submission lost its live owner/material");
            }
            transparent_size(view.world_transparent,view.world_particles);
            transparent_size(view.foreground_transparent,view.foreground_particles);
            required+=view.foreground.size()+view.background.size()+view.water_reflection_background.size();
            required+=shadow_stats[i].vertices;
            for(const auto &draw:view.effect_lights)required+=draw.vertices.size();
            // Authored pStencil specular expands raw indexed ranges into the
            // ordinary vertex upload. Reserve these before sizing GPU storage.
            if(display.graphics_mode==pstencil::GraphicsMode::pStencil)
                for(const auto& draw:view.raw_effect_lights)if(draw.pstencil_specular)
                    required+=draw.source.draw().triangle_count()*3*draw.pstencil_specular->size();
        }
        if (required > dynamic_limit) throw std::runtime_error("dynamic geometry capacity exceeded");
        std::vector<Draw> dynamic_draws, foreground_draws, background_draws;
        auto &dynamic=dynamic_vertex_staging;
        dynamic.clear();
        // The reference staging path reserves the validated upper bound once.
        // The default plan borrows the same ordered spans until GPU upload.
        const auto *copy_frame=std::getenv("HALO2_REFERENCE_COPY_FRAME_VERTICES");
        const bool borrowed_frame=!(copy_frame && *copy_frame);
        const bool verify_frame=std::getenv("HALO2_VERIFY_BORROWED_FRAME_VERTICES")!=nullptr;
        const bool verify_geometry=std::getenv("HALO2_VERIFY_FRAME_GEOMETRY")!=nullptr;
        const bool copy_vertices=!borrowed_frame || verify_frame;
        const bool plan_vertices=borrowed_frame || verify_frame;
        if(copy_vertices)dynamic.reserve(required);
        const auto *unshared=std::getenv("HALO2_REFERENCE_UNSHARED_VERTICES");
        FrameVertexReuse<DrawKey> vertex_reuse(dynamic,!(unshared && *unshared));
        FrameVertexUploadPlan<DrawKey> upload_plan(!(unshared && *unshared));
        const auto vertex_count=[&]{return copy_vertices?dynamic.size():upload_plan.size();};
        const auto append_frame_parts=[&](const DrawKey &key,const auto &parts) {
            if(verify_geometry)for(const auto part:parts) {
                if(part.size()%3)throw FormatError("Frame geometry splits a triangle between draw ranges");
                for(const auto &vertex:part) {
                    const auto p=vertex.position;
                    if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))
                        throw FormatError("Frame geometry contains a nonfinite position");
                    if(draw_key(vertex)!=key)
                        throw FormatError("Frame geometry groups a vertex under a different draw identity");
                }
            }
            // Local bytes do not identify the pose. Every GPU-containing
            // pack owns its destination, including section repeats and views.
            if(skin_plan.contains_parts(parts)) {
                const auto first=vertex_count();
                if(copy_vertices)for(const auto part:parts)
                    dynamic.insert(dynamic.end(),part.begin(),part.end());
                if(plan_vertices)for(const auto part:parts)upload_plan.append_raw(part);
                skin_plan.append_parts(parts,first);
                return first;
            }
            std::size_t first{};
            if(copy_vertices)first=vertex_reuse.append_parts(key,parts);
            if(plan_vertices) {
                const auto planned=upload_plan.append_parts(key,parts);
                if(copy_vertices && planned!=first)throw FormatError("borrowed frame vertex offset differs from original staging");
                first=planned;
            }
            return first;
        };
        const auto append_frame=[&](const DrawKey &key,std::span<const Vertex> vertices) {
            return append_frame_parts(key,std::array{vertices});
        };
        const auto append_raw_frame=[&](std::span<const Vertex> vertices) {
            if(copy_vertices)dynamic.insert(dynamic.end(),vertices.begin(),vertices.end());
            if(plan_vertices)upload_plan.append_raw(vertices);
        };
        // The only edited upload source is the full-surface UI tail. Keep
        // its private copy alive through upload; other spans stay immutable.
        std::vector<Vertex> adjusted_ui;
        std::ofstream group_input_layout,group_input_vertices;
        if(!group_input_diagnostic_done)if(const auto *path=std::getenv("HALO2_GROUP_INPUT_DIAGNOSTICS")) {
            group_input_layout.open(std::string(path)+".tsv");
            group_input_vertices.open(std::string(path)+".vertices.bin",std::ios::binary);
            if(!group_input_layout || !group_input_vertices)throw FormatError("open source geometry grouping diagnostics");
            group_input_layout<<"stride\t"<<sizeof(Vertex)<<"\nmaterials\t"<<material_count
                <<"\nlightmaps\t"<<lightmap_textures.size()<<"\ncall\tpreserve_order\tfirst_input_vertex\tvertices\n";
            group_input_diagnostic_done=true;
        }
        std::size_t group_input_call{},group_input_first{};
        std::vector<detail::FrameGeometryRun> group_scratch;
        auto group = [&](std::span<const Vertex> vertices, std::vector<Draw>& list,
                         bool preserve_order=false,std::span<detail::FrameGeometryRun> runs={}) {

            if(group_input_layout.is_open()) {
                group_input_layout<<group_input_call++<<'\t'<<preserve_order<<'\t'<<group_input_first<<'\t'<<vertices.size()<<'\n';
                if(!vertices.empty())group_input_vertices.write(reinterpret_cast<const char*>(vertices.data()),
                    std::streamsize(vertices.size_bytes()));
                group_input_first+=vertices.size();
            }
            if(preserve_order) {
                // Preserve each contiguous authored alpha-layer run and every
                // draw. Only its identical vertex storage may be shared.
                for(std::size_t i=0;i<vertices.size();) {
                    const auto &v=vertices[i];
                    if(v.material>=material_count || v.lightmap>=lightmap_textures.size())
                        throw std::runtime_error("invalid dynamic material/lightmap index");
                    const auto key=draw_key(v);auto end=i+1;
                    while(end<vertices.size() && draw_key(vertices[end])==key)++end;
                    const auto first=append_frame(key,vertices.subspan(i,end-i));
                    list.push_back({std::uint32_t(first),std::uint32_t(end-i),
                        std::get<0>(key),std::get<1>(key),VK_NULL_HANDLE,
                        std::get<2>(key),std::get<3>(key),std::get<4>(key)});
                    i=end;
                }
                return;
            }
            if(runs.empty()) {
                group_scratch.clear();
                detail::append_geometry_runs(group_scratch,vertices);
                runs=group_scratch;
            }
            detail::group_geometry_runs(runs,vertices,material_count,lightmap_textures.size(),
                                        [&](const DrawKey& key,std::uint32_t count,const auto& parts) {
                const auto first=append_frame_parts(key,parts);
                list.push_back({std::uint32_t(first),count,std::get<0>(key),std::get<1>(key),
                    VK_NULL_HANDLE,std::get<2>(key),std::get<3>(key),std::get<4>(key)});
            });
        };
        group(background, background_draws,true);
        group(debug, dynamic_draws);
        group(first_person, foreground_draws);
        const SourceBspAdmission *prepared_resident_admission=nullptr;
        std::size_t prepared_resident_prefix{};
        static const bool reference_resident_admission=[] {
            const auto *value=std::getenv("HALO2_REFERENCE_UNFILTERED_RESIDENT_BSP");
            return value && *value;
        }();
        static const bool collect_resident_admission_stats=[] {
            const auto *value=std::getenv("HALO2_RESIDENT_BSP_ADMISSION_STATS");
            return value && *value;
        }();
        std::vector<std::vector<Draw>> view_draws;
        std::array<bool,4> hidden_depth_draws{};
        struct ObjectDrawRange {std::size_t view{},object{},first{},count{};};
        std::vector<ObjectDrawRange> object_ranges;
        std::vector<std::vector<std::optional<SourceHologramDepthInput>>> hologram_depth_inputs(views.size());
        for(std::size_t i=0;i<views.size();++i) {
            const auto &view=views[i];view_draws.emplace_back();
            hologram_depth_inputs[i].resize(view.objects.size());
            if(!bsp_plans[i])group(view.vertices,view_draws.back());
            else {
            const auto &plan=*bsp_plans[i];
            if(collect_resident_admission_stats) {
                ++bsp_plan_views;
                bsp_plan_hits+=bsp_plan_reused[i];
            }
            if(group_input_layout.is_open()) {
                auto input=bsp_resident_plan->expand(view.source_bsp_bindings);
                input.insert(input.end(),view.vertices.begin(),view.vertices.end());
                group_input_layout<<group_input_call++<<"\t0\t"<<group_input_first<<'\t'<<input.size()<<'\n';
                if(!input.empty())group_input_vertices.write(reinterpret_cast<const char*>(input.data()),
                    std::streamsize(input.size()*sizeof(Vertex)));
                group_input_first+=input.size();
            }
            // The ordinary view uses this same completed BSP admission in every pass.
            // Exact constructor bindings have already validated their descriptor pairs.
            // Keep diagnostic catalogues, changed bindings, and dynamic tails complete.
            if(!reference_resident_admission && views.size()==1 && view.full_surface &&
               view.source_bsp_admission && display.graphics_mode==pstencil::GraphicsMode::Original &&
               !camera_scene && !mainmenu_world && !view.source_world_depth && !view.source_model_depth &&
               !capture_bsp_draw_bindings && !group_input_layout.is_open() && !verify_frame &&
               !view.completed_material_upload_observer && !view.completed_bsp_draw_observer &&
               !view.completed_object_draw_observer && !view.completed_geometry_draw_observer &&
               !std::getenv("HALO2_VIEW_DIAGNOSTICS") &&
               std::ranges::equal(view.source_bsp_bindings,bsp_resident_plan->parts(),
                   [](const auto &binding,const auto &part) {
                       return binding.material==part.original.material && !binding.stipple;
                   }))
                prepared_resident_admission=view.source_bsp_admission;
            if(prepared_resident_admission && collect_resident_admission_stats)++resident_bsp_admission_views;
            // The raw object runs bound the number of additional grouped
            // draws. Leave room before filling the BSP prefix to avoid moving
            // it on the first object. Cap the hint for fragmented inputs.
            const auto& offsets=depth_owner_offsets[i];
            const auto extra=offsets.empty()?0:std::min(plan.draws.size(),offsets.back()-offsets.front());
            auto &list=view_draws.back();list.reserve(plan.draws.size()+extra);
            for(const auto &token:plan.draws) {
                const auto &key=token.key;
                const bool resident=token.storage==SourceBspVertexStorage::resident;
                if(resident && prepared_resident_admission) {
                    if(!prepared_resident_admission->geometry_visible(key.geometry)) {
                        if(collect_resident_admission_stats)++resident_bsp_hidden;
                        continue;
                    }
                    if(collect_resident_admission_stats)++resident_bsp_admitted;
                }
                const DrawKey identity{key.material,key.lightmap,key.geometry,key.section,key.part};
                const auto input=token.storage==SourceBspVertexStorage::objects?view.vertices:std::span<const Vertex>{plan.dynamic_vertices};
                auto first=token.first;
                if(token.storage==SourceBspVertexStorage::object_runs) {
                    const auto runs=std::span{plan.borrowed_runs}.subspan(token.first,token.run_count);
                    const auto spans=runs | std::views::transform([&](const auto &run) {
                        return view.vertices.subspan(run.first,run.count);
                    });
                    first=std::uint32_t(append_frame_parts(identity,spans));
                } else if(!resident)first=std::uint32_t(append_frame(identity,input.subspan(token.first,token.count)));
                list.push_back({first,token.count,key.material,key.lightmap,VK_NULL_HANDLE,
                    key.geometry,key.section,key.part,resident});
                if(capture_bsp_draw_bindings && (resident || token.storage==SourceBspVertexStorage::dynamic)) {
                    const auto& parts=bsp_resident_plan->parts();const SourceBspResidentPart* source=nullptr;std::size_t source_index{};
                    for(std::size_t n=0;n<parts.size();++n) {
                        const auto& candidate=parts[n];
                        if(candidate.original.geometry==key.geometry && candidate.original.section==key.section &&
                           candidate.original.part==key.part && candidate.count==token.count) {
                            if(source)throw FormatError("BSP capture token has ambiguous original part ownership");
                            source=&candidate;source_index=n;
                        }
                    }
                    if(source) {
                        if(source_index>=view.source_bsp_bindings.size())throw FormatError("BSP capture selection binding outside catalogue");
                        const auto& binding=view.source_bsp_bindings[source_index];
                        if(!binding.material || *binding.material!=key.material)
                            throw FormatError("BSP capture token lost its exact selection binding");
                        auto& actual=list.back();actual.observed_bsp_token=token;actual.observed_bsp_binding=binding;
                        actual.observed_bsp_part=source;
                        actual.observed_bsp_vertices=resident?std::span{bsp_resident_plan->resident_vertices()}.subspan(token.first,token.count):input.subspan(token.first,token.count);
                    }
                }
            }
            if(prepared_resident_admission)prepared_resident_prefix=list.size();
            }
            const bool verify_depth_payloads=view.source_world_depth &&
                (std::getenv("HALO2_VERIFY_DEPTH_GEOMETRY_RUNS") || std::getenv("HALO2_REFERENCE_FRESH_DEPTH_GEOMETRY"));
            const bool reuse_visibility=view.source_world_depth && bsp_plans[i] &&
                display.graphics_mode==pstencil::GraphicsMode::Original && !verify_depth_payloads &&
                !reference_resident_admission && !capture_bsp_draw_bindings && !group_input_layout.is_open() &&
                !verify_frame && !verify_geometry && !view.completed_material_upload_observer &&
                !view.completed_bsp_draw_observer && !view.completed_object_draw_observer &&
                !view.completed_geometry_draw_observer && !std::getenv("HALO2_VIEW_DIAGNOSTICS");
            bool checked_resident_raster=false;
            if(view.source_world_depth)for(auto& draw:view_draws.back()) {
                const SourceBspDrawKey key{draw.material,draw.lightmap,draw.cluster,draw.source_section,draw.source_part};
                const bool visible=!view.source_bsp_admission || view.source_bsp_admission->geometry_visible(draw.cluster);
                bool world_depth;
                if(reuse_visibility && draw.cluster!=-1) {
                    // validate_resident_view matched every BSP key in order.
                    // validate_resident_visibility then proved the selected
                    // set is exactly visible BSP minus independent draws.
                    draw.visibility_view=std::uint8_t(i);
                    draw.source_visible=visible;
                    if(!visible)hidden_depth_draws[i]=true;
                    world_depth=visible && !view.source_world_depth->independent_draw(key);
                } else {
                    world_depth=view.source_world_depth->admits_draw(key);
                    if(visible && draw.cluster!=-1 && !world_depth &&
                       !view.source_world_depth->independent_draw(key))
                        throw FormatError("source world depth unexpected visible BSP draw");
                }
                if(view.source_model_depth && view.source_model_depth->admits_draw(key)) {
                    view.source_model_depth->validate_draw(*view.source_world_depth_targets,key,draw.count);
                    draw.source_depth_owned=true;draw.source_model_depth_owned=view.source_model_depth;
                    draw.source_depth_first=draw.first;draw.source_depth_count=draw.count;draw.source_depth_key=key;
                    continue;
                }
                if(!world_depth)continue;
                if(bsp_plans[i]) {
                    // Depth views never filter resident tokens above. Each token
                    // produced exactly one draw, in order, before object draws.
                    const auto& plan=*bsp_plans[i];
                    const auto& token=plan.draws.at(std::size_t(&draw-view_draws.back().data()));
                    if(token.key!=key)throw FormatError("source world depth appended BSP key lacks merged token");
                    if(draw.source_resident && !verify_depth_payloads) {
                        // validate_resident_atlas proved equality of both immutable
                        // buffers. validate_resident_view checked this exact token
                        // against the depth owner's range, storage and bounds.
                        // Only the appended draw and camera can still differ.
                        // No callbacks or camera changes inside this loop.
                        // Recording rechecks the live owner at each draw.
                        if(!checked_resident_raster) {
                            (void)view.source_world_depth->raster(*view.source_world_depth_targets);
                            checked_resident_raster=reuse_visibility;
                        }
                        if(token.storage!=SourceBspVertexStorage::resident || token.first!=draw.first || token.count!=draw.count)
                            throw FormatError("source world depth appended resident range changed");
                    } else {
                        const auto payload=draw.source_resident?std::span(source_depth_constructor_atlas).subspan(draw.first,draw.count):
                            std::span(plan.dynamic_vertices).subspan(token.first,token.count);
                        view.source_world_depth->validate_draw(*view.source_world_depth_targets,key,payload,draw.source_resident);
                    }
                } else {
                    std::vector<Vertex> payload;for(const auto& v:view.vertices)if(draw_key(v)==DrawKey{key.material,key.lightmap,key.geometry,key.section,key.part})payload.push_back(v);
                    view.source_world_depth->validate_draw(*view.source_world_depth_targets,key,payload,false);
                }
                draw.source_depth_owned=true;draw.source_depth_first=draw.first;draw.source_depth_count=draw.count;draw.source_depth_key=key;
            }
            for(const auto &object:view.objects) {
                auto &list=view_draws.back();const auto first=list.size();
                const auto object_index=std::size_t(&object-view.objects.data());
                const SourceHologramGroupDraw* hologram_group{};
                if(object.source_object)for(const auto& candidate:view.hologram_groups)
                    if(std::ranges::find(candidate.owners,*object.source_object)!=candidate.owners.end()) {
                        if(hologram_group)throw FormatError("hologram depth body belongs to ambiguous current groups");
                        hologram_group=&candidate;
                    }
                auto& hologram_depth=hologram_depth_inputs[i][object_index];
                if(hologram_group) {
                    if(!object.deferred_skins.empty())
                        throw FormatError("hologram depth requires its completed native body pose before GPU upload");
                    hologram_depth.emplace(source_hologram_depth_input(*hologram_group,*object.source_object,object.vertices,
                        {extent.width,extent.height}));
                    hologram_depth->validate_vertices(hologram_depth->vertices());
                    group(hologram_depth->vertices(),list);
                    for(auto& draw:std::span{list}.subspan(first))draw.source_hologram_depth_owned=&*hologram_depth;
                } else if(view.source_world_depth) {
                    const auto& offsets=depth_owner_offsets[i];
                    const auto begin=offsets[object_index];
                    group(object.vertices,list,false,std::span{depth_owner_runs}.subspan(begin,offsets[object_index+1]-begin));
                } else {
                    group_scratch.clear();
                    append_layout(object,group_scratch,false);
                    group(object.vertices,list,false,group_scratch);
                }
                if(object.source_model_depth)for(auto& draw:std::span{list}.subspan(first)) {
                    const SourceBspDrawKey key{draw.material,draw.lightmap,draw.cluster,draw.source_section,draw.source_part};
                    if(!object.source_model_depth->admits_draw(key))continue;
                    object.source_model_depth->validate_draw(*view.source_world_depth_targets,key,draw.count);
                    draw.source_depth_owned=true;draw.source_model_depth_owned=object.source_model_depth;
                    draw.source_depth_first=draw.first;draw.source_depth_count=draw.count;draw.source_depth_key=key;
                }
                if(path_tracing_enabled || view.completed_object_draw_observer || !view.hologram_groups.empty())for(auto &draw:std::span{list}.subspan(first))
                    draw.observed_object=std::size_t(&object-view.objects.data());
                object_ranges.push_back({i,std::size_t(&object-view.objects.data()),first,list.size()-first});
            }
        }
        struct TransparentStep {
            std::vector<Draw> geometry;
            std::optional<SourceTransparentParticleRange> particles;
            std::vector<LightVolumeDraw> lights;
            const SourceLightVolumeDraw *light_source{};
            const SourceContrailDraw *contrail_source{};
            const SourceHologramGroupDraw *hologram_source{};
            bool first_person_projection{};
            std::optional<ObjectLightingState> lighting;
        };
        light_volume_staging.clear();
        std::vector<std::deque<SourceLightVolumeDraw>> projected_lights(views.size());
        std::vector<bool> sorted_world_effects(views.size());
        std::vector<std::array<std::vector<TransparentStep>,2>> transparent_views(views.size());
        for(std::size_t i=0;i<views.size();++i)for(unsigned phase=0;phase<2;++phase) {
            const auto &view=views[i];const auto &bank=phase?view.foreground_transparent:view.world_transparent;
            if(!bank && (phase || (view.light_volumes.empty() && view.contrails.empty() && view.hologram_groups.empty())))continue;
            std::vector<SourceTransparentCommand> commands;
            std::vector<SourceTransparentDrawBinding> bindings;
            unsigned first{};
            if(bank) {
                commands.assign(bank->commands.begin(),bank->commands.end());
                bindings.assign(bank->bindings.begin(),bank->bindings.end());first=bank->first;
            }
            const auto append=[&](const SourceTransparentCommand &command,SourceTransparentDrawBinding binding) {
                if(commands.size()==1024)return;
                commands.push_back(command);bindings.push_back(std::move(binding));
            };
            if(!phase) {
                for(const auto &draw:view.hologram_groups)append(draw.command,SourceTransparentHologramGroupDraw{&draw});
                for(const auto &draw:view.contrails)append(draw.command,SourceTransparentContrailDraw{&draw});
                for(const auto &draw:view.light_volumes)append(draw.command,SourceTransparentLightVolumeDraw{&draw});
                if(!bank) {
                    // Native world effects retain their own system/location namespace.
                    // Their completed175EA0 center/depth becomes the original type3
                    // comparison key; GPU ranges still reference actual native draws.
                    for(unsigned n=0;n<view.world_particles.size();) {
                        const auto &p=view.world_particles[n];
                        if(!p.scene_sort_depth || !p.scene_sort_owner)
                            throw FormatError("Mixed world effect sorting requires its actual location/center producer");
                        const auto &owner=*p.scene_sort_owner;unsigned count=1;
                        while(n+count<view.world_particles.size()) {
                            const auto &next=view.world_particles[n+count];
                            if(!next.scene_sort_owner || next.scene_sort_owner->system!=owner.system || next.scene_sort_owner->location!=owner.location)break;
                            if(next.scene_sort_depth!=p.scene_sort_depth)throw FormatError("One particle location has inconsistent source depth");
                            ++count;
                        }
                        if(owner.system>0xffffffffu || owner.location>0xffffffffu)
                            throw FormatError("Native particle identity exceeds its transparent token adapter");
                        SourceTransparentCommand command{};command.priority=3;command.depth=*p.scene_sort_depth;
                        command.callback=0x173c90;command.center=owner.center;
                        const std::array<std::uint32_t,2> payload{std::uint32_t(owner.system),std::uint32_t(owner.location)};
                        std::memcpy(command.payload.data(),payload.data(),8);
                        append(command,SourceTransparentParticleRange{payload[0],payload[1],n,count});n+=count;
                    }
                }
                sorted_world_effects[i]=true;
            }
            const auto order=source_transparent_sort(commands,view.camera.position,first);
            for(auto ordinal:order) {
                if(!commands[ordinal].callback)continue;
                auto &step=transparent_views[i][phase].emplace_back();
                const auto &binding=bindings[ordinal];
                if(const auto *hologram=std::get_if<SourceTransparentHologramGroupDraw>(&binding)) {
                    if(phase || !hologram->draw)throw FormatError("Hologram group lost its ordinary source view");
                    step.hologram_source=hologram->draw;continue;
                }
                if(const auto *trail=std::get_if<SourceTransparentContrailDraw>(&binding)) {
                    if(phase || !trail->draw)throw FormatError("Contrail draw requires its actual ordinary world view");
                    step.contrail_source=trail->draw;continue;
                }
                if(const auto *light=std::get_if<SourceTransparentLightVolumeDraw>(&binding)) {
                    if(phase || !light->draw || !view.full_surface)
                        throw FormatError("Light-volume draw requires its actual ordinary gameplay view");
                    auto &draw=projected_lights[i].emplace_back(*light->draw);
                    const float camera_w=view.projection_clip_planes ? view.projection_clip_planes->y : 1024.f;
                    if(!draw.volume || !draw.tables || draw.actual_w_distance!=camera_w ||
                       !(draw.viewport.width>0 && draw.viewport.height>0))
                        throw FormatError("Light-volume draw lost its completed projection/definition inputs");
                    const auto physical=full_surface_viewport({view.left,view.top,view.width,view.height},extent.width,extent.height);
                    if(physical.width!=draw.viewport.width)draw.camera.viewport_half_metrics.x*=physical.width/draw.viewport.width;
                    if(physical.height!=draw.viewport.height)draw.camera.viewport_half_metrics.y*=physical.height/draw.viewport.height;
                    draw.viewport=physical;
                    auto projected=source_light_volume_vertices(*draw.volume,draw.state,draw.camera,physical,draw.actual_w_distance,*draw.tables,draw.bitmap_materials);
                    draw.vertices=std::move(projected.vertices);draw.ranges=std::move(projected.ranges);
                    const auto first_vertex=std::uint32_t(light_volume_staging.size());
                    light_volume_staging.insert(light_volume_staging.end(),draw.vertices.begin(),draw.vertices.end());
                    for(const auto &range:draw.ranges)
                        step.lights.push_back({first_vertex+range.first,range.count,range.material,draw.command.depth});
                    step.light_source=&draw;continue;
                }
                const auto *shader_geometry=std::get_if<SourceTransparentShaderGeometryDraw>(&binding);
                const auto *geometry=shader_geometry?&shader_geometry->geometry:
                    std::get_if<SourceTransparentGeometryDraw>(&binding);
                if(geometry) {
                    group(geometry->vertices,step.geometry,true);
                    step.lighting=geometry->lighting;
                    step.first_person_projection=geometry->render_cache_flags&0x800;
                } else step.particles=std::get<SourceTransparentParticleRange>(binding);
            }
        }
        std::vector<std::vector<Draw>> view_foreground;
        for(std::size_t i=0;i<views.size();++i) {
            const auto &view=views[i];
            auto &list=view_foreground.emplace_back();
            if(foreground_runs[i].empty())group(view.foreground,list);
            else {
                // Only the input runs are invariant. Validate current material
                // limits, sort the private copy and map each destination anew.
                group_scratch.assign(foreground_runs[i].begin(),foreground_runs[i].end());
                group(view.foreground,list,false,group_scratch);
                if(collect_foreground_layout_stats) {
                    ++foreground_layout_views;
                    foreground_layout_vertices+=view.foreground.size();
                    foreground_layout_runs+=foreground_runs[i].size();
                }
            }
        }
        std::vector<std::vector<Draw>> view_background;
        for(const auto& view:views) {view_background.emplace_back();group(view.background,view_background.back(),true);}
        std::vector<std::vector<Draw>> view_reflection_background;
        for(const auto& view:views) {view_reflection_background.emplace_back();group(view.water_reflection_background,view_reflection_background.back(),true);}
        std::vector<std::uint32_t> shadow_vertex_first;
        shadow_vertex_first.reserve(shadow_draw_count);
        for(const auto &view:views)if(view.source_shadows)
            for(const auto &root:view.source_shadows->roots) {
                if(root.casters.empty() || root.receivers.empty())continue;
                for(unsigned phase=0;phase<2;++phase)for(const auto &draw:phase?root.receivers:root.casters) {
                    shadow_vertex_first.push_back(std::uint32_t(vertex_count()));
                    append_raw_frame(draw.vertices);
                }
            }
        std::vector<unsigned> light_vertex_first;light_vertex_first.reserve(effect_light_draw_count);
        for(const auto &view:views)for(const auto &draw:view.effect_lights) {
            light_vertex_first.push_back(unsigned(vertex_count()));
            append_raw_frame(draw.vertices);
        }
        const auto ui_first = static_cast<std::uint32_t>(vertex_count());
        if (ui.size() % 3) throw std::runtime_error("incomplete UI triangles");
        for (const auto& v : ui) if (v.material >= textures.size()) throw std::runtime_error("invalid UI material");
        if(plan_vertices && ui_full_surface_bounds)adjusted_ui.assign(ui.begin(),ui.end());
        if(copy_vertices)dynamic.insert(dynamic.end(),ui.begin(),ui.end());
        if(plan_vertices)upload_plan.append_raw(ui_full_surface_bounds?std::span<const Vertex>{adjusted_ui}:ui);
        const bool full_surface_scene=std::any_of(views.begin(),views.end(),[](const auto &v){return v.full_surface;});
        // Match the command recorder's global scene admission. Model views
        // prepare their own direction/combiner banks independently below.
        std::vector<bool> global_material_roots(material_count);
        std::vector<unsigned> global_slots;
        const auto add_global_root=[&](unsigned root) {
            if(global_material_roots.at(root))return;
            global_material_roots[root]=true;
            material_families.append(root,global_slots);
        };
        const auto use_global=[&](unsigned material) {
            add_global_root(material_roots.at(material));
            if(pstencil_enabled && pstencil_texture_mask_materials.at(material)!=~0u)
                add_global_root(pstencil_texture_mask_materials[material]);
        };
        if(!full_surface_scene)for(const auto &draw:draws)use_global(draw.material);
        for(const auto *bank:{&background_draws,&dynamic_draws,&foreground_draws})
            for(const auto &draw:*bank)use_global(draw.material);
        for(const auto &vertex:ui)use_global(vertex.material);
        measure(frame_timing.geometry_plan_ms);
        frame_timing.geometry_pack_ms=frame_timing.geometry_plan_ms;
        if(overlap_geometry) {
            check(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"wait frame fence");
            measure(frame_timing.fence_ms);
        }
        if(gpu_timings)gpu_timings->harvest();
        retire_weather_aliases();
        if(vertex_count()>required)throw FormatError("dynamic geometry exceeds its reserved vertex range");
        if (required > debug_capacity) {
            // The frame fence above retires all reads from the previous buffer.
            if(debug_buffer_generation==std::numeric_limits<std::uint64_t>::max())
                throw FormatError("dynamic vertex buffer generation exhausted");
            ++debug_buffer_generation;
            vkDestroyBuffer(device, debug_buffer, nullptr);
            vkFreeMemory(device, debug_memory, nullptr);
            debug_buffer = VK_NULL_HANDLE;
            debug_memory = VK_NULL_HANDLE;
            debug_capacity = std::min(dynamic_limit, std::max(required, debug_capacity * 2));
            make_debug_buffer();
        }
        // The prior frame fence has retired debug_memory, and the immutable
        // prefix has no remaining writers. Keep Vulkan on this owner; only
        // byte copying runs on the worker, alongside the remaining scene,
        // material and skin preparation. The late UI tail stays editable.
        struct VertexMapping {
            VkDevice device;VkDeviceMemory memory;void *address{};
            PresentationCopyWorker::Ticket copy;
            ~VertexMapping(){unmap();}
            void unmap()noexcept {
                copy.join();
                if(address){vkUnmapMemory(device,memory);address=nullptr;}
            }
        } vertex_mapping{device,debug_memory};
        const auto steady_ns=[] {
            return std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                TimingClock::now().time_since_epoch()).count());
        };
        std::uint64_t copy_owner_begin{};
        bool stage_skin{};
        static const bool direct_skin=std::getenv("HALO2_REFERENCE_DIRECT_SKIN_INPUT")!=nullptr;
        PresentationCopyWorker::Changes skin_changes;
        VkDeviceSize skin_transfer{};
        const auto *serial_copy=std::getenv("HALO2_REFERENCE_SERIAL_PRESENTATION_COPY");
        if(borrowed_frame && presentation_copy_worker && !(serial_copy && *serial_copy) &&
           std::size_t(ui_first)*sizeof(Vertex)>=65536) {
            // Map the validated upper bound. The pStencil receiver ranges
            // appended later are part of the same mapping as the prefix.
            stage_skin=!direct_skin && skin_plan.expected_vertices() &&
                       map_skin_input(required*sizeof(Vertex),&vertex_mapping.address);
            if(stage_skin)vertex_mapping.memory=skin_input_memory;
            else check(vkMapMemory(device,debug_memory,0,required*sizeof(Vertex),0,&vertex_mapping.address),"map worker dynamic vertices");
            if(staging_pending || stage_skin!=staged_last_frame)presentation_copy_worker->invalidate();
            // Only a successful queue submission commits the matching
            // draw buffer. An out-of-date acquire must retry all transfers.
            staging_pending=staged_last_frame=stage_skin;
            std::size_t late_ranges{};
            if(pstencil_enabled)for(const auto& view:views)late_ranges+=view.raw_effect_lights.size();
            const auto* full_copy=std::getenv("HALO2_REFERENCE_FULL_VERTEX_UPLOAD");
            vertex_mapping.copy=presentation_copy_worker->start(upload_plan,vertex_mapping.address,ui_first,late_ranges,
                full_copy && *full_copy ? 0 : debug_buffer_generation);
            if(measure_frames)copy_owner_begin=steady_ns();
        }
        for(unsigned i=0;i<views.size();++i) {
            const auto &view=views[i];
            if(std::none_of(view.camouflage.begin(),view.camouflage.end(),[](const auto& b){return b.primary>0.f;}))continue;
            if(!can_capture || scene_layout!=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL)
                throw FormatError("Camouflage requires the readable current scene target");
            auto &copy=camouflage_copies[i];
            if(!copy)copy=std::make_unique<SourceSceneCopyGpu>(SourceSceneCopyGpuContext{
                physical,device,queue_family,format,shader_directory});
            // 34A90 reads the submitting camera's actual pixel rectangle.
            // Keep the authored320x240 target; logical UI coordinates cannot
            // describe rounded/offset native viewports at another resolution.
            const auto copy_pixels=model_viewport(view,extent);
            const SourceSceneCopyContext source{{camouflage_camera_edge(copy_pixels.top),camouflage_camera_edge(copy_pixels.left),
                camouflage_camera_edge(copy_pixels.top+copy_pixels.height),camouflage_camera_edge(copy_pixels.left+copy_pixels.width)},
                320,240,.015625f,1024.f};
            const auto binding=copy->prepare({source,{std::int32_t(extent.width),std::int32_t(extent.height)},extent});
            for(unsigned m=0;m<camouflage_scene_materials.size();++m)if(camouflage_scene_materials[m]) {
                const VkDescriptorImageInfo image{stage_samplers[m][2],binding.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.dstSet=camouflage_descriptors[i][m];
                write.dstBinding=2;write.descriptorCount=1;write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
                vkUpdateDescriptorSets(device,1,&write,0,nullptr);observe_descriptor_writes(&write,1);
            }
            if(view.camouflage_fog && camouflage_alias_pass && !camouflage_alias_framebuffer) {
                camouflage_alias=std::make_unique<SourceWeatherDepthAlias>(SourceWeatherDepthAliasContext{
                    this->physical,device,queue_family,shader_directory});
                camouflage_alias->prepare(extent);
                const auto alias=camouflage_alias->prepared_binding();
                const VkImageView attachments[]{alias.view,depth_attachment_view};
                VkFramebufferCreateInfo framebuffer{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
                framebuffer.renderPass=camouflage_alias_pass;framebuffer.attachmentCount=2;framebuffer.pAttachments=attachments;
                framebuffer.width=extent.width;framebuffer.height=extent.height;framebuffer.layers=1;
                check(vkCreateFramebuffer(device,&framebuffer,nullptr,&camouflage_alias_framebuffer),"create camouflage color/depth alias framebuffer");
            }
        }
        if(cinematic_crossfade) {
            cinematic_crossfade->reconfigure(format,fog_pass);
            cinematic_crossfade->prepare(campaign_crossfade);
        }
        // Original phase masks can admit a clear/filter root even when
        // shader selection produced no material/draw residency at all.
        if(raw_shadow_root_count && !shadow_render)
            shadow_render=std::make_unique<SourceShadowRender>(SourceShadowRenderContext{
                device,physical,extent,continuation_pass,shader_directory});
        std::vector<SourceLensQueryDraw> lens_draws;
        for(const auto &view:views)lens_draws.insert(lens_draws.end(),view.lens_queries.begin(),view.lens_queries.end());
        harvest_lens_queries();
        if(!lens_draws.empty() && !lens_queries)
            lens_queries=std::make_unique<SourceLensQueryGpu>(SourceLensQueryGpuContext{
                physical,device,render_pass,queue_family,lens_precise_queries,shader_directory});
        if(lens_queries)lens_queries->prepare(lens_draws);
        std::vector<SourceLensDraw> reflections;
        std::vector<unsigned> lens_first;
        std::map<unsigned,SourceLensImageBinding> lens_images;
        for(const auto &view:views) {
            lens_first.push_back(reflections.size());
            reflections.insert(reflections.end(),view.lens_draws.begin(),view.lens_draws.end());
            for(const auto &draw:view.lens_draws) {
                const auto &image=textures.at(draw.material);
                const auto sampler=authored_samplers.find({ShaderTextureState{},0});
                if(!image.source_image || !image.view || sampler==authored_samplers.end())
                    throw FormatError("Original lens draw lost its actual resident bitmap/sampler");
                lens_images.emplace(draw.material,SourceLensImageBinding{draw.material,image.view,sampler->second});
            }
        }
        if(!reflections.empty() && !lens_reflections)
            lens_reflections=std::make_unique<SourceLensDrawGpu>(SourceLensDrawGpuContext{physical,device,render_pass,shader_directory});
        if(lens_reflections) {
            std::vector<SourceLensImageBinding> images;for(const auto &[id,image]:lens_images){(void)id;images.push_back(image);}
            lens_reflections->prepare(reflections,images);
        }
        const bool crt_enabled=display.crt_filter;
        if(crt_enabled)make_crt_pipeline();
        const bool display_correction=display.brightness!=3 || display.gamma!=0;
        if(display_correction)make_display_pipeline();
        if(backdrops.size()>popup_channel_count)throw FormatError("modal UI channel count exceeds allocated blur slots");
        std::size_t previous_boundary=0;
        for(const auto &backdrop:backdrops) {
            if(backdrop.before_vertex<previous_boundary || backdrop.before_vertex>ui.size() ||
                backdrop.before_vertex%3 || !std::isfinite(backdrop.fade))
                throw FormatError("invalid modal UI backdrop boundary");
            previous_boundary=backdrop.before_vertex;
        }
        const glm::vec3 forward=camera.oriented?glm::vec3(camera.forward.x,camera.forward.y,camera.forward.z):
            glm::vec3(std::cos(camera.pitch)*std::cos(camera.yaw),std::cos(camera.pitch)*std::sin(camera.yaw),std::sin(camera.pitch));
        const auto menu_canvas=frontend_canvas(extent.width,extent.height);
        const bool title_scene=atmosphere && !background.empty();
        const auto menu_projection=title_scene?
            std::optional(menu_full_frame_projection(camera,extent.width,extent.height)):std::nullopt;
        const auto &scene_camera=menu_projection?menu_projection->camera:camera;
        VkViewport viewport{0,0,float(extent.width),float(extent.height),0,1};
        VkRect2D scissor{{0,0},extent};
        if(!ui.empty() && !title_scene) {
            viewport={menu_canvas.left,menu_canvas.top,menu_canvas.width,menu_canvas.height,0,1};
            scissor={{int(viewport.x),int(viewport.y)},{unsigned(viewport.width),unsigned(viewport.height)}};
        }
        // 2F970 ->2FB70 ->2FD90 ->12FA0 supplies the original mainmenu
        // c0..6 bank. Native aspect extension scales only clip X/Y to reveal
        // the map around its original center projection.
        // ModelView banks clone this base later and replace its camera.
        const auto title_camera=title_scene?
            std::optional(source_view_shader_constants(menu_projection->bank,1024.f,false)):
            std::nullopt;
        if(!base_camera_initialized || base_camera!=title_camera) {
        for(std::size_t i=0;i<material_uniforms.size();++i) {
            auto &u=material_uniforms[i];
            const std::array<std::uint32_t,4> control{title_camera?1u:0u,0,0,0};
            if(u.source_camera_control==control && (!title_camera ||
                (u.source_camera_world==*title_camera && u.source_camera_reflection==*title_camera)))continue;
            u.source_camera_control=control;
            if(title_camera)u.source_camera_world=u.source_camera_reflection=*title_camera;
            mark_material_changed(i);
        }
        base_camera=title_camera;base_camera_initialized=true;
        }
        std::array<PopupBlur,popup_channel_count> popups{};
        const auto popup_canvas=temporal_upscaler?frontend_canvas(presentation_extent.width,presentation_extent.height):menu_canvas;
        for(unsigned channel=0;channel<backdrops.size();++channel) {
            const auto &popup=popups[channel]=frontend_popup_blur(backdrops[channel].fade);
            const bool wide=backdrops[channel].widescreen_background;
            const ShaderVector source=popup_canvas.source(wide);
            for(unsigned i=0;i<popup.passes;++i) {
                // Keep the original physical tap spacing while sampling the
                // native expanded background rectangle. Centered callers keep
                // their unchanged 640x480 source rectangle.
                const ShaderVector controls{popup.radii[i],wide?popup_canvas.background_logical_width():640.f,480,0};
                const auto slot=7+channel*4+i;
                postprocess_pipelines[slot]=scene_filter_pipelines.at(native_fragment_kernel_path("bloom",popup.program.words));
                const auto colors=native_fragment_uniform_words(popup.program.words);
                void *mapped{};check(vkMapMemory(device,bloom_memories[slot],0,272,0,&mapped),"map popup blur constants");
                std::memcpy(mapped,colors.data(),240);
                std::memcpy(static_cast<std::byte*>(mapped)+240,controls.data(),16);
                std::memcpy(static_cast<std::byte*>(mapped)+256,source.data(),16);
                vkUnmapMemory(device,bloom_memories[slot]);
            }
        }
        const auto volume_draws=title_scene?prepare_light_volumes(camera,
            {viewport.x,viewport.y,viewport.width,viewport.height},menu_projection->scale):std::vector<LightVolumeDraw>{};
        upload_light_volumes();
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
        struct ViewParticleRange {std::size_t world{},world_count{},foreground{},foreground_count{};};
        std::vector<ViewParticleRange> view_particle_ranges;
        auto prepared_particles=particle_draws;
        if(title_scene && !prepared_particles.empty() &&
            std::all_of(prepared_particles.begin(),prepared_particles.end(),
                [](const auto &draw){return draw.scene_sort_depth.has_value();})) {
            // Particle locations and attached engine glows share original
            // type3 non-plane depth records (175EA0/1E4C0,42850,1E700).
            std::stable_sort(prepared_particles.begin(),prepared_particles.end(),
                [](const auto &a,const auto &b){return *a.scene_sort_depth<*b.scene_sort_depth;});
            unsigned boundary=0;
            for(auto &draw:prepared_particles) {
                while(boundary<volume_draws.size() && volume_draws[boundary].sort_depth<=*draw.scene_sort_depth)++boundary;
                draw.before_light_volume=boundary;
            }
        }
        for(const auto &view:views) {
            ViewParticleRange range;
            range.world=prepared_particles.size();range.world_count=view.world_particles.size();
            prepared_particles.insert(prepared_particles.end(),view.world_particles.begin(),view.world_particles.end());
            range.foreground=prepared_particles.size();range.foreground_count=view.foreground_particles.size();
            prepared_particles.insert(prepared_particles.end(),view.foreground_particles.begin(),view.foreground_particles.end());
            view_particle_ranges.push_back(range);
        }
        if(!prepared_particles.empty()) {
            if(!particle_draws.empty() && prepared_particles[particle_draws.size()-1].before_light_volume>volume_draws.size())
                throw FormatError("particle transparent order exceeds the supplied glow groups");
            if(!particle_renderer)particle_renderer=std::make_unique<ParticleRenderer>(
                physical,device,queue,queue_family,render_pass,shader_directory,sampler_mirror_clamp);
        }
        std::map<const ParticleMaterial*,std::optional<RendererParticleProgramConfiguration>> particle_programs;
        for(const auto& draw:prepared_particles)if(!particle_programs.contains(draw.material.get())) {
            std::string diagnostic;
            particle_programs.emplace(draw.material.get(),particle_renderer->try_program(draw.material,diagnostic));
        }
        const bool scene_particles=std::any_of(prepared_particles.begin(),prepared_particles.end(),[&](const auto &draw) {
            return particle_programs.at(draw.material.get()).has_value() && draw.material &&
                std::any_of(draw.material->pass.textures.begin(),draw.material->pass.textures.end(),
                    [](const auto &binding){return binding.external==23;});
        });
        if(scene_particles && !particle_scene.view && can_capture) {
            make_post_image(particle_scene,extent,format,VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        }
        std::vector<std::optional<ParticlePreparedViewBounds>> prepared_bounds;
        if(!prepared_particle_views.empty())prepared_bounds.resize(prepared_particles.size());
        for(const auto &use:prepared_particle_views) {
            if(use.device_address()!=NativeRuntimeAddress{reinterpret_cast<std::uintptr_t>(device)})
                throw FormatError("Particle prepared view belongs to another native renderer");
            const auto state=use.published_state();
            const auto &input=use.state();
            if(!particle_renderer || state.generation!=target_generation || state.local_view>=views.size() ||
               !views[state.local_view].full_surface)
                throw FormatError("Prepared particle view lacks its actual full-surface local view");
            const auto &target_view=views[state.local_view];
            auto physical=full_surface_viewport({target_view.left,target_view.top,target_view.width,target_view.height},extent.width,extent.height);
            if(target_view.source_ui_viewport) {
                const auto&r=*target_view.source_ui_viewport;
                physical={float(r[1]),float(r[0]),float(r[3]-r[1]),float(r[2]-r[0])};
            }
            const int left=std::max(0,int(physical.left)),top=std::max(0,int(physical.top));
            const int right=std::min(int(extent.width),int(physical.left+physical.width));
            const int bottom=std::min(int(extent.height),int(physical.top+physical.height));
            if(state.scissor!=std::array<std::int32_t,4>{left,top,right-left,bottom-top})
                throw FormatError("Prepared particle view differs from the actual submitting view rectangle");
            const auto &range=view_particle_ranges[state.local_view];
            const auto first=state.foreground?range.foreground:range.world;
            const auto count=state.foreground?range.foreground_count:range.world_count;
            const auto &v=state.viewport;const auto&s=state.scissor;
            for(std::size_t n=first;n<first+count;++n) {
                auto &draw=prepared_particles[n];const auto& program=particle_programs.at(draw.material.get());
                if(!program)continue;
                if(program->layout!=state.layout || program->classification<7 || program->classification>9 ||
                   std::memcmp(draw.vertex.constants.data(),state.camera_constants.data(),12*sizeof(ShaderVector)) ||
                   (draw.vertex.clip_range!=input.vertex_clip && draw.vertex.clip_range!=state.vertex_clip) ||
                   (draw.depth.clip_range!=input.depth_clip && draw.depth.clip_range!=state.depth_clip) ||
                   draw.depth.parameters!=state.depth_parameters)
                    throw FormatError("Particle draw differs from its original prepared camera publication");
                // Read the published allocation before prepare replaces its
                // arena. These bytes become each actual draw's GPU inputs.
                std::copy(state.camera_constants.begin(),state.camera_constants.end(),draw.vertex.constants.begin());
                draw.vertex.clip_range=state.vertex_clip;draw.depth.clip_range=state.depth_clip;
                prepared_bounds[n]=ParticlePreparedViewBounds{{v[0],v[1],v[2],v[3],v[4],v[5]},
                    {{s[0],s[1]},{unsigned(s[2]),unsigned(s[3])}}};
            }
        }
        prepared_particle_views.clear();
        if(particle_renderer)particle_renderer->prepare(prepared_particles,{particle_scene.view},prepared_bounds);
        if(particle_renderer)for(const auto& diagnostic:particle_renderer->take_resource_diagnostics())
            std::cerr<<"Particle resource: "<<diagnostic<<'\n';
#endif
        std::vector<std::pair<std::size_t,std::size_t>> decal_ranges(views.size());
#if HALO2_SOURCE_DECALS_AVAILABLE
        // A single view's decals are already one contiguous range; several
        // views are joined in view order.
        std::vector<SourceDecalDraw> joined_decals;
        std::span<const SourceDecalDraw> prepared_decals;
        if(views.size()==1){decal_ranges[0]={0,views[0].source_decals.size()};prepared_decals=views[0].source_decals;}
        else {
            for(std::size_t i=0;i<views.size();++i){decal_ranges[i]={joined_decals.size(),views[i].source_decals.size()};joined_decals.insert(joined_decals.end(),views[i].source_decals.begin(),views[i].source_decals.end());}
            prepared_decals=joined_decals;
        }
        if(!prepared_decals.empty() && !decal_renderer) {
            if(!source_world_device.geometry_shader_enabled || !source_world_device.depth_clamp_enabled)
                throw FormatError("Cached decal W-depth needs enabled geometry/depth-clamp features");
            decal_renderer=std::make_unique<SourceDecalRenderer>(physical,device,queue,queue_family,render_pass,shader_directory);
        }
        if(decal_renderer)decal_renderer->prepare(prepared_decals);
#endif
        std::vector<std::size_t> contrail_first(views.size());
#if HALO2_SOURCE_CONTRAILS_AVAILABLE
        std::vector<SourceContrailDraw> joined_contrails;
        std::span<const SourceContrailDraw> prepared_contrails;
        if(views.size()==1){contrail_first[0]=0;prepared_contrails=views[0].contrails;}
        else {
            for(std::size_t i=0;i<views.size();++i){contrail_first[i]=joined_contrails.size();joined_contrails.insert(joined_contrails.end(),views[i].contrails.begin(),views[i].contrails.end());}
            prepared_contrails=joined_contrails;
        }
        if(!prepared_contrails.empty() && !contrail_renderer) {
            if(!source_world_device.geometry_shader_enabled || !source_world_device.depth_clamp_enabled)
                throw FormatError("Contrail W-depth needs enabled geometry/depth-clamp features");
            contrail_renderer=std::make_unique<SourceContrailRenderer>(physical,device,queue,queue_family,render_pass,shader_directory);
        }
        if(contrail_renderer)contrail_renderer->prepare(prepared_contrails);
#else
        for(const auto &v:views)if(!v.contrails.empty())throw FormatError("Original contrail graphics unavailable");
#endif
        std::vector<std::vector<std::size_t>> weather_draw_ranges(views.size());
        std::size_t weather_draw_index=0;
        for(std::size_t view=0;view<views.size();++view)for(const auto &draw:views[view].weather_points) {
            if(!draw.sprite)throw FormatError("live weather point has no authored sprite");
            if(!weather_sprite_sampler) {
                VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
                sampler.minFilter=sampler.magFilter=VK_FILTER_LINEAR;
                sampler.mipmapMode=VK_SAMPLER_MIPMAP_MODE_LINEAR;
                sampler.addressModeU=sampler.addressModeV=sampler.addressModeW=VK_SAMPLER_ADDRESS_MODE_REPEAT;
                sampler.maxLod=VK_LOD_CLAMP_NONE;
                check(vkCreateSampler(device,&sampler,nullptr,&weather_sprite_sampler),"create authored snow sampler");
            }
            auto [texture,inserted]=weather_sprites.try_emplace(draw.sprite);
            if(inserted)upload_texture(*draw.sprite,texture->second);
            if(weather_draw_index==weather_point_renderers.size())
                weather_point_renderers.push_back(std::make_unique<SourceWeatherPointRender>(
                    SourceWeatherPointRenderContext{physical,device,render_pass,shader_directory,
                        weather_large_points,source_world_device.depth_clamp_enabled}));
            SourceWeatherPointPacket packet{draw.vertex_program,draw.camera,draw.pixel,draw.points,
                texture->second.view,weather_sprite_sampler,VK_FORMAT_BC3_UNORM_BLOCK,
                {draw.sprite->width,draw.sprite->height},unsigned(draw.sprite->mips.size()),
                {draw.clip_range,{float(extent.width),float(extent.height),0,0},0,0,7,true,true,1,1,
                    false,SourceWeatherPointSpriteCoordinates::OriginalGlRawRowsUpperLeft}};
            weather_point_renderers[weather_draw_index]->prepare_world(packet);
            weather_draw_ranges[view].push_back(weather_draw_index++);
        }
        std::vector<std::vector<std::size_t>> weather_line_ranges(views.size());
        std::size_t weather_line_index=0;
        for(std::size_t view=0;view<views.size();++view)for(const auto &draw:views[view].weather_lines) {
            if(weather_line_index==weather_line_renderers.size())
                weather_line_renderers.push_back(std::make_unique<SourceWeatherLineRender>(
                    SourceWeatherLineRenderContext{physical,device,render_pass,shader_directory,
                        source_world_device.geometry_shader_enabled,weather_wide_lines,
                        source_world_device.depth_clamp_enabled}));
            SourceWeatherLinePacket packet{draw.vertex_program,draw.camera,draw.pixel,draw.vertices,
                {draw.clip_range,{float(extent.width),float(extent.height),0,0},0,0,
                    draw.line_width,7,true,true,false}};
            weather_line_renderers[weather_line_index]->prepare(packet);
            weather_line_ranges[view].push_back(weather_line_index++);
        }
        retire_weather_aliases();
        while(weather_aliases.size()<views.size()) {
            weather_aliases.push_back({});
            weather_alias_pending.push_back(false);
        }
        std::vector<std::vector<std::size_t>> weather_plate_ranges(views.size());
        std::size_t weather_plate_index=0;
        for(std::size_t view=0;view<views.size();++view)if(!views[view].weather_plates.empty()) {
            if(!weather_aliases[view])weather_aliases[view]=std::make_unique<SourceWeatherDepthAlias>(
                SourceWeatherDepthAliasContext{physical,device,queue_family,shader_directory});
            weather_aliases[view]->prepare(extent);
            const auto alias=weather_aliases[view]->prepared_binding();
            if(!weather_sprite_sampler) {
                VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
                sampler.minFilter=sampler.magFilter=VK_FILTER_LINEAR;sampler.mipmapMode=VK_SAMPLER_MIPMAP_MODE_LINEAR;
                sampler.addressModeU=sampler.addressModeV=sampler.addressModeW=VK_SAMPLER_ADDRESS_MODE_REPEAT;
                sampler.maxLod=VK_LOD_CLAMP_NONE;
                check(vkCreateSampler(device,&sampler,nullptr,&weather_sprite_sampler),"create authored plate layer sampler");
            }
            for(const auto &draw:views[view].weather_plates) {
                if(!draw.submission.result.program)throw FormatError("live weather plate queued a source no-draw return");
                if(weather_plate_index==weather_plate_renderers.size())
                    weather_plate_renderers.push_back(std::make_unique<SourceWeatherPlateRender>(
                        SourceWeatherPlateRenderContext{physical,device,render_pass,shader_directory,
                            source_world_device.depth_clamp_enabled}));
                SourceWeatherPlatePacket packet{};packet.vertex_program=draw.vertex_program;
                packet.pixel=*draw.submission.result.program;packet.scroll=draw.submission.scroll;
                for(unsigned vertex=0;vertex<4;++vertex)packet.vertices[vertex].registers=draw.submission.vertices[vertex].registers;
                packet.clip_range=draw.clip_range;packet.surface={float(extent.width),float(extent.height),0,0};
                packet.clip_regions[0]={draw.rectangle[1],draw.rectangle[0],draw.rectangle[3],draw.rectangle[2]};
                packet.depth_clamp=true;packet.depth_clipping=true;
                packet.textures[0]={alias.view,alias.sampler,alias.format,alias.extent,alias.mips};
                for(unsigned layer=0;layer<3;++layer) {
                    const auto *source=draw.layers[layer];
                    if(!source||source->layers!=1||source->depth||source->format!=11)
                        throw FormatError("live weather plate needs owned decoded DXT45 RGBA layers");
                    auto [texture,inserted]=weather_sprites.try_emplace(source);
                    if(inserted)upload_texture(*source,texture->second);
                    packet.textures[layer+1]={texture->second.view,weather_sprite_sampler,VK_FORMAT_R8G8B8A8_UNORM,
                        {source->width,source->height},texture->second.mip_count};
                }
                weather_plate_renderers[weather_plate_index]->prepare(draw.submission.caller,packet);
                weather_plate_ranges[view].push_back(weather_plate_index++);
            }
        }
        flush_texture_uploads();
        if(title_scene && bloom_threshold) {
            const auto bloom=menu_bloom(*bloom_threshold);
            const auto raster=frontend_post_raster(extent.width,extent.height,160,120);
            for(unsigned i=0;i<6;++i) {
                const auto &program=i==0?bloom.threshold:i==5?bloom.composite:bloom.blur;
                const auto path=native_fragment_kernel_path("bloom",program.words);
                postprocess_pipelines[i]=(i==5?bloom_composite_pipelines:bloom_filter_pipelines).at(path);
                const auto colors=native_fragment_uniform_words(program.words);
                const ShaderVector controls{i<5?bloom.radii[i]:0,i==5?viewport.width:float(bloom_extent.width),
                    i==5?viewport.height:float(bloom_extent.height),0};
                // Threshold fills the padded raster at the original texel
                // spacing. Blur operates on it; composite crops its margins.
                const ShaderVector source=i==0?raster.source:i==5?raster.crop:ShaderVector{0,0,1,1};
                void *mapped{};check(vkMapMemory(device,bloom_memories[i],0,272,0,&mapped),"map bloom constants");
                std::memcpy(mapped,colors.data(),240);std::memcpy(static_cast<std::byte*>(mapped)+240,controls.data(),16);
                std::memcpy(static_cast<std::byte*>(mapped)+256,source.data(),16);
                vkUnmapMemory(device,bloom_memories[i]);
            }
        }
        if(title_scene && scene_filter) {
            postprocess_pipelines[6]=scene_filter_pipelines.at(native_fragment_kernel_path("bloom",scene_filter->words));
            const auto colors=native_fragment_uniform_words(scene_filter->words);
            const ShaderVector controls{0,viewport.width,viewport.height,0};
            const ShaderVector source{viewport.x/extent.width,viewport.y/extent.height,
                viewport.width/extent.width,viewport.height/extent.height};
            void *mapped{};check(vkMapMemory(device,bloom_memories[6],0,272,0,&mapped),"map title color filter");
            std::memcpy(mapped,colors.data(),240);
            std::memcpy(static_cast<std::byte*>(mapped)+240,controls.data(),16);
            std::memcpy(static_cast<std::byte*>(mapped)+256,source.data(),16);
            vkUnmapMemory(device,bloom_memories[6]);
        }
        if(atmosphere) {
            if(mainmenu_fog)update_menu_fog_inputs(*atmosphere,*mainmenu_fog);
            else update_menu_fog_inputs(*atmosphere,
                title_atmosphere_source->sample(camera.position,{forward.x,forward.y,forward.z}));
        }
        const auto menu_fog=atmosphere?menu_fog_draw(*atmosphere,camera.position):std::nullopt;
        if(atmosphere) {
            if(menu_fog) {
                fog_pipeline=fog_pipelines.at(native_fragment_kernel_path("fog",menu_fog->program.words));
                const auto colors=native_fragment_uniform_words(menu_fog->program.words);
                void *mapped{};check(vkMapMemory(device,fog_memory,0,272,0,&mapped),"map fog constants");
                std::memcpy(mapped,colors.data(),240);
                std::memcpy(static_cast<std::byte*>(mapped)+240,menu_fog->lookup_coordinates.data(),32);
                vkUnmapMemory(device,fog_memory);
            }
            if(title_scene && atmosphere->patchy) {
                const Vec3 f{forward.x,forward.y,forward.z};
                const auto &patch=*atmosphere->patchy;
                const auto state_before=patchy_state;
                const auto seed_before=patchy_random;
                const float haze_fov=camera_vertical_field_of_view(camera,4.f/3.f);
                const float haze_time=float(SDL_GetTicks64())*.001f;
                // Preserve the original haze state/scroll and noise scale in
                // the centered image. Extend its clip-space rows to cover the
                // added scenery rather than stretching the original noise.
                // 2BB1C ->2FD90 ->132D0 copies this inverse view directly to
                // 48568C, consumed by27AA0. Reconstructing a look basis here
                // changes the original normalization and rounding order.
                auto frame=patchy_fog_frame(patch,patchy_state,patchy_random,menu_projection->bank.inverse_view,f.z,
                    haze_fov,3.f/4.f,haze_time);
                const auto raster=frontend_post_raster(extent.width,extent.height,320,240);
                // Observation only: preserve all float/seed bits, including
                // both sides of retained history and the pre-extension rows.
                // No captured value is read back into rendering.
                if(const auto *directory=std::getenv("HALO2_MENU_HAZE_TRACE");directory && *directory) {
                    static_assert(sizeof(PatchyFogState)==136);
                    static_assert(sizeof(Transform)==52);
                    const auto ordinal=patchy_trace_frame++;
                    haze_trace_path=std::filesystem::path(directory)/("frame-"+std::to_string(ordinal));
                    std::filesystem::create_directories(*haze_trace_path);
                    const std::array<float,6> arguments{f.z,haze_fov,haze_time,3.f/4.f,.015625f,1024.f};
                    const std::array<float,19> definition{
                        patch.color.x,patch.color.y,patch.color.z,
                        patch.density[0],patch.density[1],patch.distance[0],patch.distance[1],
                        std::bit_cast<float>(patch.flags),patch.rotation,patch.strafe,patch.zoom,patch.noise_scale,
                        patch.vertical_forward,patch.vertical_up,patch.opacity_up,patch.animation_period,
                        patch.constant_wind.x,patch.constant_wind.y,patch.constant_wind.z};
                    const std::array<std::uint32_t,2> seeds{seed_before,patchy_random};
                    const auto source_frame=haze_trace_frame(frame);
                    std::array<std::uint32_t,180> programs;
                    std::copy(frame.noise.words.begin(),frame.noise.words.end(),programs.begin());
                    std::copy(frame.cached.words.begin(),frame.cached.words.end(),programs.begin()+60);
                    std::copy(frame.direct.words.begin(),frame.direct.words.end(),programs.begin()+120);
                    const auto write=[&](const char *name,const auto &value) {
                        write_haze_trace(*haze_trace_path/name,&value,sizeof(value));
                    };
                    write("view.bin",menu_projection->bank.inverse_view);
                    write("arguments.bin",arguments);write("patch.bin",definition);
                    write("state.before.bin",state_before);write("state.after.bin",patchy_state);
                    write("seed.bin",seeds);write("source-frame.bin",source_frame);write("programs.bin",programs);
                    std::ofstream metadata(*haze_trace_path/"metadata.tsv");
                    metadata<<"version\tH2LIVEHAZEV1\nsequence\t"<<ordinal
                        <<"\nsurface\t"<<extent.width<<'\t'<<extent.height
                        <<"\nviewport\t"<<viewport.x<<'\t'<<viewport.y<<'\t'<<viewport.width<<'\t'<<viewport.height
                        <<"\nnoise\t"<<patchy_extent.width<<'\t'<<patchy_extent.height
                        <<"\nnormal_reference_rectangle\t0\t0\t480\t640\npatchy_datum\t"
                        <<(mainmenu_fog?mainmenu_fog->patchy_datum:0xffffffffu)<<'\n';
                    if(!metadata)throw FormatError("cannot write live title haze trace metadata");
                }
                for(auto& row:frame.rows) {
                    if(raster.scale[0]!=1)row[0]*=raster.scale[0];
                    if(raster.scale[1]!=1)row[1]*=raster.scale[1];
                }
                std::array<PatchyFogQuad,2> quads{{
                    patchy_fog_noise_quad(frame,float(patchy_extent.width),float(patchy_extent.height)),
                    patchy_fog_direct_quad(patch,viewport.width,viewport.height,
                        float(patchy_extent.width),float(patchy_extent.height))}};
                if(raster.crop!=ShaderVector{0,0,1,1}) {
                    for(unsigned corner=0;corner<4;++corner)for(unsigned axis=0;axis<2;++axis) {
                        auto& coordinate=quads[1].attributes[16+corner][axis];
                        const auto size=axis?raster.height:raster.width;
                        coordinate=float((double(size)-raster.required[axis])*.5)+
                            (coordinate==0?0.f:float(raster.required[axis]));
                    }
                }
                for(unsigned i=0;i<quads.size();++i) {
                    void *mapped{};
                    check(vkMapMemory(device,patchy_quad_memories[i],0,sizeof(PatchyFogQuad),0,&mapped),"map completed haze quad");
                    std::memcpy(mapped,&quads[i],sizeof(PatchyFogQuad));vkUnmapMemory(device,patchy_quad_memories[i]);
                    if(haze_trace_path)write_haze_trace(*haze_trace_path/(i?"direct.quad.bin":"noise.quad.bin"),
                        &quads[i],sizeof(PatchyFogQuad));
                }
                if(haze_trace_path) {
                    const auto extended_frame=haze_trace_frame(frame);
                    write_haze_trace(*haze_trace_path/"extended-frame.bin",&extended_frame,sizeof(extended_frame));
                }
                const float inverse=1.f/std::max(.0001f,patch.distance[1]-patch.distance[0]);
                for(unsigned i=0;i<2;++i) {
                    const auto &program=i?frame.direct:frame.noise;
                    const auto path=native_fragment_kernel_path(i?"patchy-composite":"patchy-noise",program.words);
                    if(i)patchy_composite_pipeline=patchy_composite_pipelines.at(path);
                    else patchy_noise_pipeline=patchy_noise_pipelines.at(path);
                    PatchyFogUniform uniform;
                    uniform.program=native_fragment_uniform_words(program.words);uniform.rows=frame.rows;
                    uniform.controls={frame.vertical,float(i?extent.width:patchy_extent.width),
                        float(i?extent.height:patchy_extent.height),0};
                    uniform.lookup={1024.f*inverse,0,0.f-patch.distance[0]*inverse,0};
                    uniform.combiner_constants=patchy_fog_combiner_constants(program);
                    void *mapped{};check(vkMapMemory(device,patchy_memories[i],0,sizeof(uniform),0,&mapped),"map patchy fog constants");
                    std::memcpy(mapped,&uniform,sizeof(uniform));
                    vkUnmapMemory(device,patchy_memories[i]);
                    if(haze_trace_path)write_haze_trace(*haze_trace_path/(i?"direct.uniform.bin":"noise.uniform.bin"),
                        &uniform,sizeof(uniform));
                }
            }
            const auto constants=menu_fog_constants(*atmosphere,camera.position,
                {forward.x,forward.y,forward.z});
            for(std::size_t i=0;i<material_uniforms.size();++i) {
                auto &u=material_uniforms[i];
                if(native_world_kernel_indices[i]==~0u || u.fog_constants==constants)continue;
                u.fog_constants=constants;
                mark_material_changed(i);
            }
            for(const auto &[index,pass]:planar_passes) {
                auto &u=material_uniforms[index];
                const auto program=menu_planar_fog_program(pass,*atmosphere,camera.position);
                if(u.program==program.words)continue;
                u.program=program.words;
                mark_material_changed(index);
            }
            // The source-selected implementation children have independent
            // descriptors. Complete their live fog externs in the title bank,
            // just as the per-view bank below does for ordinary world views.
            if(mainmenu_fog)for(const auto &children:world_planar_materials)
                for(const auto index:children)if(index!=~0u) {
                    auto &u=material_uniforms[index];
                    const auto program=bsp_planar_fog_program(
                        fog_material_passes.at(index),*mainmenu_fog);
                    if(u.program==program.words)continue;
                    u.program=program.words;
                    mark_material_changed(index);
                }
        }
        // 33980's view-direction RGB extern also belongs to the main camera
        // path. Per-view banks below replace only these selected channels.
        const auto update_view_direction=[&](unsigned index,const MaterialPass &pass) {
            if(!global_material_roots[material_roots[index]])return;
            const auto &mappings=view_direction_remaps[index];
            if(mappings.empty())return;
            auto &uniform=material_uniforms[index];
            PixelProgram program{uniform.program,material_fragment_offsets[index]};
            const auto forward=camera.oriented?camera.forward:direction(camera.yaw,camera.pitch);
            const std::array<ShaderVector,1> colors{{{forward.x,forward.y,forward.z,0}}};
            remap_pixel_externs(program,{},colors,mappings,pass.fragments,fog_material_switches.at(index));
            if(uniform.program==program.words)return;
            uniform.program=program.words;
            mark_material_changed(index);
        };
        if(reference_view_direction_scan) {
            for(const auto &[index,pass]:fog_material_passes)
                update_view_direction(index,pass);
        } else {
            for(const auto &[index,pass]:view_direction_materials)
                update_view_direction(index,*pass);
        }
        // Only materials whose wanted frames changed can differ from the bound
        // ones (the two start equal and wanted is written only by
        // update_material_constants). HALO2_REFERENCE_ANIMATED_FRAME_SCAN=1
        // restores the scan over every material (~105k x 4 stages per frame).
        static const bool reference_frame_scan=[]{const auto *p=std::getenv("HALO2_REFERENCE_ANIMATED_FRAME_SCAN");return p && *p;}();
        std::sort(frame_dirty_materials.begin(),frame_dirty_materials.end());
        std::vector<std::uint32_t> every_material;
        if(reference_frame_scan){every_material.resize(animated_textures.size());std::iota(every_material.begin(),every_material.end(),0u);}
        for(const auto i:reference_frame_scan?every_material:frame_dirty_materials) for(unsigned stage=0;stage<4;++stage) {
            if(wanted_frames[i][stage]==bound_frames[i][stage]) continue;
            const auto &frames=animated_textures[i][stage];
            if(wanted_frames[i][stage]>=frames.size()) throw FormatError("animated texture frame outside GPU images");
            const auto &texture=frames[wanted_frames[i][stage]];
            if(texture.cube_view && !sampler_non_seamless_cube)
                throw FormatError("original animated cube face filtering requires VK_EXT_non_seamless_cube_map");
            const VkDescriptorImageInfo image{stage_samplers[i][stage],texture.depth?image_fallback.view:texture.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            const VkDescriptorImageInfo cube{stage_samplers[i][stage],texture.cube_view?texture.cube_view:cube_fallback.cube_view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            const VkDescriptorImageInfo volume{stage_samplers[i][stage],texture.depth?texture.view:volume_fallback.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet writes[3]{};
            for(unsigned k=0;k<3;++k) {
                writes[k]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};writes[k].dstSet=textures[i].descriptor;
                writes[k].dstBinding=k?k+4:stage;writes[k].dstArrayElement=k?stage:0;
                writes[k].descriptorCount=1;writes[k].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                writes[k].pImageInfo=k==2?&volume:k==1?&cube:&image;
            }
            {vkUpdateDescriptorSets(device,3,writes,0,nullptr);observe_descriptor_writes(writes,3);}
            for(const auto &[key,descriptor]:material_descriptor_range(geometry_descriptors,i)) {
                for(auto &write:writes)write.dstSet=descriptor;
                {vkUpdateDescriptorSets(device,3,writes,0,nullptr);observe_descriptor_writes(writes,3);}
            }
            if(scope_descriptors[i]) {
                for(auto &write:writes)write.dstSet=scope_descriptors[i];
                // Extern27 has a live copy producer during FP, never an
                // animated stage0 bitmap. Other authored stages still move.
                if(stage!=0){vkUpdateDescriptorSets(device,3,writes,0,nullptr);observe_descriptor_writes(writes,3);}
            }
            bound_frames[i][stage]=wanted_frames[i][stage];
        }
        for(const auto i:frame_dirty_materials)frame_dirty[i]=0;
        frame_dirty_materials.clear();
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
        const bool source_title_first=!menu_world_reported;
        const auto source_title_draws=prepare_menu_world(mainmenu_world,camera,viewport,title_scene,views);
        std::size_t source_base_recorded{},source_fog_recorded{};
#endif
        if(!changed_materials.empty()) {
            void *mapped;
            mapped=material_mapping;
            for(const auto i:changed_materials)
                std::memcpy(static_cast<std::byte*>(mapped)+material_stride*i,
                            &material_uniforms[i],sizeof(MaterialUniform));
            for(const auto index:changed_materials)material_pending[index]=0;
            changed_materials.clear();
        }
        if(!changed_vertex_banks.empty()) {
            void *mapped;
            check(vkMapMemory(device,vertex_bank_memory,0,VK_WHOLE_SIZE,0,&mapped),"map changed draw vertex globals");
            for(const auto i:changed_vertex_banks)
                std::memcpy(static_cast<std::byte*>(mapped)+vertex_bank_stride*i,
                            &vertex_bank_uniforms[i],sizeof(VertexBankUniform));
            vkUnmapMemory(device,vertex_bank_memory);
            for(const auto index:changed_vertex_banks)vertex_bank_pending[index]=0;
            changed_vertex_banks.clear();
        }
        measure(frame_timing.global_constants_ms);
        if(views.size()>4)throw FormatError("too many simultaneous model viewports");
        if(bsp_postprocess && !views.empty()) {
            std::vector<BspPostprocessView> post_views;
            const float scale=std::min(float(extent.width)/640.f,float(extent.height)/480.f);
            for(const auto &view:views) {
                if(!view.atmosphere)throw FormatError("BSP postprocess view has no atmosphere");
                const float sx=view.full_surface?float(extent.width)/640.f:scale;
                const float sy=view.full_surface?float(extent.height)/480.f:scale;
                const int left=int((view.full_surface?0.f:(float(extent.width)-640.f*scale)*.5f)+view.left*sx);
                const int top=int((view.full_surface?0.f:(float(extent.height)-480.f*scale)*.5f)+view.top*sy);
                VkRect2D rectangle{{left,top},{unsigned(view.width*sx),unsigned(view.height*sy)}};
                if(view.full_surface) {
                    const auto physical=full_surface_viewport({view.left,view.top,view.width,view.height},extent.width,extent.height);
                    rectangle={{int(physical.left),int(physical.top)},{unsigned(physical.width),unsigned(physical.height)}};
                }
                if(view.source_ui_viewport) {
                    const auto &r=*view.source_ui_viewport;
                    rectangle={{r[1],r[0]},{unsigned(r[3]-r[1]),unsigned(r[2]-r[0])}};
                }
                post_views.push_back({view.camera,*view.atmosphere,rectangle,
                    source_player_bloom_screen_context(std::int16_t(post_views.size())),
                    view.projection_clip_planes.value_or(Vec2{.015625f,1024.f})});
                // TU1.5 targets7/8 are quarter-size images of the 640x480
                // raster, and every view owns its part of them. Each native
                // view keeps that original raster for bloom at any drawable
                // size, aspect or split layout, so the glow keeps its original
                // extent in the picture instead of shrinking with resolution.
                static const bool physical_bloom=[]{const auto* value=std::getenv("HALO2_REFERENCE_PHYSICAL_BLOOM");return value && *value;}();
                if(!title_scene && !active_detail && !physical_bloom) {
                    Vec2 logical{float(view.width),float(view.height)};
                    if(view.source_ui_viewport)logical={float(rectangle.extent.width)*640.f/float(extent.width),
                        float(rectangle.extent.height)*480.f/float(extent.height)};
                    if(logical.x>=1 && logical.y>=1)post_views.back().source_logical_extent=logical;
                }
            }
            bsp_postprocess->cinematic_bloom(campaign_cinematic,campaign_bloom);
            bsp_postprocess->prepare(post_views,views.front().effect_time);
        }
        if(scope_render) {
            std::vector<std::optional<ScopeCopyFrame>> frames;
            frames.reserve(views.size());
            for(const auto &view:views)frames.push_back(view.scope);
            scope_render->prepare(frames);
        }
        struct PreparedViewMaterialInputs {
            std::array<ShaderVector,6> fog{};
            std::array<ShaderVector,1> direction{};
            MenuFogExterns fog_externs{};
            std::vector<const ObjectLightingState *> lighting;
            std::vector<float> camouflage;
            const ObjectLightingState* light(unsigned root)const {
                return lighting.empty()?nullptr:lighting[root];
            }
            float fade(unsigned root)const {
                return camouflage.empty()?0.f:camouflage[root];
            }
        };
        std::vector<PreparedViewMaterialInputs> prepared_views;
        prepared_views.reserve(views.size());
        for(const auto &view:views) {
            auto &prepared=prepared_views.emplace_back();
            const auto forward=view.camera.oriented?view.camera.forward:direction(view.camera.yaw,view.camera.pitch);
            prepared.direction={{{forward.x,forward.y,forward.z,0}}};
            if(view.atmosphere) {
                prepared.fog=bsp_fog_constants(*view.atmosphere,view.camera.position,forward);
                prepared.fog_externs=bsp_fog_externs(*view.atmosphere);
            }
            // Overlay children share their root's first matching owner range.
            // Rebuild from the current view every frame; no lighting/pose state
            // is retained across frames or shared between local players.
            if(!view.object_lighting.empty())prepared.lighting.resize(material_count);
            if(!view.camouflage.empty())prepared.camouflage.resize(material_count);
            std::vector<bool> camouflage_bound(prepared.camouflage.size());
            for(const auto &binding:view.camouflage) {
                (void)source_camouflage_fade_byte(binding.primary);
                if(binding.first_material>material_count || binding.material_count>material_count-binding.first_material)
                    throw FormatError("Camouflage owner range outside resident materials");
                for(unsigned root=binding.first_material;root<binding.first_material+binding.material_count;++root) {
                    if(camouflage_bound[root] && prepared.camouflage[root]!=binding.primary)
                        throw FormatError("Camouflage root has conflicting owners in one view");
                    camouflage_bound[root]=true;prepared.camouflage[root]=binding.primary;
                }
            }
            std::size_t unbound=material_count;
            for(const auto &binding:view.object_lighting) {
                // Once all roots have their first match, the old root-major
                // search also stops before examining any later bindings.
                if(!unbound)break;
                if(binding.first_material>material_count || binding.material_count>material_count-binding.first_material)
                    throw FormatError("object lighting material range outside renderer");
                for(unsigned root=binding.first_material;root<binding.first_material+binding.material_count;++root)
                    if(!prepared.lighting[root]) {prepared.lighting[root]=&binding.state;--unbound;}
            }
        }
        active_forward_pipeline_indices.prepare(forward_pipeline_indices);
        for(std::size_t i=0;i<views.size();++i)view_native_pipeline_indices[i].prepare(forward_pipeline_indices);
        const auto admit_combiner=[&](std::size_t m,const MaterialUniform &uniform) {
            return native_forward_pipeline(unsigned(m),uniform);
        };
        // Keep variant creation and diagnostics in ascending slot order.
        std::sort(global_slots.begin(),global_slots.end());
        for(const auto m:global_slots) {
            const auto pipeline=admit_combiner(m,material_uniforms[m]);
            if(pipeline==forward_pipeline_indices[m])continue;
            active_forward_pipeline_indices.set(m,pipeline);
            for(std::size_t i=0;i<views.size();++i)view_native_pipeline_indices[i].set(m,pipeline);
        }
        const auto *uncached_bindings=std::getenv("HALO2_REFERENCE_UNCACHED_VIEW_BINDINGS");
        const bool cache_view_bindings=!(uncached_bindings && *uncached_bindings);
        const auto apply_view_material=[&](MaterialUniform &uniform,const ModelView &view,std::size_t m,
                                             const ObjectLightingState *owner_light=nullptr,
                                             const ObjectColors *owner_colors=nullptr,const ShaderInput *owner_input=nullptr,
                                             const float *owner_camouflage=nullptr,std::uint32_t *owner_blend=nullptr,
                                             const ObjectColors *owner_render_colors=nullptr,bool native_admission=true) {

            const auto &prepared=prepared_views[std::size_t(&view-views.data())];
            static const bool reference_pass_map=[]{const auto *e=std::getenv("HALO2_REFERENCE_FOG_PASS_MAP");return e && *e;}();
            const auto& bindings=material_bindings.at(m);
            const MaterialPass *fog_pass=nullptr;
            if(reference_pass_map){const auto at=fog_material_passes.find(unsigned(m));if(at!=fog_material_passes.end())fog_pass=&at->second;}
            else fog_pass=bindings.pass;
            const auto switches=[&]() -> const auto& {
                if(!reference_pass_map && bindings.switches)return *bindings.switches;
                return std::as_const(fog_material_switches).at(unsigned(m));
            };
            if(source_material_layers[m]==18 || source_material_layers[m]==19) {
                const auto &selected=fog_material_passes.at(unsigned(m));
                std::array<float,40> scalars{};scalars[37]=prepared.fade(material_roots[m]);
                std::array<ShaderVector,42> colors{};
                if(view.camouflage_fog) {
                    const auto fog=source_shader_fog_externs(*view.camouflage_fog);
                    scalars[39]=fog.scalar39;
                    std::copy(fog.color41.begin(),fog.color41.end(),colors[41].begin());
                }
                PixelProgram program{uniform.program,material_fragment_offsets[m]};
                remap_pixel_externs(program,scalars,colors,selected.pixel_externs,selected.fragments,switches());
                ShaderConstants constants{uniform.vertex_attributes,uniform.vertex_constants};
                (void)remap_source_vertex_externs(constants,scalars,colors,selected.vertex_externs);
                uniform.program=program.words;uniform.vertex_attributes=constants[0];uniform.vertex_constants=constants[1];
            }
            if(view.source_view_shader_constants) {
                const auto &source=*view.source_view_shader_constants;
                uniform.source_camera_world=source.world;
                uniform.source_camera_reflection=source.reflection;
                uniform.source_camera_foreground=source.foreground;
                // Bit1 admits only the source-owned procedural reflection
                // projection. Authored AOT programs retain their exact path.
                uniform.source_camera_control[0]=view.water_reflection_source_rendering?3u:1u;
                const auto layer=source_material_layers[m];
                uniform.source_camera_control[1]=layer && source_shader_layer_stipple(
                    *layer,source_shader_gameplay_frame_type);
                // Preserve the original observed physical raster phase.
                // Every supplied standard target height is divisible by4.
                uniform.source_camera_control[2]=31;
            }
            if(owner_blend)*owner_blend=material_blend_colors[m];
            const auto* light=owner_light?owner_light:prepared.light(material_roots[m]);
            const auto* animation=owner_input?bindings.animation:nullptr;
            if(fog_pass && (light || owner_colors || owner_render_colors || owner_camouflage || animation)) {
                // Keep the same binding order, with a single working bank.
                // Each remap consumes the preceding stage's completed words.
                PixelProgram program{uniform.program,material_fragment_offsets[m]};
                ShaderConstants constants{uniform.vertex_attributes,uniform.vertex_constants};
                const auto& selected=switches();
                if(light) {
                    const auto brightness=material_lighting_brightness[m];
                    apply_object_lighting_bindings(program,constants,*fog_pass,*light,
                        selected,brightness[0],brightness[1]);
                }
                if(owner_colors || owner_render_colors) {
                    apply_object_render_color_bindings(program,constants,*fog_pass,
                        owner_colors?source_object_render_colors(*owner_colors):*owner_render_colors,selected);
                    if(owner_render_colors) {
                        uniform.diffuse=constants[0][10];uniform.specular=constants[0][11];
                    }
                }
                if(owner_camouflage) {
                    auto blend=material_blend_colors[m];
                    bind_object_camouflage_constants(program,constants,blend,*fog_pass,selected,*owner_camouflage);
                    if(owner_blend)*owner_blend=blend;
                }
                if(animation) {
                    animate_forward_constants(*animation,*fog_pass,selected,
                        view.effect_time,*owner_input,program,constants);
                    uniform.diffuse=constants[0][10];uniform.specular=constants[0][11];
                    std::copy_n(constants[1].begin(),8,uniform.forward_transforms.begin());
                }
                uniform.program=program.words;uniform.vertex_attributes=constants[0];uniform.vertex_constants=constants[1];
            }
            if(fog_pass && !view_direction_remaps[m].empty()) {
                PixelProgram program{uniform.program,material_fragment_offsets[m]};
                remap_pixel_externs(program,{},prepared.direction,view_direction_remaps[m],
                    fog_pass->fragments,switches());
                uniform.program=program.words;
            }
            if(view.atmosphere) {
                uniform.fog_constants=prepared.fog;
                if(fog_pass && (!cache_view_bindings || !view_fog_remaps[m].empty())) {
                    PixelProgram program{uniform.program,material_fragment_offsets[m]};
                    if(cache_view_bindings)
                        remap_pixel_externs(program,prepared.fog_externs.scalars,prepared.fog_externs.colors,
                            view_fog_remaps[m],fog_pass->fragments,switches());
                    else apply_bsp_fog_pixel_externs(program,(*fog_pass),*view.atmosphere,switches());
                    uniform.program=program.words;
                }
            }
            if(const int definition=water_material_definitions[m];definition>=0) {
                if(std::size_t(definition)>=view.water.size())throw FormatError("water material has no viewport state");
                const auto &water=view.water[definition];
                std::copy(water.constants.begin(),water.constants.end(),uniform.vertex_constants.begin()+3);
                uniform.bump_matrices=water.bump_matrices;
            }
            if(display.graphics_mode==pstencil::GraphicsMode::pStencil && pstencil_neutral_detail_stages[m])
                uniform.program=pstencil::neutral_detail_response(
                    {uniform.program,material_fragment_offsets[m]},*pstencil_neutral_detail_stages[m]).words;
            if(display.graphics_mode==pstencil::GraphicsMode::pStencil && pstencil_environment_materials[m]) {
                auto response=pstencil::adapt_environment_response({uniform.program,material_fragment_offsets[m]});
                if(const auto *reference=pstencil_environment_parameters[m]) {
                    pstencil::apply_reference_environment(*reference,response,uniform.vertex_attributes);
                    uniform.diffuse=reference->facing;uniform.specular=reference->glancing;
                }
                uniform.program=response.words;
                if(pstencil_environment_companion_slots.contains(unsigned(m)))uniform.texture_effects[1][1]|=32u;
            } else if(display.graphics_mode==pstencil::GraphicsMode::pStencil &&
                      pstencil_environment_companions[material_roots[m]]!=~0u &&
                      pstencil_combined_visors[m]) {
                PixelProgram response{uniform.program,material_fragment_offsets[m]};
                pstencil::suppress_combined_visor_environment(response);uniform.program=response.words;
            } else if(display.graphics_mode==pstencil::GraphicsMode::pStencil && pstencil_combined_environment_strengths[m]) {
                PixelProgram response{uniform.program,material_fragment_offsets[m]};
                pstencil::adapt_combined_environment_strength(response,pstencil_environment_parameters[m],pstencil_polished_armor[m]);
                uniform.program=response.words;
            }
            if(native_admission)view_native_pipeline_indices[std::size_t(&view-views.data())].set(unsigned(m),admit_combiner(m,uniform));
        };
        const auto view_material_uniform=[&](const ModelView &view,std::size_t m,auto... overrides) {
            auto uniform=material_uniforms[m];
            apply_view_material(uniform,view,m,overrides...);
            return uniform;
        };
        std::array<bool,4> view_fog_enabled{};
        std::array<VkPipeline,4> view_fog_native_pipelines{};
        if(!views.empty()) {
            void *mapped{};
            for(std::size_t i=0;i<views.size();++i) if(views[i].atmosphere) {
                if(!bsp_atmosphere)throw FormatError("viewport atmosphere gradient is unbound");
                const float camera_w=views[i].projection_clip_planes ? views[i].projection_clip_planes->y : 1024.f;
                const auto selected=bsp_fog_draw(*views[i].atmosphere,camera_w,fog_draw_controls);
                if(!selected)continue;
                view_fog_enabled[i]=true;const auto &composite=*selected;
                view_fog_native_pipelines[i]=fog_pipelines.at(native_fragment_kernel_path("fog",composite.program.words));
                const auto colors=native_fragment_uniform_words(composite.program.words);
                check(vkMapMemory(device,view_fog_memories[i],0,272,0,&mapped),"map viewport fog composite");
                std::memcpy(mapped,colors.data(),240);
                std::memcpy(static_cast<std::byte*>(mapped)+240,composite.lookup_coordinates.data(),32);
                vkUnmapMemory(device,view_fog_memories[i]);
            }
            if(water_copy_pass)for(std::size_t i=0;i<views.size();++i) {
                const auto &v=views[i];
                ShaderVector rectangle{v.left/640.f,v.top/480.f,v.width/640.f,v.height/480.f};
                if(v.full_surface) {
                    const auto physical=full_surface_viewport({v.left,v.top,v.width,v.height},extent.width,extent.height);
                    rectangle={physical.left/extent.width,physical.top/extent.height,
                               physical.width/extent.width,physical.height/extent.height};
                }
                if(v.source_ui_viewport) {
                    const auto &r=*v.source_ui_viewport;
                    rectangle={float(r[1])/extent.width,float(r[0])/extent.height,
                               float(r[3]-r[1])/extent.width,float(r[2]-r[0])/extent.height};
                }
                const auto source_taps=water_copy_taps(rectangle[2],rectangle[3]);
                const ShaderVector taps{source_taps[0][0],source_taps[0][1],source_taps[1][0],source_taps[2][1]};
                check(vkMapMemory(device,water_copy_memories[i],0,272,0,&mapped),"map water source rectangle");
                const auto program=water_copy_program();std::memcpy(mapped,program.words.data(),240);
                std::memcpy(static_cast<std::byte*>(mapped)+240,rectangle.data(),16);
                std::memcpy(static_cast<std::byte*>(mapped)+256,taps.data(),16);
                vkUnmapMemory(device,water_copy_memories[i]);
            }
        }
        measure(frame_timing.view_constants_ms);
        // Nested CPU intervals within geometry_bind_ms. Keep the enclosing
        // clock intact so the original phase totals remain comparable.
        auto bind_phase=timing_phase;
        const auto bind_interval=[&] {
            if(!measure_frames)return 0.;
            const auto now=TimingClock::now();
            return std::chrono::duration<double,std::milli>(now-std::exchange(bind_phase,now)).count();
        };
        skin_plan.validate_complete();
        std::optional<ModelSkinGpuPrepareRefusalReason> skin_cpu_fallback;
        VkResult skin_refusal_result=VK_SUCCESS;
        if(model_skin_gpu)try {
            model_skin_gpu->prepare(skin_plan.records(),skin_plan.palette(),debug_buffer,vertex_count(),debug_buffer_generation);
        } catch(const ModelSkinGpuPrepareRefused &refusal) {
            if(model_skin_gpu->vertices())throw FormatError("refused model skin GPU prepare retained a dispatch");
            skin_cpu_fallback=refusal.reason();skin_refusal_result=refusal.result();
        }
        if(model_skin_gpu) {
            const auto &input=model_skin_gpu->prepare_stats();
            frame_timing.model_skin_input_allocations=input.input_allocations;
            frame_timing.model_skin_input_maps=input.input_maps;
            frame_timing.model_skin_input_unmaps=input.input_unmaps;
            frame_timing.model_skin_record_pack_bytes=input.record_pack_bytes;
            frame_timing.model_skin_record_upload_bytes=input.record_upload_bytes;
            frame_timing.model_skin_palette_upload_bytes=input.palette_upload_bytes;
            frame_timing.model_skin_descriptor_writes=input.descriptor_writes;
            frame_timing.model_skin_record_cache_hits=input.record_cache_hits;
        }
        const auto skin_prepare_ms=bind_interval();
        const auto bind_geometry=[&](auto &draws) {
            for(auto &draw:draws)draw.descriptor=geometry_descriptor(draw.material,draw.lightmap);
        };
        bind_geometry(background_draws);bind_geometry(dynamic_draws);bind_geometry(foreground_draws);
        for(auto &draws:view_draws)bind_geometry(draws);
        for(auto &draws:view_foreground)bind_geometry(draws);
        for(auto &draws:view_background)bind_geometry(draws);
        for(auto &draws:view_reflection_background)bind_geometry(draws);
        // One19510 selection policy serves both ordinary resident draws and
        // owner aliases. Owner storage copies this image/sampler bank before
        // replacing only its independent material and optional vertex UBOs.
        std::array<bool,2> texture_camera_unwritten_ready{};
        const auto observe_texture_camera_image=[&](const SourceSceneCopyGpuImage &image) {
            if(!capture_bsp_draw_bindings)return;
            RendererObservedImageBinding facts;facts.image=observed_handle(image.image);facts.view=observed_handle(image.view);
            facts.width=image.extent.width;facts.height=image.extent.height;facts.layers=facts.mip_count=1;
            facts.format=image.format;facts.image_owner_known=true;observed_image_views[facts.view]=facts;
            for(auto &[handle,descriptor]:observed_descriptors)for(auto &table:descriptor.images)for(auto &bound:table)
                if(bound.view==facts.view) {
                    const auto sampler=bound.sampler;const auto layout=bound.layout;const auto present=bound.present;
                    bound=facts;bound.sampler=sampler;bound.layout=layout;bound.present=present;
                }
        };
        const auto texture_camera_target=[&](unsigned material,std::size_t view,bool completed)->std::optional<unsigned> {
            if(!texture_camera_materials[material])return {};
            if(!texture_camera)throw FormatError("Texture camera draw lost its source frame");
            if(camera_scene && view==0)return {}; // Recursive source19510 default2D.
            const auto target=texture_camera->source->targets().selected();
            if(!target)return {};
            const auto slot=*target==18?0u:1u;
            if(completed && !texture_camera_produced[slot] && !texture_camera_unwritten_ready[slot]) {
                const auto& source=*texture_camera->source;
                std::ostringstream error;
                error<<"Texture camera target was never produced by its actual scene: target="<<*target
                    <<" view="<<view<<" scene="<<camera_scene<<" temporal="<<bool(temporal_upscaler)
                    <<" copy="<<source.copy_target().value_or(0)<<" rendered="<<source.source_rendered_view()
                    <<" camera=0x"<<std::hex<<source.before().camera_words[0]<<std::dec
                    <<" cinematic="<<unsigned(source.before().cinematic)
                    <<" auxiliary="<<unsigned(source.before().cinematic_auxiliary);
                throw FormatError(error.str());
            }
            return slot;
        };
        std::vector<std::map<std::pair<unsigned,unsigned>,std::size_t>> object_aliases;
        object_uniforms.clear();
        // Only path tracing and hologram depth consume completed *logical*
        // owner programs. Other draws can assemble directly in the GPU bank.
        // The bank can grow here, so publish spans only after the last alias.
        const bool keep_owner_programs=path_tracing_enabled || std::any_of(views.begin(),views.end(),
            [](const auto& view){return !view.hologram_groups.empty();});
        std::vector<unsigned> object_native_pipeline_indices;
        std::vector<std::uint32_t> object_blend_colors;
        // Most aliases share the resident vertex bank. Only PRT overrides
        // need a packed bank of their own. Keep their addresses stable for
        // the upload, ambient passes and completed draw observers.
        std::deque<VertexBankUniform> owner_banks;
        std::vector<const VertexBankUniform*> object_vertex_banks;
        std::vector<VkDescriptorSet> object_residents;
        struct OwnerBitmapFrame {std::size_t owner;unsigned material,stage,frame;};
        std::vector<OwnerBitmapFrame> object_bitmap_frames;
        const auto alias_owner=[&](const ModelView &view,std::span<Draw> list,
                                   const ObjectLightingState *lighting,const ObjectColors *colors=nullptr,const ShaderInput *input=nullptr,
                                   std::span<const SourcePrtMaterialBank> prt_banks=std::span<const SourcePrtMaterialBank>{},
                                   const float *camouflage=nullptr) {
            const auto owner=object_aliases.size();object_aliases.emplace_back();
            auto &aliases=object_aliases.back();
            std::map<unsigned,const VertexBankUniform*> banks;
            for(const auto &binding:prt_banks) {
                if(binding.material>=material_count || !binding.bank || !binding.bank->prt_inputs ||
                   binding.bank->camera_inputs || binding.bank->first_constant!=68 ||
                   (binding.bank->constants.size()!=42 && binding.bank->constants.size()!=82))
                    throw FormatError("owner PRT bank has invalid source material/range");
                const auto target=environment_materials[binding.material];
                if(target==~0u || !extended_vertex_banks[target])
                    throw FormatError("owner PRT bank differs from resident layer5 declaration");
                const auto& packed=owner_banks.emplace_back(pack_vertex_program_bank(*binding.bank));
                if(vertex_bank_uniforms[target].range!=packed.range || !banks.emplace(target,&packed).second)
                    throw FormatError("owner PRT bank differs from resident layer5 declaration");
            }
            const auto add=[&](unsigned material,unsigned lightmap,const ObjectColors *render_colors=nullptr) {
                const auto slot=object_native_pipeline_indices.size();
                if(material==~0u || !aliases.try_emplace({material,lightmap},slot).second)return;
                if(water_materials[material] || scope_materials[material])
                    throw FormatError("owner draw cannot supply water or first-person external targets");
                std::uint32_t blend{};
                const auto view_index=std::size_t(&view-views.data());
                if(keep_owner_programs) {
                    object_uniforms.push_back(view_material_uniform(view,material,lighting,colors,input,camouflage,&blend,render_colors));
                } else {
                    object_gpu_uniforms.grow(slot).complete(material_uniforms[material],[&](MaterialUniform& uniform) {
                        apply_view_material(uniform,view,material,lighting,colors,input,camouflage,&blend,render_colors);
                    });
                }
                // The completed uniform just selected this exact pipeline.
                object_native_pipeline_indices.push_back(view_native_pipeline_indices[view_index].at(material));
                if(input)if(const auto* animation=material_bindings[material].bitmaps) {
                    const auto frames=animate_bitmap_frames(*animation,view.effect_time,*input,bound_frames[material]);
                    // Extern18 owns stage0, including recursive/default2D;
                    // a shader-parameter bitmap animation cannot replace it.
                    for(unsigned stage=0;stage<frames.size();++stage)if(!(texture_camera_materials[material] && stage==0) && frames[stage]!=bound_frames[material][stage])
                        object_bitmap_frames.push_back({slot,material,stage,frames[stage]});
                }
                object_blend_colors.push_back(blend);
                const auto bank=banks.find(material);
                if(required_owner_prt_banks[material] && bank==banks.end())
                    throw FormatError("Campaign PRT residency declaration has no completed owner upload");
                object_vertex_banks.push_back(bank==banks.end()?nullptr:bank->second);
                auto resident=camouflage_scene_materials[material]?
                    camouflage_descriptors[view_index][material]:geometry_descriptor(material,lightmap);
                if(const auto target=texture_camera_target(material,view_index,false))
                    resident=texture_camera_descriptors[*target][material];
                object_residents.push_back(resident);
            };
            for(auto &draw:list) {
                draw.object_alias=owner;add(draw.material,draw.lightmap);
                // Packed player/FP materials already own a completed 33980
                // bank. The shared texture residency must borrow that bank
                // without quantizing it again or changing another player.
                const auto &render_colors=material_object_render_colors[draw.material];
                if(pstencil_enabled)add(pstencil_texture_mask_materials[draw.material],draw.lightmap,
                    !colors && render_colors?&*render_colors:nullptr);
                if(pstencil_enabled)add(pstencil_environment_companions[draw.material],draw.lightmap);
                add(environment_materials[draw.material],draw.lightmap);
                for(auto m:world_before[draw.material])add(m,draw.lightmap);
                for(auto m:world_after[draw.material])add(m,draw.lightmap);
                for(auto m:world_bloom[draw.material])add(m,draw.lightmap);
                add(planar_materials[draw.material],draw.lightmap);
                for(auto m:world_planar_materials[draw.material])add(m,draw.lightmap);
            }
        };
        for(const auto &range:object_ranges) {
            const auto &view=views[range.view];const auto &object=view.objects[range.object];
            alias_owner(view,std::span{view_draws[range.view]}.subspan(range.first,range.count),
                object.lighting?&*object.lighting:nullptr,object.colors?&*object.colors:nullptr,
                object.shader_input?&object.shader_input:nullptr,object.prt_banks,
                object.camouflage?&*object.camouflage:nullptr);
        }
        for(std::size_t i=0;i<views.size();++i)for(auto &phase:transparent_views[i])for(auto &step:phase) {
            bind_geometry(step.geometry);
            if(!step.particles && !step.light_source)alias_owner(views[i],step.geometry,
                step.lighting?&*step.lighting:nullptr);
        }
        // Packed runs carry their colors in resident material roots rather
        // than ModelObjectDraw overrides. Keep their mask uniforms per root.
        if(pstencil_enabled)for(std::size_t i=0;i<views.size();++i) {
            std::map<std::pair<unsigned,unsigned>,std::size_t> color_aliases;
            const auto bind_packed_colors=[&](std::vector<Draw>& list) {
                for(auto& draw:list) {
                    if(draw.object_alias!=std::numeric_limits<std::size_t>::max() || draw.cluster!=-1)continue;
                    const auto mask=pstencil_texture_mask_materials[draw.material];
                    const auto &colors=material_object_render_colors[draw.material];
                    if(mask==~0u || mask==draw.material || !colors)continue;
                    const auto &shared=material_object_render_colors[mask];
                    bool different=false;
                    for(unsigned n=0;n<colors->size();++n) {
                        const auto a=colors->at(n),b=shared?shared->at(n):Vec3{1,1,1};
                        different|=a.x!=b.x || a.y!=b.y || a.z!=b.z;
                    }
                    if(!different)continue;
                    const auto key=std::pair{draw.material,draw.lightmap};
                    if(const auto at=color_aliases.find(key);at!=color_aliases.end())draw.object_alias=at->second;
                    else {
                        alias_owner(views[i],std::span(&draw,1),
                            prepared_views[i].light(material_roots[draw.material]),nullptr,nullptr);
                        color_aliases.emplace(key,draw.object_alias);
                    }
                }
            };
            bind_packed_colors(view_draws[i]);bind_packed_colors(view_foreground[i]);
        }
        object_gpu_uniforms.prepare(object_native_pipeline_indices.size());
        std::vector<ResidentDrawUpload> object_uploads;object_uploads.reserve(object_native_pipeline_indices.size());
        for(std::size_t i=0;i<object_native_pipeline_indices.size();++i) {
            const auto& uniform=keep_owner_programs?object_gpu_uniforms.store(i,object_uniforms[i]):object_gpu_uniforms.at(i);
            object_uploads.push_back({object_residents[i],std::as_bytes(std::span(&uniform,1)),object_vertex_banks[i]});
        }
        if(!object_draw_storage && !object_uploads.empty())
            object_draw_storage=std::make_unique<ResidentDrawStorage>(device,physical,texture_layout,sizeof(MaterialUniform),
                ResidentDrawStorage::DescriptorUpdates::tracked);
        const ResidentDescriptorObserver object_descriptor_observer=[&](auto writes,auto copies) {
            observe_descriptor_writes(writes.data(),writes.size());observe_descriptor_copies(copies);
        };
        const auto object_descriptors=object_draw_storage?object_draw_storage->upload(object_uploads,
            capture_bsp_draw_bindings?object_descriptor_observer:ResidentDescriptorObserver{}):std::span<const VkDescriptorSet>{};
        // ResidentDrawStorage has copied the global descriptor bank. Replace
        // only this owner's animated image selections after those copies;
        // another corpse may share the shader while selecting another frame.
        for(const auto &binding:object_bitmap_frames) {
            const auto &texture=animated_textures.at(binding.material).at(binding.stage).at(binding.frame);
            if(texture.cube_view && !sampler_non_seamless_cube)
                throw FormatError("original animated cube face filtering requires VK_EXT_non_seamless_cube_map");
            const auto sampler=stage_samplers[binding.material][binding.stage];
            const std::array<VkDescriptorImageInfo,3> images{{
                {sampler,texture.depth?image_fallback.view:texture.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {sampler,texture.cube_view?texture.cube_view:cube_fallback.cube_view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {sampler,texture.depth?texture.view:volume_fallback.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
            std::array<VkWriteDescriptorSet,3> writes{};
            for(unsigned table=0;table<writes.size();++table) {
                auto &write=writes[table];write={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
                write.dstSet=object_descriptors[binding.owner];write.dstBinding=table?table+4:binding.stage;
                write.dstArrayElement=table?binding.stage:0;write.descriptorCount=1;
                write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&images[table];
            }
            vkUpdateDescriptorSets(device,unsigned(writes.size()),writes.data(),0,nullptr);
            observe_descriptor_writes(writes.data(),unsigned(writes.size()));
        }
        const auto owner_bind_ms=bind_interval();
        std::array<std::size_t,4> view_upload_bytes{},view_upload_count{},view_reused{};
        std::array<std::size_t,4> view_light_count{},view_light_direct{};
        if(!views.empty()) {
            void *mapped=material_mapping;
            // Each view collects its own material set, builds uniforms from
            // immutable per-frame tables and writes only its own stride of
            // the mapped buffer, so the views run together. The upload
            // observer is an ordered diagnostic contract: keep it serial.
            const bool observed_upload=std::any_of(views.begin(),views.end(),
                [](const auto &v){return bool(v.completed_material_upload_observer) || v.source_world_depth;});
            std::array<std::exception_ptr,4> upload_errors{};
            const auto upload_view=[&](std::size_t i) {
                const auto &view=views[i];
                std::vector<bool> used(material_uniforms.size());
                std::vector<unsigned> materials;
                const auto add=[&](unsigned material) {
                    if(material==~0u || used.at(material))return;
                    used[material]=true;materials.push_back(material);
                };
                const auto collect_material=[&](unsigned m) {
                    add(m);add(environment_materials[m]);add(planar_materials[m]);
                    if(pstencil_enabled)add(pstencil_texture_mask_materials[m]);
                    if(pstencil_enabled)add(pstencil_environment_companions[m]);
                    for(const auto child:world_before[m])add(child);
                    for(const auto child:world_after[m])add(child);
                    for(const auto child:world_bloom[m])add(child);
                    for(const auto child:world_planar_materials[m])add(child);
                };
                const auto collect=[&](const auto &draws) {
                    for(const auto &draw:draws)collect_material(draw.material);
                };
                // Validate every authored material in the same order. The
                // original plan still owns the prefix before the object draws.
                if(prepared_resident_admission) {
                    for(const auto &token:bsp_plans[i]->draws)collect_material(token.key.material);
                    collect(std::span{view_draws[i]}.subspan(prepared_resident_prefix));
                } else collect(view_draws[i]);
                collect(view_foreground[i]);
                collect(view_background[i]);collect(view_reflection_background[i]);
                for(const auto &phase:transparent_views[i])for(const auto &step:phase) {
                    collect(step.geometry);
                    collect(step.lights);
                }
                auto& updates=view_material_updates[i];
                updates.prepare(material_uniforms.size());
                view_upload_count[i]=materials.size();
                std::size_t uploaded_bytes{},reused{};
                auto& prepared=depth_uniforms[i];
                // Only admitted depth slots publish spans. Ordinary uploads
                // and repeated admissions can reuse a single temporary slot.
                detail::NativeMaterialSlot scratch;
                const auto complete=[&](detail::NativeMaterialSlot& dst,unsigned m,
                                        std::array<std::uint32_t,60>* controls=nullptr) -> const MaterialUniform& {
                    return dst.complete(material_uniforms[m],[&](MaterialUniform& uniform) {
                        apply_view_material(uniform,view,m);
                        if(controls)*controls=combiner_controls(uniform.program);
                    });
                };
                std::vector<const MaterialUniform*> source_final;
                std::shared_ptr<const unsigned> source_frame_epoch;
                std::map<unsigned,SourceWorldDepthFrameReceipt> source_frame_receipts;
                if(view.source_world_depth) {
                    // A unique borrowed epoch for this completed descriptor
                    // producer. Receipt copies cannot keep it alive or cross
                    // even another draw that happens to select the same page.
                    source_frame_epoch=std::make_shared<const unsigned>(0);
                    // source_depth_pipeline either returns a valid index or
                    // fails admission. The index itself is the coverage mask.
                    source_depth_pipelines[i].prepare_depth(material_uniforms.size());
                    // Establish stable slots before publishing any spans.
                    prepared.prepare(materials.size());
                    source_final.resize(materials.size());
                    std::vector<SourceWorldDepthCompletedMaterial> completed;
                    completed.reserve(view.source_world_depth->identities().size());
                    for(std::size_t slot=0;slot<materials.size();++slot) {
                        const auto m=materials[slot];
                        const auto& identity=source_world_depth_identities.at(m);
                        if(!view.source_world_depth->admits_identity(identity))continue;
                        std::array<std::uint32_t,60> logical_controls;
                        const auto& u=complete(prepared.slot(slot),m,&logical_controls);
                        source_final[slot]=&u;
                        const auto& b=vertex_bank_uniforms.at(m);
                        const auto kernel=native_world_kernel_indices.at(m);
                        if(kernel==~0u)throw FormatError("source world depth final material lacks its native kernel");
                        completed.push_back({identity,m,std::as_bytes(std::span(&u,1)),std::as_bytes(std::span(&b,1)),
                            source_depth_constructor_materials.at(m),&generated_native_world_kernels::entries.at(kernel),logical_controls});
                        const auto pipeline=source_depth_pipeline(view_native_pipeline_indices[i].at(m));
                        const auto& controls=forward_pipelines.at(pipeline).controls;
                        if(!controls || *controls!=logical_controls)
                            throw FormatError("source world depth compiled native controls differ from final program");
                        const auto witness=[](const auto& image) {
                            return SourceWorldDepthImageUpload{&image.source_shape,image.source_pixel_fingerprint,
                                image.mip_count,image.source_image,image.source_mutated};
                        };
                        const GpuTexture* pages[]{&textures.at(m),&detail_textures.at(m),
                            &bump_textures.at(m),&auxiliary_textures.at(m)};
                        std::array<SourceWorldDepthImageUpload,4> images;
                        std::array<std::array<std::uint64_t,3>,4> page_views;
                        std::array<std::uint64_t,4> page_samplers;
                        for(unsigned stage=0;stage<4;++stage) {
                            const auto& frames=animated_textures.at(m)[stage];
                            if(!frames.empty())pages[stage]=&frames.at(bound_frames.at(m)[stage]);
                            const auto& page=*pages[stage];images[stage]=witness(page);
                            page_views[stage]={observed_handle(page.depth?image_fallback.view:page.view),
                                observed_handle(page.cube_view?page.cube_view:cube_fallback.cube_view),
                                observed_handle(page.depth?page.view:volume_fallback.view)};
                            page_samplers[stage]=observed_handle(stage_samplers.at(m)[stage]);
                        }
                        const auto* animation=material_bindings[m].bitmaps;
                        const auto animations=animation?std::span<const BitmapFrameAnimation>(*animation):
                            std::span<const BitmapFrameAnimation>{};
                        auto receipt=SourceWorldDepthFrameReceipt(view.source_world_depth,
                            *view.source_world_depth_targets,identity,source_depth_constructor_materials.at(m),m,
                            source_frame_epoch,observed_handle(textures.at(m).descriptor),wanted_frames.at(m),
                            bound_frames.at(m),images,stage_sampler_states.at(m),page_views,page_samplers,animations);
                        view.source_world_depth->validate_uploaded_material(*view.source_world_depth_targets,identity,
                            source_depth_constructor_materials.at(m),*controls,images,stage_sampler_states.at(m),bound_frames.at(m),
                            &receipt,m);
                        // The validator borrows this receipt synchronously.
                        // Only an upload observer needs it after this step.
                        if(view.completed_material_upload_observer && !source_frame_receipts.emplace(m,std::move(receipt)).second)
                            throw FormatError("ordinary depth duplicate completed frame receipt");
                        source_depth_pipelines[i].set(m,pipeline);
                    }
                    view.source_world_depth->validate_completed(*view.source_world_depth_targets,completed);
                    std::vector<SourceWorldDepthImageUpload> lightmaps;
                    for(const auto& image:lightmap_textures)lightmaps.push_back({&image.source_shape,
                        image.source_pixel_fingerprint,image.mip_count,image.source_image,image.source_mutated});
                    view.source_world_depth->validate_uploaded_lightmaps(*view.source_world_depth_targets,lightmaps);
                    std::vector<const SourceModelDepthInput*> model_inputs;
                    if(view.source_model_depth)model_inputs.push_back(view.source_model_depth);
                    for(const auto& object:view.objects)if(object.source_model_depth)
                        model_inputs.push_back(object.source_model_depth);
                    for(std::size_t slot=0;slot<materials.size();++slot) {
                        const auto m=materials[slot];
                        const auto admits=[&](const SourceModelDepthInput* input) {
                            return input->admits_material(material_roots.at(m),*source_depth_constructor_materials.at(m));
                        };
                        if(!std::any_of(model_inputs.begin(),model_inputs.end(),admits))continue;
                        std::array<std::uint32_t,60> logical_controls;
                        const auto& u=complete(source_final[slot]?scratch:prepared.slot(slot),m,&logical_controls);
                        if(!source_final[slot])source_final[slot]=&u;
                        if(native_world_kernel_indices.at(m)==~0u)
                            throw FormatError("model receiver depth final material lacks its exact native kernel");
                        const auto pipeline=source_depth_pipeline(view_native_pipeline_indices[i].at(m),true);
                        const auto& controls=forward_pipelines.at(pipeline).controls;
                        if(!controls || *controls!=logical_controls)
                            throw FormatError("model receiver depth native controls differ from the completed ordinary program");
                        source_depth_pipelines[i].set(m,pipeline);
                    }
                    // A pStencil texture-target companion rasterizes its
                    // root's own triangles into the retained world depth.
                    // It borrows the root's source W-depth raster, so both
                    // produce the same depth sample; with the ordinary raster
                    // a one-step difference rejected scattered pixels and
                    // left them black. The owning draw keeps every check.
                    static const bool ordinary_mask_depth=[]{const auto* value=std::getenv("HALO2_REFERENCE_PSTENCIL_ORDINARY_MASK_DEPTH");return value && *value;}();
                    if(pstencil_enabled && !ordinary_mask_depth)for(const auto root:materials) {
                        if(root>=material_count || !source_depth_pipelines[i].has_depth(root))continue;
                        const auto mask=pstencil_texture_mask_materials[root];
                        if(mask==~0u || mask==root || source_depth_pipelines[i].has_depth(mask) ||
                           native_world_kernel_indices.at(mask)==~0u || view_native_pipeline_indices[i].at(mask)==~0u)continue;
                        const auto& base=forward_pipelines.at(view_native_pipeline_indices[i].at(mask));
                        if(base.base_world || base.extended_vertex_bank || !source_world_depth_cull_admitted(base.state.cull))continue;
                        source_depth_pipelines[i].set(mask,source_depth_pipeline(view_native_pipeline_indices[i].at(mask)));
                    }
                }
                const auto observe_material=[&](unsigned m,const MaterialUniform& uniform) {
                    if(view.completed_material_upload_observer) {
                        RendererCompletedMaterialUpload upload;
                        upload.root_material_count=material_count;
                        upload.expanded_material_count=material_uniforms.size();
                        upload.root_slot=material_roots.at(m);upload.material_slot=m;
                        upload.source_shader=source_material_identities.at(m)[0];
                        upload.selected_shader_lod=source_material_identities.at(m)[1];
                        upload.target_generation=target_generation;
                        upload.source_frames_submitted=source_frames_submitted;
                        upload.wanted_frames=wanted_frames.at(m);upload.bound_frames=bound_frames.at(m);
                        upload.texture_states=stage_sampler_states.at(m);
                        if(native_world_kernel_indices.at(m)!=~0u)
                            upload.native_world_kernel=native_world_kernel_indices[m];
                        for(const auto &instruction:uniform.vertex_instructions)
                            for(const auto word:instruction)upload.uploaded_vertex_instruction_words+=word!=0u;
                        upload.baked_lightmap=baked_materials.at(m);
                        upload.accumulation=accumulation_materials.at(m);upload.scope=scope_materials.at(m);
                        upload.water_targets=water_texture_bindings.at(m);
                        // These are cached material pages, not the lightmap
                        // or external image selected by a later actual draw.
                        const GpuTexture* pages[]{&textures.at(m),&detail_textures.at(m),
                            &bump_textures.at(m),&auxiliary_textures.at(m)};
                        const auto handle_identity=[](auto handle)->std::uint64_t {
                            if constexpr(std::is_pointer_v<decltype(handle)>)
                                return std::uint64_t(reinterpret_cast<std::uintptr_t>(handle));
                            else return std::uint64_t(handle);
                        };
                        for(unsigned stage=0;stage<4;++stage) {
                            const auto& frames=animated_textures.at(m)[stage];
                            if(!frames.empty())pages[stage]=&frames.at(bound_frames.at(m)[stage]);
                            const auto& page=*pages[stage];auto& observed=upload.cached_material_pages[stage];
                            observed.width=page.width;observed.height=page.height;observed.depth=page.depth;
                            observed.layers=page.source_shape.layers;observed.mip_count=page.mip_count;
                            observed.format=page.format;observed.source_image=page.source_image;
                            observed.source_mutated=page.source_mutated;
                            observed.source_pixel_fingerprint=page.source_pixel_fingerprint;
                            observed.image_identity=handle_identity(page.image);
                            observed.view_identity=handle_identity(page.view);
                            observed.cube_view_identity=handle_identity(page.cube_view);
                            observed.sampler_identity=handle_identity(stage_samplers.at(m)[stage]);
                            observed.source_mips=page.source_shape.mips;
                        }
                        upload.material_uniform={reinterpret_cast<const std::byte*>(&uniform),sizeof(uniform)};
                        const auto& bank=vertex_bank_uniforms.at(m);
                        upload.vertex_bank_uniform={reinterpret_cast<const std::byte*>(&bank),sizeof(bank)};
                        if(const auto frame=source_frame_receipts.find(m);frame!=source_frame_receipts.end())
                            upload.source_depth_frame_receipt=&frame->second;
                        view.completed_material_upload_observer(upload);
                    }
                };
                // The retained view slot may refresh just its camera, fog and
                // object lighting. Depth and observed uploads still complete
                // every binding, screen-space program and receipt in order.
                const bool reuse_view=!reference_view_material_reuse && cache_view_bindings &&
                    display.graphics_mode==pstencil::GraphicsMode::Original &&
                    view.source_view_shader_constants && view.atmosphere && !view.completed_material_upload_observer;
                const auto& inputs=prepared_views[i];
                if(reuse_view)updates.begin_view(*view.source_view_shader_constants,
                    view.water_reflection_source_rendering?3u:1u,inputs.fog);
                for(std::size_t slot=0;slot<materials.size();++slot) {
                    const auto m=materials[slot];
                    auto* destination=static_cast<std::byte*>(mapped)+
                        material_stride*(material_uniforms.size()*(i+1)+m);
                    const auto* depth=source_final.empty()?nullptr:source_final[slot];
                    const auto* light=reuse_view && !depth?inputs.light(material_roots[m]):nullptr;
                    const bool ordinary=reuse_view && !depth && !light;
                    if(ordinary) {
                        if(const auto pipeline=updates.reuse_current(m,destination,uploaded_bytes)) {
                            // Pipeline indices are append-only. Swapchain
                            // rebuilds replace the handles in those same slots.
                            view_native_pipeline_indices[i].set(m,*pipeline);
                            ++reused;
                            continue;
                        }
                    }
                    const bool stable=(ordinary || (light && !reference_view_lighting)) &&
                        source_material_layers[m]!=18 && source_material_layers[m]!=19 &&
                        view_direction_remaps[m].empty() && view_fog_remaps[m].empty() &&
                        water_material_definitions[m]<0;
                    const bool lighting=stable && light;
                    if(lighting) {
                        const auto& binding=material_bindings.at(m);
                        const auto apply=[&](PixelProgram& p,ShaderConstants& c) {
                            if(!binding.pass)return;
                            const auto brightness=material_lighting_brightness[m];
                            apply_object_lighting_bindings(p,c,*binding.pass,*light,binding.switches?
                                *binding.switches:std::as_const(fog_material_switches).at(m),
                                brightness[0],brightness[1]);
                        };
                        const auto admit=[&](unsigned p){view_native_pipeline_indices[i].set(m,p);};
                        const auto result=updates.update_light(m,destination,uploaded_bytes,material_uniforms[m],
                            material_fragment_offsets[m],apply,admit);
                        if(collect_view_reuse_stats) {
                            ++view_light_count[i];
                            view_light_direct[i]+=result;
                        }
                        if(result) {
                            if(verify_view_lighting) {
                                const auto pipeline=view_native_pipeline_indices[i].at(m);
                                const auto& checked=complete(scratch,m);
                                if(view_native_pipeline_indices[i].at(m)!=pipeline || !updates.matches_current(m,checked))
                                    throw FormatError("View lighting differs from complete material");
                            }
                            continue;
                        }
                    }
                    const auto& uniform=depth?*depth:complete(scratch,m);
                    observe_material(m,uniform);
                    // These authored properties are immutable until the
                    // resident mesh (and every view shadow) is replaced.
                    std::optional<unsigned> plain_pipeline;
                    if(stable)plain_pipeline=view_native_pipeline_indices[i].at(m);
                    uploaded_bytes+=updates.upload(m,destination,uniform,plain_pipeline,lighting);
                }
                view_upload_bytes[i]=uploaded_bytes;
                view_reused[i]=reused;
            };
            if(observed_upload)for(std::size_t i=0;i<views.size();++i)upload_view(i);
            else {
                native_parallel_for(views.size(),[&](std::size_t i) {
                    try{upload_view(i);}catch(...){upload_errors[i]=std::current_exception();}
                });
                for(const auto &error:upload_errors)if(error)std::rethrow_exception(error);
            }
            if(collect_view_reuse_stats) {
                view_reuse_views+=views.size();
                for(std::size_t i=0;i<views.size();++i) {
                    view_reuse_slots+=view_upload_count[i];
                    view_reuse_hits+=view_reused[i];
                    light_slots+=view_light_count[i];
                    light_direct+=view_light_direct[i];
                }
            }
        }
        // Descriptor validation and material collection need the complete
        // ordered list. Once the owner ranges are consumed, all ordinary
        // passes would reject these same hidden draws via draw_visible.
        // Keep full lists for replay and for passes borrowing draw identities.
        if(!rebuild_bsp && !path_tracing_enabled)for(std::size_t i=0;i<views.size();++i)
            if(hidden_depth_draws[i] && views[i].hologram_groups.empty()) {
                const auto hidden=std::erase_if(view_draws[i],[i](const Draw& draw) {
                    return draw.visibility_view==i && !draw.source_visible;
                });
                if(collect_resident_admission_stats)bsp_depth_hidden+=hidden;
            }
        const auto view_material_ms=bind_interval();
        struct PathSkyAliases {
            std::map<std::pair<unsigned,unsigned>,std::size_t> indices;
            std::vector<MaterialUniform> uniforms;
            std::vector<VertexBankUniform> banks;
            std::vector<unsigned> pipelines;
            std::vector<std::uint32_t> blend_colors;
            std::span<const VkDescriptorSet> descriptors;
        };
        std::array<PathSkyAliases,5> path_sky_aliases;
        struct PathAmbientAliases {
            std::map<std::tuple<std::size_t,unsigned,unsigned>,std::size_t> indices;
            std::vector<MaterialUniform> uniforms;
            std::span<const VkDescriptorSet> descriptors;
        };
        std::array<PathAmbientAliases,4> path_ambient_aliases;
        std::array<std::vector<path_tracing::MaterialAliasBinding>,5> path_material_bindings;
        constexpr std::uint64_t path_unowned_material=std::numeric_limits<std::uint64_t>::max();
        const auto path_object_owner=[&](const ModelView& view,std::size_t object) {
            return view.objects[object].source_object?std::uint64_t(*view.objects[object].source_object):
                (std::uint64_t(1)<<63)|std::uint64_t(object);
        };
        if(path_tracing_enabled) {
            if(!path_tracing_state)path_tracing_state=std::make_unique<PathTracingState>();
            const auto prepare_sky_aliases=[&](std::size_t slot,const ModelView* view,const std::vector<Draw>& list) {
                auto& aliases=path_sky_aliases[slot];
                const auto add=[&](unsigned material,unsigned lightmap) {
                    if(material==~0u || aliases.indices.contains({material,lightmap}))return;
                    aliases.indices.emplace(std::pair{material,lightmap},aliases.uniforms.size());
                    std::uint32_t blend=material_blend_colors[material];
                    auto uniform=view?view_material_uniform(*view,material,nullptr,nullptr,nullptr,nullptr,&blend):material_uniforms[material];
                    const auto native=admit_combiner(material,uniform);
                    if(native==~0u || forward_pipelines[native].native_kernel==~0u)
                        throw FormatError("Path Tracing sky capture lacks its exact native shader");
                    // Only camera globals change for a cubemap face. All
                    // native instructions, colors, texture transforms and
                    // source sampler/animated image bindings stay authored.
                    uniform.source_camera_control[0]=0;
                    aliases.uniforms.push_back(native_material_gpu_uniform(uniform));
                    auto bank=vertex_bank_uniforms[material];bank.range[3]=0;aliases.banks.push_back(bank);
                    aliases.pipelines.push_back(native);aliases.blend_colors.push_back(blend);
                };
                for(const auto& draw:list)if(draw.count) {
                    add(draw.material,draw.lightmap);add(environment_materials[draw.material],draw.lightmap);
                    for(const auto m:world_before[draw.material])add(m,draw.lightmap);
                    for(const auto m:world_after[draw.material])add(m,draw.lightmap);
                }
                // Preserve index order rather than the map's material order.
                std::vector<ResidentDrawUpload> uploads(aliases.uniforms.size());
                for(const auto& [key,index]:aliases.indices)
                    uploads[index]={geometry_descriptor(key.first,key.second),
                        {reinterpret_cast<const std::byte*>(&aliases.uniforms[index]),sizeof(MaterialUniform)},&aliases.banks[index]};
                auto& storage=path_tracing_state->sky_storage[slot];
                if(uploads.empty()){storage.reset();return;}
                if(!storage)storage=std::make_unique<ResidentDrawStorage>(device,physical,texture_layout,sizeof(MaterialUniform));
                aliases.descriptors=storage->upload(uploads);
            };
            prepare_sky_aliases(0,nullptr,background_draws);
            for(std::size_t i=0;i<views.size();++i)if(views[i].full_surface)
                prepare_sky_aliases(i+1,&views[i],view_background[i]);
            // The native primary/lighting/sky descriptors remain immutable.
            // Only the optional PT opaque/depth roles bind these copies of
            // each completed owner/view bank, including its current images.
            for(std::size_t i=0;i<views.size();++i) {
                auto& aliases=path_ambient_aliases[i];
                std::vector<ResidentDrawUpload> uploads;
                std::vector<VkDescriptorSet> bump_sources;
                const auto add=[&](const Draw& draw) {
                    const auto m=draw.material;
                    if(!views[i].full_surface || !draw.count || !path_tracing_source_mesh ||
                       m>=path_tracing_source_mesh->materials.size())return;
                    const auto& root=path_tracing_source_mesh->materials[m];
                    if(!path_tracing::traces_material(root))return;
                    const auto* source=path_tracing::source_ambient_owner(root);if(!source)return;
                    const auto key=std::tuple{draw.object_alias,m,draw.lightmap};
                    if(aliases.indices.contains(key))return;
                    const unsigned lighting=source==&root?m:environment_materials[m];
                    const bool owner=draw.object_alias!=std::numeric_limits<std::size_t>::max();
                    const auto primary_index=owner?object_aliases.at(draw.object_alias).at({m,draw.lightmap}):0;
                    const auto lighting_index=owner?object_aliases.at(draw.object_alias).at({lighting,draw.lightmap}):0;
                    auto uniform=owner?object_uniforms.at(primary_index):view_material_uniform(views[i],m);
                    const auto illumination=owner?object_uniforms.at(lighting_index):view_material_uniform(views[i],lighting);
                    uniform=path_tracing::source_ambient_uniform(uniform,illumination,
                        path_tracing::source_ambient_color_word(*source));
                    aliases.indices.emplace(key,aliases.uniforms.size());
                    aliases.uniforms.push_back(native_material_gpu_uniform(uniform));
                    uploads.push_back({owner?object_descriptors[primary_index]:geometry_descriptor(m,draw.lightmap),{},
                        owner?object_vertex_banks[primary_index]:&vertex_bank_uniforms[m]});
                    bump_sources.push_back(owner?object_descriptors[lighting_index]:geometry_descriptor(lighting,draw.lightmap));
                };
                for(const auto& draw:view_draws[i])add(draw);
                for(const auto& draw:view_foreground[i])add(draw);
                auto& storage=path_tracing_state->ambient_storage[i];
                if(uploads.empty()){storage.reset();continue;}
                for(std::size_t n=0;n<uploads.size();++n)
                    uploads[n].material={reinterpret_cast<const std::byte*>(&aliases.uniforms[n]),sizeof(MaterialUniform)};
                if(!storage)storage=std::make_unique<ResidentDrawStorage>(device,physical,texture_layout,sizeof(MaterialUniform));
                aliases.descriptors=storage->upload(uploads);
                std::vector<VkCopyDescriptorSet> copies;copies.reserve(uploads.size());
                for(std::size_t n=0;n<uploads.size();++n) {
                    VkCopyDescriptorSet copy{VK_STRUCTURE_TYPE_COPY_DESCRIPTOR_SET};
                    copy.srcSet=bump_sources[n];copy.srcBinding=2;copy.dstSet=aliases.descriptors[n];
                    copy.dstBinding=2;copy.descriptorCount=1;copies.push_back(copy);
                }
                vkUpdateDescriptorSets(device,0,nullptr,unsigned(copies.size()),copies.data());
            }
            for(std::size_t i=views.size();i<path_tracing_state->ambient_storage.size();++i)
                path_tracing_state->ambient_storage[i].reset();
        }
        struct ShadowDrawRecord {
            const SourceShadowMaterial *authored{};
            std::uint32_t first{},count{},binding{};
            VkPipeline pipeline{};
        };
        struct ShadowRootRecord {
            SourceShadowUniforms uniforms;
            std::array<std::vector<ShadowDrawRecord>,2> draws;
        };
        std::vector<std::vector<ShadowRootRecord>> shadow_views(views.size());
        std::vector<MaterialUniform> shadow_uniforms;shadow_uniforms.reserve(shadow_draw_count);
        std::vector<SourceShadowDrawUpload> shadow_uploads;shadow_uploads.reserve(shadow_draw_count);
        for(std::size_t i=0;i<views.size();++i)if(views[i].source_shadows) {
            const auto &plan=*views[i].source_shadows;
            for(const auto &root:plan.roots) {
                if(root.casters.empty() || root.receivers.empty())continue;
                auto &record=shadow_views[i].emplace_back();record.uniforms=root.uniforms;
                for(unsigned phase=0;phase<2;++phase)for(const auto &draw:phase?root.receivers:root.casters) {
                    const auto resident=std::find_if(shadow_materials.begin(),shadow_materials.end(),
                        [&](const auto &entry){return entry.material_slot==draw.material_slot;});
                    if(resident==shadow_materials.end())throw FormatError("validated shadow resident disappeared");
                    const auto bound=source_shadow_plan_bindings(plan,root,draw,*resident);
                    auto &uniform=shadow_uniforms.emplace_back(material_uniforms.at(draw.material_slot));
                    if(native_world_kernel_indices.at(draw.material_slot)==~0u)
                        throw FormatError("shadow slot requires its exact compiled native vertex kernel");
                    uniform.program=bound.program.words;
                    uniform.vertex_attributes=bound.constants[0];uniform.vertex_constants=bound.constants[1];
                    std::copy_n(bound.camera.begin(),7,uniform.source_camera_world.begin());
                    uniform.source_camera_control={1,0,0,phase};
                    // Extern8 is linear target10. Preserve this only in the
                    // queued shadow uniform, never in accumulation metadata.
                    if(bound.external_targets[0])uniform.texture_effects[0][1]=1;
                    SourceShadowDrawUpload upload;
                    upload.resident=textures.at(draw.material_slot).descriptor;
                    upload.material_uniform={reinterpret_cast<const std::byte *>(&uniform),sizeof(uniform)};
                    upload.vertex_bank=pack_vertex_program_bank(source_shadow_plan_vertex_bank(bound));
                    if(bound.external_targets[0]) {
                        upload.target_view=shadow_render->target_view();
                        upload.target_sampler=stage_samplers.at(draw.material_slot)[0];
                    }
                    record.draws[phase].push_back({resident->authored,shadow_vertex_first.at(shadow_uploads.size()),
                        std::uint32_t(draw.vertices.size()),std::uint32_t(shadow_uploads.size()),
                        shadow_storage->pipeline(*resident->authored,phase?SourceShadowPhase::Apply:
                            SourceShadowPhase::Generate,*draw.raster)});
                    shadow_uploads.push_back(upload);
                }
            }
        }
        const auto shadow_descriptors=shadow_storage?shadow_storage->upload(shadow_uploads):std::span<const VkDescriptorSet>{};
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
        struct RawShadowDrawRecord {
            const SourceShadowRawDraw *source{};
            std::size_t native_index{};
            std::array<const GpuTexture*,4> images{};
        };
        struct RawShadowRootRecord {
            const SourceShadowRawPlanRoot *source{};
            std::array<std::vector<RawShadowDrawRecord>,2> draws;
        };
        std::vector<std::vector<RawShadowRootRecord>> raw_shadow_views(views.size());
        std::vector<MaterialUniform> raw_shadow_uniforms;raw_shadow_uniforms.reserve(raw_shadow_draw_count);
        std::vector<SourceWorldDrawUpload> raw_shadow_uploads;raw_shadow_uploads.reserve(raw_shadow_draw_count);
        for(std::size_t i=0;i<views.size();++i)if(views[i].raw_source_shadows && !views[i].raw_source_shadow_gpu_disabled) {
            const auto &plan=*views[i].raw_source_shadows;
            for(const auto &root:plan.roots) {
                if(!source_shadow_raw_phases_present(root.command_masks))continue;
                auto &record=raw_shadow_views[i].emplace_back();record.source=&root;
                for(unsigned phase=0;phase<2;++phase)for(const auto &draw:phase?root.receivers:root.casters) {
                    const auto slot=draw.material_slot;
                    const auto& completed=draw.authored->material;
                    std::array<const GpuTexture*,4> selected_images{&textures.at(slot),&detail_textures.at(slot),
                        &bump_textures.at(slot),&auxiliary_textures.at(slot)};
                    auto &uniform=raw_shadow_uniforms.emplace_back(material_uniforms.at(draw.material_slot));
                    uniform.program=draw.program.words;
                    uniform.vertex_attributes=draw.constants[0];uniform.vertex_constants=draw.constants[1];
                    std::copy_n(draw.source.constants().begin(),7,uniform.source_camera_world.begin());
                    uniform.source_camera_control={1,unsigned(source_shadow_raw_entry_stipple_tu15(draw.command.layer)),0,phase};
                    SourceWorldDrawUpload upload;
                    upload.resident=textures.at(draw.material_slot).descriptor;
                    upload.material_uniform={reinterpret_cast<const std::byte*>(&uniform),sizeof(uniform)};
                    // Set0/binding7 is unused by native raw shaders. Retain
                    // the actual c34..191 words even in that descriptor; the
                    // independently owned set1 carries all source c0..191.
                    upload.vertex_bank.range={34,158,0,0};
                    std::copy_n(draw.source.constants().begin()+34,158,upload.vertex_bank.constants.begin());
                    const Texture* base_images[]{&completed.diffuse,&completed.detail,&completed.bump,&completed.auxiliary};
                    for(unsigned stage=0;stage<4;++stage) {
                        if(draw.authored->external_targets[stage])continue;
                        const auto& frames=completed.animated_textures[stage];
                        const auto& resident_frames=animated_textures.at(slot)[stage];
                        const Texture* expected=base_images[stage];
                        if(frames.size()!=resident_frames.size())
                            throw FormatError("raw shadow selected image bank differs from preloaded residency");
                        if(!frames.empty()) {
                            const auto frame=completed.texture_frames[stage];
                            if(frame>=frames.size())throw FormatError("raw shadow completed bitmap frame escapes its resident bank");
                            expected=&frames[frame];selected_images[stage]=&resident_frames[frame];
                        }
                        const auto& image=*selected_images[stage];
                        if(!frames.empty() && expected->pixels.empty())
                            throw FormatError("raw shadow selected bitmap frame has no authored pixel owner");
                        if(!expected->pixels.empty() && !detail::shadow_bitmap_page_matches(*expected,image.source_shape,
                            image.source_pixel_fingerprint,image.mip_count,image.source_image,image.source_mutated))
                            throw FormatError("raw shadow selected bitmap page differs from its completed source image/mip owner");
                        if(frames.empty())continue;
                        if(image.cube_view && !sampler_non_seamless_cube)
                            throw FormatError("original animated cube face filtering requires VK_EXT_non_seamless_cube_map");
                        upload.stage_images[stage]=SourceWorldDrawStageImages{stage_samplers.at(slot)[stage],
                            image.depth?image_fallback.view:image.view,
                            image.cube_view?image.cube_view:cube_fallback.cube_view,
                            image.depth?image.view:volume_fallback.view};
                    }
                    if(draw.authored->external_targets[0]) {
                        uniform.texture_effects[0][1]|=1u;
                        upload.target_view=shadow_render->target_view();
                        upload.target_sampler=stage_samplers.at(draw.material_slot)[0];
                    }
                    record.draws[phase].push_back({&draw,raw_shadow_uploads.size(),selected_images});
                    raw_shadow_uploads.push_back(upload);
                }
            }
        }
        // The frame fence retired all previous uses. Keep only the descriptor
        // slots and fixed buffer ranges. Upload still replaces both payloads,
        // all resident images and this draw's selected pages and target.
        if(!raw_shadow_storage && !raw_shadow_uploads.empty())
            raw_shadow_storage=std::make_unique<SourceWorldDrawStorage>(SourceWorldDrawStorageContext{
                device,physical,texture_layout,sizeof(MaterialUniform),!reference_raw_shadow_descriptors,
                collect_raw_shadow_descriptors?&raw_shadow_descriptor_stats:nullptr});
        const auto raw_shadow_descriptors=raw_shadow_storage?upload_source_world(*raw_shadow_storage,std::move(raw_shadow_uploads)):
            std::span<const VkDescriptorSet>{};
        std::array<std::vector<MenuWorldNativeDrawInput>,2> raw_shadow_inputs;
        raw_shadow_inputs[0].reserve(raw_shadow_draw_count);raw_shadow_inputs[1].reserve(raw_shadow_draw_count);
        Texture shadow_target_shape;
        shadow_target_shape.width=SourceShadowRender::target_width;
        shadow_target_shape.height=SourceShadowRender::target_height;
        shadow_target_shape.format=11; // Actual BGRA8 target10, not a resident fallback.
        const auto &shadow_enabled=source_world_device;
        for(auto &view:raw_shadow_views)for(auto &root:view)
            for(unsigned phase=0;phase<2;++phase)for(auto &record:root.draws[phase]) {
                const auto &draw=*record.source;const auto slot=draw.material_slot;
                const auto binding=record.native_index;
                const Vec2 input_scale=phase?
                    Vec2{float(extent.width)/draw.surface_size[0],float(extent.height)/draw.surface_size[1]}:Vec2{1,1};
                const auto scaled_source=menu_world_source_resized_viewport(draw.source,input_scale);
                MenuWorldNativePacketInput input{scaled_source,generated_menu_world_vertex_catalog::entries,
                    raw_shadow_uniforms[binding]};
                input.fragment_offsets=draw.program.fragment_offsets;
                input.forward=draw.authored->material.forward_raster;input.forward.cull=draw.controls.cull;
                input.forward_blend=draw.authored->material.forward_blend;
                input.texture_states=stage_sampler_states.at(slot);
                input.sampler_limits={shadow_enabled.maximum_lod_bias,shadow_enabled.maximum_anisotropy,
                    shadow_enabled.anisotropy_enabled,shadow_enabled.custom_border_colors_enabled};
                input.raster=draw.raster;input.clip_range=draw.clip_range;input.fog_parameters=draw.fog_parameters;
                // Source bound surface/AA facts are distinct from the
                // physical Vulkan viewport and raster.surface_scale.
                input.surface_size=phase?std::array<float,2>{float(extent.width),float(extent.height)}:draw.surface_size;
                if(phase && (input_scale.x!=1.f || input_scale.y!=1.f))
                    for(auto& region:input.raster.regions)for(unsigned edge=0;edge<4;++edge) {
                        const float value=region[edge]*(edge%2?input_scale.y:input_scale.x);
                        region[edge]=std::int32_t(edge<2?std::floor(value):std::ceil(value));
                    }
                input.w_clip_mode=draw.controls.depth_clamp?MenuWorldWClipMode::clamp:MenuWorldWClipMode::cull;
                input.demote_to_helper_enabled=shadow_enabled.demote_to_helper_enabled;
                input.material_set=raw_shadow_descriptors[binding];input.material_offset=0;
                for(unsigned stage=0;stage<4;++stage) {
                    if(draw.authored->external_targets[stage]) {
                        if(stage!=0 || draw.authored->external_targets[stage]!=SourceShadowRender::target_index ||
                           !shadow_render->target_view())
                            throw FormatError("raw shadow lacks its actual external8 target10 binding");
                        input.images[0]=&shadow_target_shape;
                        input.texture_coordinates[0]=MenuWorldTextureCoordinates::pixel;
                        continue;
                    }
                    const auto &image=*record.images[stage];
                    if(image.source_image && (image.view || image.cube_view))input.images[stage]=&image.source_shape;
                }
                record.native_index=raw_shadow_inputs[phase].size();
                auto packet=menu_world_native_packet(input);
                if(phase && temporal_upscaler) {
                    const auto jitter=temporal_upscaler->jitter();packet.raster_offset={jitter.x,jitter.y};
                }
                raw_shadow_inputs[phase].push_back(std::move(packet));
            }
        for(unsigned phase=0;phase<2;++phase) {
            if(!raw_shadow_native[phase] && raw_shadow_root_count)
                raw_shadow_native[phase]=std::make_unique<MenuWorldNativeDraw>(MenuWorldNativeDrawContext{
                    device,physical,phase?continuation_pass:shadow_render->generation_pass(),texture_layout,
                    shadow_enabled.instance_api_version,shadow_enabled.geometry_shader_enabled,
                    shadow_enabled.geometry_point_size_enabled,shadow_enabled.depth_clamp_enabled,
                    shadow_enabled.demote_to_helper_enabled,shader_directory});
            // This draw's frame fence has completed before either storage or
            // native preparation rewrites independent material/set1 slices.
            if(raw_shadow_native[phase])prepare_native_world(*raw_shadow_native[phase],raw_shadow_inputs[phase],
                phase==0?frame_timing.world_native_shadow_generate_prepared_draws:frame_timing.world_native_shadow_apply_prepared_draws);
        }
#endif
        const auto shadow_bind_ms=bind_interval();
        struct HologramPartRecord {
            std::optional<Draw> body;
            unsigned material{};
            std::vector<std::size_t> raw;
        };
        struct HologramGroupRecord {
            std::size_t copy{};
            std::vector<HologramPartRecord> parts;
        };
        std::vector<std::vector<HologramGroupRecord>> hologram_views(views.size());
        std::vector<std::vector<SourceHologramGroupSubmission>> hologram_ledgers(views.size());
        const bool hologram_depth_diagnostic=!screenshot.empty() &&
            std::getenv("HALO2_HOLOGRAM_DEPTH_DIAGNOSTICS");
        std::ostringstream hologram_depth_report;
        bool hologram_depth_case=false;
        if(hologram_depth_diagnostic)hologram_depth_report<<"{\"schema\":\"H2_HOLOGRAM_DEPTH_INPUT_V1\",\"width\":"
            <<extent.width<<",\"height\":"<<extent.height<<",\"cases\":[";
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
        std::size_t hologram_count{};
        for(const auto &view:views)hologram_count+=view.hologram_groups.size();
        if(hologram_copies.size()<hologram_count)hologram_copies.resize(hologram_count);
        std::vector<MaterialUniform> hologram_uniforms;
        std::vector<SourceWorldDrawUpload> hologram_uploads;
        struct HologramRawInput {
            const SourceHologramGroupDraw *group{};
            const SourceHologramGroupPart *part{};
            const MenuWorldSourceDraw *range{};
            std::array<const GpuTexture*,4> images{};
            std::size_t view_index{},group_index{},descriptor{};
        };
        std::vector<HologramRawInput> hologram_raw;
        std::size_t hologram_copy{};
        for(std::size_t i=0;i<views.size();++i)for(const auto &group:views[i].hologram_groups) {
            if(!group.cache || group.command.callback!=0x423b0u || !views[i].full_surface)
                throw FormatError("hologram group lost its current ordinary Cache/view owner");
            auto &record=hologram_views[i].emplace_back();record.copy=hologram_copy++;
            auto &copy=hologram_copies[record.copy];
            if(copy.pending)throw FormatError("hologram copy was not retired before preparation");
            if(!copy.image)copy.image=std::make_unique<SourceSceneCopyGpu>(SourceSceneCopyGpuContext{
                physical,device,queue_family,format,shader_directory});
            const auto target=copy.image->prepare({{{0,0,std::int16_t(group.surface_size[1]),std::int16_t(group.surface_size[0])},
                320,240,group.clip_range[2],group.clip_range[3]},
                {std::int32_t(group.surface_size[0]),std::int32_t(group.surface_size[1])},extent});
            for(const auto &part:group.parts) {
                auto &bound=record.parts.emplace_back();
                if(part.layer!=21) {
                    for(const auto &draw:view_draws[i]) {
                        if(draw.observed_object>=views[i].objects.size() ||
                           views[i].objects[draw.observed_object].source_object!=part.object ||
                           draw.source_section!=part.section || draw.source_part!=part.part)continue;
                        std::optional<unsigned> selected;
                        for(unsigned m=0;m<material_uniforms.size();++m) {
                            if(material_roots[m]!=draw.material || source_material_layers[m]!=part.layer ||
                               source_material_identities[m]!=std::array{part.pass->shader(),part.pass->choice().shader_lod})continue;
                            const auto pass=fog_material_passes.find(m);
                            if(pass==fog_material_passes.end() || pass->second.template_pass!=part.pass->template_pass() ||
                               pass->second.implementation!=part.pass->choice().implementation)continue;
                            if(selected)throw FormatError("hologram body descriptor has ambiguous resident material ownership");
                            selected=m;
                        }
                        if(!selected)continue;
                        if(bound.body)throw FormatError("hologram body descriptor has ambiguous source geometry ownership");
                        if(!draw.source_hologram_depth_owned || &draw.source_hologram_depth_owned->group()!=&group)
                            throw FormatError("hologram body has no exact current-group native depth capability");
                        bound.body=draw;bound.material=*selected;
                    }
                    if(!bound.body || !bound.body->count || bound.body->count!=part.body_vertices) {
                        std::ostringstream detail;
                        detail<<"hologram body descriptor has no exact resident owner/pass/geometry draw: wanted={owner:"
                            <<part.object<<",section:"<<part.section<<",part:"<<part.part<<",layer:"<<part.layer
                            <<",shader:"<<part.pass->shader()<<",lod:"<<part.pass->choice().shader_lod
                            <<",template:"<<part.pass->template_pass()<<",implementation:"<<part.pass->choice().implementation
                            <<",vertices:"<<part.body_vertices<<",command:"<<part.command<<",base_ordinal:"<<part.base_ordinal
                            <<"} selected={present:"<<bool(bound.body)<<",material:"<<bound.material
                            <<",vertices:"<<(bound.body?bound.body->count:0)<<"} same_owner_draws=[";
                        unsigned owners{},geometry{},shown{};
                        for(const auto &draw:view_draws[i])if(draw.observed_object<views[i].objects.size() &&
                            views[i].objects[draw.observed_object].source_object==part.object) {
                            ++owners;geometry+=draw.source_section==part.section && draw.source_part==part.part;
                            if(shown==32)continue;
                            if(shown++)detail<<',';
                            detail<<"{object:"<<draw.observed_object<<",section:"<<draw.source_section<<",part:"<<draw.source_part
                                <<",root:"<<draw.material<<",shader:"<<source_material_identities.at(draw.material)[0]
                                <<",lod:"<<source_material_identities.at(draw.material)[1]<<",layer:";
                            if(source_material_layers.at(draw.material))detail<<*source_material_layers.at(draw.material);else detail<<"none";
                            detail<<",vertices:"<<draw.count<<",first:"<<draw.first<<'}';
                        }
                        detail<<"] same_owner_total="<<owners<<" same_geometry_total="<<geometry<<" shader_materials=[";
                        unsigned materials{};shown=0;
                        for(unsigned m=0;m<material_uniforms.size();++m)if(source_material_identities[m][0]==part.pass->shader()) {
                            ++materials;if(shown==64)continue;
                            if(shown++)detail<<',';
                            detail<<"{slot:"<<m<<",root:"<<material_roots[m]<<",lod:"<<source_material_identities[m][1]<<",layer:";
                            if(source_material_layers[m])detail<<*source_material_layers[m];else detail<<"none";
                            if(const auto pass=fog_material_passes.find(m);pass!=fog_material_passes.end())
                                detail<<",template:"<<pass->second.template_pass<<",implementation:"<<pass->second.implementation;
                            else detail<<",pass:none";
                            detail<<'}';
                        }
                        detail<<"] shader_material_total="<<materials;
                        throw FormatError(detail.str());
                    }
                    continue;
                }
                const auto slot=part.hologram_material;
                if(slot>=material_count || source_material_layers.at(slot)!=21 ||
                   source_material_identities.at(slot)!=std::array{part.pass->shader(),part.pass->choice().shader_lod})
                    throw FormatError("hologram override changed its authored resident material slot");
                auto uniform=view_material_uniform(views[i],slot);
                const auto &pass=fog_material_passes.at(slot);
                if(pass.template_pass!=part.pass->template_pass() || pass.implementation!=part.pass->choice().implementation)
                    throw FormatError("hologram override changed its actual selected pass");
                PixelProgram program=pass.program;ShaderConstants constants=pass.constants;
                if(const auto animation=owner_material_animations.find(slot);animation!=owner_material_animations.end())
                    animate_forward_constants(animation->second,pass,fog_material_switches.at(slot),
                        group.shader_clock,{},program,constants);
                uniform.program=program.words;uniform.vertex_attributes=constants[0];uniform.vertex_constants=constants[1];
                uniform.texture_effects[0][1]|=1u;
                auto frames=bound_frames.at(slot);
                if(const auto animation=owner_bitmap_animations.find(slot);animation!=owner_bitmap_animations.end())
                    frames=animate_bitmap_frames(animation->second,group.shader_clock,{},frames);
                for(const auto &range:part.hologram_ranges) {
                    bound.raw.push_back(hologram_raw.size());
                    hologram_raw.push_back({&group,&part,&range,{&textures.at(slot),&detail_textures.at(slot),
                        &bump_textures.at(slot),&auxiliary_textures.at(slot)},i,
                        std::size_t(&group-views[i].hologram_groups.data()),std::size_t(&part-group.parts.data())});
                    SourceWorldDrawUpload upload;upload.resident=textures.at(slot).descriptor;
                    upload.target_view=target.view;upload.target_sampler=stage_samplers.at(slot)[0];
                    upload.vertex_bank.range={34,158,0,0};
                    for(unsigned stage=1;stage<4;++stage) {
                        const auto &animated=animated_textures.at(slot)[stage];
                        if(animated.empty())continue;
                        const auto &image=animated.at(frames[stage]);hologram_raw.back().images[stage]=&image;
                        upload.stage_images[stage]=SourceWorldDrawStageImages{stage_samplers.at(slot)[stage],
                            image.depth?image_fallback.view:image.view,image.cube_view?image.cube_view:cube_fallback.cube_view,
                            image.depth?image.view:volume_fallback.view};
                    }
                    hologram_uniforms.push_back(uniform);hologram_uploads.push_back(upload);
                }
            }
        }
        for(unsigned n=0;n<hologram_uploads.size();++n)
            hologram_uploads[n].material_uniform=std::as_bytes(std::span{&hologram_uniforms[n],1});
        if(!hologram_storage && !hologram_uploads.empty())
            hologram_storage=std::make_unique<SourceWorldDrawStorage>(SourceWorldDrawStorageContext{
                device,physical,texture_layout,sizeof(MaterialUniform)});
        const auto hologram_sets=hologram_storage?upload_source_world(*hologram_storage,std::move(hologram_uploads)):std::span<const VkDescriptorSet>{};
        std::vector<MenuWorldNativeDrawInput> hologram_packets;
        const Texture hologram_target{320,240,11,{},{}};
        const auto &hologram_device=source_world_device;
        for(unsigned n=0;n<hologram_raw.size();++n) {
            const auto &raw=hologram_raw[n];const auto &group=*raw.group;const auto &part=*raw.part;
            const auto slot=part.hologram_material;auto constants=group.constants;
            std::copy(hologram_uniforms[n].vertex_constants.begin(),hologram_uniforms[n].vertex_constants.end(),constants.begin()+18);
            const auto &geometry=*raw.range->geometry;
            auto source=menu_world_source_binding_class(*group.cache,{MenuWorldSourceOwnerKind::dynamic_object,
                geometry.owner_datum(),part.object&65535u,part.object},*raw.range,part.pass->vertex_shader(),part.vertex_class,constants);
            const Vec2 scale{float(extent.width)/group.surface_size[0],float(extent.height)/group.surface_size[1]};
            source=menu_world_source_resized_viewport(source,scale);
            MenuWorldNativePacketInput input{source,generated_menu_world_vertex_catalog::entries,hologram_uniforms[n]};
            input.fragment_offsets=material_fragment_offsets.at(slot);input.forward=material_forward_states.at(slot);
            input.forward_blend=material_forward_blends.at(slot);input.texture_states=stage_sampler_states.at(slot);
            input.images[0]=&hologram_target;input.texture_coordinates[0]=MenuWorldTextureCoordinates::pixel;
            for(unsigned stage=1;stage<4;++stage)if(raw.images[stage]->source_image)input.images[stage]=&raw.images[stage]->source_shape;
            input.sampler_limits={hologram_device.maximum_lod_bias,hologram_device.maximum_anisotropy,
                hologram_device.anisotropy_enabled,hologram_device.custom_border_colors_enabled};
            input.raster=group.raster;
            for(auto &region:input.raster.regions)for(unsigned edge=0;edge<4;++edge) {
                const auto value=region[edge]*(edge%2?scale.y:scale.x);
                region[edge]=std::int32_t(edge<2?std::floor(value):std::ceil(value));
            }
            input.clip_range=group.clip_range;input.fog_parameters=group.fog_parameters;
            input.surface_size={float(extent.width),float(extent.height)};
            input.demote_to_helper_enabled=hologram_device.demote_to_helper_enabled;input.material_set=hologram_sets[n];
            auto packet=menu_world_native_packet(input);
            if(temporal_upscaler) {const auto jitter=temporal_upscaler->jitter();packet.raster_offset={jitter.x,jitter.y};}
            if(hologram_depth_diagnostic) {
                const auto native_positions=pstencil::complete_world_positions(packet.source);
                const std::array selected_section{geometry.section()};
                // Immutable source vertex origins are an ordinal witness;
                // no floating-point position search pairs these two paths.
                const auto model=group.cache->load_model_sections(geometry.owner_datum(),true,0,5,selected_section);
                std::vector<RenderModel::VertexOrigin> origins;
                std::vector<Vec3> local;
                for(std::size_t v=0;v<model.vertex_origins.size();++v) {
                    const auto &origin=model.vertex_origins[v];
                    if(origin.section==part.section && origin.part==part.part) {
                        origins.push_back(origin);local.push_back(model.mesh.vertices.at(v).source_local_position);
                    }
                }
                const auto words=[&](const auto &vectors) {
                    hologram_depth_report<<'[';bool first=true;
                    for(const auto &vector:vectors) {
                        if(!first)hologram_depth_report<<',';first=false;hologram_depth_report<<'[';
                        unsigned lane=0;for(const auto value:vector) {
                            if(lane++)hologram_depth_report<<',';
                            hologram_depth_report<<std::bit_cast<std::uint32_t>(value);
                        }hologram_depth_report<<']';
                    }hologram_depth_report<<']';
                };
                for(unsigned d=0;d<group.parts.size();++d) {
                    const auto &body=group.parts[d];
                    if(body.layer==21 || body.object!=part.object || body.section!=part.section || body.part!=part.part)continue;
                    const auto &actual=hologram_views[raw.view_index][raw.group_index].parts[d];
                    if(!actual.body)throw FormatError("Hologram depth diagnostic lost its exact body draw");
                    const auto &object=views[raw.view_index].objects[actual.body->observed_object];
                    if(!object.deferred_skins.empty())throw FormatError("Hologram depth diagnostic cannot label deferred GPU skin inputs as completed WORLD vertices");
                    std::vector<const Vertex*> vertices;
                    std::vector<unsigned> source_indices;
                    const auto* depth=actual.body->source_hologram_depth_owned;
                    const auto uploaded=depth?depth->vertices():object.vertices;
                    for(std::size_t v=0;v<uploaded.size();++v) {
                        const auto& vertex=uploaded[v];
                        if(vertex.material==actual.body->material && vertex.source_section==body.section && vertex.source_part==body.part) {
                            vertices.push_back(&vertex);if(depth)source_indices.push_back(depth->source_vertices()[v]);
                        }
                    }
                    if(depth) {
                        const auto original_origins=origins;const auto original_local=local;
                        origins.clear();local.clear();
                        for(const auto index:source_indices) {
                            const auto at=std::find_if(original_origins.begin(),original_origins.end(),
                                [&](const auto& origin){return origin.vertex==index;});
                            if(at==original_origins.end())throw FormatError("Hologram diagnostic lost its native primitive ordinal");
                            const auto offset=std::size_t(at-original_origins.begin());
                            origins.push_back(*at);local.push_back(original_local[offset]);
                        }
                    }
                    if(vertices.size()!=origins.size() || vertices.size()!=actual.body->count)
                        throw FormatError("Hologram depth diagnostic lost its complete source primitive occurrence bank");
                    unsigned changed{};float maximum{};
                    std::vector<std::array<float,3>> cpu,original;
                    std::vector<std::array<unsigned,3>> source_triangles,native_triangles;
                    for(std::size_t v=0;v<vertices.size();++v) {
                        if(std::memcmp(&vertices[v]->source_local_position,&local[v],sizeof(Vec3)))
                            throw FormatError("Hologram depth diagnostic source vertex ordinal changed its local input");
                        const auto a=vertices[v]->position,b=native_positions.at(origins[v].vertex);
                        changed+=std::memcmp(&a,&b,sizeof(Vec3))!=0;
                        maximum=std::max({maximum,std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)});
                        cpu.push_back({a.x,a.y,a.z});original.push_back({b.x,b.y,b.z});
                        if(v%3==0)source_triangles.push_back({origins[v].vertex,origins.at(v+1).vertex,origins.at(v+2).vertex});
                    }
                    auto whole=packet.source.draw();whole.range.reset();
                    for(std::size_t triangle=0;triangle<whole.triangle_count();++triangle) {
                        const auto t=whole.triangle(triangle);
                        if(t[0]!=t[1] && t[0]!=t[2] && t[1]!=t[2])native_triangles.push_back({t[0],t[1],t[2]});
                    }
                    const auto alias=actual.body->object_alias==std::numeric_limits<std::size_t>::max()?
                        std::numeric_limits<std::size_t>::max():
                        object_aliases.at(actual.body->object_alias).at({actual.material,actual.body->lightmap});
                    const auto base_pipeline=alias!=std::numeric_limits<std::size_t>::max()?
                        object_native_pipeline_indices.at(alias):view_native_pipeline_indices[raw.view_index].at(actual.material);
                    const auto body_pipeline=depth?source_depth_pipeline(base_pipeline,true):base_pipeline;
                    const auto &body_raster=forward_pipelines.at(body_pipeline).state;
                    const auto body_uniform=alias!=std::numeric_limits<std::size_t>::max()?
                        object_uniforms.at(alias):view_material_uniform(views[raw.view_index],actual.material);
                    const auto raster=[&](const ForwardRasterState &state,unsigned blend) {
                        hologram_depth_report<<"{\"depth_enable\":"<<state.depth_enable
                            <<",\"depth_write\":"<<state.depth_write<<",\"depth_function\":"<<state.depth_function
                            <<",\"cull\":"<<state.cull<<",\"blend\":"<<blend<<",\"color_write\":"<<state.color_write
                            <<",\"alpha_test\":"<<state.alpha_test<<",\"alpha_function\":"<<state.alpha_function
                            <<",\"alpha_reference\":"<<state.alpha_reference<<'}';
                    };
                    if(hologram_depth_case)hologram_depth_report<<',';hologram_depth_case=true;
                    hologram_depth_report<<"{\"owner\":"<<body.object<<",\"section\":"<<body.section
                        <<",\"part\":"<<body.part<<",\"body_descriptor\":"<<d<<",\"overlay_descriptor\":"<<raw.descriptor
                        <<",\"body_layer\":"<<body.layer<<",\"body_shader\":"<<body.pass->shader()
                        <<",\"overlay_shader\":"<<part.pass->shader()<<",\"vertex_class\":"<<part.vertex_class
                        <<",\"body_source_depth_owned\":"<<actual.body->source_depth_owned
                        <<",\"body_native_model_depth_owned\":"<<bool(actual.body->source_model_depth_owned)
                        <<",\"body_hologram_depth_owned\":"<<bool(depth)
                        <<",\"body_material_slot\":"<<actual.material<<",\"body_pipeline_index\":"<<body_pipeline
                        <<",\"vertices\":"<<vertices.size()<<",\"changed_world_positions\":"<<changed
                        <<",\"maximum_world_delta\":"<<maximum<<",\"same_triangle_order\":"<<(source_triangles==native_triangles)
                        <<",\"body_raster\":";raster(body_raster,forward_pipelines.at(body_pipeline).blend);
                    hologram_depth_report<<",\"overlay_raster\":";raster(packet.forward,packet.forward_blend);
                    hologram_depth_report<<",\"overlay_depth_factor_offset_bits\":["
                        <<std::bit_cast<std::uint32_t>(packet.raster.depth_factor_offset[0])<<','
                        <<std::bit_cast<std::uint32_t>(packet.raster.depth_factor_offset[1])
                        <<"],\"body_source_camera_control\":[";
                    for(unsigned j=0;j<4;++j) {if(j)hologram_depth_report<<',';hologram_depth_report<<body_uniform.source_camera_control[j];}
                    hologram_depth_report<<"],\"body_source_camera_world_bits\":";words(body_uniform.source_camera_world);
                    hologram_depth_report<<",\"body_position_bits\":";words(cpu);
                    hologram_depth_report<<",\"native_position_bits_in_body_order\":";words(original);
                    hologram_depth_report<<",\"body_source_triangles\":[";
                    for(std::size_t t=0;t<source_triangles.size();++t) {
                        if(t)hologram_depth_report<<',';const auto a=source_triangles[t];
                        hologram_depth_report<<'['<<a[0]<<','<<a[1]<<','<<a[2]<<']';
                    }
                    hologram_depth_report<<"],\"native_source_triangles\":[";
                    for(std::size_t t=0;t<native_triangles.size();++t) {
                        if(t)hologram_depth_report<<',';const auto a=native_triangles[t];
                        hologram_depth_report<<'['<<a[0]<<','<<a[1]<<','<<a[2]<<']';
                    }
                    hologram_depth_report<<"],\"native_constants_bits\":";words(packet.source.constants());
                    hologram_depth_report<<'}';
                    if(hologram_depth_report.tellp()>8*1024*1024)
                        throw FormatError("Hologram depth diagnostic exceeded its bounded frame report");
                }
            }
            hologram_packets.push_back(std::move(packet));
        }
        if(!hologram_native && !hologram_packets.empty())hologram_native=std::make_unique<MenuWorldNativeDraw>(
            MenuWorldNativeDrawContext{device,physical,continuation_pass,texture_layout,hologram_device.instance_api_version,
                hologram_device.geometry_shader_enabled,hologram_device.geometry_point_size_enabled,
                hologram_device.depth_clamp_enabled,hologram_device.demote_to_helper_enabled,shader_directory});
        if(hologram_native)hologram_native->prepare(hologram_packets);
#else
        for(const auto &view:views)if(!view.hologram_groups.empty())throw FormatError("hologram group requires native raw shader support");
#endif
        struct EffectLightRecord {unsigned material{},first{},count{},binding{};};
        std::vector<std::vector<EffectLightRecord>> light_views(views.size());
        std::size_t pstencil_specular_count{};
        if(pstencil_enabled)for(const auto& view:views)for(const auto& draw:view.raw_effect_lights)
            if(draw.pstencil_specular)pstencil_specular_count+=draw.pstencil_specular->size();
        std::vector<MaterialUniform> light_uniforms;
        light_uniforms.reserve(effect_light_draw_count+raw_effect_light_draw_count+pstencil_specular_count);
        std::vector<std::vector<EffectLightRecord>> pstencil_specular_views(views.size());
        std::vector<std::vector<std::vector<std::size_t>>> pstencil_specular_indices(views.size());
        std::vector<std::vector<Vertex>> pstencil_specular_vertices;
        pstencil_specular_vertices.reserve(pstencil_specular_count);
        static const bool reference_light_preparation=[] {
            const auto *value=std::getenv("HALO2_REFERENCE_EFFECT_LIGHT_PREPARATION");
            return value && *value;
        }();
        std::vector<SourceWorldDrawUpload> light_uploads;light_uploads.reserve(effect_light_draw_count+raw_effect_light_draw_count);
        for(std::size_t i=0;i<views.size();++i)for(const auto &draw:views[i].effect_lights) {
            auto &uniform=light_uniforms.emplace_back(view_material_uniform(views[i],draw.material_slot));
            // Native programs carry no interpreter instruction count in the
            // uniform. Residency already selected their exact compiled kernel.
            if(native_world_kernel_indices.at(draw.material_slot)==~0u)
                throw FormatError("Sphere diffuse draw lacks its exact compiled native vertex kernel");
            uniform.program=draw.program.words;
            uniform.vertex_attributes=draw.constants[0];uniform.vertex_constants=draw.constants[1];
            light_views[i].push_back({draw.material_slot,light_vertex_first.at(light_uploads.size()),unsigned(draw.vertices.size()),unsigned(light_uploads.size())});
            light_uploads.push_back({textures.at(draw.material_slot).descriptor,
                {reinterpret_cast<const std::byte*>(&uniform),sizeof(uniform)},draw.vertex_bank});
        }
        pstencil::Frame pstencil_frame(views.size());
        std::vector<std::vector<std::size_t>> raw_light_views(views.size());
        std::set<std::size_t> pstencil_response_receivers;
        for(std::size_t i=0;i<views.size();++i) {
          const EffectLightRawDraw *previous=nullptr;
          std::size_t upload{};
          for(const auto &draw:views[i].raw_effect_lights) {
            if(draw.shadow_generate || draw.shadow_sample) {
                if(std::max(draw.shadow_generate,draw.shadow_sample)>16)
                    throw FormatError("Raw light draw names a shadow target outside the frame bank");
                ensure_light_shadow_targets(std::max(draw.shadow_generate,draw.shadow_sample));
            }
            // Projected depth neighbours change raster state only. Keep every
            // draw and its order while sharing byte-identical upload inputs
            // from this view, including the selected shadow image bank.
            const bool same_upload=!reference_light_preparation && previous &&
                draw.material_slot==previous->material_slot && draw.shadow_sample==previous->shadow_sample &&
                draw.program.words==previous->program.words &&
                std::memcmp(&draw.constants,&previous->constants,sizeof(draw.constants))==0 &&
                std::memcmp(draw.vertex_globals.data(),previous->vertex_globals.data(),sizeof(draw.vertex_globals))==0;
            if(!same_upload) {
                upload=light_uploads.size();
                auto &uniform=light_uniforms.emplace_back(view_material_uniform(views[i],draw.material_slot));
                uniform.program=draw.program.words;
                uniform.vertex_attributes=draw.constants[0];uniform.vertex_constants=draw.constants[1];
                auto &descriptor=light_uploads.emplace_back();
                descriptor.resident=textures.at(draw.material_slot).descriptor;
                descriptor.material_uniform={reinterpret_cast<const std::byte*>(&uniform),sizeof(uniform)};
                descriptor.vertex_bank.range={34,6,0,0};
                std::copy(draw.vertex_globals.begin(),draw.vertex_globals.end(),descriptor.vertex_bank.constants.begin());
                if(draw.shadow_sample) {
                    const auto &target=light_shadow_targets.at(draw.shadow_sample-1u);
                    for(unsigned stage=0;stage<4;++stage)if(shadow_stage_masks.at(draw.material_slot)&(1u<<stage))
                        light_uploads.back().stage_images[stage]=SourceWorldDrawStageImages{
                            stage_samplers.at(draw.material_slot)[stage],target.sample_view,cube_fallback.cube_view,volume_fallback.view};
                }
            }
            raw_light_views[i].push_back(upload);
            previous=&draw;
            auto& specular_indices=pstencil_specular_indices[i].emplace_back();
            // All companion phases use this receiver's identical posed stream.
            // Material is descriptor-selected, not a vertex input attribute.
            unsigned response_first{},response_count{};
            if(pstencil_enabled && draw.pstencil_specular && !draw.pstencil_specular->empty()) {
                auto& vertices=pstencil_specular_vertices.emplace_back(pstencil::posed_triangles(draw.source,draw.pstencil_specular->front().material_slot));
                response_first=unsigned(vertex_count());response_count=unsigned(vertices.size());append_raw_frame(vertices);
                if(vertex_count()>required)throw FormatError("pStencil specular geometry exceeds its reserved vertex range");
            }
            if(pstencil_enabled && draw.pstencil_specular)for(const auto& specular:*draw.pstencil_specular) {
                auto& specular_uniform=light_uniforms.emplace_back(view_material_uniform(views[i],specular.material_slot));
                specular_uniform.program=specular.program.words;
                specular_uniform.vertex_attributes=specular.constants[0];specular_uniform.vertex_constants=specular.constants[1];
                specular_indices.push_back(pstencil_specular_views[i].size());
                pstencil_specular_views[i].push_back({specular.material_slot,response_first,response_count,unsigned(light_uploads.size())});
                light_uploads.push_back({textures.at(specular.material_slot).descriptor,
                    {reinterpret_cast<const std::byte*>(&specular_uniform),sizeof(specular_uniform)},specular.vertex_bank});
            }
          }
        }
        if(!effect_light_storage && !light_uploads.empty())
            effect_light_storage=std::make_unique<SourceWorldDrawStorage>(SourceWorldDrawStorageContext{
                device,physical,texture_layout,sizeof(MaterialUniform),!reference_light_preparation});
        const auto light_descriptors=effect_light_storage?upload_source_world(*effect_light_storage,std::move(light_uploads)):std::span<const VkDescriptorSet>{};
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
        std::vector<MenuWorldNativeDrawInput> raw_light_inputs;
        raw_light_inputs.reserve(raw_effect_light_draw_count);
        std::vector<std::array<std::size_t,2>> raw_light_record_ranges(views.size());
        std::size_t prepared_light_draws{};
        Texture accumulation_shape;
        accumulation_shape.width=extent.width;accumulation_shape.height=extent.height;
        accumulation_shape.format=11;
        Texture light_shadow_shape;
        light_shadow_shape.width=light_shadow_shape.height=light_shadow_size;light_shadow_shape.format=11;
        // Prepared draw indices that render into a light shadow target.
        std::map<std::size_t,std::pair<unsigned,std::array<std::uint16_t,2>>> raw_light_casters;
        std::vector<std::size_t> raw_light_texture_writes;
        const auto &enabled=source_world_device;
        if(raw_effect_light_draw_count && (enabled.instance_api_version<VK_API_VERSION_1_3 ||
           enabled.physical_api_version<VK_API_VERSION_1_3 || !enabled.geometry_shader_enabled ||
           !enabled.geometry_point_size_enabled || !enabled.depth_clamp_enabled ||
           !enabled.demote_to_helper_enabled || depth_format!=VK_FORMAT_D24_UNORM_S8_UINT))
            throw FormatError("Raw sphere diffuse requires its enabled Vulkan source-world features");
        for(std::size_t i=0;i<views.size();++i) {
            const auto &view=views[i];
            auto& range=raw_light_record_ranges[i];
            range[0]=prepared_light_draws;
            bool packed_bsp_view=false;
            if(pstencil_enabled && campaign_cinematic && !temporal_upscaler && !view.source_world_depth &&
               view.full_surface && !view.source_ui_viewport && view.source_view_shader_constants &&
               !view.raw_effect_lights.empty()) {
                const auto viewport=model_viewport(view,extent);
                packed_bsp_view=viewport.left==0.f && viewport.top==0.f &&
                    viewport.width==float(extent.width) && viewport.height==float(extent.height);
            }
            const std::array<float,2> half_surface{float(extent.width)*.5f,float(extent.height)*.5f};
            for(std::size_t j=0;j<view.raw_effect_lights.size();++j) {
                const auto &draw=view.raw_effect_lights[j];const auto slot=draw.material_slot;
                const auto upload=raw_light_views[i][j];
                if(draw.texture_accumulation_write) {
                    if(display.graphics_mode!=pstencil::GraphicsMode::Original || draw.shadow_generate ||
                       draw.shadow_sample || draw.depth_neighbour_steps || accumulation_materials.at(slot) ||
                       source_material_layers.at(slot)!=14 || !foreground_accumulation_pass)
                        throw FormatError("Layer 14 light draw lacks its authored retained texture target");
                    raw_light_texture_writes.push_back(prepared_light_draws);
                }
                if(draw.depth_neighbour_steps && (draw.depth_neighbour_steps>8 || pstencil_enabled || draw.shadow_generate))
                    throw FormatError("Raw light depth candidates require an Original receiver");
                // A shadow caster owns its fixed light-target raster; the
                // temporal input scale and jitter belong to the main view.
                const Vec2 input_scale=temporal_upscaler && !draw.shadow_generate?Vec2{float(extent.width)/presentation_extent.width,float(extent.height)/presentation_extent.height}:Vec2{1,1};
                std::optional<MenuWorldSourceBinding> scaled_source;
                if(reference_light_preparation || input_scale.x!=1.f || input_scale.y!=1.f)
                    scaled_source.emplace(menu_world_source_resized_viewport(draw.source,input_scale));
                MenuWorldNativePacketInput input{scaled_source?*scaled_source:draw.source,generated_menu_world_vertex_catalog::entries,
                    light_uniforms[upload]};
                input.fragment_offsets=draw.program.fragment_offsets;
                input.forward=material_forward_states.at(slot);
                input.forward_blend=draw.texture_accumulation_write?material_forward_blends.at(slot):effect_light_blends.at(slot);
                input.vertex_attribute_components=draw.vertex_attribute_components;
                input.fog_alpha_bound=draw.pstencil_light_domain==2;
                input.texture_states=stage_sampler_states.at(slot);
                input.sampler_limits={enabled.maximum_lod_bias,enabled.maximum_anisotropy,
                    enabled.anisotropy_enabled,enabled.custom_border_colors_enabled};
                input.raster=draw.raster;input.clip_range=draw.clip_range;input.fog_parameters=draw.fog_parameters;
                // Original c8..11 already encode the view's screen offset and
                // size. The raw shader converts those framebuffer coordinates
                // against the whole surface; use a full Vulkan viewport below.
                // Match the ordinary base path's physical12FA0 viewport and
                // 1/16-pixel quantization, including its unscaled half-pixel
                // bias. Raw and packed W-depth must sample the same pixels.
                input.surface_size={float(extent.width),float(extent.height)};
                if(draw.shadow_generate)input.surface_size={float(light_shadow_size),float(light_shadow_size)};
                input.linear_z_depth=draw.shadow_generate!=0;
                if(temporal_upscaler && !draw.shadow_generate)for(auto& region:input.raster.regions)for(unsigned edge=0;edge<4;++edge) {
                    const float value=region[edge]*(edge%2?input_scale.y:input_scale.x);
                    region[edge]=std::int32_t(edge<2?std::floor(value):std::ceil(value));
                }
                input.demote_to_helper_enabled=enabled.demote_to_helper_enabled;
                input.material_set=light_descriptors[upload];input.material_offset=0;
                const GpuTexture *stages[]{&textures.at(slot),&detail_textures.at(slot),
                    &bump_textures.at(slot),&auxiliary_textures.at(slot)};
                for(unsigned stage=0;stage<4;++stage) {
                    if(stage==0 && accumulation_materials.at(slot)) {
                        if(!accumulation_view || !accumulation_pass)
                            throw FormatError("Raw sphere diffuse lacks its live texture-mapping target");
                        input.images[0]=&accumulation_shape;
                        input.texture_coordinates[0]=MenuWorldTextureCoordinates::pixel;
                        continue;
                    }
                    if(shadow_stage_masks.at(slot)&(1u<<stage)) {
                        if(!draw.shadow_sample)throw FormatError("Raw light comparison pass lacks its shadow target");
                        input.images[stage]=&light_shadow_shape;
                        input.texture_coordinates[stage]=MenuWorldTextureCoordinates::pixel;
                        input.shadow_compare[stage]=true;
                        continue;
                    }
                    const auto &animated=animated_textures.at(slot)[stage];
                    if(!animated.empty())stages[stage]=&animated.at(bound_frames.at(slot)[stage]);
                    const auto &image=*stages[stage];
                    if(image.source_image && (image.view || image.cube_view))input.images[stage]=&image.source_shape;
                }
                if(pstencil_enabled && draw.pstencil_specular && (draw.pstencil_specular->empty() ||
                    std::any_of(pstencil_specular_indices[i][j].begin(),pstencil_specular_indices[i][j].end(),[&](auto index) {
                    return pstencil_response_phases.at(pstencil_specular_views[i].at(index).material)==2;
                })))pstencil_response_receivers.insert(prepared_light_draws);
                if(pstencil_enabled)pstencil_frame.add(i,draw,prepared_light_draws,pstencil_specular_indices[i][j],
                    !views[i].pstencil_native_point_casters);
                if(pstencil_enabled)input.raster=pstencil::receiver_raster(input.raster);
                auto packet=menu_world_native_packet(input);
                if(temporal_upscaler && !draw.shadow_generate) {
                    const auto jitter=temporal_upscaler->jitter();packet.raster_offset={jitter.x,jitter.y};
                }
                packet.depth_neighbour_steps=draw.depth_neighbour_steps;
                if(packed_bsp_view && packet.vertex_shader->packed_bsp_receiver_depth &&
                   draw.pstencil_light_domain==2 && !draw.shadow_generate && !draw.shadow_sample &&
                   !draw.texture_accumulation_write && !packet.depth_neighbour_steps &&
                   packet.forward.depth_enable && !packet.forward.depth_write && packet.forward.depth_function==0x202u &&
                   packet.w_clip_mode==MenuWorldWClipMode::cull && packet.raster.depth_factor_offset==std::array<float,2>{}) {
                    const auto owner=draw.source.owner().kind;
                    const auto &constants=packet.vertex.constants;
                    // The packed base and raw receiver must share the same 12FA0 raster basis.
                    packet.packed_bsp_receiver_depth=
                        (owner==MenuWorldSourceOwnerKind::bsp_cluster || owner==MenuWorldSourceOwnerKind::bsp_instance) &&
                        constants[10][0]==half_surface[0] && constants[10][1]==-half_surface[1] &&
                        constants[11][0]==half_surface[0]+.5f && constants[11][1]==half_surface[1]+.5f;
                }
                if(draw.shadow_generate)raw_light_casters.emplace(prepared_light_draws,std::pair{unsigned(draw.shadow_generate),draw.shadow_extent});
                raw_light_inputs.push_back(std::move(packet));
                prepared_light_draws+=draw.draw_count();
            }
            range[1]=prepared_light_draws;
        }
        if(!effect_light_native && !raw_light_inputs.empty())effect_light_native=std::make_unique<MenuWorldNativeDraw>(
            MenuWorldNativeDrawContext{device,physical,render_pass,texture_layout,enabled.instance_api_version,
                enabled.geometry_shader_enabled,enabled.geometry_point_size_enabled,
                enabled.depth_clamp_enabled,enabled.demote_to_helper_enabled,shader_directory});
        const bool sample_projected_depth=projected_depth_read_pass && depth_view && fog_depth_sampler &&
            prepared_light_draws>raw_light_casters.size() && views.size()==1 && views.front().full_surface &&
            raw_light_texture_writes.empty() &&
            !camera_scene && !path_tracing_enabled && !temporal_upscaler && display.graphics_mode==pstencil::GraphicsMode::Original &&
            !capture_bsp_draw_bindings &&
            std::ranges::all_of(raw_light_inputs,[](const auto &input) {
                if(input.linear_z_depth)return true;
                return input.depth_neighbour_steps && input.forward.depth_enable && input.forward.depth_function==0x202u &&
                    !input.forward.depth_write && !input.raster.stencil.enabled && input.raster_offset==std::array<float,2>{};
            });
        const MenuWorldProjectedDepthSource projected_depth{depth_view,fog_depth_sampler};
        if(effect_light_native)prepare_native_world(*effect_light_native,raw_light_inputs,
            frame_timing.world_native_light_prepared_draws,sample_projected_depth?&projected_depth:nullptr);
        if(pstencil_enabled)for(std::size_t i=0;i<views.size();++i) {
            // The ordinary campaign model pipeline writes a varying dot(c3)
            // depth. Coincident point-shadow caps must compare in that same
            // arithmetic domain without changing the retained scene depth.
            const bool legacy_model_depth=campaign_cinematic && !views[i].source_world_depth;
            for(const auto& caster:views[i].pstencil_point_casters)
                pstencil_frame.add_caster(i,caster,legacy_model_depth);
            for(const auto& caster:views[i].pstencil_lightmap_casters)
                pstencil_frame.add_lightmap(i,caster,pstencil_caster_materials);
            if(!views[i].pstencil_native_point_casters)for(const auto& object:views[i].objects)
                pstencil_frame.add_casters(i,object.vertices,pstencil_caster_materials);
            // This explicit resident path owns BSP separately: the remaining
            // ordinary vertices are actual current dynamic/model geometry.
            if(views[i].source_bsp_resident_plan && !views[i].pstencil_native_point_casters)
                pstencil_frame.add_casters(i,views[i].vertices,pstencil_caster_materials);
        }
        if(pstencil_enabled && !pstencil_frame.empty()) {
            if(!pstencil_render)pstencil_render=std::make_unique<pstencil::Render>(pstencil::RenderContext{
                device,physical,extent,continuation_pass,depth,this->views,shader_directory});
            pstencil_frame.prepare(*pstencil_render);
        }
        if(pstencil_enabled && !screenshot.empty())std::cout<<pstencil_frame.describe()<<'\n';
#else
        if(raw_effect_light_draw_count)throw FormatError("Raw sphere diffuse catalog was not built");
#endif
        if (ui_full_surface_bounds) {
            const auto adjust=[&](Vertex &vertex) {
                // Retain the original full-surface UI placement arithmetic.
                auto &p=vertex.position;
                p.x = (menu_canvas.left + p.x * menu_canvas.scale) * 640 / extent.width;
                p.y = (menu_canvas.top + p.y * menu_canvas.scale) * 480 / extent.height;
            };
            if(copy_vertices)for(auto& vertex:std::span(dynamic).subspan(ui_first,ui.size()))adjust(vertex);
            if(plan_vertices)for(auto &vertex:adjusted_ui)adjust(vertex);
        }
        if(verify_frame) {
            std::vector<Vertex> actual(upload_plan.size());upload_plan.copy_to(actual.data());
            if(actual.size()!=dynamic.size() || (!actual.empty() &&
               std::memcmp(actual.data(),dynamic.data(),actual.size()*sizeof(Vertex))))
                throw FormatError("borrowed frame upload bytes differ from original staging");
        }
        measure(frame_timing.geometry_bind_ms);
        frame_timing.geometry_pack_ms+=frame_timing.geometry_bind_ms;
        std::vector<std::pair<std::uint32_t,std::array<std::byte,sizeof(Vertex)>>> verified_skin_vertices;
        std::vector<Vertex> verified_ui_vertices;
        if(verify_frame)verified_ui_vertices.assign(dynamic.begin()+ui_first,dynamic.end());
        const bool verify_skin=std::getenv("HALO2_VERIFY_GPU_SKINNING")!=nullptr;
        if (vertex_count()) {
            if(vertex_mapping.copy) {
                const auto owner_end=measure_frames?steady_ns():0;
                const auto result=vertex_mapping.copy.finish();
                const auto joined=measure_frames?steady_ns():0;
                if(result.executor==std::this_thread::get_id() || result.vertices!=ui_first)
                    throw FormatError("presentation copy did not execute its complete prefix on the worker");
                frame_timing.presentation_copy_jobs=1;
                frame_timing.presentation_copy_bytes=result.vertices*sizeof(Vertex);
                frame_timing.presentation_upload_bytes=result.uploaded_vertices*sizeof(Vertex);
                // In direct mode the GPU deforms the upload itself. A CPU
                // fallback also mutates the input, including new destinations
                // that may have had unchanged local bytes before this frame.
                if(stage_skin)skin_changes=result.changes;
                if(!stage_skin || skin_cpu_fallback)for(const auto& range:skin_plan.destinations()) {
                    presentation_copy_worker->invalidate_range(range.first,range.end-range.first);
                    if(stage_skin)skin_changes.changed(range.first,range.end-range.first);
                }
                frame_timing.presentation_copy_separate_thread=true;
                if(measure_frames) {
                    frame_timing.presentation_copy_ns=result.end_ns-result.begin_ns;
                    frame_timing.presentation_copy_wait_ns=joined-owner_end;
                    const auto begin=std::max(copy_owner_begin,result.begin_ns),end=std::min(owner_end,result.end_ns);
                    frame_timing.presentation_copy_overlap_ns=end>begin?end-begin:0;
                }
                upload_plan.copy_to(static_cast<Vertex*>(vertex_mapping.address)+ui_first,
                    ui_first,upload_plan.size()-ui_first);
            } else {
                check(vkMapMemory(device,debug_memory,0,vertex_count()*sizeof(Vertex),0,&vertex_mapping.address),"map dynamic vertices");
                if(presentation_copy_worker)presentation_copy_worker->invalidate();
                if(borrowed_frame)upload_plan.copy_to(vertex_mapping.address);
                else std::memcpy(vertex_mapping.address,dynamic.data(),dynamic.size()*sizeof(Vertex));
            }
            if(verify_frame && borrowed_frame && !dynamic.empty() &&
               std::memcmp(vertex_mapping.address,dynamic.data(),dynamic.size()*sizeof(Vertex)))
                throw FormatError("completed presentation copy differs from original staging bytes");
            if(skin_cpu_fallback) {
                // The immutable prefix and editable tail are complete. Join
                // before the first CPU skin write; borrowed input banks stay
                // unchanged, and the helper validates all records before any
                // mutation while restoring the complete caller FP/errno owner.
                vertex_mapping.copy.join();
                if(!model_skin_gpu || model_skin_gpu->vertices())
                    throw FormatError("CPU model skin fallback overlaps a pending GPU dispatch");
                auto* mapped=static_cast<Vertex*>(vertex_mapping.address);
                // Reads of host-visible device memory can be uncached. In a
                // fallback use the same immutable vertex chunks as the worker
                // and publish only the validated deformation ranges. Keep the
                // in-place route when the optional CPU bank cannot be made.
                std::unique_ptr<Vertex[]> local;
                if(borrowed_frame && vertex_count()<=(64u*1024u*1024u)/sizeof(Vertex))
                    local.reset(new(std::nothrow) Vertex[vertex_count()]);
                if(local) {
                    for(const auto& range:skin_plan.destinations())
                        upload_plan.copy_to(local.get()+range.first,range.first,range.end-range.first);
                    model_skin_cpu_materialize(std::span{local.get(),vertex_count()},skin_plan.records(),skin_plan.palette());
                    for(const auto& range:skin_plan.destinations())
                        std::memcpy(mapped+range.first,local.get()+range.first,(range.end-range.first)*sizeof(Vertex));
                } else {
                    model_skin_cpu_materialize(std::span{mapped,vertex_count()},skin_plan.records(),skin_plan.palette());
                }
                frame_timing.model_skin_cpu_fallback_jobs=1;
                frame_timing.model_skin_cpu_fallback_vertices=skin_plan.records().size();
                frame_timing.model_skin_cpu_fallback_vulkan_result=std::int32_t(skin_refusal_result);
                frame_timing.model_skin_cpu_fallback_post_identity_vertices+=skin_plan.post_identity_vertices();
                frame_timing.model_skin_cpu_fallback_deformed_vertices+=skin_plan.weighted_vertices();
                switch(*skin_cpu_fallback) {
                case ModelSkinGpuPrepareRefusalReason::device_quota:frame_timing.model_skin_cpu_fallback_quota_jobs=1;break;
                case ModelSkinGpuPrepareRefusalReason::input_allocation:frame_timing.model_skin_cpu_fallback_allocation_jobs=1;break;
                case ModelSkinGpuPrepareRefusalReason::input_mapping:frame_timing.model_skin_cpu_fallback_mapping_jobs=1;break;
                }
            }
            if(verify_skin && !skin_cpu_fallback && !skin_plan.records().empty()) {
                // Diagnostic CPU work has its own saved environment. The
                // ordinary eliminated kernel was admitted at its source call.
                struct SavedEnvironment {
                    std::fenv_t fp;int error=errno;
                    SavedEnvironment(){std::fegetenv(&fp);std::feholdexcept(&fp);std::fesetround(FE_TONEAREST);}
                    ~SavedEnvironment(){std::fesetenv(&fp);errno=error;}
                } saved;
                verified_skin_vertices.reserve(skin_plan.records().size());
                const auto *actual=verify_frame && borrowed_frame ?
                    dynamic.data() : static_cast<const Vertex*>(vertex_mapping.address);
                for(const auto &record:skin_plan.records()) {
                    Vertex expected;std::memcpy(&expected,actual+record.destination,sizeof(Vertex));
                    SkinBinding binding;
                    for(unsigned j=0;j<4;++j)binding.bones[j]=std::uint16_t(record.bones[j]);
                    binding.weights=record.weights;
                    skin_model_vertices(std::span{&expected,1},std::span{&binding,1},
                        skin_plan.palette().subspan(record.palette,record.palette_count),true);
                    if(record.post_identity_placement) {
                        const Transform identity{};
                        const auto rotate=[&](Vec3 v) {
                            return identity.basis[0]*v.x+identity.basis[1]*v.y+identity.basis[2]*v.z;
                        };
                        expected.position=identity.position+rotate(expected.position)*identity.scale;
                        expected.normal=rotate(expected.normal);
                        expected.tangent=rotate(expected.tangent);
                        expected.binormal=rotate(expected.binormal);
                    }
                    auto &bytes=verified_skin_vertices.emplace_back().second;
                    verified_skin_vertices.back().first=record.destination;
                    std::memcpy(bytes.data(),&expected,sizeof(Vertex));
                }
            }
            vertex_mapping.unmap();
        }
        measure(frame_timing.geometry_upload_ms);
        if(const auto *path=std::getenv("HALO2_VIEW_DIAGNOSTICS")) {
            const auto stem=std::string(path)+"-"+std::to_string(diagnostic_frame++);
            std::ofstream layout(stem+".tsv");
            layout<<"material_count\t"<<material_uniforms.size()<<"\nstride\t"<<material_stride<<"\nvertices\t"<<vertex_count()<<"\n";
            void *mapped{};
            const auto bytes=material_stride*material_uniforms.size()*5;
            mapped=material_mapping;
            std::ofstream banks(stem+".uniforms.bin",std::ios::binary);
            banks.write(static_cast<const char *>(mapped),static_cast<std::streamsize>(bytes));
            for(unsigned bank=0;bank<=views.size();++bank)for(unsigned m=0;m<material_uniforms.size();++m) {
                const auto *uniform=reinterpret_cast<const MaterialUniform *>(static_cast<const std::byte *>(mapped)+material_stride*(material_uniforms.size()*bank+m));
                layout<<bank<<'\t'<<m;
                for(const auto flag:uniform->flags)layout<<'\t'<<flag;
                layout<<'\n';
            }
            std::ofstream geometry(stem+".vertices.bin",std::ios::binary);
            if(borrowed_frame)upload_plan.write_to(geometry);
            else geometry.write(reinterpret_cast<const char *>(dynamic.data()),static_cast<std::streamsize>(dynamic.size()*sizeof(Vertex)));
        }
        frame_timing.dynamic_vertices=vertex_count();
        measure(frame_timing.geometry_diagnostics_ms);
        frame_timing.geometry_ms=frame_timing.geometry_pack_ms+frame_timing.geometry_upload_ms+
            frame_timing.geometry_diagnostics_ms;
        // Set up the optional worker before acquiring an image or resetting
        // a fence. Readbacks and diagnostic paths remain synchronous.
        const bool display_ready=overlap_presentation && screenshot.empty() && !texture_camera &&
            !path_tracing_enabled && !haze_trace_path && !verify_frame && !verify_skin &&
            verified_ui_vertices.empty() && lens_draws.empty() && prepare_presenter();
        std::uint32_t presentation_index;
        const auto status = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, acquired, VK_NULL_HANDLE, &presentation_index);
        measure(frame_timing.acquire_ms);
        if (status == VK_ERROR_OUT_OF_DATE_KHR) { dirty = true; return false; }
        if (status != VK_SUBOPTIMAL_KHR) check(status, "acquire swapchain image");
        else dirty = true;
        const auto index=source_double_buffer?std::uint32_t(source_frames_submitted&1u):presentation_index;
        VkBuffer capture{};
        VkDeviceMemory capture_memory{};
        VkBuffer depth_capture{};
        VkDeviceMemory depth_capture_memory{};
        struct Capture { VkDevice device; VkBuffer& buffer; VkDeviceMemory& memory;
            ~Capture() { if (buffer) { vkDeviceWaitIdle(device); vkDestroyBuffer(device, buffer, nullptr); } if (memory) vkFreeMemory(device, memory, nullptr); }
        } capture_guard{device, capture, capture_memory};
        Capture depth_capture_guard{device,depth_capture,depth_capture_memory};
        const VkDeviceSize depth_capture_size = VkDeviceSize(extent.width) * extent.height * 4;
        // Theater stills and the internal RGB diagnostic both need the
        // source color before the final downsample.
        const bool capture_internal_color=!screenshot.empty() && (theater_still_internal || [] {
            const auto *value=std::getenv("HALO2_INTERNAL_COLOR_DIAGNOSTICS");
            return value && std::strcmp(value,"1")==0;
        }());
        const auto capture_extent=capture_internal_color?extent:presentation_extent;
        const VkDeviceSize capture_size = VkDeviceSize(capture_extent.width) * capture_extent.height * 4;
        const VkDeviceSize stencil_capture_size=VkDeviceSize(extent.width)*extent.height;
        if (!screenshot.empty()) {
            if (!can_capture) throw std::runtime_error("surface does not support frame readback");
            if(capture_internal_color && (temporal_upscaler || scene_targets.empty() ||
               (source_double_buffer && images.size()!=2) ||
               (format!=VK_FORMAT_B8G8R8A8_UNORM && format!=VK_FORMAT_R8G8B8A8_UNORM)))
                throw FormatError("Internal RGB diagnostic requires a complete offscreen RGBA8/BGRA8 UNORM target without temporal upscaling");
            make_buffer(capture_size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, capture, capture_memory);
            if(std::getenv("HALO2_DEPTH_DIAGNOSTICS"))
                make_buffer(depth_capture_size+stencil_capture_size,VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                    depth_capture,depth_capture_memory);
        }
        if(path_tracing_enabled) {
            if(!path_tracing_source_mesh || path_tracing_source_mesh->materials.size()!=material_count)
                throw FormatError("Path Tracing requires the current scene's explicit asset owner");
            const auto& path_tracing_materials=path_tracing_source_mesh->materials;
            if(!path_tracing_state)path_tracing_state=std::make_unique<PathTracingState>();
            // Each view owns its light/environment bank. Full BSP residency is
            // independent of primary visibility: secondary rays leave the view.
            const auto prepare=[&](std::size_t slot,const ModelView* view) {
                auto& scene=path_tracing_state->scenes[slot];
                auto& static_world=path_tracing_state->static_world[slot];
                if(!scene) {
                    scene=path_tracing::build_scene({},path_tracing_materials);
                    scene->downlights=path_tracing::bsp_downlights(*path_tracing_source_mesh);
                    scene->exterior_windows=path_tracing::bsp_window_triangles(
                        path_tracing_source_mesh->vertices,path_tracing_materials);
                    scene->material_normal_maps=path_tracing::find_normal_maps(path_tracing_materials,view && view->full_surface);
                    scene->material_environment_maps=path_tracing::find_environment_maps(path_tracing_materials);
                    scene->material_lightmap_emission.assign(path_tracing_materials.size(),{});
                    for(std::size_t m=0;m<path_tracing_materials.size();++m)
                        if(const auto found=path_tracing_emissions.find(path_tracing_materials[m].source_shader_datum);
                           found!=path_tracing_emissions.end())
                            scene->material_lightmap_emission[m]=path_tracing::lightmap_radiance(found->second);
                    scene->cpu_hierarchy=!path_tracing_hardware_rays;
                    static_world={};
                }
                path_tracing::clear_material_aliases(*scene,path_tracing_materials.size());
                path_tracing::refresh_color_guides(*scene,path_tracing_source_mesh->lightmaps);
                std::vector<Vertex> geometry;
                struct OwnerGeometry {std::size_t first,count,object;std::uint64_t owner;};
                std::vector<OwnerGeometry> owner_geometry;
                constexpr auto no_object=std::numeric_limits<std::size_t>::max();
                const auto append_owner=[&](std::span<const Vertex> bank,std::uint64_t owner,
                                             std::size_t object,bool replace=true) {
                    const auto first=geometry.size();
                    path_tracing::append_secondary_geometry(geometry,bank,path_tracing_materials,
                        view && replace?view->path_tracing_replaced_body_materials:
                            std::span<const path_tracing::MaterialRange>{});
                    if(geometry.size()>first)owner_geometry.push_back({first,geometry.size()-first,object,owner});
                };
                const auto append=[&](std::span<const Vertex> bank) {append_owner(bank,path_unowned_material,no_object);};
                // Ordinary game views without a resident plan already carry
                // their BSP followed by dynamic vertices in the same bank.
                // The resident bank is immutable while its plan lives; its
                // identity plus each part's selected material key the cache.
                std::uint64_t static_key{};
                const auto append_resident_world=[&] {
                    const auto& resident=*view->source_bsp_resident_plan;
                    const auto& bank=resident.resident_vertices();
                    const auto& parts=resident.parts();
                    for(std::size_t part=0;part<parts.size();++part) {
                        const auto& range=parts[part];
                        const auto material=view->source_bsp_bindings[part].material.value_or(range.original.material);
                        if(!path_tracing::ray_material(path_tracing_materials[material]))continue;
                        for(const auto& source:std::span(bank).subspan(range.first,range.count)) {
                            auto vertex=source;vertex.material=material;geometry.push_back(vertex);
                        }
                    }
                };
                if(view && view->source_bsp_resident_plan) {
                    const auto& resident=*view->source_bsp_resident_plan;
                    const auto& parts=resident.parts();
                    if(view->source_bsp_bindings.size()!=parts.size())
                        throw FormatError("Path Tracing BSP bindings lost their resident part owner");
                    std::uint64_t key=14695981039346656037ull;
                    const auto add=[&](std::uint64_t value){key^=value;key*=1099511628211ull;};
                    add(reinterpret_cast<std::uintptr_t>(resident.resident_vertices().data()));
                    add(resident.resident_vertices().size());add(parts.size());
                    for(std::size_t part=0;part<parts.size();++part) {
                        const auto material=view->source_bsp_bindings[part].material.value_or(parts[part].original.material);
                        if(material>=path_tracing_materials.size())throw FormatError("Path Tracing BSP material outside resident roots");
                        add(parts[part].first);add(parts[part].count);add(material);
                    }
                    static_key=key|1u;
                }
                const bool reuse_static=path_tracing_hardware_rays && static_world.valid && static_key &&
                    static_world.key==static_key && !scene->triangles.empty() && scene->static_triangles>0;
                if(view && view->source_bsp_resident_plan) {
                    if(!reuse_static) {
                        append_resident_world();
                        if(!geometry.empty())owner_geometry.push_back({0,geometry.size(),no_object,path_unowned_material});
                    }
                } else if(!view || !view->full_surface)
                    append(path_tracing_source_mesh->vertices);
                // Everything appended so far is the static world (BSP).
                const auto static_vertices=geometry.size();
                if(view) {
                    append(path_tracing::posed_vertices(view->vertices,view->deferred_skins));
                    for(std::size_t index=0;index<view->objects.size();++index) {
                        const auto& object=view->objects[index];
                        append_owner(path_tracing::posed_vertices(object.vertices,object.deferred_skins),
                            path_object_owner(*view,index),index);
                    }
                    std::vector<const path_tracing::SecondaryBodyOwner*> bodies;
                    for(const auto& body:view->path_tracing_secondary_bodies)bodies.push_back(&body);
                    std::sort(bodies.begin(),bodies.end(),[](const auto* a,const auto* b){return a->first_vertex<b->first_vertex;});
                    std::size_t cursor{};
                    for(const auto* body:bodies) {
                        const auto first=std::size_t(body->first_vertex),count=std::size_t(body->vertex_count);
                        if(first<cursor || first>view->path_tracing_body_occluders.size() ||
                           count>view->path_tracing_body_occluders.size()-first)
                            throw FormatError("Path Tracing material owner lost its secondary body range");
                        append_owner(view->path_tracing_body_occluders.subspan(cursor,first-cursor),path_unowned_material,no_object,false);
                        auto object=no_object;
                        for(std::size_t n=0;n<view->objects.size();++n)
                            if(view->objects[n].source_object==body->root){object=n;break;}
                        append_owner(view->path_tracing_body_occluders.subspan(first,count),body->root,object,false);
                        cursor=first+count;
                    }
                    append_owner(view->path_tracing_body_occluders.subspan(cursor),path_unowned_material,no_object,false);
                    const auto view_index=std::size_t(view-views.data());
                    std::map<std::size_t,std::size_t> object_bindings;
                    for(const auto& draw:view_draws[view_index])if(draw.observed_object<view->objects.size())
                        object_bindings.try_emplace(draw.observed_object,draw.object_alias);
                    struct CompletedMaterial {
                        MaterialUniform primary;
                        std::optional<MaterialUniform> environment,ambient;
                        const Material* environment_source{};
                        std::array<const Texture*,4> images{};
                        const Texture* ambient_image{};
                        const ObjectLightingState* cinematic_lighting{};
                    };
                    std::map<path_tracing::MaterialAliasKey,CompletedMaterial> completed;
                    std::set<unsigned> resident_roots;
                    const auto logical_index=[&](std::size_t object,unsigned material,unsigned lightmap)->std::optional<std::size_t> {
                        if(const auto owner=object_bindings.find(object);owner!=object_bindings.end()) {
                            const auto& aliases=object_aliases.at(owner->second);
                            if(const auto found=aliases.find({material,lightmap});found!=aliases.end())return found->second;
                        }
                        return {};
                    };
                    const auto uniform=[&](std::size_t object,unsigned material,unsigned lightmap) {
                        if(const auto index=logical_index(object,material,lightmap))return object_uniforms.at(*index);
                        const auto* context=object<view->objects.size()?&view->objects[object]:nullptr;
                        return view_material_uniform(*view,material,context && context->lighting?&*context->lighting:nullptr,
                            context && context->colors?&*context->colors:nullptr,context && context->shader_input?&context->shader_input:nullptr,
                            context && context->camouflage?&*context->camouflage:nullptr,nullptr,nullptr,false);
                    };
                    const auto image=[&](std::size_t object,unsigned material,unsigned lightmap,const Material& source,unsigned stage)->const Texture* {
                        if(const auto index=logical_index(object,material,lightmap)) {
                            for(const auto& frame:object_bitmap_frames)if(frame.owner==*index && frame.stage==stage)
                                return &source.animated_textures[stage].at(frame.frame);
                        } else if(object<view->objects.size() && view->objects[object].shader_input)
                            if(const auto animation=owner_bitmap_animations.find(material);animation!=owner_bitmap_animations.end()) {
                                const auto frames=animate_bitmap_frames(animation->second,view->effect_time,
                                    view->objects[object].shader_input,bound_frames[material]);
                                if(frames[stage]!=bound_frames[material][stage])return &source.animated_textures[stage].at(frames[stage]);
                            }
                        return nullptr;
                    };
                    const auto request=[&](path_tracing::MaterialAliasKey key,std::size_t object) {
                        resident_roots.insert(key.material);
                        if(completed.contains(key))return;
                        const auto& root=path_tracing_materials[key.material];
                        if(!path_tracing::qualified_surface(root))return;
                        CompletedMaterial value;value.primary=uniform(object,key.material,key.lightmap);
                        for(unsigned stage=0;stage<4;++stage)value.images[stage]=image(object,key.material,key.lightmap,root,stage);
                        if(const auto* source=path_tracing::reflection_pass(root)) {
                            unsigned environment=~0u;
                            if(source==&root)environment=key.material;
                            else if(source==root.environment_pass.get())environment=environment_materials[key.material];
                            const auto find_environment=[&](const auto& passes,const auto& indices) {
                                for(std::size_t n=0;n<passes.size();++n)
                                    if(environment==~0u && passes[n].get()==source)environment=indices[n];
                            };
                            find_environment(root.world_overlays_before,world_before[key.material]);
                            find_environment(root.world_overlays_after,world_after[key.material]);
                            if(environment!=~0u) {
                                value.environment=uniform(object,environment,key.lightmap);
                                value.environment_source=source;
                            }
                        }
                        if(const auto* ambient=path_tracing::source_ambient_owner(root)) {
                            const auto material=ambient==&root?key.material:environment_materials[key.material];
                            value.ambient=uniform(object,material,key.lightmap);
                            value.ambient_image=image(object,material,key.lightmap,*ambient,2);
                            if(object<view->objects.size()) {
                                const auto& draw=view->objects[object];
                                if(draw.source_cinematic_lighting && draw.lighting)
                                    value.cinematic_lighting=&*draw.lighting;
                            }
                        }
                        completed.emplace(key,std::move(value));
                    };
                    for(const auto& run:owner_geometry)for(std::size_t n=run.first;n<run.first+run.count;n+=3)
                        request({run.owner,geometry[n].material,geometry[n].lightmap},run.object);
                    // A kept static world still needs its material aliases
                    // refreshed (current animated constants) every frame.
                    if(reuse_static)for(const auto& key:static_world.keys)request(key,no_object);
                    else if(static_key) {
                        static_world.keys.clear();
                        for(std::size_t n=0;n<static_vertices;n+=3)
                            static_world.keys.push_back({path_unowned_material,geometry[n].material,geometry[n].lightmap});
                        std::sort(static_world.keys.begin(),static_world.keys.end());
                        static_world.keys.erase(std::unique(static_world.keys.begin(),static_world.keys.end()),static_world.keys.end());
                    }
                    const auto request_primary=[&](const auto& list) {
                        for(const auto& draw:list)if(draw.count && draw.material<path_tracing_materials.size() &&
                           path_tracing::traces_material(path_tracing_materials[draw.material]))
                            request({draw.observed_object<view->objects.size()?path_object_owner(*view,draw.observed_object):path_unowned_material,
                                draw.material,draw.lightmap},draw.observed_object);
                    };
                    request_primary(view_draws[view_index]);request_primary(view_foreground[view_index]);
                    std::vector<Vertex> residency;residency.reserve(resident_roots.size()*3);
                    for(const auto material:resident_roots)for(unsigned n=0;n<3;++n) {
                        Vertex vertex;vertex.material=material;vertex.source_stipple_level=16;residency.push_back(vertex);
                    }
                    path_tracing::refresh_materials_for_geometry(*scene,path_tracing_materials,residency);
                    std::vector<path_tracing::MaterialAliasInput> inputs;inputs.reserve(completed.size());
                    for(auto& [key,value]:completed) {
                        path_tracing::MaterialAliasInput input;input.key=key;input.primary=&value.primary;
                        input.environment=value.environment?&*value.environment:nullptr;input.environment_source=value.environment_source;
                        input.ambient=value.ambient?&*value.ambient:nullptr;input.surface_images=value.images;
                        input.cinematic_lighting=value.cinematic_lighting;
                        input.ambient_image=value.ambient_image;inputs.push_back(input);
                    }
                    auto& bindings=path_material_bindings[slot];
                    bindings=path_tracing::refresh_material_aliases(*scene,path_tracing_materials,inputs);
                    const auto bound_material=[&](const path_tracing::MaterialAliasKey& key)->std::uint32_t {
                        const auto at=std::lower_bound(bindings.begin(),bindings.end(),key,
                            [](const auto& binding,const auto& wanted){return binding.key<wanted;});
                        return at!=bindings.end() && at->key==key?at->material:key.material;
                    };
                    for(const auto& run:owner_geometry)for(std::size_t n=run.first;n<run.first+run.count;++n) {
                        auto& vertex=geometry[n];
                        vertex.material=bound_material({run.owner,vertex.material,vertex.lightmap});
                    }
                    // A kept static world is valid only while each of its
                    // keys still resolves to the same ray material.
                    bool keep_static=reuse_static;
                    for(std::size_t n=0;keep_static && n<static_world.keys.size();++n)
                        keep_static=bound_material(static_world.keys[n])==static_world.bound[n];
                    if(keep_static)path_tracing::update_dynamic_geometry(*scene,geometry,view->path_tracing_lights);
                    else {
                        auto static_count=static_vertices;
                        if(reuse_static) {
                            // An alias binding moved: rebuild the static prefix now.
                            auto dynamic=std::move(geometry);geometry.clear();
                            append_resident_world();static_count=geometry.size();
                            for(auto& vertex:geometry)vertex.material=bound_material({path_unowned_material,vertex.material,vertex.lightmap});
                            geometry.insert(geometry.end(),dynamic.begin(),dynamic.end());
                        }
                        path_tracing::update_geometry(*scene,geometry,view->path_tracing_lights,static_count);
                        static_world.valid=static_key!=0 && static_count>0;static_world.key=static_key;
                        static_world.bound.clear();
                        for(const auto& key:static_world.keys)static_world.bound.push_back(bound_material(key));
                    }
                    if(std::getenv("HALO2_PT_DIAG_DUMP")) {
                        static unsigned diag_frame=0;
                        if(++diag_frame==120) {
                            std::fprintf(stderr,"PTDIAG lights=%zu env=(%.3f,%.3f,%.3f) tris=%zu static=%u emissive=%u downlights=%u\n",
                                scene->lights.size(),view->path_tracing_environment.x,view->path_tracing_environment.y,
                                view->path_tracing_environment.z,scene->triangles.size(),scene->static_triangles,scene->emissive_count,
                                scene->uploaded_downlights);
                            for(std::size_t li=0;li<view->path_tracing_lights.size();++li) {
                                const auto& l=view->path_tracing_lights[li];
                                const Vec3 ld=l.direction?*l.direction:Vec3{};
                                std::fprintf(stderr,"PTDIAG_LIGHT %zu pos=(%.2f,%.2f,%.2f) dir=(%.2f,%.2f,%.2f) d=%d rad=%.2f col=(%.3f,%.3f,%.3f) int=%.3f pl0=(%.2f,%.2f,%.2f,%.2f) pl4=(%.2f,%.2f,%.2f,%.2f)\n",
                                    li,l.position.x,l.position.y,l.position.z,ld.x,ld.y,ld.z,int(l.direction.has_value()),l.radius,l.color.x,l.color.y,l.color.z,l.intensity,
                                    l.planes[0][0],l.planes[0][1],l.planes[0][2],l.planes[0][3],
                                    l.planes[4][0],l.planes[4][1],l.planes[4][2],l.planes[4][3]);
                            }
                            std::set<std::tuple<unsigned,unsigned,std::size_t>> seen;
                            for(const auto& draw:view_draws[view_index]) {
                                if(!draw.count || draw.material>=path_tracing_materials.size())continue;
                                const auto m=draw.material;
                                const auto owner=draw.observed_object<view->objects.size()?path_object_owner(*view,draw.observed_object):path_unowned_material;
                                const auto bm=bound_material({owner,m,draw.lightmap});
                                if(!seen.insert({m,bm,draw.object_alias}).second)continue;
                                const auto& r=path_tracing_materials[m];
                                const auto& g=scene->materials[bm];
                                const auto qs=path_tracing::qualified_surface(r);
                                const auto* sa=path_tracing::source_ambient_owner(r);
                                const std::string p=r.forward_pass_index<r.passes.size()?r.passes[r.forward_pass_index].name:"";
                                const std::string vs=r.forward_pass_index<r.passes.size()?r.passes[r.forward_pass_index].vertex_shader:"";
                                const auto leaf=[](const std::string& s){auto k=s.find_last_of('\\');return k==std::string::npos?s:s.substr(k+1);};
                                std::uint32_t w15=r.forward_program.words[15],w17=r.forward_program.words[17],w23=r.forward_program.words[23],w25=r.forward_program.words[25];
                                if(draw.object_alias!=std::numeric_limits<std::size_t>::max()) {
                                    const auto& oa=object_aliases.at(draw.object_alias);
                                    if(auto it=oa.find({m,draw.lightmap});it!=oa.end()) {
                                        const auto& u=object_uniforms.at(it->second);
                                        w15=u.program[15];w17=u.program[17];w23=u.program[23];w25=u.program[25];
                                    }
                                }
                                std::string env_s="-";
                                if(r.environment_pass) {
                                    const auto& ep=*r.environment_pass;
                                    const std::string epn=ep.forward_pass_index<ep.passes.size()?ep.passes[ep.forward_pass_index].name:"";
                                    env_s=leaf(epn)+"/fv"+std::to_string(ep.forward_vertex)+"/b"+std::to_string(ep.forward_blend);
                                    if(ep.diffuse.layers==6)env_s+="/c0";if(ep.detail.layers==6)env_s+="/c1";
                                    if(ep.bump.layers==6)env_s+="/c2";if(ep.auxiliary.layers==6)env_s+="/c3";
                                }
                                std::string aft_s="-";
                                for(const auto& ap:r.world_overlays_after)if(ap) {
                                    const std::string apn=ap->forward_pass_index<ap->passes.size()?ap->passes[ap->forward_pass_index].name:"";
                                    if(aft_s=="-")aft_s.clear();else aft_s+=",";
                                    aft_s+=leaf(apn)+"/fv"+std::to_string(ap->forward_vertex)+"/b"+std::to_string(ap->forward_blend);
                                    if(ap->diffuse.layers==6)aft_s+="/c0";if(ap->detail.layers==6)aft_s+="/c1";
                                    if(ap->bump.layers==6)aft_s+="/c2";if(ap->auxiliary.layers==6)aft_s+="/c3";
                                }
                                std::fprintf(stderr,"PTDIAG_DRAW m=%u bm=%u tr=%d cnt=%u lm=%u obj=%zu name=%s tmpl=%s fv=%u b=%u slm=%d pass=%s vs=%s qs=%u sa=%d flg=0x%x resp=(%.2f,%.2f,%.2f) base=(%.2f,%.2f,%.2f) gl=(%.2f,%.2f,%.2f) det=(%u,%u) cg=(%u,%u) em=(%.2f,%.2f,%.2f) specB=%.2f w15=%08x w17=%08x w23=%08x w25=%08x t=(%ux%u/%u,%ux%u/%u,%ux%u/%u,%ux%u/%u) env=%s aft=%s\n",
                                    m,bm,int(path_tracing::traces_material(r)),draw.count,draw.lightmap,draw.observed_object,
                                    leaf(r.name).c_str(),leaf(r.template_name).c_str(),r.forward_vertex,r.forward_blend,int(r.static_lightmap_pass),
                                    leaf(p).c_str(),leaf(vs).c_str(),qs?unsigned(qs->family):0u,int(sa!=nullptr),g.texture[3],
                                    g.response[0],g.response[1],g.response[2],g.base[0],g.base[1],g.base[2],
                                    g.glancing_tint[0],g.glancing_tint[1],g.glancing_tint[2],g.detail[0],g.detail[1],
                                    g.color_guide[0],g.color_guide[3],g.emission[0],g.emission[1],g.emission[2],r.specular_brightness,
                                    w15,w17,w23,w25,r.diffuse.width,r.diffuse.height,r.diffuse.layers,r.detail.width,r.detail.height,r.detail.layers,
                                    r.bump.width,r.bump.height,r.bump.layers,r.auxiliary.width,r.auxiliary.height,r.auxiliary.layers,
                                    env_s.c_str(),aft_s.c_str());
                                if(m==1384 || m==994 || m==995 || m==1028 || m==1045 || m==1061 || m==871 || m==916 || m==686 || m==34 || m==9 || m==14 || m==607) {
                                    auto dump_prog=[&](const char* tag,const Material& pm){
                                        auto tmean=[](const Texture& tx)->std::array<float,4>{
                                            if(!tx.width || !tx.height || tx.pixels.empty() || tx.layers!=1 || tx.depth)return {-1,-1,-1,-1};
                                            Texture dec=tx;
                                            if(dec.mips.empty()){const auto bytes=dec.format==11?std::size_t(dec.width)*dec.height*4:std::size_t((dec.width+3)/4)*((dec.height+3)/4)*(dec.format==14?8:16);dec.mips.push_back({dec.width,dec.height,0,bytes});}
                                            try{if(dec.format>=14 && dec.format<=16)dec=prepare_xemu_bc_texture(dec);}catch(...){return {-2,-2,-2,-2};}
                                            if(dec.format!=11 || dec.mips.empty())return {-3,-3,-3,-3};
                                            const auto& mip=dec.mips.back();
                                            const std::size_t cnt=std::size_t(mip.width)*mip.height;
                                            if(!cnt || mip.offset+cnt*4>dec.pixels.size())return {-4,-4,-4,-4};
                                            double s[4]{};Bytes bytes(dec.pixels);
                                            for(std::size_t p=0;p<cnt;++p){auto w=bytes.u32(mip.offset+p*4);for(int c=0;c<4;++c)s[c]+=double((w>>(c*8))&255u)/255.0;}
                                            return {float(s[0]/cnt),float(s[1]/cnt),float(s[2]/cnt),float(s[3]/cnt)};
                                        };
                                        auto m0=tmean(pm.diffuse);auto m1=tmean(pm.detail);auto m2=tmean(pm.bump);
                                        std::fprintf(stderr,"PTDIAG_MEAN %s m=%u name=%s t0=(%.2f,%.2f,%.2f,%.2f) t1=(%.2f,%.2f,%.2f,%.2f) t2=(%.2f,%.2f,%.2f,%.2f)\n",
                                            tag,m,leaf(pm.name).c_str(),m0[0],m0[1],m0[2],m0[3],m1[0],m1[1],m1[2],m1[3],m2[0],m2[1],m2[2],m2[3]);
                                    };
                                    dump_prog("ROOT",r);
                                    if(r.environment_pass)dump_prog("ENV",*r.environment_pass);
                                    for(const auto& ap:r.world_overlays_after)if(ap && ap->forward_vertex==4)dump_prog("AFT4",*ap);
                                }
                            }
                            // Dump local Armory emitters (near camera 29.5,-49.9,3.1)
                            std::map<unsigned,std::tuple<unsigned,float,std::array<float,3>,std::array<float,3>,bool>> local_em;
                            for(std::uint32_t ei=0;ei<scene->emissive_count;++ei) {
                                const auto entry=scene->pixels[scene->texture_texel_count+ei];
                                const bool baked=(entry&path_tracing::emitter_baked_bit)!=0u;
                                const auto& tri=scene->triangles[entry&~path_tracing::emitter_baked_bit];
                                const float cx=(tri.p0[0]+tri.p1[0]+tri.p2[0])/3.f,cy=(tri.p0[1]+tri.p1[1]+tri.p2[1])/3.f,cz=(tri.p0[2]+tri.p1[2]+tri.p2[2])/3.f;
                                if(cx<20.f||cx>42.f||cy<-56.f||cy>-38.f||cz<-2.f||cz>10.f)continue;
                                const float x=(tri.p1[1]-tri.p0[1])*(tri.p2[2]-tri.p0[2])-(tri.p1[2]-tri.p0[2])*(tri.p2[1]-tri.p0[1]);
                                const float y=(tri.p1[2]-tri.p0[2])*(tri.p2[0]-tri.p0[0])-(tri.p1[0]-tri.p0[0])*(tri.p2[2]-tri.p0[2]);
                                const float z=(tri.p1[0]-tri.p0[0])*(tri.p2[1]-tri.p0[1])-(tri.p1[1]-tri.p0[1])*(tri.p2[0]-tri.p0[0]);
                                const float area=.5f*std::sqrt(x*x+y*y+z*z);
                                const auto sm=path_tracing::source_material(*scene,tri.metadata[0]);
                                auto& rec=local_em[sm];
                                std::get<0>(rec)++;std::get<1>(rec)+=area;
                                const auto& gm=scene->materials[tri.metadata[0]];
                                std::get<2>(rec)={gm.emission[0],gm.emission[1],gm.emission[2]};
                                std::get<3>(rec)={cx,cy,cz};std::get<4>(rec)=baked;
                            }
                            for(const auto& [sm,rec]:local_em) {
                                const auto& r=path_tracing_materials[sm];
                                const auto& e=std::get<2>(rec);const auto& c=std::get<3>(rec);
                                std::fprintf(stderr,"PTDIAG_EMITTER m=%u name=%s tris=%u area=%.3f em=(%.3f,%.3f,%.3f) baked=%d sample_pos=(%.1f,%.1f,%.1f)\n",
                                    sm,r.name.c_str(),std::get<0>(rec),std::get<1>(rec),e[0],e[1],e[2],int(std::get<4>(rec)),c[0],c[1],c[2]);
                            }
                            // Also dump Armory dynamic object vertex color averages for obj 10..21
                            for(std::size_t oi=10;oi<view->objects.size() && oi<=21;++oi) {
                                const auto& o=view->objects[oi];
                                double sr=0,sg=0,sb=0;std::size_t cnt=0;
                                for(const auto& v:o.vertices){sr+=v.color.x;sg+=v.color.y;sb+=v.color.z;++cnt;}
                                if(cnt)std::fprintf(stderr,"PTDIAG_OBJVTX obj=%zu verts=%zu avg_color=(%.3f,%.3f,%.3f) pos0=(%.2f,%.2f,%.2f)\n",
                                    oi,cnt,sr/cnt,sg/cnt,sb/cnt,o.vertices[0].position.x,o.vertices[0].position.y,o.vertices[0].position.z);
                            }
                        }
                    }
                    if(path_tracing_capture) {
                        auto& captured=path_tracing_capture->at(slot);
                        for(const auto& triangle:scene->triangles)
                            if(std::any_of(view->path_tracing_replaced_body_materials.begin(),
                                view->path_tracing_replaced_body_materials.end(),[&](const auto& range) {
                                    const auto material=path_tracing::source_material(*scene,triangle.metadata[0]);
                                    return material>=range.first && material-range.first<range.count;
                                }))++captured.native_player_occluder_triangles;
                        captured.native_player_occluder_vertices=captured.native_player_occluder_triangles*3;
                        captured.native_body_roots=path_tracing::secondary_body_counts(*scene,
                            view->path_tracing_body_occluders,view->path_tracing_secondary_bodies,
                            path_tracing_materials,view->path_tracing_replaced_body_materials);
                        for(const auto& body:captured.native_body_roots)
                            captured.native_body_occluder_triangles+=body.triangles;
                    }
                } else {
                    append(debug);
                    path_tracing::refresh_materials_for_geometry(*scene,path_tracing_materials,geometry);
                    path_tracing::update_geometry(*scene,geometry,{},static_vertices);
                }
                auto& renderer=path_tracing_state->renderers[slot];
                if(!renderer) {
                    path_tracing::RenderContext context{device,physical,render_pass,texture_layout,shader_directory};
                    context.hardware_rays=path_tracing_hardware_rays;
                    context.dynamic_cull=source_world_device.instance_api_version>=VK_API_VERSION_1_3 &&
                        source_world_device.physical_api_version>=VK_API_VERSION_1_3;
                    context.pipeline_cache=pipeline_cache->get();
                    renderer=std::make_unique<path_tracing::Render>(context);
                }
                renderer->set_quality(display.path_tracing_samples,display.path_tracing_bounces);
                const auto source_environment=view?view->path_tracing_environment:Vec3{};
                renderer->upload(*scene,scene->uniform(source_environment));
                renderer->prepare_environment(format,depth_format,64,
                    (view?!view->background.empty():!background.empty()) ||
                    source_environment.x>0 || source_environment.y>0 || source_environment.z>0);
                renderer->prepare_visibility(extent);
                if(view && !view->water.empty() && water_reflection_pass)
                    renderer->prepare_water_reflection(water_reflection_pass);
            };
            const bool global_view=!full_surface_scene || !debug.empty() || !first_person.empty();
            const auto prepare_start=std::chrono::steady_clock::now();
            if(global_view)prepare(0,nullptr);
            for(std::size_t i=0;i<views.size();++i)if(views[i].full_surface)prepare(i+1,&views[i]);
            // HALO2_PATH_TRACING_CPU_LOG: mean host cost of the per-frame ray
            // scene (geometry, materials, upload) every 120 frames.
            if(static const bool log=std::getenv("HALO2_PATH_TRACING_CPU_LOG")!=nullptr;log) {
                static double total{};static unsigned frames{};
                total+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-prepare_start).count();
                if(++frames==120){std::fprintf(stderr,"PT host prepare %.3f ms/frame\n",total/frames);total=0;frames=0;}
            }
            for(std::size_t slot=0;slot<path_tracing_state->renderers.size();++slot) {
                const bool used=slot==0?global_view:
                    slot<=views.size() && views[slot-1].full_surface;
                if(!used){path_tracing_state->renderers[slot].reset();path_tracing_state->scenes[slot].reset();path_tracing_state->sky_storage[slot].reset();
                    path_tracing_state->static_world[slot]={};}
            }
        }
        check(vkResetCommandBuffer(command, 0), "reset commands");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        // Recheck complete immutable owners at the recording boundary. Per
        // accessor checks below retain lifetime/camera and individual draw
        // receipts without rescanning every texture for every BSP triangle.
        for(const auto& view:views)if(view.source_world_depth)
            view.source_world_depth->validate_source_owners(*view.source_world_depth_targets);
        check(vkBeginCommandBuffer(command, &begin), "begin commands");
        if(gpu_timings)gpu_timings->begin(command);
        // Build this frame's ray-tracing acceleration structures before any
        // traced draw. Software traversal records nothing.
        if(path_tracing_enabled && path_tracing_state)
            for(auto& rt:path_tracing_state->renderers)if(rt)rt->record_acceleration(command);
        // Every successful alias record is covered by this frame's actual
        // fence. If recording fails before queue submission, reset the never
        // submitted command and restore each alias's previous layout history.
        struct WeatherFrameSubmission {
            Impl &renderer;bool fence_reset{},submitted{};
            ~WeatherFrameSubmission() {
                if(!submitted && renderer.lens_queries)renderer.lens_queries->discard_unsubmitted();
                if(submitted||!fence_reset)return;
                try {
                    check(vkResetCommandBuffer(renderer.command,0),"discard unsubmitted weather frame");
                    for(std::size_t i=0;i<renderer.weather_aliases.size();++i)if(renderer.weather_alias_pending[i]) {
                        renderer.weather_aliases[i]->discard_unsubmitted(renderer.command);
                        renderer.weather_alias_pending[i]=false;
                    }
                    for(unsigned i=0;i<2;++i)if(renderer.texture_camera_pending[i]) {
                        renderer.texture_camera_copies[i]->discard_unsubmitted(renderer.command);
                        renderer.texture_camera_pending[i]=false;renderer.texture_camera_produced[i]=renderer.texture_camera_before_produced[i];
                    }
                    for(unsigned i=0;i<renderer.camouflage_copies.size();++i)if(renderer.camouflage_copy_pending[i]) {
                        renderer.camouflage_copies[i]->discard_unsubmitted(renderer.command);renderer.camouflage_copy_pending[i]=false;
                    }
                    for(auto &copy:renderer.hologram_copies)if(copy.pending) {
                        copy.image->discard_unsubmitted(renderer.command);copy.pending=false;
                    }
                    if(renderer.camouflage_alias_pending) {
                        renderer.camouflage_alias->discard_unsubmitted(renderer.command);renderer.camouflage_alias_pending=false;
                    }
                    VkSubmitInfo empty{VK_STRUCTURE_TYPE_SUBMIT_INFO};
                    check(vkQueueSubmit(renderer.queue,1,&empty,renderer.fence),"restore discarded weather frame fence");
                    check(vkWaitForFences(renderer.device,1,&renderer.fence,VK_TRUE,UINT64_MAX),"retire discarded weather frame");
                }catch(...){std::terminate();}
            }
        } weather_submission{*this};
        //1DE30/1DC20 allocates target18 during a cinematic even when25800
        // has no camera object and requests no scene/copy.19510 still selects
        // that allocation. Admit its real image layout and fence lifetime;
        // its unwritten contents do not establish a completed camera copy.
        if(texture_camera && !camera_scene)if(const auto selected=texture_camera->source->targets().selected()) {
            const auto slot=*selected==18?0u:1u;
            if(!texture_camera_produced[slot]) {
                if(!texture_camera_copies[slot])throw FormatError("Unwritten texture-camera allocation lost its native owner");
                check(vkResetFences(device,1,&fence),"reset unwritten texture-camera allocation fence");
                weather_submission.fence_reset=true;
                const auto image=texture_camera_copies[slot]->record_unwritten_access({device,command,fence,queue_family,true,true});
                if(!texture_camera_pending[slot])texture_camera_before_produced[slot]=texture_camera_produced[slot];
                texture_camera_pending[slot]=true;texture_camera_unwritten_ready[slot]=true;
                observe_texture_camera_image(image);
            }
        }
        if(lens_queries)lens_queries->reset(command);
        const bool motion_blur_enabled=display.object_motion_blur || Renderer::object_motion_blur_requested();
        bool reset_object_motion=false;
        // Texture-camera production can precede ordinary views in this same
        // submission. Its presence must not shift the players' history slots.
        const std::size_t ordinary_first=camera_scene?1:0;
        const auto ordinary_views=views.subspan(ordinary_first);
        const bool record_object_motion=motion_blur_enabled &&
            (can_capture || !scene_targets.empty()) &&
            std::ranges::any_of(ordinary_views,[](const auto& view){return view.full_surface;});
        if(motion_blur_enabled)++object_motion_frame;
        else if(!object_motion_views.empty()) {
            object_motion_views.clear();
            object_motion_time={};
        }
        if(record_object_motion) {
            if(!object_motion_blur) {
                for(const auto* stage:{"object_motion_blur.vert.spv","object_motion_blur.frag.spv"})
                    if(!std::filesystem::is_regular_file(shader_directory/stage))
                        throw FormatError("Object motion blur shaders are unavailable in this runtime.");
                object_motion_blur=std::make_unique<ObjectMotionBlurPass>(physical,device,pipeline_cache->get(),
                    fog_pass,shader_directory,depth,depth_view,bloom_scene.view);
            }
            const auto now=std::chrono::steady_clock::now();
            reset_object_motion=now-object_motion_time>std::chrono::milliseconds(250) ||
                object_motion_mode!=display.graphics_mode || object_motion_views.size()!=ordinary_views.size();
            object_motion_time=now;
            object_motion_mode=display.graphics_mode;
            object_motion_views.resize(ordinary_views.size());
            object_motion_blur->begin_frame();
        }
        if(temporal_upscaler) {
            if(temporal_graphics_mode!=display.graphics_mode)temporal_upscaler->reset_history();
            temporal_graphics_mode=display.graphics_mode;temporal_upscaler->begin(command);
        }
        record_dynamic_images();
        if(stage_skin)skin_transfer=record_skin_input(skin_changes,ui_first,vertex_count());
        if(model_skin_gpu && model_skin_gpu->vertices()) {
            model_skin_gpu->record(command);
            frame_timing.model_skin_gpu_jobs=1;
            frame_timing.model_skin_gpu_vertices=model_skin_gpu->vertices();
            frame_timing.model_skin_gpu_post_identity_vertices+=skin_plan.post_identity_vertices();
            frame_timing.model_skin_gpu_deformed_vertices+=skin_plan.weighted_vertices();
        }
        if(gpu_timings)gpu_timings->mark(command,1);
        VkClearValue clear[2]{};
        clear[0].color = ui.empty()?VkClearColorValue{{0.018f, 0.026f, 0.044f, 1}}:VkClearColorValue{{0,0,0,1}};
        clear[1].depthStencil = {1, 0};
        VkRenderPassBeginInfo render{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        render.renderPass = render_pass;
        render.framebuffer = framebuffers[index];
        render.renderArea = {{0, 0}, extent};
        render.clearValueCount = 2;
        render.pClearValues = clear;
        vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        auto initial_viewport=viewport;
        if(temporal_upscaler){const auto j=temporal_upscaler->jitter();initial_viewport.x+=j.x;initial_viewport.y+=j.y;}
        vkCmdSetViewport(command,0,1,&initial_viewport);
        vkCmdSetScissor(command, 0, 1, &scissor);
        VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(command, 0, 1, &vertex_buffer, &offset);
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
        const auto record_particles=[&](VkViewport particle_view,VkRect2D clip,std::size_t first,std::size_t count) {
            if(temporal_upscaler){const auto j=temporal_upscaler->jitter();particle_view.x+=j.x;particle_view.y+=j.y;}
            if(first>prepared_particles.size() || count>prepared_particles.size()-first)
                throw FormatError("ordered particle draw escapes its prepared frame");
            const auto *hide_value=std::getenv("HALO2_REFERENCE_PARTICLE_DISTORTION_HIDE");
            const bool hide=hide_value && *hide_value;
            std::size_t copies{},hidden{};
            const auto end=first+count;
            while(first<end) {
                if(!particle_renderer->reads_scene_texture(first)) {
                    auto next=first+1;while(next<end && !particle_renderer->reads_scene_texture(next))++next;
                    particle_renderer->record(command,particle_view,clip,first,next-first);first=next;continue;
                }
                const auto &draw=prepared_particles.at(first);
                source_apply_particle_sampler_writes(particle_sampler_state,draw.material->sampler_writes);
                const auto width=draw.vertex.surface_fog[0],height=draw.vertex.surface_fog[1];
                if(!(width>0 && height>0))throw FormatError("particle external23 has no completed surface dimensions");
                particle_renderer->resolve_scene_lookup(first,{source_particle_bump_matrix(particle_sampler_state,1),{1.f/width,1.f/height,0,0}});
                if(hide){++first;++hidden;continue;} // Final presentation control; source state writes still occur.
                vkCmdEndRenderPass(command);
                std::array<VkImageMemoryBarrier,2> barriers{};
                for(auto &barrier:barriers) {
                    barrier.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                    barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
                    barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
                }
                auto &color=barriers[0],&target=barriers[1];
                color.image=images[index];color.oldLayout=scene_layout;color.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                color.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;color.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
                target.image=particle_scene.image;target.oldLayout=particle_scene_initialized?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED;
                target.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                target.srcAccessMask=particle_scene_initialized?VK_ACCESS_SHADER_READ_BIT:0;target.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
                vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,barriers.size(),barriers.data());
                VkImageCopy copy{};copy.srcSubresource=copy.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.extent={extent.width,extent.height,1};
                vkCmdCopyImage(command,images[index],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,particle_scene.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
                color.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;color.newLayout=scene_layout;
                color.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;color.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                target.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;target.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                target.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;target.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
                vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                    0,0,nullptr,0,nullptr,barriers.size(),barriers.data());particle_scene_initialized=true;
                auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);
                particle_renderer->record(command,particle_view,clip,first,1);++first;++copies;
            }
            if((copies || hidden) && std::getenv("HALO2_REFERENCE_PARTICLE_DISTORTION_TRACE"))
                std::cout<<"Source distortion: copies="<<copies<<" hidden="<<hidden
                    <<" sdk22="<<particle_sampler_state[1][0]<<" sdk23="<<particle_sampler_state[1][1]
                    <<" sdk24="<<particle_sampler_state[1][2]<<" sdk25="<<particle_sampler_state[1][3]<<'\n';
        };
#endif

        struct BspCaptureContext {
            const ModelView* view{};std::array<std::byte,112> push{};
            std::array<float,6> viewport{};std::array<std::int64_t,4> scissor{};
            VkRenderPass pass{};VkFramebuffer framebuffer{};
            bool camera_known{},viewport_known{},scissor_known{},target_known{};
            std::uint64_t serial{};std::vector<RendererObservedTargetTransition> transitions;
        } bsp_capture;
        std::array<std::byte,path_tracing::Render::camera_bytes> path_tracing_camera{};
        // While a view supplies source camera rows: its ordinary world matrix
        // and the source-equivalent one Path Tracing rasterizes with instead
        // (source_view_clip). Matched by value when the camera is pushed.
        std::optional<std::pair<glm::mat4,glm::mat4>> path_tracing_projection;
        const auto capture_unknown=[&]{if(!capture_bsp_draw_bindings)return;bsp_capture.camera_known=bsp_capture.viewport_known=bsp_capture.scissor_known=bsp_capture.target_known=false;};
        // SourceDecalRenderer::record contains only in-pass state/binding/draw
        // commands, no render-pass transitions or secondary commands. Retain
        // an already-known target; require the caller's camera/raster restores.
        // Unknown targets remain unknown. Audited bodies/negative controls:
        // shadow-v31-observer-inpass-target-repair-v1.
        const auto capture_in_pass=[&]{if(!capture_bsp_draw_bindings)return;bsp_capture.camera_known=bsp_capture.viewport_known=bsp_capture.scissor_known=false;};
        // MenuWorldNativeDraw::record (effect_light_native below) writes only
        // pipeline/descriptor/vertex/index bindings and DrawIndexed. It writes
        // no push, viewport, scissor, or render-pass state, so all tracked view
        // facts retain their exact prior known/unknown status. The next BSP
        // emitter binds its own pipeline/descriptor/vertices. This marker adds
        // no state command or observer fact; see the audited callee body and
        // shadow-v32-observer-binding-only-repair-v1 controls.
        const auto capture_binding_only=[]{};
        const auto capture_push=[&](const void* data,std::size_t size) {
            if(path_tracing_enabled) {
                if(size!=path_tracing_camera.size())throw FormatError("Path Tracing camera ABI differs from112 bytes");
                std::memcpy(path_tracing_camera.data(),data,size);
                if(path_tracing_projection && std::memcmp(data,&path_tracing_projection->first,sizeof(glm::mat4))==0)
                    std::memcpy(path_tracing_camera.data(),&path_tracing_projection->second,sizeof(glm::mat4));
            }
            if(!bsp_capture.view || (!bsp_capture.view->completed_bsp_draw_observer &&
                !bsp_capture.view->completed_geometry_draw_observer))return;
            if(size!=bsp_capture.push.size())throw FormatError("BSP recorded camera push ABI differs from112 bytes");
            std::memcpy(bsp_capture.push.data(),data,size);bsp_capture.camera_known=true;
        };
        const auto capture_viewport=[&](const VkViewport& v) {
            if(!capture_bsp_draw_bindings)return;
            bsp_capture.viewport={v.x,v.y,v.width,v.height,v.minDepth,v.maxDepth};bsp_capture.viewport_known=true;
        };
        const auto capture_scissor=[&](const VkRect2D& r) {
            if(!capture_bsp_draw_bindings)return;
            bsp_capture.scissor={r.offset.x,r.offset.y,r.extent.width,r.extent.height};bsp_capture.scissor_known=true;
        };
        const auto capture_target=[&](const VkRenderPassBeginInfo& r) {
            if(!capture_bsp_draw_bindings)return;
            bsp_capture.pass=r.renderPass;bsp_capture.framebuffer=r.framebuffer;bsp_capture.target_known=true;
        };
        const auto temporal_viewport=[&](const VkViewport& original) {
            auto jittered=original;
            if(temporal_upscaler){const auto jitter=temporal_upscaler->jitter();jittered.x+=jitter.x;jittered.y+=jitter.y;}
            return jittered;
        };
        const auto set_temporal_viewport=[&](const VkViewport& original) {
            const auto jittered=temporal_viewport(original);
            vkCmdSetViewport(command,0,1,&jittered);capture_viewport(jittered);
        };
        const auto matrix = view_projection(scene_camera,scissor.extent,bool(atmosphere));
        struct CameraUniform { glm::mat4 matrix; glm::vec4 eye, position, viewport; };
        const CameraUniform camera_uniform{matrix,glm::vec4(forward,atmosphere && source_depth_mode==2?1.f:0.f),
            glm::vec4(camera.position.x,camera.position.y,camera.position.z,1),
            glm::vec4(viewport.x,viewport.y,viewport.width,viewport.height)};
        static_assert(sizeof(CameraUniform)==112);
        CameraUniform ordinary_push{};bool ordinary_push_valid=false;
        const auto push_ordinary=[&](const CameraUniform& value) {
            ordinary_push=value;ordinary_push_valid=true;
            vkCmdPushConstants(command,pipeline_layout,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(value),&value);
            capture_push(&value,sizeof(value));
        };
        push_ordinary(camera_uniform);
        std::uint32_t material_bank_offset=0;
        std::size_t active_material_view=std::numeric_limits<std::size_t>::max();
        std::optional<std::size_t> path_sky_capture;
        bool sky_raster=false,first_person_draw=false;
        const SourceHologramGroupPart* hologram_depth_part{};
        const auto is_hologram_depth=[&](const Draw* draw) {
            return draw && draw->source_hologram_depth_owned && hologram_depth_part &&
                !sky_raster && !first_person_draw && active_material_view<views.size();
        };
        const auto is_source_material=[&](unsigned material,const Draw* draw) {
            return is_hologram_depth(draw) || (draw && draw->source_depth_owned && !sky_raster && !first_person_draw &&
                active_material_view<views.size() && views[active_material_view].source_world_depth &&
                source_depth_pipelines[active_material_view].has_depth(material));
        };
        bool path_tracing_material=false;
        const auto draw_material_geometry=[&](const Draw& draw,bool indexed=false) {
            if(indexed)vkCmdDrawIndexed(command,draw.count,1,draw.first,0,0);
            else vkCmdDraw(command,draw.count,1,draw.first,0);
            if(draw.source_model_depth_owned) {
                ++frame_timing.world_native_model_depth_recorded_draws;
                frame_timing.world_native_model_depth_recorded_vertices+=draw.count;
            }
            if(path_tracing_capture && path_sky_capture) {
                auto& captured=path_tracing_capture->at(*path_sky_capture);
                ++captured.sky_draws;captured.sky_vertices+=draw.count;
            }
            if(path_tracing_capture && path_tracing_material) {
                const auto slot=active_material_view<views.size()?active_material_view+1:0;
                auto& captured=path_tracing_capture->at(slot);
                ++captured.draws;captured.vertices+=draw.count;
            }
        };
        const auto trace_material=[&](unsigned material) {
            return path_tracing_enabled && !sky_raster &&
                (active_material_view>=views.size() || views[active_material_view].full_surface) &&
                path_tracing_source_mesh && material<path_tracing_source_mesh->materials.size() &&
                path_tracing::traces_material(path_tracing_source_mesh->materials[material]);
        };
        // Path Tracing rasterizes each surface with its retail cull state, as
        // the Original forward pipeline does (0x900 back, 0x901 front).
        const auto path_cull=[&](unsigned material)->VkCullModeFlags {
            if(material>=material_forward_states.size() || !path_tracing_source_mesh->materials[material].forward_pass)
                return VK_CULL_MODE_NONE;
            const auto cull=material_forward_states[material].cull;
            return cull==0x901?VK_CULL_MODE_FRONT_BIT:cull==0x900?VK_CULL_MODE_BACK_BIT:VK_CULL_MODE_NONE;
        };
        const auto path_material_index=[&](const Draw& draw,unsigned material) {
            if(active_material_view>=views.size())return material;
            const auto& view=views[active_material_view];
            const path_tracing::MaterialAliasKey key{
                draw.observed_object<view.objects.size()?path_object_owner(view,draw.observed_object):path_unowned_material,
                material,draw.lightmap};
            const auto& bindings=path_material_bindings[active_material_view+1];
            const auto at=std::lower_bound(bindings.begin(),bindings.end(),key,
                [](const auto& binding,const auto& wanted){return binding.key<wanted;});
            return at!=bindings.end() && at->key==key?at->material:material;
        };
        const PreparedViewMaterialInputs *camouflage_view=nullptr;
        const auto material_descriptor=[&](const Draw& draw,unsigned material) {
            if(const auto target=texture_camera_target(material,active_material_view,true))
                return texture_camera_descriptors[*target][material];
            if(first_person_draw && scope_descriptors[material])return scope_descriptors[material];
            // The root's baked-lightmap pair was already resolved by the
            // geometry binding pass. Child passes have their own descriptors.
            if(material==draw.material && draw.descriptor)return draw.descriptor;
            return geometry_descriptor(material,draw.lightmap);
        };
        const auto material_binding=[&](const Draw &draw,unsigned material) {
            if(path_sky_capture) {
                const auto& aliases=path_sky_aliases[*path_sky_capture];
                return std::pair{aliases.descriptors[aliases.indices.at({material,draw.lightmap})],std::uint32_t(0)};
            }
            if(trace_material(material) && active_material_view<views.size()) {
                const auto& aliases=path_ambient_aliases[active_material_view];
                if(const auto at=aliases.indices.find({draw.object_alias,material,draw.lightmap});at!=aliases.indices.end())
                    return std::pair{aliases.descriptors[at->second],std::uint32_t(0)};
            }
            const bool owner=draw.object_alias!=std::numeric_limits<std::size_t>::max();
            if(owner)(void)texture_camera_target(material,active_material_view,true);
            const auto descriptor=owner?object_descriptors[object_aliases.at(draw.object_alias).at({material,draw.lightmap})]:
                material_descriptor(draw,material);
            const std::uint32_t bank=owner?0u:material_bank_offset;
            return std::pair{descriptor,bank};
        };
        // Local to one uninterrupted sequence of ordinary geometry draws.
        // Other passes and external recorders can change all of these bindings.
        struct DrawBindings {
            VkPipeline pipeline{};
            std::uint32_t color{};
            VkPipelineLayout layout{};
            VkDescriptorSet descriptor{};
            std::uint32_t bank{};
            VkBuffer vertices{};
            bool resident_indices_bound{};
            VkPipelineLayout push_layout{};
            std::array<std::byte,sizeof(CameraUniform)> camera{};
            ShaderVector raster{};
        };
        std::size_t draw_push_requested{},draw_push_bytes{};
        const auto push_draw_constants=[&](DrawBindings* last,const ShaderVector* raster=nullptr) {
            const auto layout=raster?source_world_depth_layout:pipeline_layout;
            const bool changed_layout=!last || last->push_layout!=layout;
            draw_push_requested+=sizeof(ordinary_push)+(raster?sizeof(*raster):0);
            // Push constant state belongs to the command buffer. An ordinary
            // camera and a source-depth camera use incompatible ranges even
            // when their first 112 bytes happen to agree.
            if(changed_layout || std::memcmp(last->camera.data(),&ordinary_push,sizeof(ordinary_push))) {
                vkCmdPushConstants(command,layout,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(ordinary_push),&ordinary_push);
                draw_push_bytes+=sizeof(ordinary_push);
                if(last)std::memcpy(last->camera.data(),&ordinary_push,sizeof(ordinary_push));
            }
            capture_push(&ordinary_push,sizeof(ordinary_push));
            if(raster && (changed_layout || std::memcmp(last->raster.data(),raster->data(),sizeof(*raster)))) {
                vkCmdPushConstants(command,layout,VK_SHADER_STAGE_FRAGMENT_BIT,sizeof(ordinary_push),sizeof(*raster),raster->data());
                draw_push_bytes+=sizeof(*raster);
                if(last)std::memcpy(last->raster.data(),raster->data(),sizeof(*raster));
            }
            if(last)last->push_layout=layout;
        };
        const auto bind_material=[&](const Draw &draw,unsigned material,DrawBindings* last=nullptr) {
            const auto [descriptor,bank]=material_binding(draw,material);
            if(path_tracing_material) {
                const auto slot=active_material_view<views.size()?active_material_view+1:0;
                auto& rt=*path_tracing_state->renderers.at(slot);
                rt.set_draw_cull_mode(path_cull(material));
                rt.bind(command,descriptor,bank,path_tracing_camera,path_material_index(draw,material));
            } else {
                const auto layout=is_source_material(material,&draw)?source_world_depth_layout:pipeline_layout;
                if(!last || last->layout!=layout || last->descriptor!=descriptor || last->bank!=bank) {
                    vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&descriptor,1,&bank);
                    if(last){last->layout=layout;last->descriptor=descriptor;last->bank=bank;}
                }
            }
            return std::pair{descriptor,bank};
        };
        auto material_pipeline=[&](unsigned m,const Draw *draw=nullptr,DrawBindings* last=nullptr) {
            path_tracing_material=trace_material(m);
            if(path_tracing_material) {
                const auto slot=active_material_view<views.size()?active_material_view+1:0;
                const auto handle=path_tracing_state->renderers.at(slot)->pipeline();
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,handle);
                return std::tuple{handle,~0u,std::array<float,4>{}};
            }
            if(path_tracing_enabled && !path_sky_capture)
                vkCmdPushConstants(command,pipeline_layout,VK_SHADER_STAGE_VERTEX_BIT,0,
                    path_tracing_camera.size(),path_tracing_camera.data());
            const auto owner=draw && draw->object_alias!=std::numeric_limits<std::size_t>::max()?
                object_aliases.at(draw->object_alias).at({m,draw->lightmap}):std::numeric_limits<std::size_t>::max();
            const auto sky_alias=path_sky_capture?path_sky_aliases[*path_sky_capture].indices.at({m,draw?draw->lightmap:0}):0;
            const bool source=is_source_material(m,draw);
            const bool hologram=is_hologram_depth(draw);
            if(hologram && source_depth_bias!=0 && source_output_state[0]!=0)
                throw FormatError("hologram native depth caller has an unqualified polygon offset");
            const auto index=hologram?source_depth_pipeline(owner!=std::numeric_limits<std::size_t>::max()?
                object_native_pipeline_indices.at(owner):view_native_pipeline_indices[active_material_view].at(m),true):
                source && draw->source_model_depth_owned && owner!=std::numeric_limits<std::size_t>::max()?
                source_depth_pipeline(object_native_pipeline_indices.at(owner),true):source?source_depth_pipelines[active_material_view].at(m):
                path_sky_capture?path_sky_aliases[*path_sky_capture].pipelines[sky_alias]:
                owner!=std::numeric_limits<std::size_t>::max()?object_native_pipeline_indices.at(owner):
                active_material_view<views.size()?view_native_pipeline_indices[active_material_view].at(m):active_forward_pipeline_indices.at(m);
            if(native_world_kernel_indices[m]!=~0u && (index==~0u ||
               forward_pipelines.at(index).native_kernel!=native_world_kernel_indices[m]))
                throw FormatError("Native world draw selected an incompatible pipeline");
            const bool authored_sky=material_uniforms[m].flags[3]!=0u ||
                source_material_identities.at(m)[0]!=0xffffffffu || source_material_layers.at(m)==15 ||
                (draw && (draw->source_section!=0xffffffffu || draw->source_part!=0xffffffffu));
            if(sky_raster && authored_sky && (native_world_kernel_indices[m]==~0u ||
               index==~0u || forward_pipelines.at(index).native_kernel==~0u))
                throw FormatError("Sky material has no exact native Vulkan kernel: shader="+
                    std::to_string(source_material_identities.at(m)[0])+" lod="+
                    std::to_string(source_material_identities.at(m)[1])+" layer="+
                    (source_material_layers.at(m)?std::to_string(*source_material_layers.at(m)):"none")+
                    " material="+std::to_string(m));
            if(hologram) {
                if(!ordinary_push_valid || !views[active_material_view].full_surface)
                    throw FormatError("hologram native depth lost its actual ordinary full-surface camera");
                const auto& depth=*draw->source_hologram_depth_owned;
                const auto& group=depth.group();
                const SourceBspDrawKey key{draw->material,draw->lightmap,draw->cluster,draw->source_section,draw->source_part};
                const auto uniform=owner!=std::numeric_limits<std::size_t>::max()?object_uniforms.at(owner):
                    view_material_uniform(views[active_material_view],m);
                const auto& bank=owner!=std::numeric_limits<std::size_t>::max() && object_vertex_banks.at(owner)?
                    *object_vertex_banks.at(owner):vertex_bank_uniforms.at(m);
                const auto vector=[](glm::vec4 value){return ShaderVector{value.x,value.y,value.z,value.w};};
                depth.validate_draw(group,*hologram_depth_part,key,draw->count,*source_depth_constructor_materials.at(m),
                    uniform,bank,vector(ordinary_push.eye),vector(ordinary_push.position),vector(ordinary_push.viewport),
                    forward_pipelines.at(index).state,forward_pipelines.at(index).blend,forward_pipelines.at(index).pstencil_mask);
                const auto jitter=temporal_upscaler?temporal_upscaler->jitter():glm::vec2{};
                const ShaderVector raster{group.clip_range[2],group.clip_range[3],jitter.x,jitter.y};
                push_draw_constants(last,&raster);
            } else if(source) {
                const auto& view=views[active_material_view];
                const auto& depth=*view.source_world_depth;
                const auto& use=*view.source_world_depth_targets;
                const auto& state=depth.raster(use);
                const SourceBspDrawKey key{draw->material,draw->lightmap,draw->cluster,draw->source_section,draw->source_part};
                if(!ordinary_push_valid || draw->first!=draw->source_depth_first || draw->count!=draw->source_depth_count ||
                   key!=draw->source_depth_key || (!draw->source_model_depth_owned && !depth.admits_draw(key)))
                    throw FormatError("source world depth final draw owner changed");
                if(draw->source_model_depth_owned) {
                    draw->source_model_depth_owned->validate_draw(use,key,draw->count);
                }
                const auto vector=[](glm::vec4 value){return ShaderVector{value.x,value.y,value.z,value.w};};
                depth.validate_camera_push(use,vector(ordinary_push.eye),vector(ordinary_push.position),vector(ordinary_push.viewport));
                const auto jitter=temporal_upscaler?temporal_upscaler->jitter():glm::vec2{};
                const ShaderVector depth_raster{state.clip_range[2],state.clip_range[3],jitter.x,jitter.y};
                push_draw_constants(last,&depth_raster);
            } else if(active_material_view<views.size() && (views[active_material_view].source_world_depth ||
                      !views[active_material_view].hologram_groups.empty())) {
                // Raw source draws use a128-byte layout. Restore the actual
                // ordinary112-byte camera before a body/sky/FP continuation.
                if(!ordinary_push_valid)throw FormatError("ordinary continuation lost its camera owner");
                push_draw_constants(last);
            }
            const auto handle=index!=~0u?(sky_raster?forward_pipelines.at(index).sky_handle:forward_pipelines.at(index).handle):
                (sky_raster?sky_pipeline:pipeline);
            const bool bind_pipeline=!last || last->pipeline!=handle;
            if(bind_pipeline)vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,handle);
            const auto color=path_sky_capture?path_sky_aliases[*path_sky_capture].blend_colors[sky_alias]:
                owner!=std::numeric_limits<std::size_t>::max()?object_blend_colors.at(owner):material_blend_colors[m];
            const float constants[]{float((color>>16)&255)/255.f,float((color>>8)&255)/255.f,
                float(color&255)/255.f,float(color>>24)/255.f};
            if(bind_pipeline || last->color!=color)vkCmdSetBlendConstants(command,constants);
            if(last){last->pipeline=handle;last->color=color;}
            return std::tuple{handle,index,std::array<float,4>{constants[0],constants[1],constants[2],constants[3]}};
        };
        const BspAtmosphere *visibility_bank=nullptr;
        const SourceBspAdmission *bsp_admission=nullptr;
        const SourceGeometryLodPolicy *source_policy=nullptr;
        bool source_transparency_active=false;
        const auto layer_enabled=[&](unsigned material) {
            const auto layer=source_material_layers.at(material);
            if(camouflage_group_materials[material])return false; // Owned by the copied-scene group below.
            if(camouflage_view && camouflage_view->fade(material_roots[material])>0.f &&
                camouflage_variants[material_roots[material]][0]!=~0u)return false;
            // TU1.5 3EDD0 -> 4C680 owns the dedicated sky independently of
            // the ordinary layer15 transparent drain, including reflections.
            if(source_transparency_active && !sky_raster && layer==15)return false;
            return !source_policy || !layer || source_render_layer_enabled(*source_policy,*layer);
        };
        std::vector<std::uint32_t> visible_clusters;
        bool hologram_body_scope=false;
        auto draw_visible=[&](const Draw &draw) {
            if(!hologram_body_scope && active_material_view<views.size()) {
                const auto &view=views[active_material_view];
                if(draw.observed_object<view.objects.size())if(const auto owner=view.objects[draw.observed_object].source_object)
                    for(const auto &group:view.hologram_groups)
                        if(std::ranges::find(group.owners,*owner)!=group.owners.end())return false;
            }
            if(bsp_admission) {
                if(draw.cluster==-1)return true;
                if(draw.visibility_view==active_material_view)return draw.source_visible;
                if(draw.source_resident && bsp_admission==prepared_resident_admission)return true;
                return bsp_admission->geometry_visible(draw.cluster);
            }
            return !visibility_bank || visibility_bank->geometry_visible(draw.cluster,visible_clusters);
        };
        const auto bind_draw_vertices=[&](const Draw &draw,VkBuffer ordinary,DrawBindings* last=nullptr) {
            const auto buffer=draw.source_resident?vertex_buffer:ordinary;
            if(!last || last->vertices!=buffer)vkCmdBindVertexBuffers(command,0,1,&buffer,&offset);
            if(last)last->vertices=buffer;
            return buffer;
        };
        const auto record_path_visibility=[&](std::size_t slot,
            std::span<const Draw> first,VkBuffer first_buffer,std::span<const Draw> second,VkBuffer second_buffer,
            const VkViewport& target_viewport,const VkRect2D& target_clip) {
            if(!path_tracing_enabled)return;
            auto& rt=*path_tracing_state->renderers.at(slot);
            // This private depth pass uses the identical source W expression,
            // current material bindings and alpha/stipple coverage. Rejecting
            // hidden fragments then happens before their expensive ray work.
            vkCmdEndRenderPass(command);
            const auto actual_viewport=temporal_viewport(target_viewport);
            rt.prepare_visibility(extent,actual_viewport);
            rt.begin_visibility(command);
            vkCmdSetViewport(command,0,1,&actual_viewport);
            vkCmdSetScissor(command,0,1,&target_clip);
            bool lighting=false;
            const auto emit=[&](const Draw& draw,unsigned material,VkBuffer buffer) {
                if(!draw.count || !draw_visible(draw) || !layer_enabled(material) || !trace_material(material))return;
                const auto [descriptor,bank]=material_binding(draw,material);
                const auto selected=path_material_index(draw,material);
                rt.set_draw_cull_mode(path_cull(material));
                if(lighting)rt.bind_lighting(command,descriptor,bank,path_tracing_camera,selected);
                else rt.bind_visibility(command,descriptor,bank,path_tracing_camera,selected);
                bind_draw_vertices(draw,buffer);
                vkCmdDraw(command,draw.count,1,draw.first,0);
            };
            const auto bank=[&](std::span<const Draw> list,VkBuffer buffer) {
                // Only submitted opaque parents are occluders. Independent
                // overlay/transparent schedules retain their original order;
                // omitting them here is conservative, never a false cull.
                for(const auto& draw:list)emit(draw,draw.material,buffer);
            };
            bank(first,first_buffer);bank(second,second_buffer);
            rt.end_visibility(command);
            rt.begin_lighting(command);lighting=true;
            bank(first,first_buffer);bank(second,second_buffer);
            rt.end_lighting(command);
            auto resumed=render;resumed.renderPass=continuation_pass;
            resumed.clearValueCount=0;resumed.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
            {set_temporal_viewport(target_viewport);}{vkCmdSetScissor(command,0,1,&target_clip);capture_scissor(target_clip);}
            vkCmdPushConstants(command,pipeline_layout,VK_SHADER_STAGE_VERTEX_BIT,0,
                path_tracing_camera.size(),path_tracing_camera.data());
        };
        std::uint64_t generic_geometry_serial{};
        const auto emit_bsp_draw=[&](const Draw& draw,unsigned material,VkBuffer ordinary,RendererBspDrawPhase phase,
            DrawBindings* last=nullptr,SourceHologramGroupSubmission *hologram_event=nullptr) {
            if(path_tracing_enabled || capture_bsp_draw_bindings)last=nullptr;
            const auto [handle,index,blend_constants]=material_pipeline(material,&draw,last);
            const auto [descriptor,dynamic_offset]=bind_material(draw,material,last);
            const auto buffer=bind_draw_vertices(draw,ordinary,last);
            if(path_tracing_material && bsp_capture.view &&
               (bsp_capture.view->completed_bsp_draw_observer || bsp_capture.view->completed_object_draw_observer))
                throw FormatError("Original material draw capture is unavailable for the optional Path Tracing pipeline");
            if(draw.observed_bsp_token && bsp_capture.view && bsp_capture.view->completed_bsp_draw_observer) {
                if(!capture_bsp_draw_bindings || !bsp_capture.camera_known || !bsp_capture.viewport_known ||
                   !bsp_capture.scissor_known || !bsp_capture.target_known || sky_raster || first_person_draw ||
                   draw.object_alias!=std::numeric_limits<std::size_t>::max() || !bsp_resident_plan ||
                   buffer!=(draw.source_resident?vertex_buffer:debug_buffer))
                    throw FormatError("BSP recorded draw has unknown or unsupported actual command context: serial="+
                        std::to_string(bsp_capture.serial)+" phase="+std::to_string(unsigned(phase))+
                        " root="+std::to_string(draw.material)+" material="+std::to_string(material)+
                        " geometry="+std::to_string(draw.cluster)+" section="+std::to_string(draw.source_section)+
                        " part="+std::to_string(draw.source_part)+" capture="+std::to_string(capture_bsp_draw_bindings)+
                        " camera="+std::to_string(bsp_capture.camera_known)+" viewport="+std::to_string(bsp_capture.viewport_known)+
                        " scissor="+std::to_string(bsp_capture.scissor_known)+" target="+std::to_string(bsp_capture.target_known)+
                        " sky="+std::to_string(sky_raster)+" first_person="+std::to_string(first_person_draw)+
                        " object_alias="+std::to_string(draw.object_alias!=std::numeric_limits<std::size_t>::max())+
                        " bsp_plan="+std::to_string(bool(bsp_resident_plan))+
                        " vertex_buffer="+std::to_string(buffer==(draw.source_resident?vertex_buffer:debug_buffer)));
                const auto* part=draw.observed_bsp_part;const auto& token=*draw.observed_bsp_token;
                if(!part || !draw.observed_bsp_binding || draw.observed_bsp_vertices.size()!=draw.count ||
                   token.count!=draw.count || token.key.material!=draw.material || token.key.lightmap!=draw.lightmap ||
                   (draw.source_resident && (token.storage!=SourceBspVertexStorage::resident || token.first!=draw.first)) ||
                   (!draw.source_resident && token.storage!=SourceBspVertexStorage::dynamic))
                    throw FormatError("BSP recorded draw escaped its actual source part/token/payload owner");
                const auto& pipeline_facts=observed_pipelines.at(observed_handle(handle));
                const auto& descriptor_facts=observed_descriptors.at(observed_handle(descriptor));
                for(const auto& table:descriptor_facts.images)for(const auto& image:table)
                    if(!image.present || !image.image_owner_known || !image.view || !image.image || !image.sampler)
                        throw FormatError("BSP recorded descriptor lacks actual image/write ownership");
                if(descriptor_facts.buffers[0][0]!=observed_handle(material_buffer) ||
                   descriptor_facts.buffers[0][1]!=material_stride*material || descriptor_facts.buffers[0][2]!=sizeof(MaterialUniform) ||
                   descriptor_facts.buffers[1][0]!=observed_handle(vertex_bank_buffer) || descriptor_facts.buffers[1][1]!=vertex_bank_stride*material ||
                   descriptor_facts.buffers[1][2]!=sizeof(VertexBankUniform))
                    throw FormatError("BSP recorded descriptor lost actual final material/bank buffer provenance");
                RendererObservedBspDraw observed;observed.serial=bsp_capture.serial++;observed.target_generation=target_generation;
                observed.render_pass=observed_handle(bsp_capture.pass);observed.framebuffer=observed_handle(bsp_capture.framebuffer);
                observed.phase=phase;observed.root_slot=material_roots.at(material);observed.material_slot=material;
                observed.parent_material=draw.material;observed.pipeline_index=index;observed.source_material=source_material_identities.at(material);
                observed.target_transitions=bsp_capture.transitions;observed.camera_push=bsp_capture.push;observed.viewport=bsp_capture.viewport;observed.scissor=bsp_capture.scissor;
                observed.pipeline=&pipeline_facts;observed.descriptor=&descriptor_facts;observed.dynamic_offset=dynamic_offset;observed.lightmap=draw.lightmap;observed.blend_constants=blend_constants;
                observed.vertex_buffer=observed_handle(buffer);observed.vertex_offset=offset;observed.vertex_stride=sizeof(Vertex);
                observed.first=draw.first;observed.count=draw.count;observed.instances=1;observed.first_instance=0;
                observed.geometry=draw.cluster;observed.section=draw.source_section;observed.part=draw.source_part;observed.resident_part=part;
                observed.source_resident=draw.source_resident;observed.source_token=&token;observed.source_binding=&*draw.observed_bsp_binding;
                observed.source_vertices=draw.observed_bsp_vertices;
                bsp_capture.view->completed_bsp_draw_observer(observed);
            }
            // Only an uninterrupted native batch owns the index binding.
            // Observer, path tracing and dynamic draws keep their source path.
            const bool indexed=last && draw.source_resident && resident_index_offset;
            if(indexed && !last->resident_indices_bound) {
                vkCmdBindIndexBuffer(command,vertex_buffer,resident_index_offset,VK_INDEX_TYPE_UINT32);
                last->resident_indices_bound=true;
            }
            draw_material_geometry(draw,indexed);
            if(bsp_capture.view && bsp_capture.view->completed_geometry_draw_observer &&
               (!bsp_capture.view->completed_geometry_draw_filter ||
                bsp_capture.view->completed_geometry_draw_filter(draw.observed_object,source_material_layers.at(material)))) {
                const auto pipeline_facts=observed_pipelines.find(observed_handle(handle));
                const auto descriptor_facts=observed_descriptors.find(observed_handle(descriptor));
                if(!capture_bsp_draw_bindings || !bsp_capture.camera_known || !bsp_capture.viewport_known ||
                   !bsp_capture.scissor_known || pipeline_facts==observed_pipelines.end() || descriptor_facts==observed_descriptors.end())
                    throw FormatError("Generic geometry observation lacks actual command/descriptor provenance");
                RendererObservedGeometryDraw facts;facts.serial=generic_geometry_serial++;
                facts.pipeline_handle=observed_handle(handle);facts.pipeline=&pipeline_facts->second;
                facts.descriptor=&descriptor_facts->second;facts.vertex_buffer=observed_handle(buffer);
                facts.source_material=source_material_identities.at(material);facts.material_slot=material;
                facts.parent_material=draw.material;facts.first=draw.first;facts.count=draw.count;facts.dynamic_offset=dynamic_offset;
                facts.object_index=draw.observed_object;facts.owner_constants=draw.object_alias!=std::numeric_limits<std::size_t>::max();
                facts.camera_push=bsp_capture.push;facts.viewport=bsp_capture.viewport;facts.scissor=bsp_capture.scissor;
                facts.source_layer=source_material_layers.at(material);
                if(const auto pass=fog_material_passes.find(material);pass!=fog_material_passes.end()) {
                    facts.source_implementation=pass->second.implementation;
                    facts.source_template_pass=pass->second.template_pass;
                }
                if(facts.owner_constants) {
                    const auto alias=object_aliases.at(draw.object_alias).at({material,draw.lightmap});
                    const auto &uniform=object_gpu_uniforms.at(alias);
                    facts.material_uniform={reinterpret_cast<const std::byte*>(&uniform),sizeof(uniform)};
                    if(object_vertex_banks.at(alias)) {
                        const auto &bank=*object_vertex_banks.at(alias);
                        facts.vertex_bank_uniform={reinterpret_cast<const std::byte*>(&bank),sizeof(bank)};
                    }
                } else {
                    if(descriptor_facts->second.buffers[0][0]!=observed_handle(material_buffer) ||
                       descriptor_facts->second.buffers[0][1]!=material_stride*material ||
                       descriptor_facts->second.buffers[0][2]!=sizeof(MaterialUniform))
                        throw FormatError("Generic geometry uniform lacks its actual mapped source bank");
                    facts.material_uniform={static_cast<const std::byte*>(material_mapping)+material_stride*material+dynamic_offset,sizeof(MaterialUniform)};
                }
                if(facts.vertex_bank_uniform.empty() && descriptor_facts->second.buffers[1][0]==observed_handle(vertex_bank_buffer) &&
                   descriptor_facts->second.buffers[1][1]==vertex_bank_stride*material && descriptor_facts->second.buffers[1][2]==sizeof(VertexBankUniform)) {
                    const auto &bank=vertex_bank_uniforms.at(material);
                    facts.vertex_bank_uniform={reinterpret_cast<const std::byte*>(&bank),sizeof(bank)};
                }
                bsp_capture.view->completed_geometry_draw_observer(facts);
            }
            if(draw.observed_object!=std::numeric_limits<std::size_t>::max() && bsp_capture.view &&
               bsp_capture.view->completed_object_draw_observer)
                bsp_capture.view->completed_object_draw_observer({draw.observed_object,phase,
                    source_material_identities.at(material),material,draw.material,observed_handle(handle),
                    observed_handle(descriptor),observed_handle(buffer),draw.first,draw.count,
                    draw.object_alias!=std::numeric_limits<std::size_t>::max()});
            if(hologram_event) {
                hologram_event->pipeline=observed_handle(handle);hologram_event->descriptor_set=observed_handle(descriptor);
                hologram_event->index_count=draw.count;
            }
        };
        const auto texture_mapping_overlay=[&](unsigned material) {
            return source_material_layers[material]==2;
        };
        const auto deferred_water_edge=[&](unsigned material) {
            return source_water_alpha_order && active_material_view<views.size() &&
                !sky_raster && water_edge_materials[material];
        };
        // Source layer 7 follows every lightmap pass. See emissive_forward_materials.
        static const bool emissive_after_lighting=[]{const auto* value=std::getenv("HALO2_REFERENCE_EARLY_EMISSIVE_PARTS");return !(value && *value);}();
        const auto deferred_emissive=[&](unsigned material) {
            return emissive_after_lighting && emissive_forward_materials[material] && environment_materials[material]==~0u &&
                !after_fog[material] && !water_materials[material] && projected_decal_layers[material]==~0u &&
                !texture_mapping_overlay(material) && !deferred_water_edge(material);
        };
        auto draw_dynamic = [&](const std::vector<Draw>& list,int phase=-1) {
            vkCmdBindVertexBuffers(command, 0, 1, &debug_buffer, &offset);
            DrawBindings last;
            for (const auto &draw:list) if(draw.count && draw_visible(draw) && layer_enabled(draw.material) && !water_materials[draw.material] &&
                projected_decal_layers[draw.material]==~0u &&
                !texture_mapping_overlay(draw.material) &&
                !deferred_water_edge(draw.material) &&
                !deferred_emissive(draw.material) &&
                (phase<0 || after_fog[draw.material]==bool(phase))) {
                emit_bsp_draw(draw,draw.material,debug_buffer,RendererBspDrawPhase::scene_base,&last);
            }
        };
        const auto draw_decals=[&](const std::vector<Draw>& list) {
            DrawBindings last;
            // TU1.5 2C04A..2C068: layers2,3,4,5 follow dynamic lights and
            // texture mapping, before25D30 fog. Do not sort them by texture.
            for(unsigned layer=2;layer<=5;++layer)for(const auto &draw:list)
                if(draw.count && projected_decal_layers[draw.material]==layer && draw_visible(draw)) {
                    emit_bsp_draw(draw,draw.material,debug_buffer,RendererBspDrawPhase::decal,&last);
                }
        };
        auto draw_texture_mapping_overlays = [&](const std::vector<Draw>& list,VkBuffer buffer,bool children=false) {
            DrawBindings last;
            // TU1.5 2C032 submits shader layer2 between cached decal layers1/2.
            // Its target is the current final target, not accumulation layer1.
            for(const auto &draw:list)if(draw.count && draw_visible(draw)) {
                const auto emit=[&](unsigned material) {
                    if(texture_mapping_overlay(material) && layer_enabled(material))
                        emit_bsp_draw(draw,material,buffer,RendererBspDrawPhase::texture_mapping,&last);
                };
                emit(draw.material);
                if(children) {
                    for(const auto material:world_before[draw.material])emit(material);
                    for(const auto material:world_after[draw.material])if(!after_fog[material])emit(material);
                }
            }
        };
        auto draw_overlays = [&](const std::vector<Draw>& list,bool before,VkBuffer buffer,bool late=false,bool defer_texture_mapping=false) {
            vkCmdBindVertexBuffers(command,0,1,&buffer,&offset);
            DrawBindings last;
            for(const auto &draw:list)if(draw_visible(draw))for(const auto material:(before?world_before:world_after)[draw.material]) {
                if((!before && after_fog[material]!=late) || !layer_enabled(material))continue;
                const auto vertex=material_uniforms[material].flags[2];
                // Keep authored self-illumination in the primary view. Its
                // separately admitted RT payload supplies indirect light.
                if(trace_material(draw.material) && (vertex==4 || vertex==6 || vertex==9))continue;
                // An additive self-illumination layer over a path-traced
                // surface tests depth EQUAL against it: Path Tracing draws it
                // with the surface's own depth expression (glow_layer.frag).
                if(!before && trace_material(draw.material) && vertex==2 && material_forward_blends[material]==3) {
                    const auto slot=active_material_view<views.size()?active_material_view+1:0;
                    auto& rt=*path_tracing_state->renderers.at(slot);
                    const auto [descriptor,bank]=material_binding(draw,material);
                    const auto& layers=world_after[draw.material];
                    const auto ordinal=unsigned(std::ranges::find(layers,material)-layers.begin());
                    rt.set_draw_cull_mode(path_cull(draw.material));
                    if(rt.bind_glow_layer(command,descriptor,bank,path_tracing_camera,path_material_index(draw,draw.material),ordinal)) {
                        bind_draw_vertices(draw,buffer);
                        vkCmdDraw(command,draw.count,1,draw.first,0);
                        continue;
                    }
                }
                if(defer_texture_mapping && texture_mapping_overlay(material))continue;
                emit_bsp_draw(draw,material,buffer,before?RendererBspDrawPhase::overlay_before:RendererBspDrawPhase::overlay_after,&last);
            }
        };
        auto draw_environment = [&](const std::vector<Draw>& list,bool defer_texture_mapping=false) {
            vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
            DrawBindings last;
            for(const auto &draw:list)if(draw.count && draw_visible(draw) && !trace_material(draw.material) && environment_materials[draw.material]!=~0u) {
                const auto material=environment_materials[draw.material];
                if(!layer_enabled(material))continue;
                emit_bsp_draw(draw,material,debug_buffer,RendererBspDrawPhase::environment,&last);
            }
            if(pstencil_enabled)for(const auto& draw:list)if(draw.count && draw_visible(draw)) {
                const auto material=pstencil_environment_companions[draw.material];
                if(material!=~0u && layer_enabled(material)) {
                    emit_bsp_draw(draw,material,debug_buffer,RendererBspDrawPhase::environment,&last);
                    pstencil::trace_visor_environment(source_frames_submitted,
                        source_material_identities[material][1],draw.count);
                }
            }
            vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
            for(const auto &draw:list)if(draw.count && draw_visible(draw) && layer_enabled(draw.material) &&
                deferred_emissive(draw.material))
                emit_bsp_draw(draw,draw.material,debug_buffer,RendererBspDrawPhase::scene_base);
            draw_overlays(list,false,debug_buffer,false,defer_texture_mapping);
            if(!defer_texture_mapping)draw_texture_mapping_overlays(list,debug_buffer);
            draw_overlays(list,true,debug_buffer,false,defer_texture_mapping);
        };
        auto base_dynamic=[&](const std::vector<Draw>& list) {
            vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
            DrawBindings last;
            for(const auto &draw:list)if(draw.count && draw_visible(draw)) {
                if(trace_material(draw.material))continue;
                const auto material=pstencil_enabled && pstencil_texture_mask_materials[draw.material]!=~0u?
                    pstencil_texture_mask_materials[draw.material]:environment_materials[draw.material]!=~0u?draw.material:
                    pstencil_enabled?pstencil_texture_mask_materials[draw.material]:~0u;
                if(material==~0u || !layer_enabled(draw.material))continue;
                emit_bsp_draw(draw,material,debug_buffer,RendererBspDrawPhase::accumulation_base,&last);
            }
        };
        auto composite_view_fog=[&](VkDescriptorSet descriptor,VkPipeline selected_pipeline) {
            vkCmdEndRenderPass(command);
            VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            barrier.srcAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
            barrier.oldLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            barrier.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            barrier.image=depth;barrier.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT,0,1,0,1};
            if(depth_format==VK_FORMAT_D24_UNORM_S8_UINT)barrier.subresourceRange.aspectMask|=VK_IMAGE_ASPECT_STENCIL_BIT;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
            auto composite=render;composite.renderPass=fog_pass;composite.framebuffer=fog_framebuffers[index];
            composite.clearValueCount=0;composite.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&composite,VK_SUBPASS_CONTENTS_INLINE);capture_target(composite);}
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,selected_pipeline);
            vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,fog_layout,0,1,&descriptor,0,nullptr);
            vkCmdDraw(command,3,1,0,0);vkCmdEndRenderPass(command);
            barrier.srcAccessMask=VK_ACCESS_SHADER_READ_BIT;
            barrier.dstAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            barrier.oldLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            barrier.newLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                0,0,nullptr,0,nullptr,1,&barrier);
            auto resumed=render;resumed.renderPass=continuation_pass;
            resumed.clearValueCount=0;resumed.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
        };
        if(path_tracing_enabled) {
            constexpr unsigned side=64;
            const std::array<glm::vec3,6> directions{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
            const std::array<glm::vec3,6> ups{{{0,-1,0},{0,-1,0},{0,0,1},{0,0,-1},{0,-1,0},{0,-1,0}}};
            const VkViewport sky_viewport{0,0,float(side),float(side),0,1};
            const VkRect2D sky_clip{{0,0},{side,side}};
            for(std::size_t slot=0;slot<path_tracing_state->renderers.size();++slot)if(path_tracing_state->renderers[slot]) {
                const auto* view=slot?&views[slot-1]:nullptr;
                active_material_view=slot?slot-1:std::numeric_limits<std::size_t>::max();
                const auto& list=slot?view_background[slot-1]:background_draws;
                const auto eye=view?view->camera.position:camera.position;
                const auto fallback=view?view->path_tracing_environment:Vec3{};
                // c12..17 are the source fog bank even for native sky
                // programs. Preserve the primary phase's selector while
                // replacing only the cubemap's camera c0..11 inputs.
                const float source_w=view?(view->atmosphere && source_depth_mode==2?1.f:0.f):camera_uniform.eye.w;
                const auto clear=list.empty()?fallback:view && view->atmosphere?
                    view->atmosphere->clear.value_or(Vec3{}):scene_clear.value_or(Vec3{});
                auto& rt=*path_tracing_state->renderers[slot];
                path_sky_capture=slot;sky_raster=true;
                for(unsigned face=0;face<6;++face) {
                    rt.begin_environment(command,face,{clear.x,clear.y,clear.z,1});
                    // Cube faces use their native sampling orientation. In
                    // contrast to the presentation camera, this projection
                    // deliberately has no extra Vulkan Y inversion.
                    const auto position=glm::vec3(eye.x,eye.y,eye.z);
                    const auto matrix=glm::perspective(1.5707963267948966f,1.f,.015625f,1024.f)*
                        glm::lookAt(position,position+directions[face],ups[face]);
                    const CameraUniform uniform{matrix,glm::vec4(directions[face],source_w),glm::vec4(position,1),glm::vec4(0,0,side,side)};
                    push_ordinary(uniform);
                    vkCmdSetViewport(command,0,1,&sky_viewport);vkCmdSetScissor(command,0,1,&sky_clip);
                    draw_dynamic(list);draw_environment(list);draw_overlays(list,false,debug_buffer,true);
                    rt.end_environment(command);
                }
                path_sky_capture.reset();sky_raster=false;
            }
            active_material_view=std::numeric_limits<std::size_t>::max();
            push_ordinary(camera_uniform);
            set_temporal_viewport(viewport);vkCmdSetScissor(command,0,1,&scissor);
        }
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
        // TU1.5 31150/30EB0: each shadowed light's layer 10 casters into its
        // own depth target (44360 clears depth to one). They depend only on
        // the light and its casters, so every target is complete before the
        // main pass in which the light's layer 11 comparison samples it.
        if(effect_light_native && !raw_light_casters.empty()) {
            std::map<unsigned,std::pair<std::array<std::uint16_t,2>,std::vector<std::size_t>>> targets;
            for(const auto &[draw,target]:raw_light_casters) {
                auto &entry=targets[target.first];entry.first=target.second;entry.second.push_back(draw);
            }
            for(const auto &[target,entry]:targets) {
                std::array<VkClearValue,2> clear{};clear[1].depthStencil={1.f,0};
                VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
                begin.renderPass=light_shadow_pass;begin.framebuffer=light_shadow_targets.at(target-1u).framebuffer;
                begin.renderArea={{0,0},{light_shadow_size,light_shadow_size}};
                begin.clearValueCount=unsigned(clear.size());begin.pClearValues=clear.data();
                vkCmdBeginRenderPass(command,&begin,VK_SUBPASS_CONTENTS_INLINE);
                const VkViewport shadow_viewport{0,0,float(light_shadow_size),float(light_shadow_size),0,1};
                const VkRect2D shadow_scissor{{0,0},{entry.first[0],entry.first[1]}};
                vkCmdSetViewport(command,0,1,&shadow_viewport);vkCmdSetScissor(command,0,1,&shadow_scissor);
                for(const auto draw:entry.second)record_native_world(*effect_light_native,command,draw);
                vkCmdEndRenderPass(command);
            }
        }
#endif
        const bool empty_full_surface_accumulation=full_surface_scene &&
            background_draws.empty() && dynamic_draws.empty() && foreground_draws.empty();
        if(accumulation_pass && !empty_full_surface_accumulation) {
            // Extern 3 is the texture-mapping accumulation surface. The same
            // camera, posed vertices and viewport feed both authored passes.
            auto target=render;target.renderPass=accumulation_pass;target.framebuffer=accumulation_framebuffer;
            std::array<VkClearValue,2> target_clear{};target_clear[1].depthStencil={1,0};
            target.pClearValues=target_clear.data();
            {vkCmdBeginRenderPass(command,&target,VK_SUBPASS_CONTENTS_INLINE);capture_target(target);}
            sky_raster=true;base_dynamic(background_draws);sky_raster=false;
            vkCmdBindVertexBuffers(command,0,1,&vertex_buffer,&offset);
            for(const auto &draw:draws) if(!full_surface_scene) {
                if(trace_material(draw.material))continue;
                const auto material=pstencil_enabled && pstencil_texture_mask_materials[draw.material]!=~0u?
                    pstencil_texture_mask_materials[draw.material]:environment_materials[draw.material]!=~0u?draw.material:
                    pstencil_enabled?pstencil_texture_mask_materials[draw.material]:~0u;
                if(material==~0u)continue;
                emit_bsp_draw(draw,material,vertex_buffer,RendererBspDrawPhase::accumulation_base);
            }
            base_dynamic(dynamic_draws);
            VkClearAttachment depth_clear{};depth_clear.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT;
            depth_clear.clearValue.depthStencil={1,0};VkClearRect area{scissor,0,1};
            vkCmdClearAttachments(command,1,&depth_clear,1,&area);
            base_dynamic(foreground_draws);
            vkCmdEndRenderPass(command);
        }
        {vkCmdBeginRenderPass(command,&render,VK_SUBPASS_CONTENTS_INLINE);capture_target(render);}
        if(scene_clear) {
            VkClearAttachment attachment{};attachment.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;
            attachment.clearValue.color={{scene_clear->x,scene_clear->y,scene_clear->z,1}};
            VkClearRect rectangle{scissor,0,1};vkCmdClearAttachments(command,1,&attachment,1,&rectangle);
        }
        vkCmdBindVertexBuffers(command,0,1,&vertex_buffer,&offset);
        if (!background.empty()) {
            sky_raster=true;
            draw_dynamic(background_draws);
            draw_environment(background_draws);
            draw_overlays(background_draws,false,debug_buffer,true);
            sky_raster=false;
            VkClearAttachment attachment{};
            attachment.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT;
            attachment.clearValue.depthStencil={1,0};
            VkClearRect rectangle{scissor,0,1};
            vkCmdClearAttachments(command,1,&attachment,1,&rectangle);
            vkCmdBindVertexBuffers(command,0,1,&vertex_buffer,&offset);
        }
        auto draw_world_phase=[&](unsigned phase) {
            if(full_surface_scene || (phase && !atmosphere))return;
            vkCmdBindVertexBuffers(command,0,1,&vertex_buffer,&offset);
            for(const auto &draw:draws) if(draw.count && !water_materials[draw.material] &&
                !texture_mapping_overlay(draw.material) &&
                (!atmosphere || after_fog[draw.material]==bool(phase))) {
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
                if(!phase && !trace_material(draw.material))if(const auto raw=source_title_draws.find(draw_key(draw));raw!=source_title_draws.end()) {
                    for(const auto &pair:raw->second) {
                        record_native_world(*menu_world_native,command,pair.first);
                        ++source_base_recorded;
                    }
                    vkCmdBindVertexBuffers(command,0,1,&vertex_buffer,&offset);
                    continue;
                }
#endif
                material_pipeline(draw.material,&draw);
                bind_material(draw,draw.material);
                draw_material_geometry(draw);
            }
        };
        if(path_tracing_enabled && !full_surface_scene)
            record_path_visibility(0,draws,vertex_buffer,dynamic_draws,debug_buffer,viewport,scissor);
        draw_world_phase(0);
        for(const auto &draw:draws) if(!full_surface_scene && !trace_material(draw.material) && environment_materials[draw.material]!=~0u) {
            const auto material=environment_materials[draw.material];material_pipeline(material,&draw);
            const auto descriptor=geometry_descriptor(material,draw.lightmap);
            vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,&descriptor,1,&material_bank_offset);
            draw_material_geometry(draw);
        }
        if(!full_surface_scene) {
            draw_overlays(draws,false,vertex_buffer);
            draw_texture_mapping_overlays(draws,vertex_buffer);
            draw_overlays(draws,true,vertex_buffer);
        }
        if (!debug.empty()) {draw_dynamic(dynamic_draws,atmosphere?0:-1);draw_environment(dynamic_draws);}
        if(!debug.empty())draw_decals(dynamic_draws);
        if(atmosphere) {
            // 2BCD0 submits 25D50's selected pass before layer 16 and 15.
            // The plasma programs already attenuate
            // their own colors with c12..17; do not fog them a second time.
            if(menu_fog) {
                vkCmdEndRenderPass(command);
                VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
                barrier.srcAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
                barrier.oldLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                barrier.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
                barrier.image=depth;barrier.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT,0,1,0,1};
                if(depth_format==VK_FORMAT_D24_UNORM_S8_UINT)barrier.subresourceRange.aspectMask|=VK_IMAGE_ASPECT_STENCIL_BIT;
                vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
                auto fog_render=render;fog_render.renderPass=fog_pass;fog_render.framebuffer=fog_framebuffers[index];
                fog_render.clearValueCount=0;fog_render.pClearValues=nullptr;
                {vkCmdBeginRenderPass(command,&fog_render,VK_SUBPASS_CONTENTS_INLINE);capture_target(fog_render);}
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,fog_pipeline);
                vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,fog_layout,0,1,&fog_descriptor,0,nullptr);
                vkCmdDraw(command,3,1,0,0);
                vkCmdEndRenderPass(command);
                barrier.srcAccessMask=VK_ACCESS_SHADER_READ_BIT;
                barrier.dstAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                barrier.oldLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                barrier.newLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                    VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                    0,0,nullptr,0,nullptr,1,&barrier);
                auto resumed=render;resumed.renderPass=continuation_pass;
                resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
                {push_ordinary(camera_uniform);}
            }
            // 2BCD0: 25D50 selected fog, then layer 16 at 2C0DB, then layer 15
            // at 2C173. Only the audited BSP admissions are submitted here.
            vkCmdBindVertexBuffers(command,0,1,&vertex_buffer,&offset);
            const auto &plane=atmosphere->planar;
            const float height=((camera.position.z*plane.plane[2]+camera.position.y*plane.plane[1])+
                camera.position.x*plane.plane[0])-plane.plane[3];
            const bool submerged=(0.f-height/plane.opaque_depth)>.9999f && height<1023.f;
            for(const auto &draw:draws) {
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
                if(const auto raw=source_title_draws.find(draw_key(draw));raw!=source_title_draws.end()) {
                    for(const auto &pair:raw->second)if(pair.second) {
                        record_native_world(*menu_world_native,command,*pair.second);
                        ++source_fog_recorded;
                    }
                    vkCmdBindVertexBuffers(command,0,1,&vertex_buffer,&offset);
                    continue;
                }
#endif
                if(submerged || !draw.count || planar_materials[draw.material]==~0u)continue;
                const auto material=planar_materials[draw.material];material_pipeline(material,&draw);
                vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,&textures[material].descriptor,1,&material_bank_offset);
                draw_material_geometry(draw);
            }
        }
        // Authored material order is retained within the transparent phase.
        // Per-view retail transparent sorting remains a separate task.
        draw_world_phase(1);
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
        std::size_t expected_base{},expected_fog{};
        for(const auto &[identity,pairs]:source_title_draws) {
            if(!trace_material(std::get<0>(identity)))expected_base+=pairs.size();
            expected_fog+=std::count_if(pairs.begin(),pairs.end(),
                [](const auto &pair){return bool(pair.second);});
        }
        if(source_base_recorded!=expected_base || source_fog_recorded!=expected_fog)
            throw FormatError("source title replacement did not submit its complete base/fog pairs");
        if(source_title_first && !source_title_draws.empty() && !path_tracing_enabled)
            std::cout<<"Source title recorded: base="<<source_base_recorded<<" fog="<<source_fog_recorded
                <<" duplicate_cpu_base=0 duplicate_cpu_fog=0\n";
#endif
        if(atmosphere && !debug.empty())draw_dynamic(dynamic_draws,1);
        // Layer15 children run after fog in authored order, including views
        // without atmosphere. Layer8/7 children already ran before fog.
        if(!full_surface_scene)draw_overlays(draws,false,vertex_buffer,true);
        if(!debug.empty())draw_overlays(dynamic_draws,false,debug_buffer,true);
        if(!volume_draws.empty() || !particle_draws.empty()) {
            // Original captured glow groups occur after body/beam layer 15,
            // before the direct patchy-haze composition and bloom.
            const VkViewport full_viewport{0,0,float(extent.width),float(extent.height),0,1};
            auto volume_camera=camera_uniform;
            volume_camera.viewport={0,0,float(extent.width),float(extent.height)};
            {vkCmdSetViewport(command,0,1,&full_viewport);capture_viewport(full_viewport);}
            {push_ordinary(volume_camera);}
            std::size_t particle_cursor=0;
            for(std::size_t group=0;group<=volume_draws.size();++group) {
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
                const auto first=particle_cursor;
                while(particle_cursor<particle_draws.size() &&
                      prepared_particles[particle_cursor].before_light_volume==group)++particle_cursor;
                if(particle_cursor>first){capture_unknown();record_particles(full_viewport,scissor,
                    first,particle_cursor-first);}
#endif
                if(group==volume_draws.size())break;
                const auto &draw=volume_draws[group];
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,light_volume_pipeline);
                vkCmdBindVertexBuffers(command,0,1,&light_volume_buffer,&offset);
                vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,
                    &textures[draw.material].descriptor,1,&material_bank_offset);
                vkCmdDraw(command,draw.count,1,draw.first,0);
            }
            {set_temporal_viewport(viewport);}
            {push_ordinary(camera_uniform);}
            vkCmdBindVertexBuffers(command,0,1,&vertex_buffer,&offset);
        }
        if(title_scene && atmosphere->patchy) {
            // 2BCD0's non-sort-behind branch runs 25DC0 after material layer 15.
            // The original fpch separates the four slice depths in target 19.
            vkCmdEndRenderPass(command);
            VkClearValue clear_noise{};
            VkRenderPassBeginInfo noise_render{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
            noise_render.renderPass=patchy_pass;noise_render.framebuffer=patchy_framebuffer;
            noise_render.renderArea={{0,0},patchy_extent};noise_render.clearValueCount=1;noise_render.pClearValues=&clear_noise;
            {vkCmdBeginRenderPass(command,&noise_render,VK_SUBPASS_CONTENTS_INLINE);capture_target(noise_render);}
            const VkViewport noise_view{0,0,float(patchy_extent.width),float(patchy_extent.height),0,1};
            const VkRect2D noise_clip{{0,0},patchy_extent};
            {vkCmdSetViewport(command,0,1,&noise_view);capture_viewport(noise_view);}{vkCmdSetScissor(command,0,1,&noise_clip);capture_scissor(noise_clip);}
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,patchy_noise_pipeline);
            vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,patchy_layout,0,1,&patchy_descriptors[0],0,nullptr);
            vkCmdDraw(command,6,1,0,0);vkCmdEndRenderPass(command);
            VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            barrier.srcAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
            barrier.oldLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            barrier.image=depth;barrier.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT,0,1,0,1};
            if(depth_format==VK_FORMAT_D24_UNORM_S8_UINT)barrier.subresourceRange.aspectMask|=VK_IMAGE_ASPECT_STENCIL_BIT;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
            {set_temporal_viewport(viewport);}{vkCmdSetScissor(command,0,1,&scissor);capture_scissor(scissor);}
            auto patchy_render=render;patchy_render.renderPass=fog_pass;patchy_render.framebuffer=fog_framebuffers[index];
            patchy_render.clearValueCount=0;patchy_render.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&patchy_render,VK_SUBPASS_CONTENTS_INLINE);capture_target(patchy_render);}
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,patchy_composite_pipeline);
            vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,patchy_layout,0,1,&patchy_descriptors[1],0,nullptr);
            vkCmdDraw(command,6,1,0,0);vkCmdEndRenderPass(command);
            barrier.srcAccessMask=VK_ACCESS_SHADER_READ_BIT;
            barrier.dstAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            barrier.oldLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,0,0,nullptr,0,nullptr,1,&barrier);
            auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
            {push_ordinary(camera_uniform);}
        }
        if (!first_person.empty()) {
            if(path_tracing_enabled)
                record_path_visibility(0,foreground_draws,debug_buffer,{},debug_buffer,viewport,scissor);
            VkClearAttachment depth_clear{};
            depth_clear.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
            depth_clear.clearValue.depthStencil = {1,0};
            VkClearRect area{{{0,0},extent},0,1};
            vkCmdClearAttachments(command,1,&depth_clear,1,&area);
            draw_dynamic(foreground_draws);
            draw_environment(foreground_draws);
            draw_overlays(foreground_draws,false,debug_buffer,true);
        }
        if(title_scene && bloom_threshold) {
            if(!can_capture)throw FormatError("title bloom requires swapchain transfer-source support");
            copy_scene_for_post(index);
            VkClearValue clear_bloom{};
            const VkViewport quarter_view{0,0,float(bloom_extent.width),float(bloom_extent.height),0,1};
            const VkRect2D quarter_clip{{0,0},bloom_extent};
            {vkCmdSetViewport(command,0,1,&quarter_view);capture_viewport(quarter_view);}{vkCmdSetScissor(command,0,1,&quarter_clip);capture_scissor(quarter_clip);}
            for(unsigned i=0;i<5;++i) {
                VkRenderPassBeginInfo blur{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
                blur.renderPass=patchy_pass;blur.framebuffer=bloom_framebuffers[i%2];blur.renderArea=quarter_clip;
                blur.clearValueCount=1;blur.pClearValues=&clear_bloom;
                {vkCmdBeginRenderPass(command,&blur,VK_SUBPASS_CONTENTS_INLINE);capture_target(blur);}
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,postprocess_pipelines[i]);
                vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,bloom_layout,0,1,&bloom_descriptors[i],0,nullptr);
                vkCmdDraw(command,3,1,0,0);vkCmdEndRenderPass(command);
            }
            {set_temporal_viewport(viewport);}{vkCmdSetScissor(command,0,1,&scissor);capture_scissor(scissor);}
            auto composite=render;composite.renderPass=fog_pass;composite.framebuffer=fog_framebuffers[index];
            composite.clearValueCount=0;composite.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&composite,VK_SUBPASS_CONTENTS_INLINE);capture_target(composite);}
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,postprocess_pipelines[5]);
            vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,bloom_layout,0,1,&bloom_descriptors[5],0,nullptr);
            vkCmdDraw(command,3,1,0,0);vkCmdEndRenderPass(command);
            auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
            {push_ordinary(camera_uniform);}
        }
        if(title_scene && scene_filter) {
            if(!can_capture)throw FormatError("title color filter requires transfer-source support");
            // The original desaturation pass samples the world AFTER bloom,
            // with blending disabled, before any title bitmap or text.
            copy_scene_for_post(index);
            auto filtered=render;filtered.renderPass=fog_pass;filtered.framebuffer=fog_framebuffers[index];
            filtered.clearValueCount=0;filtered.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&filtered,VK_SUBPASS_CONTENTS_INLINE);capture_target(filtered);}
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,postprocess_pipelines[6]);
            vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,bloom_layout,0,1,&bloom_descriptors[6],0,nullptr);
            vkCmdDraw(command,3,1,0,0);vkCmdEndRenderPass(command);
            auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
            {push_ordinary(camera_uniform);}
        }
        const auto draw_reticle=[&] {
          if (reticle && effects.hud > 0 && extent.width > 16 && extent.height > 16) {
            VkClearAttachment color{};
            color.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            color.clearValue.color = {{0.9f * effects.hud,0.9f * effects.hud,0.9f * effects.hud,1}};
            // The workbench marker uses the same 640x480 layout scale as UI;
            // its size/thickness must not shrink as display resolution grows.
            const float hud_scale=std::min(float(extent.width)/640.f,float(extent.height)/480.f);
            const auto thickness=std::max(1u,unsigned(std::lround(hud_scale)));
            const auto length=std::max(1u,unsigned(std::lround(11.f*hud_scale)));
            const int x=int(extent.width/2),y=int(extent.height/2);
            VkClearRect marks[2]{{{{x-int(length/2),y-int(thickness/2)}, {length,thickness}},0,1},
                                 {{{x-int(thickness/2),y-int(length/2)}, {thickness,length}},0,1}};
            vkCmdClearAttachments(command, 1, &color, 2, marks);
          }
        };
        if(!temporal_upscaler)draw_reticle();
        const auto draw_player_flash=[&](const PlayerScreenFlash &flash,const VkViewport &view,const VkRect2D &clip) {
            if(flash.intensity<=0 || !flash.type || effects.fade>0)return;
            if(flash.type!=1 && flash.type!=2 && flash.type!=5)
                throw FormatError("Player screen flash requires its original blend implementation");
            const auto packed=player_screen_flash_argb(flash);
            constexpr float byte_scale=1.f/255.f;
            const std::array<float,8> color{float((packed>>16)&255)*byte_scale,float((packed>>8)&255)*byte_scale,
                float(packed&255)*byte_scale,float(packed>>24)*byte_scale,float(extent.width),float(extent.height),0,0};
            {vkCmdSetViewport(command,0,1,&view);capture_viewport(view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
            const auto pipeline=flash.type==5?player_flash_invert_pipeline:
                flash.type==2?player_flash_darken_pipeline:player_flash_pipeline;
            if(flash.type==5)vkCmdSetBlendConstants(command,color.data());
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
            vkCmdPushConstants(command,overlay_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(color),color.data());
            vkCmdDraw(command,3,1,0,0);
        };
        const auto draw_screen_effects=[&] {
            if(effects.fade<=0 && effects.letterbox<=0)return;
            const VkViewport full{0,0,float(extent.width),float(extent.height),0,1};
            const VkRect2D clip{{0,0},extent};
            {vkCmdSetViewport(command,0,1,&full);capture_viewport(full);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
            vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, overlay);
            if (effects.letterbox > 0) {
                const auto values=cinematic_letterbox_program(effects.letterbox,
                    extent.width,extent.height,campaign_letterbox_aspect);
                vkCmdPushConstants(command, overlay_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(values), values.data());
                vkCmdDraw(command, 3, 1, 0, 0);
            }
            if (effects.fade > 0) {
                const std::array<float, 8> values{effects.fade_color.x,effects.fade_color.y,effects.fade_color.z,effects.fade,float(extent.width),float(extent.height),0,0};
                vkCmdPushConstants(command, overlay_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(values), values.data());
                vkCmdDraw(command, 3, 1, 0, 0);
            }
        };
        if(temporal_upscaler) {
            vkCmdEndRenderPass(command);
            TemporalView temporal;temporal.matrix=matrix;temporal.rectangle=scissor;temporal.w_depth=atmosphere && source_depth_mode==2;
            temporal.near_plane=atmosphere?.015625f:.05f;temporal.far_plane=atmosphere?1024.f:10000.f;
            temporal.vertical_fov=camera_vertical_field_of_view(scene_camera,float(scissor.extent.width)/scissor.extent.height);
            temporal.vertices=debug;temporal.foreground=first_person;temporal.foreground_matrix=matrix;
            temporal_upscaler->view(command,0,temporal);
            auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
            vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);
        }
        bool native_ui_active=false,native_ui_recorded=false;
        struct UiTargetRestore {
            Impl& renderer;bool& active;
            ~UiTargetRestore(){if(active)renderer.swap_native_ui_targets();}
        } ui_target_restore{*this,native_ui_active};
        const bool full_surface_world=std::any_of(views.begin(),views.end(),[](const auto &view){
            return view.full_surface && view.atmosphere.has_value();
        });
        if(!full_surface_world)draw_screen_effects();
        if (!ui.empty() || !views.empty() || !backdrops.empty() || effects.flash.intensity>0 ||
            (temporal_upscaler && (reticle || display.framerate_counter))) {
            float scale{},x{},y{};int canvas_left{},canvas_right{},canvas_top{},canvas_bottom{};
            VkViewport ui_view{},hud_view{},wide_ui_view{};VkRect2D wide_ui_clip{},ui_clip{};
            auto ui_canvas=menu_canvas;
            const auto configure_ui=[&] {
                ui_canvas=frontend_canvas(extent.width,extent.height);
                scale=ui_canvas.scale;x=ui_canvas.left;y=ui_canvas.top;
                ui_view={x,y,640.f*scale,480.f*scale,0,1};hud_view={0,0,float(extent.width),float(extent.height),0,1};
                wide_ui_view={0,y,float(extent.width),480.f*scale,0,1};
                canvas_left=int(std::ceil(x-.5f));canvas_right=int(std::ceil(x+ui_canvas.width-.5f));
                canvas_top=int(std::ceil(y-.5f));canvas_bottom=int(std::ceil(y+ui_canvas.height-.5f));
                wide_ui_clip={{0,canvas_top},{extent.width,unsigned(canvas_bottom-canvas_top)}};
                ui_clip={{canvas_left,canvas_top},{unsigned(canvas_right-canvas_left),unsigned(canvas_bottom-canvas_top)}};
                if(std::any_of(views.begin(),views.end(),[](const auto &v){return v.full_surface;}))ui_clip={{0,0},extent};
            };
            configure_ui();
            {vkCmdSetViewport(command,0,1,&ui_view);capture_viewport(ui_view);}
            {vkCmdSetScissor(command,0,1,&ui_clip);capture_scissor(ui_clip);}
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,ui_pipeline);
            vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
            auto draw_view = [&](std::size_t i) {
                struct RestoreMaterialView {std::size_t& target;std::size_t previous;
                    ~RestoreMaterialView(){target=previous;}
                } restore_material_view{active_material_view,active_material_view};
                active_material_view=i;
                const auto& v=views[i];
                const auto actual_pass=bsp_capture.pass;const auto actual_framebuffer=bsp_capture.framebuffer;
                const bool actual_target_known=bsp_capture.target_known;
                bsp_capture={};bsp_capture.view=&v;
                bsp_capture.pass=actual_pass;bsp_capture.framebuffer=actual_framebuffer;bsp_capture.target_known=actual_target_known;
                if(v.completed_bsp_draw_observer && !capture_bsp_draw_bindings)
                    throw FormatError("BSP draw observer lacks its explicitly enabled creation/write ledger");
                // Preserve intra-view native W-depth history after the existing
                // full-frame/per-view initialization. This is not admission of
                // the original132D0 conditional clear or caller profile.
                const bool retain_world_history=v.full_surface && v.atmosphere.has_value();
                source_policy=v.source_render_policy?&*v.source_render_policy:nullptr;
                source_transparency_active=v.world_transparent.has_value();
                if(v.width<=0 || v.height<=0)return;
                if(v.camera.projection_vertical_angle) {
                    const float angle=*v.camera.projection_vertical_angle;
                    if(!std::isfinite(angle) || angle<=0 || angle>=3.14159265358979323846f)return;
                } else if(v.camera.field_of_view<=0 || v.camera.field_of_view>=180)return;
                const auto model_pixels=model_viewport(v,extent);
                VkViewport model_view{model_pixels.left,model_pixels.top,model_pixels.width,model_pixels.height,0,1};
                const auto left=std::max(0,int(model_view.x)),top=std::max(0,int(model_view.y));
                const auto right=std::min(int(extent.width),int(model_view.x+model_view.width));
                const auto bottom=std::min(int(extent.height),int(model_view.y+model_view.height));
                if(right<=left || bottom<=top)return;
                VkRect2D clip{{left,top},{unsigned(right-left),unsigned(bottom-top)}};
                VkClearAttachment depth_clear{};depth_clear.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT;depth_clear.clearValue.depthStencil={1,0};
                VkClearRect area{clip,0,1};
                if(v.source_view_clear) {
                    const auto &events=source_initializations[i];
                    const auto argb=events[1].words[1];constexpr float byte_scale=1.f/255.f;
                    VkClearAttachment source_clear[2]{};
                    source_clear[0].aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;source_clear[0].colorAttachment=0;
                    source_clear[0].clearValue.color={{float((argb>>16)&255)*byte_scale,float((argb>>8)&255)*byte_scale,
                        float(argb&255)*byte_scale,float(argb>>24)*byte_scale}};
                    source_clear[1].aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT;
                    source_clear[1].clearValue.depthStencil={std::bit_cast<float>(events[1].words[2]),events[1].words[3]};
                    vkCmdClearAttachments(command,2,source_clear,1,&area);
                } else {
                  vkCmdClearAttachments(command,1,&depth_clear,1,&area);
                  if(v.full_surface) {
                    VkClearAttachment color_clear{};color_clear.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;
                    const auto color=v.atmosphere?v.atmosphere->clear.value_or(Vec3{}):scene_clear.value_or(Vec3{.02f,.025f,.035f});
                    color_clear.colorAttachment=0;color_clear.clearValue.color={{color.x,color.y,color.z,v.atmosphere?0.f:1.f}};
                    vkCmdClearAttachments(command,1,&color_clear,1,&area);
                  }
                }
                {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
                const auto model_matrix=view_projection(v.camera,{unsigned(model_view.width),unsigned(model_view.height)},bool(v.atmosphere),v.projection_clip_planes);
                auto foreground_camera=v.camera;
                if(v.foreground_projection_vertical_angle)
                    foreground_camera.projection_vertical_angle=v.foreground_projection_vertical_angle;
                const auto foreground_matrix=v.foreground_projection_vertical_angle?
                    view_projection(foreground_camera,{unsigned(model_view.width),unsigned(model_view.height)},bool(v.atmosphere),v.projection_clip_planes):model_matrix;
                visibility_bank=v.atmosphere_source;
                bsp_admission=v.source_bsp_admission;
                visible_clusters=visibility_bank && v.atmosphere?
                    visibility_bank->potentially_visible_clusters(v.atmosphere->cluster):std::vector<std::uint32_t>{};
                path_tracing_projection.reset();
                if(path_tracing_enabled && v.source_view_shader_constants)
                    if(const auto clip=source_view_clip(v.source_view_shader_constants->world,model_matrix))
                        path_tracing_projection=std::pair{model_matrix,*clip};
                const auto view_forward=v.camera.oriented?v.camera.forward:direction(v.camera.yaw,v.camera.pitch);
                const CameraUniform model_uniform{model_matrix,glm::vec4(view_forward.x,view_forward.y,view_forward.z,v.atmosphere && source_depth_mode==2?1.f:0.f),
                    glm::vec4(v.camera.position.x,v.camera.position.y,v.camera.position.z,1),
                    glm::vec4(model_view.x,model_view.y,model_view.width,model_view.height)};
                camouflage_view=&prepared_views[i];
                const auto draw_camouflage=[&](const std::vector<Draw>& list,bool foreground) {
                    std::vector<std::vector<std::uint32_t>> separate;
                    auto groups=v.camouflage_groups;
                    if(foreground || groups.empty()) {
                        std::set<std::uint32_t> completed;
                        for(const auto &binding:v.camouflage)if(binding.primary>0.f && completed.insert(binding.owner).second)
                            separate.push_back({binding.owner});
                        groups=separate;
                    }
                    for(const auto &group:groups) {
                        const auto owner_range=[&](const Draw& draw)->const CamouflageBinding* {
                            const auto found=std::find_if(v.camouflage.begin(),v.camouflage.end(),[&](const auto &range) {
                                return range.primary>0.f && std::find(group.begin(),group.end(),range.owner)!=group.end() &&
                                    draw.material>=range.first_material && draw.material-range.first_material<range.material_count;
                            });
                            return found==v.camouflage.end()?nullptr:&*found;
                        };
                        const auto admitted=[&](const Draw& draw) {
                            return draw.count && draw_visible(draw) && camouflage_variants[draw.material][0]!=~0u && owner_range(draw);
                        };
                        if(std::none_of(list.begin(),list.end(),admitted))continue;
                        //41CC0: current-frame four-tap target19 precedes this
                        //group's layer18; another owner gets a fresh copy.
                        vkCmdEndRenderPass(command);
                        if(!weather_submission.fence_reset) {
                            check(vkResetFences(device,1,&fence),"reset camouflage frame fence");weather_submission.fence_reset=true;
                        }
                        camouflage_copies[i]->record({device,command,images[index],format,extent,
                            VK_IMAGE_USAGE_TRANSFER_SRC_BIT,scene_layout,VK_SAMPLE_COUNT_1_BIT,1,1,queue_family,fence,true,true});
                        camouflage_copy_pending[i]=true;
                        auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                        vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);
                        auto push=model_uniform;
                        if(foreground) {
                            push.matrix=foreground_matrix;push.position.w=2;
                            if(v.atmosphere){push.matrix*=.15f;push.eye.w=.15f;}
                        }
                        const auto restore=[&] {
                            set_temporal_viewport(model_view);vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);
                            push_ordinary(push);
                        };
                        restore();
                        //The global override's layer1 is texaccum_disabled:
                        //its authored depth writes establish the equality
                        //test consumed by partial layer18 and layer19. Target1
                        //keeps those color writes separate from scene color.
                        vkCmdEndRenderPass(command);
                        auto base=resumed;base.renderPass=foreground_accumulation_pass;base.framebuffer=accumulation_framebuffer;
                        vkCmdBeginRenderPass(command,&base,VK_SUBPASS_CONTENTS_INLINE);capture_target(base);restore();
                        for(const auto &draw:list)if(admitted(draw)) {
                            const auto material=camouflage_variants[draw.material][4];
                            material_pipeline(material);bind_material(draw,material);bind_draw_vertices(draw,debug_buffer);
                            draw_material_geometry(draw);
                        }
                        vkCmdEndRenderPass(command);
                        vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);restore();
                        for(const auto &draw:list)if(admitted(draw)) {
                            const auto &binding=*owner_range(draw);
                            const auto fade=source_camouflage_fade_byte(binding.primary);
                            const auto implementation=source_camouflage_implementation(camouflage_original_layers[draw.material],fade);
                            const auto material=camouflage_variants[draw.material][implementation];
                            material_pipeline(material);
                            std::array<std::uint32_t,256> states{};states[75]=material_blend_colors[material];
                            std::array<ShaderVector,41> colors{};colors[40]={binding.primary,binding.primary,binding.primary,0};
                            for(const auto &write:remap_source_shader_states(states,{},colors,
                                fog_material_passes.at(material).state_externs,0x023f)) {
                                if(write.index!=75)throw FormatError("Camouflage group has an unsupported authored state extern");
                                const auto c=write.value;const float value[]{float(c>>16&255)/255.f,float(c>>8&255)/255.f,float(c&255)/255.f,float(c>>24)/255.f};
                                vkCmdSetBlendConstants(command,value);
                            }
                            if(draw.object_alias!=std::numeric_limits<std::size_t>::max())bind_material(draw,material);
                            else {
                                const auto descriptor=camouflage_scene_materials[material]?camouflage_descriptors[i][material]:geometry_descriptor(material,draw.lightmap);
                                vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,&descriptor,1,&material_bank_offset);
                            }
                            bind_draw_vertices(draw,debug_buffer);draw_material_geometry(draw);
                            if(v.completed_camouflage_draw_observer)
                                v.completed_camouflage_draw_observer(binding.owner,18,implementation,foreground,binding.primary,draw.count);
                        }
                        const auto fog_admitted=[&](const Draw& draw) {
                            return admitted(draw) && source_camouflage_fade_byte(owner_range(draw)->primary)!=255;
                        };
                        if(v.camouflage_fog && std::any_of(list.begin(),list.end(),fog_admitted)) {
                            vkCmdEndRenderPass(command);
                            SourceWeatherDepthAliasRecord record{};
                            record.source={device,depth,depth_format,extent,source_depth_usage,
                                VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_SAMPLE_COUNT_1_BIT,1,1,queue_family,VK_SHARING_MODE_EXCLUSIVE};
                            record.command_owner=device;record.command=command;record.completion=fence;
                            record.command_queue_family=queue_family;record.outside_render_pass=record.exclusive_access=true;
                            camouflage_alias->begin_color(record);camouflage_alias_pending=true;
                            auto alias=resumed;alias.renderPass=camouflage_alias_pass;alias.framebuffer=camouflage_alias_framebuffer;
                            vkCmdBeginRenderPass(command,&alias,VK_SUBPASS_CONTENTS_INLINE);capture_target(alias);restore();
                            for(const auto &draw:list)if(fog_admitted(draw)) {
                                const auto &binding=*owner_range(draw);
                                const auto material=camouflage_variants[draw.material][3];
                                material_pipeline(material);bind_material(draw,material);bind_draw_vertices(draw,debug_buffer);
                                draw_material_geometry(draw);
                                if(v.completed_camouflage_draw_observer)
                                    v.completed_camouflage_draw_observer(binding.owner,19,0,foreground,binding.primary,draw.count);
                            }
                            vkCmdEndRenderPass(command);camouflage_alias->end_color(command);
                            vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);restore();
                        }
                    }
                };
                const auto draw_transparent=[&](unsigned phase) {
                    for(const auto &step:transparent_views[i][phase]) {
                        if(step.hologram_source) {
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
                            if(phase)throw FormatError("hologram group entered a foreground drain");
                            const auto g=std::size_t(step.hologram_source-v.hologram_groups.data());
                            if(g>=v.hologram_groups.size())throw FormatError("hologram drain lost its prepared group owner");
                            const auto &group=v.hologram_groups[g];const auto &prepared=hologram_views[i].at(g);
                            std::vector<SourceHologramGroupSubmission> ledger;
                            const auto observe=[&](SourceHologramGroupSubmission event) {
                                ledger.push_back(event);
                                hologram_ledgers[i].push_back(event);
                                if(v.completed_hologram_submission_observer)v.completed_hologram_submission_observer(event);
                            };
                            if(!can_capture)throw FormatError("hologram target19 requires the actual scene transfer source");
                            vkCmdEndRenderPass(command);
                            if(!weather_submission.fence_reset) {
                                check(vkResetFences(device,1,&fence),"reset hologram frame fence");weather_submission.fence_reset=true;
                            }
                            auto &copy=hologram_copies.at(prepared.copy);
                            copy.image->record({device,command,images[index],format,extent,VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                scene_layout,VK_SAMPLE_COUNT_1_BIT,1,1,queue_family,fence,true,true});copy.pending=true;
                            observe({SourceHologramGroupSubmission::Kind::scene_copy,unsigned(g)});
                            auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                            const auto restore=[&] {
                                set_temporal_viewport(model_view);vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);
                                push_ordinary(model_uniform);
                            };
                            vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);restore();
                            bool accumulation=false;
                            hologram_body_scope=true;
                            struct BodyScope {bool &active;~BodyScope(){active=false;}} body_scope{hologram_body_scope};
                            for(unsigned d=0;d<group.parts.size();++d) {
                                const auto &part=group.parts[d];const auto &bound=prepared.parts.at(d);
                                const bool next=part.layer==1;
                                if(next!=accumulation) {
                                    vkCmdEndRenderPass(command);
                                    if(next) {
                                        if(!world_accumulation_pass || !accumulation_framebuffer)
                                            throw FormatError("hologram body layer1 has no actual accumulation target");
                                        auto target=resumed;target.renderPass=world_accumulation_pass;
                                        target.framebuffer=accumulation_framebuffer;
                                        VkClearValue zero{};target.clearValueCount=1;target.pClearValues=&zero;
                                        vkCmdBeginRenderPass(command,&target,VK_SUBPASS_CONTENTS_INLINE);capture_target(target);
                                    } else {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
                                    accumulation=next;restore();
                                }
                                SourceHologramGroupSubmission event{SourceHologramGroupSubmission::Kind::part,
                                    unsigned(g),d,part.layer,0,0,part.object,part.pass->shader()};
                                if(part.layer!=21) {
                                    hologram_depth_part=&part;
                                    emit_bsp_draw(*bound.body,bound.material,debug_buffer,
                                        part.layer==1?RendererBspDrawPhase::accumulation_base:RendererBspDrawPhase::overlay_after,nullptr,&event);
                                    hologram_depth_part=nullptr;
                                    observe(event);continue;
                                }
                                const VkViewport full{0,0,float(extent.width),float(extent.height),0,1};
                                vkCmdSetViewport(command,0,1,&full);capture_viewport(full);
                                vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);
                                if(bound.raw.empty())observe(event);
                                for(unsigned r=0;r<bound.raw.size();++r) {
                                    event.range=r;
                                    hologram_native->record(command,bound.raw[r],[&](const auto &actual) {
                                        event.pipeline=observed_handle(actual.pipeline);event.descriptor_set=observed_handle(actual.material);
                                        event.indexed=actual.indexed;event.index_buffer=observed_handle(actual.index_buffer);
                                        event.index_offset=actual.index_offset;event.first_index=actual.first_index;
                                        event.vertex_offset=actual.vertex_offset;
                                        event.index_count=actual.index_count;observe(event);
                                    });
                                    ++frame_timing.world_native_record_calls;
                                }
                            }
                            if(accumulation)throw FormatError("hologram group did not restore its scene target after layer1");
                            // The ledger is assembled only after the actual copy and
                            // draw calls above. Validate this sorted group's range
                            // without imposing increasing IDs on the shared drain.
                            for(auto &event:ledger)event.group=0;
                            validate_source_hologram_group_submissions(std::span{&group,1},ledger);
                            restore();
#endif
                            continue;
                        }
                        if(step.contrail_source) {
#if HALO2_SOURCE_CONTRAILS_AVAILABLE
                            const auto index=std::size_t(step.contrail_source-v.contrails.data());
                            if(!contrail_renderer || index>=v.contrails.size())throw FormatError("Contrail transparent range lost its prepared owner");
                            capture_unknown();contrail_renderer->record(command,model_view,clip,contrail_first[i]+index,1);
                            if(!step.contrail_source->vertices.empty() && v.contrail_observer)v.contrail_observer(*step.contrail_source);
#endif
                            continue;
                        }
                        if(step.light_source) {
                            for(const auto &draw:step.lights)if(draw.count) {
                                auto push=model_uniform;push.viewport={0,0,float(extent.width),float(extent.height)};
                                const VkViewport full{0,0,float(extent.width),float(extent.height),0,1};
                                {vkCmdSetViewport(command,0,1,&full);capture_viewport(full);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                                {push_ordinary(push);}
                                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,light_volume_pipeline);
                                vkCmdBindVertexBuffers(command,0,1,&light_volume_buffer,&offset);
                                vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,
                                    &textures[draw.material].descriptor,1,&material_bank_offset);
                                vkCmdDraw(command,draw.count,1,draw.first,0);
                            }
                            if(!step.lights.empty() && v.light_volume_observer)v.light_volume_observer(*step.light_source);
                            continue;
                        }
                        if(step.particles) {
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
                            const auto &range=view_particle_ranges[i];const auto &particles=*step.particles;
                            if(particles.count){capture_unknown();record_particles(
                                {0,0,float(extent.width),float(extent.height),0,1},clip,
                                (phase?range.foreground:range.world)+particles.first,particles.count);}
#endif
                            continue;
                        }
                        if(source_policy && !source_render_layer_enabled(*source_policy,15))continue;
                        auto push=model_uniform;
                        if(step.first_person_projection) {
                            push.matrix=foreground_matrix;
                            push.position.w=2;
                            if(v.atmosphere){push.matrix*=.15f;push.eye.w=.15f;}
                        }
                        {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                        {push_ordinary(push);}
                        for(const auto &draw:step.geometry)if(draw.count &&
                            !(camouflage_view->fade(draw.material)>0.f && camouflage_variants[draw.material][0]!=~0u))
                            for(auto material:source_layer15_passes[draw.material]) {
                                material_pipeline(material,&draw);bind_material(draw,material);
                                bind_draw_vertices(draw,debug_buffer);
                                draw_material_geometry(draw);
                            }
                    }
                    {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    {push_ordinary(model_uniform);}
                };
                {push_ordinary(model_uniform);}
                material_bank_offset=std::uint32_t(material_stride*material_uniforms.size()*(i+1));
                if(accumulation_pass) {
                    // Each local player and clipped model owns its projected
                    // coordinates. Generate extern 3 with that view's camera
                    // before its lighting layer samples the image.
                    vkCmdEndRenderPass(command);
                    auto target=render;target.renderPass=retain_world_history?world_accumulation_pass:accumulation_pass;
                    target.framebuffer=accumulation_framebuffer;target.renderArea=clip;
                    std::array<VkClearValue,2> target_clear{};target_clear[1].depthStencil={1,0};
                    target.pClearValues=target_clear.data();
                    if(retain_world_history)target.clearValueCount=1;
                    {vkCmdBeginRenderPass(command,&target,VK_SUBPASS_CONTENTS_INLINE);capture_target(target);}
                    sky_raster=true;base_dynamic(view_background[i]);sky_raster=false;
                    if(!retain_world_history)vkCmdClearAttachments(command,1,&depth_clear,1,&area);
                    base_dynamic(view_draws[i]);
                    vkCmdEndRenderPass(command);
                    auto resumed=render;resumed.renderPass=continuation_pass;
                    resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                    {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
                    if(!retain_world_history)vkCmdClearAttachments(command,1,&depth_clear,1,&area);
                    {push_ordinary(model_uniform);}
                }
                if(!retain_world_history && !v.background.empty()) {
                    sky_raster=true;
                    draw_dynamic(view_background[i]);draw_environment(view_background[i]);
                    draw_overlays(view_background[i],false,debug_buffer,true);
                    sky_raster=false;
                    vkCmdClearAttachments(command,1,&depth_clear,1,&area);
                }
                if(path_tracing_enabled && v.full_surface)
                    record_path_visibility(i+1,view_draws[i],debug_buffer,{},debug_buffer,model_view,clip);
                draw_dynamic(view_draws[i],v.atmosphere?0:-1);
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
                // The 2003 layer6/7 composite runs twice. First here, against
                // the dynamic models' own depth and before their environment
                // and emission, where a lit caster surface cancels its prism
                // exactly. The completed world depth does not exist yet, so
                // world surfaces get the same mask in a second, world-only
                // pass just before the dynamic lights; the casters' own
                // visible surfaces are restored there so nothing darkens
                // twice. HALO2_REFERENCE_PSTENCIL_NO_WORLD_SHADOWS omits the
                // second pass for a paired isolation capture.
                static const bool world_lightmap_shadow=[]{const auto* value=std::getenv("HALO2_REFERENCE_PSTENCIL_NO_WORLD_SHADOWS");return !(value && *value);}();
                const auto pstencil_lightmap_composite=[&](bool world_only) {
                    if(!pstencil_enabled || pstencil_frame.lightmaps(i).empty())return;
                    if(!v.source_view_shader_constants)
                        throw FormatError("pStencil baked shadows require the current source camera");
                    const auto camera_for=[&](Vec3 light,float bias) {
                        pstencil::VolumeCamera camera;
                        for(unsigned row=0;row<4;++row)for(unsigned column=0;column<4;++column)
                            camera.matrix[column*4+row]=v.source_view_shader_constants->world[row][column];
                        camera.viewport={model_view.x,model_view.y,model_view.width,model_view.height};
                        camera.depth_row=v.source_view_shader_constants->world[3];
                        camera.light={light.x,light.y,light.z,pstencil::lightmap_shadow_extrusion};
                        camera.control={model_uniform.eye.w,1,1,bias};
                        return camera;
                    };
                    std::vector<pstencil::VolumeDraw> masks;
                    for(const auto& caster:pstencil_frame.lightmaps(i))
                        masks.push_back({caster.upload,camera_for(caster.position,0.f)});
                    std::optional<pstencil::VolumeDraw> owners;
                    // The owner surface is drawn well in front of its completed
                    // depth so every visible owner pixel passes LEQUAL.
                    if(world_only)if(const auto* batch=pstencil_frame.lightmap_owners(i))
                        owners=pstencil::VolumeDraw{batch->upload,camera_for({},-4096.f)};
                    capture_unknown();pstencil_render->begin(command,index);
                    pstencil_render->lightmap(command,masks,temporal_viewport(model_view),clip,owners?&*owners:nullptr);
                    pstencil_render->end(command,framebuffers[index]);
                    set_temporal_viewport(model_view);vkCmdSetScissor(command,0,1,&clip);
                    push_ordinary(model_uniform);
                };
                pstencil_lightmap_composite(false);
#endif
                draw_environment(view_draws[i],true);
#if HALO2_SOURCE_DECALS_AVAILABLE
                if(decal_renderer) {
                    const auto [first,count]=decal_ranges[i];
                    capture_in_pass();decal_renderer->record(command,model_view,clip,first,count,1u);
                    {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    {push_ordinary(model_uniform);}
                }
#endif
                const auto record_shadow_targets=[&](const auto& submissions) {
                    const auto prior_pass=bsp_capture.pass;const auto prior_framebuffer=bsp_capture.framebuffer;
                    const bool prior_known=bsp_capture.target_known;std::size_t begins{};
                    SourceShadowTargetObserver observer;
                    if(capture_bsp_draw_bindings && v.completed_bsp_draw_observer)observer=[&](const SourceShadowTargetObservation& event) {
                        RendererObservedTargetTransition row;row.phase=unsigned(event.phase);row.transitions=event.transitions;
                        row.complete=event.phase==SourceShadowTargetPhase::Complete;
                        if(event.begin) {
                            capture_target(*event.begin);++begins;
                            row.render_area={event.begin->renderArea.offset.x,event.begin->renderArea.offset.y,event.begin->renderArea.extent.width,event.begin->renderArea.extent.height};
                            for(unsigned n=0;n<event.begin->clearValueCount;++n)row.clear_values.push_back(std::bit_cast<std::array<std::uint32_t,4>>(event.begin->pClearValues[n]));
                        } else {
                            if(!row.complete || begins!=event.transitions)throw FormatError("BSP shadow target completion lost actual transition count");
                            if(!begins){bsp_capture.pass=prior_pass;bsp_capture.framebuffer=prior_framebuffer;bsp_capture.target_known=prior_known;}
                        }
                        row.render_pass=observed_handle(bsp_capture.pass);row.framebuffer=observed_handle(bsp_capture.framebuffer);
                        bsp_capture.transitions.push_back(std::move(row));
                    };
                    capture_unknown();
                    shadow_render->record(command,{framebuffers[index],temporal_viewport(model_view),clip},submissions,observer);
                };
                if(!path_tracing_enabled && !shadow_views[i].empty()) {
                    // Original335E0 follows world/environment layer8/20 and
                    // precedes fog, late transparency and first person.
                    std::vector<SourceShadowSubmission> submissions;
                    std::vector<std::array<std::vector<SourceShadowDraw>,2>> roots(shadow_views[i].size());
                    submissions.reserve(roots.size());
                    for(std::size_t r=0;r<roots.size();++r) {
                        for(unsigned phase=0;phase<2;++phase)for(const auto &draw:shadow_views[i][r].draws[phase]) {
                            auto push=model_uniform;
                            push.eye.w=1;push.position.w=1;
                            if(!phase)push.viewport=glm::vec4(0,0,128,128);
                            const auto descriptor=shadow_descriptors[draw.binding];
                            roots[r][phase].push_back({draw.authored,[&,draw,descriptor,push](VkCommandBuffer buffer,const SourceShadowUniforms &) {
                                vkCmdBindPipeline(buffer,VK_PIPELINE_BIND_POINT_GRAPHICS,draw.pipeline);
                                vkCmdBindVertexBuffers(buffer,0,1,&debug_buffer,&offset);
                                constexpr std::uint32_t dynamic_offset=0;
                                vkCmdBindDescriptorSets(buffer,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,
                                    0,1,&descriptor,1,&dynamic_offset);
                                vkCmdPushConstants(buffer,pipeline_layout,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(push),&push);
                                vkCmdDraw(buffer,draw.count,1,draw.first,0);
                            }});
                        }
                        submissions.push_back({shadow_views[i][r].uniforms,roots[r][0],roots[r][1]});
                    }
                    record_shadow_targets(submissions);
                    {push_ordinary(model_uniform);}
                    {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                }
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
                if(!path_tracing_enabled && !raw_shadow_views[i].empty()) {
                    std::vector<SourceShadowRawSubmission> submissions;
                    std::vector<std::array<std::vector<SourceShadowRawCallback>,2>> roots(raw_shadow_views[i].size());
                    submissions.reserve(roots.size());
                    const auto raw_shadow_viewport=temporal_viewport(VkViewport{0,0,float(extent.width),float(extent.height),0,1});
                    for(std::size_t r=0;r<roots.size();++r) {
                        const auto &record=raw_shadow_views[i][r];
                        for(unsigned phase=0;phase<2;++phase)for(const auto &draw:record.draws[phase]) {
                            roots[r][phase].push_back({draw.source,
                                [&,phase,draw,raw_shadow_viewport](VkCommandBuffer buffer,const SourceShadowUniforms &) {
                                    // Generate's pass owns its full128 target
                                    // viewport. Apply retains source c0..11 and
                                    // converts to the full physical scene.
                                    // SURFACE_CLIP is a separate explicit
                                    // physical source rectangle, independent
                                    // of the shader WINDOW_CLIP packet.
                                    if(phase)vkCmdSetViewport(buffer,0,1,&raw_shadow_viewport);
                                    const auto &source_clip=draw.source->controls.surface_clip;
                                    const float scale_x=phase?float(extent.width)/draw.source->surface_size[0]:1.f;
                                    const float scale_y=phase?float(extent.height)/draw.source->surface_size[1]:1.f;
                                    const auto left=std::max(0,std::int32_t(std::floor(source_clip[0]*scale_x)));
                                    const auto top=std::max(0,std::int32_t(std::floor(source_clip[1]*scale_y)));
                                    const auto right=std::min(std::int32_t(phase?extent.width:128),
                                        std::int32_t(std::ceil((source_clip[0]+source_clip[2])*scale_x)));
                                    const auto bottom=std::min(std::int32_t(phase?extent.height:128),
                                        std::int32_t(std::ceil((source_clip[1]+source_clip[3])*scale_y)));
                                    const VkRect2D surface_clip{{left,top},{unsigned(std::max(0,right-left)),unsigned(std::max(0,bottom-top))}};
                                    vkCmdSetScissor(buffer,0,1,&surface_clip);
                                    record_native_world(*raw_shadow_native[phase],buffer,draw.native_index);
                                }});
                        }
                        submissions.push_back({record.source->root_owner,record.source->uniforms,
                            roots[r][0],roots[r][1],record.source->command_masks});
                    }
                    record_shadow_targets(submissions);
                    vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
                    {push_ordinary(model_uniform);}
                    {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                }
#endif
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
                if(world_lightmap_shadow)pstencil_lightmap_composite(true);
#endif
                // Original2BCD0 runs31C80 after335E0, retaining the same world
                // depth. Explicit submissions already contain source-cull and
                // shader selections; preserve their complete light/pass order.
                if(!path_tracing_enabled)for(const auto &draw:light_views[i]) {
                    material_pipeline(draw.material);
                    vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
                    const auto descriptor=light_descriptors[draw.binding];
                    constexpr std::uint32_t dynamic_offset=0;
                    vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,
                        0,1,&descriptor,1,&dynamic_offset);
                    vkCmdDraw(command,draw.count,1,draw.first,0);
                }
#ifdef HALO2_MENU_WORLD_NATIVE_AVAILABLE
                const auto raw_light_viewport=temporal_viewport(VkViewport{0,0,float(extent.width),float(extent.height),0,1});
                if(!path_tracing_enabled && !raw_light_views[i].empty()){set_temporal_viewport(raw_light_viewport);}
                if(pstencil_enabled && !pstencil_frame.lights(i).empty()) {
                    capture_unknown();pstencil_render->begin(command,index);
                    const auto draw_response=[&](std::size_t receiver) {
                        const auto& draw=pstencil_specular_views[i].at(receiver);material_pipeline(draw.material);
                        const auto descriptor=light_descriptors[draw.binding];constexpr std::uint32_t dynamic_offset=0;
                        vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,&descriptor,1,&dynamic_offset);
                        vkCmdDraw(command,draw.count,1,draw.first,0);
                    };
                    const auto phase=[&](auto receiver) {
                        return pstencil_response_phases.at(pstencil_specular_views[i].at(receiver).material);
                    };
                    const bool normals=std::any_of(pstencil_specular_views[i].begin(),pstencil_specular_views[i].end(),[&](const auto& draw){return pstencil_response_phases.at(draw.material)==3;});
                    if(normals) {
                        set_temporal_viewport(model_view);vkCmdSetScissor(command,0,1,&clip);
                        push_ordinary(model_uniform);
                        vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
                        // Build target9 once per view. Only depth-matched source
                        // receivers write it; each light subsequently reads the
                        // same normal/alpha while its own stencil gates target10.
                        pstencil_render->normals(command,[&] {
                            for(const auto& light:pstencil_frame.lights(i))
                                for(const auto receiver:light.specular_receivers)if(phase(receiver)==3)draw_response(receiver);
                        });
                    }
                    for(const auto& light:pstencil_frame.lights(i)) {
                        if(!v.source_view_shader_constants)
                            throw FormatError("pStencil requires the current source camera bank");
                        pstencil::VolumeCamera volume_camera;
                        for(unsigned row=0;row<4;++row)for(unsigned column=0;column<4;++column)
                            volume_camera.matrix[column*4+row]=v.source_view_shader_constants->world[row][column];
                        volume_camera.viewport={model_view.x,model_view.y,model_view.width,model_view.height};
                        volume_camera.depth_row=v.source_view_shader_constants->world[3];
                        volume_camera.light={light.position.x,light.position.y,light.position.z,pstencil::shadow_extrusion_distance};
                        volume_camera.control={model_uniform.eye.w,1,1,0};
                        pstencil_render->light(command,light.upload,volume_camera,temporal_viewport(model_view),clip,[&] {
                            set_temporal_viewport(raw_light_viewport);vkCmdSetScissor(command,0,1,&clip);
                            for(const auto draw:light.receivers)if(!pstencil_response_receivers.contains(draw) && !raw_light_casters.contains(draw))record_native_world(*effect_light_native,command,draw);
                            set_temporal_viewport(model_view);vkCmdSetScissor(command,0,1,&clip);
                            push_ordinary(model_uniform);
                            vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
                            const bool utility=std::any_of(light.specular_receivers.begin(),light.specular_receivers.end(),[&](auto receiver){return phase(receiver)==1 || phase(receiver)==4;});
                            if(utility)pstencil_render->utility(command,[&] {
                                for(const auto receiver:light.specular_receivers)if(phase(receiver)==1 || phase(receiver)==4)draw_response(receiver);
                            });
                            for(const auto receiver:light.specular_receivers)
                                if(phase(receiver)==0 || phase(receiver)==2)draw_response(receiver);
                        });
                    }
                    pstencil_render->end(command,framebuffers[index]);
                } else if(!path_tracing_enabled) {
                    const auto [first,last]=raw_light_record_ranges[i];
                    constexpr auto depth_stages=VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
                    VkImageMemoryBarrier depth_boundary{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
                    if(sample_projected_depth) {
                        vkCmdEndRenderPass(command);
                        depth_boundary.srcAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                        depth_boundary.dstAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_SHADER_READ_BIT;
                        depth_boundary.oldLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                        depth_boundary.newLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
                        depth_boundary.srcQueueFamilyIndex=depth_boundary.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
                        depth_boundary.image=depth;
                        depth_boundary.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,0,1,0,1};
                        vkCmdPipelineBarrier(command,depth_stages,depth_stages|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                            0,0,nullptr,0,nullptr,1,&depth_boundary);
                        auto read_only=render;read_only.renderPass=projected_depth_read_pass;
                        read_only.clearValueCount=0;read_only.pClearValues=nullptr;
                        vkCmdBeginRenderPass(command,&read_only,VK_SUBPASS_CONTENTS_INLINE);capture_target(read_only);
                    }
                    const auto switch_light_target=[&](bool texture_target) {
                        vkCmdEndRenderPass(command);
                        auto target=render;
                        target.renderPass=texture_target?foreground_accumulation_pass:continuation_pass;
                        if(texture_target) {
                            target.framebuffer=accumulation_framebuffer;
                            target.renderArea=clip;
                        }
                        target.clearValueCount=0;target.pClearValues=nullptr;
                        vkCmdBeginRenderPass(command,&target,VK_SUBPASS_CONTENTS_INLINE);capture_target(target);
                    };
                    auto texture_write=std::lower_bound(raw_light_texture_writes.begin(),raw_light_texture_writes.end(),first);
                    bool texture_target=false;
                    for(auto draw=first;draw<last;++draw)if(!raw_light_casters.contains(draw)) {
                        const bool writes_texture=texture_write!=raw_light_texture_writes.end() && *texture_write==draw;
                        if(writes_texture)++texture_write;
                        // TU1.5 3135D binds target 1 for layer 14 without
                        // clearing color or shared depth before layer 12.
                        if(texture_target!=writes_texture) {
                            switch_light_target(writes_texture);
                            texture_target=writes_texture;
                        }
                        capture_binding_only();record_native_world(*effect_light_native,command,draw);
                    }
                    if(texture_target)switch_light_target(false);
                    if(sample_projected_depth) {
                        vkCmdEndRenderPass(command);
                        std::swap(depth_boundary.oldLayout,depth_boundary.newLayout);
                        std::swap(depth_boundary.srcAccessMask,depth_boundary.dstAccessMask);
                        vkCmdPipelineBarrier(command,depth_stages|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,depth_stages,
                            0,0,nullptr,0,nullptr,1,&depth_boundary);
                        auto resumed=render;resumed.renderPass=continuation_pass;
                        resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                        vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);
                    }
                }
                if(!path_tracing_enabled && !raw_light_views[i].empty()) {
                    {set_temporal_viewport(model_view);}
                    {push_ordinary(model_uniform);}
                    vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
                }
#endif
#if HALO2_SOURCE_DECALS_AVAILABLE
                if(decal_renderer) {
                    const auto [first,count]=decal_ranges[i];
                    capture_in_pass();decal_renderer->record(command,model_view,clip,first,count,2u);
                    {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    {push_ordinary(model_uniform);}
                }
#endif
                draw_texture_mapping_overlays(view_draws[i],debug_buffer,true);
#if HALO2_SOURCE_DECALS_AVAILABLE
                if(decal_renderer) {
                    const auto [first,count]=decal_ranges[i];
                    capture_in_pass();decal_renderer->record(command,model_view,clip,first,count,0x3cu);
                    {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    {push_ordinary(model_uniform);}
                }
#endif
                if(retain_world_history && !v.background.empty()) {
                    // The named ordinary source schedule places main sky after
                    // world/shadows and before fog without clearing shared DS.
                    // Retain the earlier base pass for authored extern3 users
                    // and each sky material's raster state; owner/part admission
                    // for dedicated4C690 remains a separate source input.
                    sky_raster=true;
                    draw_dynamic(view_background[i]);draw_environment(view_background[i]);
                    draw_overlays(view_background[i],false,debug_buffer,true);
                    sky_raster=false;
                }
                draw_decals(view_draws[i]);
                if(v.atmosphere) {
                    if(view_fog_enabled[i])composite_view_fog(view_fog_descriptors[i],view_fog_native_pipelines[i]);
                    {push_ordinary(model_uniform);}
                    vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
                    for(const auto &draw:view_draws[i]) {
                        if(!draw_visible(draw))continue;
                        const bool containing=bsp_admission?
                            bsp_admission->geometry_contains_fog(draw.cluster):
                            (v.atmosphere_source && v.atmosphere_source->contains_planar(
                                draw.cluster,v.atmosphere->planar_datum,visible_clusters));
                        const auto implementation=bsp_planar_fog_implementation(*v.atmosphere,containing);
                        if(!implementation)continue;
                        const auto material=world_planar_materials[draw.material][*implementation];
                        if(material==~0u)continue;
                        emit_bsp_draw(draw,material,debug_buffer,RendererBspDrawPhase::planar_fog);
                    }
                }
                const auto clear_water_alpha=[&] {
                    {set_temporal_viewport(model_view);}
                    {vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    capture_unknown();
                    vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,source_water_alpha_clear_pipeline);
                    const std::array<float,8> clear{0,0,0,0,float(extent.width),float(extent.height),0,0};
                    vkCmdPushConstants(command,overlay_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(clear),clear.data());
                    vkCmdDraw(command,3,1,0,0);
                    {push_ordinary(model_uniform);}
                };
                bool infinite_water_alpha_clear=false;
                if(source_water_alpha_order) {
                    bool edge=false,infinite=false;
                    for(const auto& draw:view_draws[i])if(draw.count && draw_visible(draw) && layer_enabled(draw.material)) {
                        edge|=water_edge_materials[draw.material];
                        if(water_materials[draw.material] && material_uniforms[draw.material].flags[2]==8) {
                            const int definition=water_material_definitions[draw.material];
                            if(definition<0 || std::size_t(definition)>=v.water.size())
                                throw FormatError("Native water alpha phase lost its authored scenario record");
                            infinite|=v.water[definition].infinite;
                        }
                    }
                    if(edge) {
                        // TU1.5 2C0B1..2C112: fog, layer16, then layer6.
                        // 3BA80 returns1 only when collection+8 lacks bit6;
                        // 3C3B0 then clears alpha itself. With layer6 present,
                        // 44370 clears it before the authored edge mask instead.
                        // This is the ordinary main-view phase, before the late
                        // first-person clear-override bracket.
                        clear_water_alpha();
                        vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
                        for(const auto& draw:view_draws[i])if(draw.count && draw_visible(draw) &&
                            layer_enabled(draw.material) && water_edge_materials[draw.material])
                            emit_bsp_draw(draw,draw.material,debug_buffer,RendererBspDrawPhase::overlay_after);
                    } else infinite_water_alpha_clear=infinite;
                }
                if(water_copy_pass && !v.water.empty()) {
                    // 3BD00 renders sky alone into 21; 3BEA0/352E0 preserve
                    // the current viewport's pre-water color in target 22.
                    vkCmdEndRenderPass(command);
                    constexpr VkExtent2D target_extent{512,256};
                    VkViewport target_view{0,0,512,256,0,1};VkRect2D target_clip{{0,0},target_extent};
                    {vkCmdSetViewport(command,0,1,&target_view);capture_viewport(target_view);}{vkCmdSetScissor(command,0,1,&target_clip);capture_scissor(target_clip);}
                    std::array<VkClearValue,2> water_clear{};water_clear[1].depthStencil={1,0};
                    const auto horizon=v.water.front().horizon_argb;
                    water_clear[0].color={{float((horizon>>16)&255)/255,float((horizon>>8)&255)/255,float(horizon&255)/255,0}};
                    VkRenderPassBeginInfo reflection{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
                    reflection.renderPass=water_reflection_pass;reflection.framebuffer=water_reflection_framebuffer;
                    reflection.renderArea=target_clip;reflection.clearValueCount=2;reflection.pClearValues=water_clear.data();
                    {vkCmdBeginRenderPass(command,&reflection,VK_SUBPASS_CONTENTS_INLINE);capture_target(reflection);}
                    const auto &c=v.water_reflection_camera;
                    glm::mat4 reflected_matrix;
                    if(v.water_reflection_source_rendering) {
                        if(!v.source_view_shader_constants || !v.projection_clip_planes)
                            throw FormatError("Native water reflection lost its exact source bank/W-distance owner");
                        const auto expected=source_view_shader_constants(*v.water_reflection_source_rendering,
                            v.projection_clip_planes->y,false);
                        if(std::memcmp(expected.data(),v.source_view_shader_constants->reflection.data(),sizeof(expected)))
                            throw FormatError("Water reflection c0..6 differ from the actual completed3BCF0/12F80 bank");
                        reflected_matrix=source_water_reflection_clip(expected);
                    } else reflected_matrix=view_projection(c,{unsigned(model_view.width),unsigned(model_view.height)},true);
                    // 3BD00 changes the raster rectangle, retaining the
                    // player's projection coefficients and aspect ratio.
                    const CameraUniform reflected{reflected_matrix,
                        glm::vec4(c.forward.x,c.forward.y,c.forward.z,0),glm::vec4(c.position.x,c.position.y,c.position.z,3),
                        glm::vec4(0,0,512,256)};
                    {push_ordinary(reflected);}
                    sky_raster=true;
                    draw_dynamic(view_reflection_background[i]);draw_environment(view_reflection_background[i]);
                    sky_raster=false;
                    if(path_tracing_enabled && path_tracing_state->renderers[i+1] &&
                       std::ranges::any_of(view_draws[i],[&](const Draw& draw) {
                           return draw.count && water_materials[draw.material] &&
                               water_texture_bindings[draw.material][0] && draw_visible(draw);
                       })) {
                        const auto row=[&](unsigned r) {
                            return ShaderVector{reflected_matrix[0][r],reflected_matrix[1][r],reflected_matrix[2][r],0};
                        };
                        const auto eye=v.camera.position;
                        const auto plane=v.water.front().reflection_height;
                        const auto distance=v.projection_clip_planes.value_or(Vec2{.015625f,1024.f}).y;
                        const path_tracing::WaterReflectionView rays{row(0),row(1),row(3),
                            {eye.x,eye.y,eye.z,plane},{float(target_extent.width),float(target_extent.height),distance,0}};
                        path_tracing_state->renderers[i+1]->draw_water_reflection(command,rays);
                    }
                    vkCmdEndRenderPass(command);
                    std::array<VkImageMemoryBarrier,2> barriers{};
                    for(auto &barrier:barriers) {
                        barrier.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                        barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
                        barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
                    }
                    auto &color=barriers[0],&target=barriers[1];
                    color.image=images[index];color.oldLayout=scene_layout;
                    color.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                    color.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;color.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
                    target.image=water_scene.image;target.oldLayout=water_scene_initialized?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED;
                    target.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                    target.srcAccessMask=water_scene_initialized?VK_ACCESS_SHADER_READ_BIT:0;target.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
                    vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,2,barriers.data());
                    VkImageCopy copy{};copy.srcSubresource=copy.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
                    copy.extent={extent.width,extent.height,1};
                    vkCmdCopyImage(command,images[index],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,water_scene.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
                    color.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;color.newLayout=scene_layout;
                    color.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;color.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                    target.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;target.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                    target.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;target.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
                    vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,
                        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        0,0,nullptr,0,nullptr,2,barriers.data());water_scene_initialized=true;
                    auto downsample=reflection;downsample.renderPass=water_copy_pass;downsample.framebuffer=water_copy_framebuffer;
                    downsample.clearValueCount=1;
                    {vkCmdBeginRenderPass(command,&downsample,VK_SUBPASS_CONTENTS_INLINE);capture_target(downsample);}
                    vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,water_copy_pipeline);
                    vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,fog_layout,0,1,&water_copy_descriptors[i],0,nullptr);
                    vkCmdDraw(command,3,1,0,0);vkCmdEndRenderPass(command);
                    auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                    {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
                    {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    {push_ordinary(model_uniform);}
                }
                // The no-layer6 clear is3C3B0:3C4EF..3C505, after the
                // optional scene/reflection copies and before the water draw.
                if(infinite_water_alpha_clear)clear_water_alpha();
                vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
                for(const auto &draw:view_draws[i])if(draw_visible(draw) && water_materials[draw.material]) {
                    if(v.water.empty())throw FormatError("water draw has no authored viewport state");
                    const int definition=water_material_definitions[draw.material];
                    if(definition<0 || std::size_t(definition)>=v.water.size())throw FormatError("water sampler state has no source definition");
                    // Source3C640 writes every logical SDK bump component.
                    // Retain those raw values for later18540 particle writes.
                    for(unsigned stage=1;stage<4;++stage)for(unsigned component=0;component<4;++component)
                        particle_sampler_state[stage][component]=std::bit_cast<std::uint32_t>(v.water[definition].bump_matrices[stage][component]);
                    material_pipeline(draw.material,&draw);
                    vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,&draw.descriptor,1,&material_bank_offset);
                    bind_draw_vertices(draw,debug_buffer);
                    draw_material_geometry(draw);
                }
                // 2BCE0 -> 3C3C0 -> 2C340: independent water precedes the
                // authored transparent queue (highest-LOD layer 15).
                draw_camouflage(view_draws[i],false);
                if(v.atmosphere)draw_dynamic(view_draws[i],1);
                draw_overlays(view_draws[i],false,debug_buffer,true);
                auto* motion=record_object_motion && v.full_surface && i>=ordinary_first?
                    &object_motion_views[i-ordinary_first]:nullptr;
                const auto motion_kernels=path_tracing_enabled?std::span<const unsigned>{}:
                    std::span<const unsigned>{native_world_kernel_indices};
                bool reset_motion=false;
                const auto blur_objects=[&](std::span<const ObjectMotionBlurVertex> vertices,
                                            const CameraUniform& uniform,bool foreground) {
                    if(vertices.empty())return;
                    auto projection=uniform.matrix;
                    const bool w_depth=uniform.eye.w!=0.f;
                    float w_distance=w_depth?1024.f:0.f;
                    if(const auto& source=v.source_view_shader_constants) {
                        // c3 uses the submitting clip distance. Foreground c3
                        // and its ordinary matrix both already carry the .15
                        // scale. Match the same camera substitution as capture_push.
                        if(w_depth && v.projection_clip_planes)w_distance=v.projection_clip_planes->y;
                        if(path_tracing_enabled) {
                            if(path_tracing_projection &&
                               std::memcmp(&projection,&path_tracing_projection->first,sizeof(projection))==0)
                                projection=path_tracing_projection->second;
                        } else if(w_depth) {
                            const auto source_clip=foreground?source_view_clip(source->foreground,projection):
                                source_view_clip(source->world,projection);
                            if(source_clip)projection=*source_clip;
                        }
                    }
                    const auto jitter=temporal_upscaler?temporal_upscaler->jitter():glm::vec2{};
                    copy_scene_for_post(index,clip);
                    object_motion_blur->record(command,fog_framebuffers[index],model_view,clip,projection,
                        jitter,w_distance,.5f,vertices);
                    auto resumed=render;resumed.renderPass=continuation_pass;
                    resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                    vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);
                    set_temporal_viewport(model_view);
                    vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);
                    push_ordinary(uniform);
                };
                if(motion) {
                    reset_motion=reset_object_motion || !motion->clip || motion->clip->offset.x!=clip.offset.x ||
                        motion->clip->offset.y!=clip.offset.y || motion->clip->extent.width!=clip.extent.width ||
                        motion->clip->extent.height!=clip.extent.height || motion->camera_epochs!=v.object_motion_camera_epochs;
                    motion->clip=clip;
                    motion->camera_epochs=v.object_motion_camera_epochs;
                    blur_objects(motion->world.update(object_motion_frame,reset_motion,v.objects,v.object_motion_owners,motion_kernels),
                        model_uniform,false);
                }
                if(v.world_transparent || sorted_world_effects[i])draw_transparent(0);
                validate_source_hologram_group_submissions(v.hologram_groups,hologram_ledgers[i]);
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
                const auto &particle_range=view_particle_ranges[i];
                if(!v.world_transparent && !sorted_world_effects[i] && particle_range.world_count)
                    {capture_unknown();record_particles({0,0,float(extent.width),float(extent.height),0,1},clip,
                        particle_range.world,particle_range.world_count);}
                {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
#endif
                const BspPostprocessTarget post_target{command,images[index],fog_framebuffers[index],framebuffers[index]};
                if(v.atmosphere && bsp_postprocess) {
                    bsp_postprocess->record_patchy(i,post_target);
                    {push_ordinary(model_uniform);}
                }
                //36B50 follows late world effects and precedes first person.
                const auto *hide_weather=std::getenv("HALO2_REFERENCE_WEATHER_HIDE");
                if(!(hide_weather && *hide_weather)) {
                    const auto *hide_plates=std::getenv("HALO2_REFERENCE_WEATHER_PLATES_HIDE");
                    if(!(hide_plates&&*hide_plates)&&!weather_plate_ranges[i].empty()) {
                        vkCmdEndRenderPass(command);
                        if(!weather_submission.fence_reset) {
                            check(vkResetFences(device,1,&fence),"reset current weather frame fence");
                            weather_submission.fence_reset=true;
                        }
                        SourceWeatherDepthAliasRecord alias_record{};
                        alias_record.source={device,depth,depth_format,extent,source_depth_usage,
                            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_SAMPLE_COUNT_1_BIT,1,1,queue_family,VK_SHARING_MODE_EXCLUSIVE};
                        alias_record.command_owner=device;alias_record.command=command;alias_record.completion=fence;
                        alias_record.command_queue_family=queue_family;alias_record.outside_render_pass=true;alias_record.exclusive_access=true;
                        weather_aliases[i]->record(alias_record);weather_alias_pending[i]=true;
                        if(const auto *abort=std::getenv("HALO2_REFERENCE_WEATHER_RECORD_ABORT");abort&&*abort)
                            throw FormatError("controlled weather alias frame recording abort");
                        auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                        {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
                        for(const auto weather:weather_plate_ranges[i])weather_plate_renderers[weather]->record(command,
                            {0,0,float(extent.width),float(extent.height),0,1},clip);
                    }
                    for(const auto weather:weather_draw_ranges[i])
                        weather_point_renderers[weather]->record(command,
                            {0,0,float(extent.width),float(extent.height),0,1},clip);
                    for(const auto weather:weather_line_ranges[i])
                        weather_line_renderers[weather]->record(command,
                            {0,0,float(extent.width),float(extent.height),0,1},clip);
                }
                if(!weather_draw_ranges[i].empty() || !weather_line_ranges[i].empty() || !weather_plate_ranges[i].empty()) {
                    {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    {push_ordinary(model_uniform);}
                }
                if(lens_queries && !v.lens_queries.empty()) {
                    lens_queries->record(command,v.lens_queries,extent,clip);
                    {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    {push_ordinary(model_uniform);}
                }
                source_transparency_active=v.foreground_transparent.has_value();
                if(!v.foreground.empty()) {
                    if(scope_render && v.scope) {
                        scope_render->record(unsigned(i),command,images[index],framebuffers[index]);
                        {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    }
                    first_person_draw=bool(v.scope);
                    auto foreground_uniform=model_uniform;
                    foreground_uniform.matrix=foreground_matrix;
                    foreground_uniform.position.w=2;
                    if(v.atmosphere) {
                        // 4D640 draw flag 0x800 selects 12D50's 0.15
                        // projection/W-depth range. World depth survives FP.
                        foreground_uniform.matrix*=.15f;
                        foreground_uniform.eye.w=.15f;
                    }
                    {push_ordinary(foreground_uniform);}
                    if(accumulation_pass) {
                        vkCmdEndRenderPass(command);
                        auto target=render;target.renderPass=retain_world_history?foreground_accumulation_pass:accumulation_pass;
                        target.framebuffer=accumulation_framebuffer;target.renderArea=clip;
                        std::array<VkClearValue,2> target_clear{};target_clear[1].depthStencil={1,0};
                        target.pClearValues=target_clear.data();
                        if(retain_world_history) {target.clearValueCount=0;target.pClearValues=nullptr;}
                        {vkCmdBeginRenderPass(command,&target,VK_SUBPASS_CONTENTS_INLINE);capture_target(target);}
                        base_dynamic(view_foreground[i]);vkCmdEndRenderPass(command);
                        auto resumed=render;resumed.renderPass=continuation_pass;
                        resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                        {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
                    }
                    if(!v.atmosphere)vkCmdClearAttachments(command,1,&depth_clear,1,&area);
                    if(path_tracing_enabled && v.full_surface)
                        record_path_visibility(i+1,view_foreground[i],debug_buffer,{},debug_buffer,model_view,clip);
                    draw_camouflage(view_foreground[i],true);
                    draw_dynamic(view_foreground[i]);draw_environment(view_foreground[i]);
                    draw_overlays(view_foreground[i],false,debug_buffer,true);
                    if(motion)
                        blur_objects(motion->foreground.update_foreground(object_motion_frame,reset_motion,v,motion_kernels),
                            foreground_uniform,true);
                    first_person_draw=false;
                }
                if(path_tracing_enabled && v.full_surface)
                    path_tracing_state->renderers[i+1]->disable_visibility();
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
                if(!v.foreground_transparent && particle_range.foreground_count)
                    {capture_unknown();record_particles({0,0,float(extent.width),float(extent.height),0,1},clip,
                        particle_range.foreground,particle_range.foreground_count);}
                {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
#endif
                if(v.foreground_transparent)draw_transparent(1);
                if(v.atmosphere && bsp_postprocess) {
                    // 2C2F8 submits alpha-only layer 17 after FP; 2C322
                    // consumes that mask in 13870 before the authored HUD.
                    // 44360 sets 492294 only when this view's collected layer
                    // mask contains layer 17. It then clears target alpha, so
                    // the mask holds these passes alone, and 214D0 carries
                    // that mask through the filter chain into the composite.
                    static const bool no_bloom_mask=[]{const auto* value=std::getenv("HALO2_REFERENCE_NO_BLOOM_MASK");return value && *value;}();
                    bool bloom_mask=false;
                    if(!no_bloom_mask)for(const auto &draw:view_draws[i]) {
                        if(!draw_visible(draw))continue;
                        for(const auto material:world_bloom[draw.material])if(layer_enabled(material)) {bloom_mask=true;break;}
                        if(bloom_mask)break;
                    }
                    if(bloom_mask) {
                        bsp_postprocess->record_bloom_mask_clear(i,post_target);
                        capture_unknown();
                        {set_temporal_viewport(model_view);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
                    }
                    {push_ordinary(model_uniform);}
                    vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
                    for(const auto &draw:view_draws[i])if(draw_visible(draw))for(const auto material:world_bloom[draw.material]) {
                        if(!layer_enabled(material))continue;
                        material_pipeline(material,&draw);
                        bind_material(draw,material);
                        bind_draw_vertices(draw,debug_buffer);
                        draw_material_geometry(draw);
                    }
                    bsp_postprocess->record_bloom(i,post_target,bloom_mask);
                }
                //2BCB0/2C302 ->13850/13B5E: final flares follow foreground
                // and the original screen-effect/bloom phase, before the HUD.
                if(lens_reflections && !v.lens_draws.empty())
                    lens_reflections->record(command,v.lens_draws,lens_first.at(i),extent,clip);
                // A campaign world is submitted through ModelView. Apply its
                // fade/bars after the completed world and before its HUD;
                // drawing them on the earlier root target gets overwritten.
                if(retain_world_history)draw_screen_effects();
                if(temporal_upscaler) {
                    vkCmdEndRenderPass(command);
                    TemporalView temporal;temporal.matrix=model_matrix;temporal.rectangle=clip;temporal.w_depth=v.atmosphere && source_depth_mode==2;
                    const auto planes=v.projection_clip_planes.value_or(v.atmosphere?Vec2{.015625f,1024.f}:Vec2{.05f,10000.f});
                    temporal.near_plane=planes.x;temporal.far_plane=planes.y;
                    temporal.vertical_fov=camera_vertical_field_of_view(v.camera,model_view.width/model_view.height);
                    TemporalGeometry temporal_world,temporal_foreground;
                    temporal_world.append(v.vertices,v.deferred_skins);
                    for(const auto& object:v.objects)temporal_world.append(object.vertices,object.deferred_skins);
                    temporal_foreground.append(v.foreground,v.deferred_foreground_skins);
                    temporal.vertices=temporal_world.vertices;temporal.identities=temporal_world.identities;
                    temporal.foreground=temporal_foreground.vertices;temporal.foreground_identities=temporal_foreground.identities;
                    temporal.foreground_matrix=foreground_matrix;
                    temporal_upscaler->view(command,unsigned(i)+1,temporal);
                    auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                    vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);
                }
                material_bank_offset=0;
                source_policy=nullptr;
                source_transparency_active=false;
                visibility_bank=nullptr;visible_clusters.clear();
                bsp_admission=nullptr;
                {vkCmdSetViewport(command,0,1,&ui_view);capture_viewport(ui_view);}
                vkCmdSetScissor(command,0,1,v.full_surface?&clip:&ui_clip);
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,ui_pipeline);
                vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
            };
            auto draw_backdrop = [&](unsigned channel) {
                const auto &backdrop=backdrops[channel];
                const auto &popup=popups[channel];
                if(!can_capture)throw FormatError("popup blur requires a readable color target");
                vkCmdSetViewport(command,0,1,backdrop.widescreen_background?&wide_ui_view:&ui_view);
                vkCmdSetScissor(command,0,1,backdrop.widescreen_background?&wide_ui_clip:&ui_clip);
                // 234F8C tints the completed lower channels BEFORE 235756
                // samples them. Byte packing is part of the original path.
                const auto tint=frontend_popup_tint(backdrop.fade,backdrop.tint);
                const std::array<float,8> color{float((tint>>16)&255)/255.f,
                    float((tint>>8)&255)/255.f,float(tint&255)/255.f,float(tint>>24)/255.f,
                    float(extent.width),float(extent.height),0,0};
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,popup_tint_pipeline);
                vkCmdPushConstants(command,overlay_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(color),color.data());
                vkCmdDraw(command,3,1,0,0);
                for(unsigned i=0;i<popup.passes;++i) {
                    copy_scene_for_post(index);
                    auto filtered=render;filtered.renderPass=fog_pass;filtered.framebuffer=fog_framebuffers[index];
                    filtered.clearValueCount=0;filtered.pClearValues=nullptr;
                    {vkCmdBeginRenderPass(command,&filtered,VK_SUBPASS_CONTENTS_INLINE);capture_target(filtered);}
                    vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,postprocess_pipelines[7+channel*4+i]);
                    vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,bloom_layout,0,1,&bloom_descriptors[7+channel*4+i],0,nullptr);
                    vkCmdDraw(command,3,1,0,0);vkCmdEndRenderPass(command);
                    auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                    {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
                }
                {vkCmdSetViewport(command,0,1,&ui_view);capture_viewport(ui_view);}{vkCmdSetScissor(command,0,1,&ui_clip);capture_scissor(ui_clip);}
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,ui_pipeline);
                vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
            };
            if(temporal_upscaler) {
                // Full-surface game views occupy independent split-screen
                // cells. Finish all 3D cells before their native-resolution HUDs.
                // Interface model widgets take the native frontend path instead.
                for(std::size_t i=0;i<views.size();++i)draw_view(i);
                vkCmdEndRenderPass(command);
                temporal_upscaler->present(command,images[index],this->views[index],native_ui_images[index],scene_layout);
                swap_native_ui_targets();native_ui_active=native_ui_recorded=true;
                VkImageMemoryBarrier ready{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};ready.image=images[index];
                ready.srcQueueFamilyIndex=ready.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
                ready.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;ready.newLayout=scene_layout;
                ready.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
                ready.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                ready.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
                vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                    0,0,nullptr,0,nullptr,1,&ready);
                render.renderPass=native_ui_pass;render.framebuffer=framebuffers[index];render.renderArea={{0,0},extent};
                vkCmdBeginRenderPass(command,&render,VK_SUBPASS_CONTENTS_INLINE);capture_target(render);
                configure_ui();draw_reticle();
                vkCmdSetViewport(command,0,1,&ui_view);vkCmdSetScissor(command,0,1,&ui_clip);
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,ui_pipeline);
                vkCmdBindVertexBuffers(command,0,1,&debug_buffer,&offset);
            }
            // Keep model viewports, channel backdrops and alpha-composited
            // widgets in authored order. Foreground popup views at the same
            // boundary are submitted after their lower channels are blurred.
            std::size_t next_view=0;
            unsigned next_backdrop=0;
            //2B9F0 calls1977AB (HUD), then40880 (flash), then external UI.
            // Explicit boundaries keep the flash before pause backdrops and
            // preserve each split-screen cell's own completed HUD interval.
            struct FlashEvent {std::size_t boundary,view;};
            std::vector<FlashEvent> flashes;
            if(effects.flash.intensity>0)flashes.push_back({effects.flash_after_ui_vertex.value_or(ui.size()),views.size()});
            for(std::size_t i=0;i<views.size();++i)if(views[i].screen_flash.intensity>0)
                flashes.push_back({views[i].screen_flash_after_ui_vertex.value_or(ui.size()),i});
            std::stable_sort(flashes.begin(),flashes.end(),[](const auto &a,const auto &b){return a.boundary<b.boundary;});
            for(const auto &event:flashes)if(event.boundary>ui.size() || event.boundary%3 ||
                (event.view<views.size() && event.boundary<views[event.view].before_ui_vertex))
                throw FormatError("Invalid player screen flash HUD boundary");
            std::size_t next_flash=0;
            const auto flush_flashes=[&](std::size_t first) {
                while(next_flash<flashes.size() && flashes[next_flash].boundary==first) {
                    const auto &event=flashes[next_flash];
                    if(event.view<views.size() && event.view>=next_view)break;
                    if(event.view==views.size() && next_view<views.size() && views[next_view].before_ui_vertex==first)break;
                    ++next_flash;
                    if(event.view==views.size()) {
                        const VkViewport full{0,0,float(extent.width),float(extent.height),0,1};
                        draw_player_flash(effects.flash,full,{{0,0},extent});
                    } else {
                        const auto &v=views[event.view];
                        const auto r=model_viewport(v,extent);
                        const VkViewport viewport{r.left,r.top,r.width,r.height,0,1};
                        const int left=std::max(0,int(r.left)),top=std::max(0,int(r.top));
                        const int right=std::min(int(extent.width),int(r.left+r.width)),bottom=std::min(int(extent.height),int(r.top+r.height));
                        if(right>left && bottom>top)draw_player_flash(v.screen_flash,viewport,
                            {{left,top},{unsigned(right-left),unsigned(bottom-top)}});
                    }
                }
            };
            for (std::size_t first = 0; first < ui.size() || next_view<views.size() || next_backdrop<backdrops.size() || next_flash<flashes.size();) {
                flush_flashes(first);
                while(next_backdrop<backdrops.size() && first==backdrops[next_backdrop].before_vertex)
                    draw_backdrop(next_backdrop++);
                while(next_view<views.size() && views[next_view].before_ui_vertex==first) {
                    if(!native_ui_recorded) {
                        draw_view(next_view);
                        if(camera_scene && next_view==0 && texture_camera->source->copy_target()) {
                            const auto target=*texture_camera->source->copy_target();const auto slot=target==18?0u:1u;
                            if(!texture_camera_copies[slot] || texture_camera->source->targets().selected()!=target)
                                throw FormatError("Texture camera copy lost its actual selected native allocation");
                            vkCmdEndRenderPass(command);
                            if(!weather_submission.fence_reset) {
                                check(vkResetFences(device,1,&fence),"reset texture-camera frame fence");weather_submission.fence_reset=true;
                            }
                            const auto image=texture_camera_copies[slot]->record({device,command,images[index],format,extent,
                                VK_IMAGE_USAGE_TRANSFER_SRC_BIT,scene_layout,VK_SAMPLE_COUNT_1_BIT,1,1,queue_family,fence,true,true});
                            if(!texture_camera_pending[slot])texture_camera_before_produced[slot]=texture_camera_produced[slot];
                            texture_camera_pending[slot]=texture_camera_produced[slot]=true;
                            observe_texture_camera_image(image);
                            if(texture_camera->copied)texture_camera->copied(target,
                                observed_handle(image.image),observed_handle(image.view));
                            auto resumed=render;resumed.renderPass=continuation_pass;resumed.clearValueCount=0;resumed.pClearValues=nullptr;
                            vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);
                        }
                    }
                    ++next_view;
                }
                flush_flashes(first);
                if(first==ui.size())break;
                const auto material = ui[first].material;
                const auto hud_blend=material<hud_materials.size()?hud_materials[material]:0;
                const bool full_surface_ui=material<ui_full_surfaces.size() && ui_full_surfaces[material];
                const bool wide_background=material<ui_widescreen_backgrounds.size() && ui_widescreen_backgrounds[material];
                const bool centered_emblem=material<ui_emblem_materials.size() && ui_emblem_materials[material];
                const bool full_surface=ui_full_surface_bounds||(hud_blend&&!centered_emblem)||full_surface_ui;
                const auto frame_edge=ui_frame_extensions.at(material);
                VkViewport edge_view=ui_view;
                if(frame_edge==UiFrameExtension::Left) {
                    edge_view.x=0;edge_view.width=ui_canvas.left;
                } else if(frame_edge==UiFrameExtension::Right) {
                    edge_view.x=ui_canvas.left+ui_canvas.width;
                    edge_view.width=std::max(0.f,float(extent.width)-edge_view.x);
                }
                auto end = first + 1;
                auto boundary=next_view<views.size()?views[next_view].before_ui_vertex:ui.size();
                if(next_backdrop<backdrops.size())boundary=std::min(boundary,backdrops[next_backdrop].before_vertex);
                if(next_flash<flashes.size())boundary=std::min(boundary,flashes[next_flash].boundary);
                while (end < boundary && ui[end].material == material) ++end;
                if(frame_edge!=UiFrameExtension::None && edge_view.width<=0) {first=end;continue;}
                const VkRect2D edge_clip{{frame_edge==UiFrameExtension::Left?0:canvas_right,canvas_top},
                    {frame_edge==UiFrameExtension::Left?unsigned(canvas_left):extent.width-unsigned(canvas_right),
                     unsigned(canvas_bottom-canvas_top)}};
                vkCmdSetViewport(command,0,1,frame_edge!=UiFrameExtension::None?&edge_view:
                    full_surface?&hud_view:wide_background?&wide_ui_view:&ui_view);
                const VkRect2D full_ui_clip{{0,0},extent};
                vkCmdSetScissor(command,0,1,frame_edge!=UiFrameExtension::None?&edge_clip:
                    full_surface?&full_ui_clip:wide_background?&wide_ui_clip:&ui_clip);
                if(const auto& loading=vista_loading_materials.at(material)) {
                    struct LoadingPush { ShaderVector constant0;Vec2 clip_offset;std::uint32_t program,reserved; };
                    static_assert(sizeof(LoadingPush)==32);
                    const LoadingPush push{loading->constant0,{},loading->shader,0};
                    auto loading_view=hud_view;
                    loading_view.x=loading->raster_offset_pixels.x;loading_view.y=loading->raster_offset_pixels.y;
                    {vkCmdSetViewport(command,0,1,&loading_view);capture_viewport(loading_view);}
                    vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,vista_loading_pipelines.at(unsigned(loading->blend)));
                    vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,vista_loading_layout,0,1,
                        &textures[material].descriptor,1,&material_bank_offset);
                    vkCmdPushConstants(command,vista_loading_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(push),&push);
                    vkCmdDraw(command,static_cast<std::uint32_t>(end-first),1,ui_first+static_cast<std::uint32_t>(first),0);
                    first=end;continue;
                }
                // Only the native horizontal extension needs this local
                // sampling limit. The authored quad/UVs and4:3 route stay
                // untouched, including all interior texel footprints.
                if(ui_frame_widths.at(material) && menu_canvas.left>0) {
                    if((end-first)%6)throw FormatError("frame center is not an authored quad stream");
                    vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,
                        next_backdrop<backdrops.size()?ui_frame_backdrop_pipeline:ui_frame_pipeline);
                    vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,ui_frame_layout,0,1,
                        &textures[material].descriptor,1,&material_bank_offset);
                    for(auto quad=first;quad<end;quad+=6) {
                        const auto &a=ui[quad],&b=ui[quad+1];
                        const auto bounds=frontend_frame_sampling(a.position.x,b.position.x-a.position.x,
                            a.uv.x,b.uv.x,ui_frame_widths[material]);
                        const ShaderVector sampling{bounds.left_u.value_or(0),bounds.right_u.value_or(0),
                            float(bounds.left_u.has_value()),float(bounds.right_u.has_value())};
                        vkCmdPushConstants(command,ui_frame_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(sampling),sampling.data());
                        vkCmdDraw(command,6,1,ui_first+static_cast<std::uint32_t>(quad),0);
                    }
                    first=end;continue;
                }
                vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,hud_blend?hud_pipelines.at(
                    native_fragment_kernel_path("hud",material_uniforms.at(material).program)).at(hud_blend):
                    next_backdrop<backdrops.size()?ui_backdrop_pipeline:ui_pipeline);
                vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,&textures[material].descriptor,1,&material_bank_offset);
                vkCmdDraw(command,static_cast<std::uint32_t>(end-first),1,ui_first+static_cast<std::uint32_t>(first),0);
                first = end;
            }
        }
        // Original2B5B0/13B70 follows every completed view and its UI. The
        // retained full-frame crossfade precedes native display transforms.
        if(cinematic_crossfade)
            campaign_capture_completed=cinematic_crossfade->record({command,images[index],extent,scene_layout,
                fog_pass,continuation_pass,fog_framebuffers[index],framebuffers[index]});
        if(display_correction) {
            copy_scene_for_post(index);
            auto filtered=render;filtered.renderPass=fog_pass;filtered.framebuffer=fog_framebuffers[index];
            filtered.clearValueCount=0;filtered.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&filtered,VK_SUBPASS_CONTENTS_INLINE);capture_target(filtered);}
            const VkViewport full{0,0,float(extent.width),float(extent.height),0,1};
            const VkRect2D clip{{0,0},extent};
            {vkCmdSetViewport(command,0,1,&full);capture_viewport(full);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,display_pipeline);
            vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,display_layout,0,1,&bloom_descriptors[6],0,nullptr);
            // Original PC663D0E/663E28 scalar outputs; the composition is a native display adapter.
            constexpr float brightness[]{-.15f,-.10f,-.05f,0,.05f,.10f,.15f,.20f,.25f,.30f};
            constexpr float gamma[]{1.f,.833333313f,.769230783f,.714285731f,.625f,.555555582f,
                .5f,.454545438f,.416666657f,.384615391f,.357142866f};
            const std::array<float,4> values{brightness[display.brightness],gamma[display.gamma],0,0};
            vkCmdPushConstants(command,display_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(values),values.data());
            vkCmdDraw(command,3,1,0,0);vkCmdEndRenderPass(command);
            auto resumed=render;resumed.renderPass=continuation_pass;
            resumed.clearValueCount=0;resumed.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
        }
        if(crt_enabled) {
            // Phase-Distorter's direct-scene path filters the completed image
            // on the GPU, before presentation, without quantizing scene positions.
            copy_scene_for_post(index);
            auto filtered=render;filtered.renderPass=fog_pass;filtered.framebuffer=fog_framebuffers[index];
            filtered.clearValueCount=0;filtered.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&filtered,VK_SUBPASS_CONTENTS_INLINE);capture_target(filtered);}
            const VkViewport full{0,0,float(extent.width),float(extent.height),0,1};
            const VkRect2D clip{{0,0},extent};
            {vkCmdSetViewport(command,0,1,&full);capture_viewport(full);}{vkCmdSetScissor(command,0,1,&clip);capture_scissor(clip);}
            vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,crt_pipeline);
            vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,crt_layout,0,1,&bloom_descriptors[6],0,nullptr);
            // Halo's source canvas has 480 rows; widen its logical raster with
            // the output aspect, keeping the same beam density on resize.
            const std::array<float,4> sizes{480.f*float(extent.width)/float(extent.height),480.f,
                float(extent.width),float(extent.height)};
            vkCmdPushConstants(command,crt_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(sizes),sizes.data());
            vkCmdDraw(command,3,1,0,0);vkCmdEndRenderPass(command);
            auto resumed=render;resumed.renderPass=continuation_pass;
            resumed.clearValueCount=0;resumed.pClearValues=nullptr;
            {vkCmdBeginRenderPass(command,&resumed,VK_SUBPASS_CONTENTS_INLINE);capture_target(resumed);}
        }
        if (display.framerate_counter)
            framerate_counter.draw(command, extent);
        vkCmdEndRenderPass(command);
        VkImage native_composite=VK_NULL_HANDLE;
        if(native_ui_active) {
            native_composite=images[index];swap_native_ui_targets();native_ui_active=false;
        }
        if(depth_capture) {
            VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            barrier.srcAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
            barrier.oldLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            barrier.image=depth;
            barrier.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,0,1,0,1};
            constexpr auto depth_stages=VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            vkCmdPipelineBarrier(command,depth_stages,VK_PIPELINE_STAGE_TRANSFER_BIT,
                0,0,nullptr,0,nullptr,1,&barrier);
            VkBufferImageCopy copies[2]{};
            copies[0].imageSubresource={VK_IMAGE_ASPECT_DEPTH_BIT,0,0,1};
            copies[1].bufferOffset=depth_capture_size;
            copies[1].imageSubresource={VK_IMAGE_ASPECT_STENCIL_BIT,0,0,1};
            for(auto &copy:copies)copy.imageExtent={extent.width,extent.height,1};
            vkCmdCopyImageToBuffer(command,depth,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,depth_capture,2,copies);
            barrier.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
            barrier.dstAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.newLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,depth_stages,
                0,0,nullptr,0,nullptr,1,&barrier);
            VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
            host.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
            host.srcQueueFamilyIndex=host.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            host.buffer=depth_capture;host.size=VK_WHOLE_SIZE;
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                0,0,nullptr,1,&host,0,nullptr);
        }
        if(capture_internal_color && (native_composite || native_ui_active || temporal_upscaler))
            throw FormatError("Internal RGB diagnostic cannot label a separate native-UI/upscaled composite");
        if(gpu_timings)gpu_timings->mark(command,2);
        const auto presentation_layout=present_color(index,presentation_index,native_composite);
        if (capture) {
            VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            // present_color reads/blits this internal image without changing
            // its pixels. Its complete pre-downsample RGB remains available
            // in TRANSFER_SRC layout; normal screenshots select the surface.
            const auto capture_image=capture_internal_color?images[index]:presentation_images[presentation_index];
            barrier.srcAccessMask = capture_internal_color?VK_ACCESS_TRANSFER_READ_BIT:
                scene_targets.empty()?VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT:VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
            barrier.oldLayout = capture_internal_color?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:presentation_layout;
            barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = capture_image;
            barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
            VkBufferImageCopy copy{};
            copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            copy.imageExtent = {capture_extent.width, capture_extent.height, 1};
            vkCmdCopyImageToBuffer(command, capture_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, capture, 1, &copy);
            if(!capture_internal_color) {
                barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
                barrier.dstAccessMask = 0;
                barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
                vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
            }
            VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
            host.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
            host.srcQueueFamilyIndex = host.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            host.buffer = capture;
            host.size = VK_WHOLE_SIZE;
            vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 0, nullptr, 1, &host, 0, nullptr);
            if(path_tracing_capture)for(const auto& renderer:path_tracing_state->renderers)
                if(renderer)renderer->record_temporal_stats(command);
        }
        if((!capture || capture_internal_color) && presentation_layout!=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
            VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            barrier.srcAccessMask=scene_targets.empty()?VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT:VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.oldLayout=presentation_layout;barrier.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            barrier.image=presentation_images[presentation_index];barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                0,0,nullptr,0,nullptr,1,&barrier);
        }
        if(gpu_timings)gpu_timings->mark(command,3);
        check(vkEndCommandBuffer(command), "end commands");
        measure(frame_timing.commands_ms);
        if(!weather_submission.fence_reset) {
            check(vkResetFences(device, 1, &fence), "reset frame fence");
            weather_submission.fence_reset=true;
        }
        const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &acquired;
        submit.pWaitDstStageMask = &wait_stage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &command;
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &present_ready[presentation_index];
        // Readbacks, query ownership and diagnostic work must complete
        // in the original order. Only a sealed local frame can hand off
        // its queue, with no other queue users until finish_presentation.
        const bool overlap_display=display_ready && !capture;
        check(vkQueueSubmit(queue, 1, &submit, fence), "submit frame");
        if(stage_skin) {
            staging_pending=false;
            overwritten_skin.dirty.reset();
            for(const auto& region:skin_plan.destinations())
                overwritten_skin.changed(region.first,region.end-region.first);
        }
        if(gpu_timings)gpu_timings->submitted(gpu_timing_serial++,extent.width,extent.height,views.size());
        ++texture_camera_submit_serial;
        last_submitted_color=index;if(source_double_buffer){source_color_written[index]=true;++source_frames_submitted;}
        weather_submission.submitted=true;
        if(lens_queries)lens_queries->submitted();
        measure(frame_timing.submit_ms);
        const detail::PresentImage submitted_image{queue,present_ready[presentation_index],swapchain,presentation_index};
        if(overlap_display) {
            // The queue is idle on the CPU until the next explicit use.
            // Keep its image index and wait semaphore alive in the worker.
            if(measure_frames)present_started=timing_phase;
            count_present=display.framerate_counter;
            presenter->submit(submitted_image);
            presenting=true;
            ++asynchronous_presents;
        } else {
            const auto presented=submitted_image.send(&vkQueuePresentKHR);
            if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) dirty = true;
            else check(presented, "present frame");
            if (display.framerate_counter && (presented == VK_SUCCESS || presented == VK_SUBOPTIMAL_KHR))
                framerate_counter.presented();
            if(haze_trace_path) {
                std::ofstream submission(*haze_trace_path/"submission.tsv");
                submission<<"submitted\t1\npresent_result\t"<<int(presented)<<'\n';
                if(!submission)throw FormatError("cannot write live title haze submission trace");
            }
        }
        // For asynchronous frames the actual return time replaces this
        // handoff cost in finish_presentation before the row is published.
        measure(frame_timing.present_ms);
        if(!verified_skin_vertices.empty() || !verified_ui_vertices.empty() ||
           (verify_frame && vertex_count())) {
            check(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"wait GPU model skin verification");
            void *mapped{};check(vkMapMemory(device,debug_memory,0,vertex_count()*sizeof(Vertex),0,&mapped),"map completed GPU model skins");
            struct ReadMapping {VkDevice device;VkDeviceMemory memory;~ReadMapping(){vkUnmapMemory(device,memory);}} read_mapping{device,debug_memory};
            // Copy a bounded block before inspecting individual bytes. Direct
            // PCI reads inside a fingerprint loop can stall even split views
            // that took the non-staged upload path.
            std::vector<Vertex> readback(std::min<std::size_t>(vertex_count(),4096));
            std::size_t begin=vertex_count(),end=begin;
            const auto actual=[&](std::size_t index) {
                if(index<begin || index>=end) {
                    if(index>=vertex_count())throw FormatError("verification exceeds completed vertex buffer");
                    begin=index;
                    end=begin+std::min(readback.size(),vertex_count()-begin);
                    std::memcpy(readback.data(),static_cast<const Vertex*>(mapped)+begin,(end-begin)*sizeof(Vertex));
                }
                return readback.data()+(index-begin);
            };
            for(const auto &[destination,expected]:verified_skin_vertices)
                if(std::memcmp(actual(destination),expected.data(),sizeof(Vertex)))
                    throw FormatError("ordinary GPU skin differs from complete original CPU vertex bytes at destination "+std::to_string(destination));
            for(std::size_t i=0;i<verified_ui_vertices.size();++i)
                if(std::memcmp(actual(ui_first+i),&verified_ui_vertices[i],sizeof(Vertex)))
                    throw FormatError("GPU execution changed an unskinned UI vertex at destination "+std::to_string(ui_first+i));
            if(verify_frame) {
                // Read the same completed buffer bound for ordinary draws.
                // Only actual deferred-skin destinations can differ from the
                // independently rebuilt staging bank; CPU-skinned bodies are
                // checked byte-for-byte even across frames sharing one tick.
                std::vector<bool> deferred(dynamic.size());
                for(const auto& record:skin_plan.records()) {
                    if(record.destination>=deferred.size())
                        throw FormatError("completed frame skin destination escapes its actual staging bank");
                    deferred[record.destination]=true;
                }
                std::size_t verified{},excluded{};
                std::uint64_t fingerprint=14695981039346656037ull;
                for(std::size_t i=0;i<dynamic.size();++i) {
                    if(deferred[i]) {++excluded;continue;}
                    if(std::memcmp(actual(i),&dynamic[i],sizeof(Vertex)))
                        throw FormatError("completed GPU frame upload differs from current unskinned staging bytes at destination "+std::to_string(i));
                    for(const auto byte:std::as_bytes(std::span{actual(i),1}))
                        fingerprint=(fingerprint^std::to_integer<unsigned char>(byte))*1099511628211ull;
                    ++verified;
                }
                std::cout<<"Verified completed frame upload: vertices="<<dynamic.size()
                    <<" deferred="<<excluded<<" verified="<<verified<<" fnv1a="<<fingerprint<<'\n';
            }
            frame_timing.model_skin_gpu_verified_vertices=verified_skin_vertices.size();
        }
        if(frame_timing.model_skin_gpu_jobs && std::any_of(views.begin(),views.end(),
            [](const auto &view){return bool(view.model_skin_gpu_owner_observer);})) {
            // The source mapping counts exactly the records appended to the
            // compute plan, including repeated material/view copies. A CPU
            // fallback never reaches this actual-GPU submission witness.
            const bool verified=!skin_plan.records().empty() &&
                frame_timing.model_skin_gpu_verified_vertices==skin_plan.records().size();
            skin_plan.observe_mapped_owners([&](unsigned index,const ModelSkinGeometry &geometry,
                std::size_t vertices,std::size_t weighted) {
                if(index>=views.size())throw FormatError("GPU skin owner escaped its submitting view");
                const auto &observe=views[index].model_skin_gpu_owner_observer;
                if(observe)observe({geometry.owner,geometry.definition,geometry.render_model,geometry.lod,
                    vertices,weighted,verified?vertices:0,geometry.post_identity_placement});
            });
        }
        if (capture) {
            check(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX), "wait screenshot");
            void* mapped;
            check(vkMapMemory(device, capture_memory, 0, capture_size, 0, &mapped), "map screenshot");
            struct Mapping { VkDevice d; VkDeviceMemory m; ~Mapping() { vkUnmapMemory(d, m); } } mapping{device, capture_memory};
            if (!screenshot.parent_path().empty()) std::filesystem::create_directories(screenshot.parent_path());
            std::ofstream file(screenshot, std::ios::binary);
            if (!file) throw std::runtime_error("cannot write screenshot " + screenshot.string());
            file << "P6\n" << capture_extent.width << ' ' << capture_extent.height << "\n255\n";
            const auto pixels = static_cast<const unsigned char*>(mapped);
            const bool bgra = format == VK_FORMAT_B8G8R8A8_SRGB || format == VK_FORMAT_B8G8R8A8_UNORM;
            const auto pixel_count=std::size_t(capture_extent.width)*capture_extent.height;
            std::vector<char> rgb(pixel_count*3);
            for (std::size_t i = 0; i < pixel_count; ++i) {
                rgb[i*3]=char(pixels[i*4+(bgra?2:0)]);
                rgb[i*3+1]=char(pixels[i*4+1]);
                rgb[i*3+2]=char(pixels[i*4+(bgra?0:2)]);
            }
            file.write(rgb.data(),std::streamsize(rgb.size()));
            file.flush();
            if (!file) throw std::runtime_error("failed writing screenshot");
            std::cout << (capture_internal_color?"Captured internal RGB ":"Captured ") << screenshot.string()
                << " (" << capture_extent.width << 'x' << capture_extent.height << ')';
            if(capture_internal_color)std::cout<<" format="<<unsigned(format)<<" rgb_bytes="<<rgb.size();
            std::cout<<'\n';
            std::cout<<"Temporal Upscaling frame: {\"completed\":true,\"enabled\":"
                <<(temporal_upscaler?"true":"false")<<",\"method\":"<<unsigned(active_upscaler)
                <<",\"quality\":"<<unsigned(active_upscaling_quality)
                <<",\"frames\":"<<(temporal_upscaler?temporal_upscaler->frames():0)
                <<",\"input_width\":"<<extent.width<<",\"input_height\":"<<extent.height
                <<",\"output_width\":"<<presentation_extent.width
                <<",\"output_height\":"<<presentation_extent.height<<"}\n";
            if(depth_capture) {
                void *depth_mapped;
                check(vkMapMemory(device,depth_capture_memory,0,depth_capture_size+stencil_capture_size,0,&depth_mapped),
                    "map original integer-depth diagnostic");
                Mapping depth_mapping{device,depth_capture_memory};
                const auto *bytes=static_cast<const char *>(depth_mapped);
                const auto write=[&](const char *suffix,const char *data,VkDeviceSize size) {
                    std::ofstream output(screenshot.string()+suffix,std::ios::binary);
                    if(!output || !output.write(data,std::streamsize(size)))
                        throw std::runtime_error("failed writing integer-depth diagnostic");
                };
                // Vulkan aspect-copy layout: one low24 DWORD per depth texel,
                // one byte per stencil texel. No original-word reinterpretation.
                write(".depth-d24-low24.bin",bytes,depth_capture_size);
                write(".stencil-u8.bin",bytes+depth_capture_size,stencil_capture_size);
                std::cout<<"Captured D24S8 depth/stencil aspects ("<<extent.width<<'x'<<extent.height<<")\n";
            }
            if(hologram_depth_diagnostic && hologram_depth_case) {
                hologram_depth_report<<"],\"completed_frame\":true,\"scope\":\"CPU upload inputs and exact fixed native position prefix; actual GPU depth is the separately completed D24 aspect capture\"}\n";
                std::ofstream output(screenshot.string()+".hologram-depth.json");
                if(!output || !(output<<hologram_depth_report.str()))
                    throw FormatError("Failed writing bounded completed hologram depth inputs");
            }
            if(path_tracing_capture) {
                // This receipt follows successful submission, the actual frame
                // fence, readback and image write. Selecting a mode alone does
                // not increment its submitted RT geometry counters.
                std::uint64_t count{},draws{},vertices{},triangles{},lights{},emitters{},gpu_bytes{};
                Vec3 source_environment{};
                std::ostringstream per_view;
                for(std::size_t slot=0;slot<path_tracing_capture->size();++slot) {
                    const auto& rt=path_tracing_state->renderers[slot];
                    const auto& scene=path_tracing_state->scenes[slot];
                    if(!rt || !scene)continue;
                    const auto environment=slot && slot<=views.size()?views[slot-1].path_tracing_environment:Vec3{};
                    source_environment.x=std::max(source_environment.x,environment.x);
                    source_environment.y=std::max(source_environment.y,environment.y);
                    source_environment.z=std::max(source_environment.z,environment.z);
                    const auto& captured=(*path_tracing_capture)[slot];
                    const auto history=rt->temporal_stats();
                    if(count++)per_view<<',';
                    per_view<<"{\"slot\":"<<slot<<",\"opaque_draws\":"<<captured.draws
                        <<",\"vertices\":"<<captured.vertices<<",\"triangles\":"<<scene->triangles.size()
                        <<",\"native_player_occluder_vertices\":"<<captured.native_player_occluder_vertices
                        <<",\"native_player_occluder_triangles\":"<<captured.native_player_occluder_triangles
                        <<",\"native_body_occluder_triangles\":"<<captured.native_body_occluder_triangles
                        <<",\"native_body_roots\":[";
                    for(unsigned n=0;n<captured.native_body_roots.size();++n) {
                        if(n)per_view<<',';const auto& body=captured.native_body_roots[n];
                        per_view<<"{\"owner\":"<<body.root<<",\"definition\":"<<body.definition
                            <<",\"render_model\":"<<body.render_model<<",\"source_tick\":"<<body.source_tick
                            <<",\"lod\":"<<body.lod<<",\"triangles\":"<<body.triangles
                            <<",\"eligible_triangles\":"<<body.eligible_triangles<<'}';
                    }
                    per_view<<']'
                        <<",\"lights\":"<<scene->lights.size()<<",\"downlights\":"<<scene->uploaded_downlights
                        <<",\"exterior_window_triangles\":"<<scene->exterior_windows
                        <<",\"window_gi\":"<<scene->uniform(environment).transport[3]
                        <<",\"emissive_triangles\":"<<scene->emissive_count
                        <<",\"sky_capture_draws\":"<<captured.sky_draws<<",\"sky_capture_vertices\":"<<captured.sky_vertices
                        <<",\"environment_side\":64,\"environment_faces\":6"
                        <<",\"frame_serial\":"<<history.frame_serial
                        <<",\"history_world_cells\":"<<history.banks[0].sampled_cells
                        <<",\"history_world_valid\":"<<history.banks[0].sampled_valid_count
                        <<",\"history_world_max\":"<<history.banks[0].maximum_count
                        <<",\"history_world_mean\":"<<history.banks[0].mean_count
                        <<",\"history_foreground_cells\":"<<history.banks[1].sampled_cells
                        <<",\"history_foreground_valid\":"<<history.banks[1].sampled_valid_count
                        <<",\"history_foreground_max\":"<<history.banks[1].maximum_count
                        <<",\"history_foreground_mean\":"<<history.banks[1].mean_count
                        <<",\"source_environment\":["<<environment.x<<','<<environment.y<<','<<environment.z<<"]}";
                    draws+=captured.draws;vertices+=captured.vertices;triangles+=scene->triangles.size();
                    lights+=scene->lights.size();emitters+=scene->emissive_count;gpu_bytes+=rt->allocated_bytes();
                    if(const auto& aliases=path_tracing_state->sky_storage[slot])gpu_bytes+=aliases->allocated_bytes();
                    if(slot && path_tracing_state->ambient_storage[slot-1])
                        gpu_bytes+=path_tracing_state->ambient_storage[slot-1]->allocated_bytes();
                }
                std::ostringstream receipt;
                receipt<<"Path Tracing frame: {\"completed\":true,\"views\":"<<count
                    <<",\"opaque_draws\":"<<draws<<",\"vertices\":"<<vertices
                    <<",\"triangles\":"<<triangles<<",\"lights\":"<<lights
                    <<",\"emissive_triangles\":"<<emitters<<",\"gpu_bytes\":"<<gpu_bytes
                    <<",\"source_environment\":["<<source_environment.x<<','<<source_environment.y<<','<<source_environment.z<<']'
                    <<",\"samples_per_pixel\":"<<display.path_tracing_samples
                    <<",\"max_bounces\":"<<display.path_tracing_bounces
                    <<",\"max_ray_queries_per_fragment\":"<<display.path_tracing_samples*(1+2*display.path_tracing_bounces)
                    <<",\"width\":"<<capture_extent.width<<",\"height\":"<<capture_extent.height
                    <<",\"view_counts\":["<<per_view.str()<<"]}";
                std::cout<<receipt.str()<<'\n';
            }
        }
        measure(frame_timing.screenshot_ms);
        if(timing_report.is_open()) {
            // The draw owns its sources only through this call. Save the
            // numeric suffix, never any pointer to a borrowed host packet.
            const auto cpu_done=TimingClock::now();
            std::ostringstream deferred;
            std::ostream &row=overlap_display?static_cast<std::ostream&>(deferred):timing_report;
            if(!overlap_display)timing_header(timing_interval,cpu_done-timing_start);
            row<<'\t'<<frame_timing.materials<<'\t'<<frame_timing.dynamic_vertices
                <<'\t'<<extent.width<<'\t'<<extent.height
                <<'\t'<<presentation_extent.width<<'\t'<<presentation_extent.height
                <<'\t'<<frame_timing.geometry_plan_ms<<'\t'<<frame_timing.geometry_bind_ms
                <<'\t'<<frame_timing.presentation_copy_jobs<<'\t'<<frame_timing.presentation_copy_bytes
                <<'\t'<<frame_timing.presentation_copy_separate_thread<<'\t'<<frame_timing.presentation_copy_ns
                <<'\t'<<frame_timing.presentation_copy_overlap_ns<<'\t'<<frame_timing.presentation_copy_wait_ns
                <<'\t'<<frame_timing.model_skin_gpu_jobs<<'\t'<<frame_timing.model_skin_gpu_vertices
                <<'\t'<<frame_timing.model_skin_gpu_deformed_vertices<<'\t'<<frame_timing.model_skin_gpu_verified_vertices
                <<'\t'<<frame_timing.model_skin_gpu_post_identity_vertices
                <<'\t'<<frame_timing.model_skin_cpu_fallback_jobs<<'\t'<<frame_timing.model_skin_cpu_fallback_vertices
                <<'\t'<<frame_timing.model_skin_cpu_fallback_deformed_vertices<<'\t'<<frame_timing.model_skin_cpu_fallback_post_identity_vertices
                <<'\t'<<frame_timing.model_skin_cpu_fallback_quota_jobs<<'\t'<<frame_timing.model_skin_cpu_fallback_allocation_jobs
                <<'\t'<<frame_timing.model_skin_cpu_fallback_mapping_jobs<<'\t'<<frame_timing.model_skin_cpu_fallback_vulkan_result
                <<'\t'<<frame_timing.model_skin_input_allocations
                <<'\t'<<frame_timing.model_skin_input_maps
                <<'\t'<<frame_timing.model_skin_input_unmaps
                <<'\t'<<frame_timing.model_skin_record_pack_bytes
                <<'\t'<<frame_timing.model_skin_record_upload_bytes
                <<'\t'<<frame_timing.model_skin_palette_upload_bytes
                <<'\t'<<frame_timing.model_skin_descriptor_writes
                <<'\t'<<frame_timing.model_skin_record_cache_hits
                <<'\t'<<frame_timing.world_native_prepare_calls<<'\t'<<frame_timing.world_native_prepare_completed_calls
                <<'\t'<<frame_timing.world_native_prepare_nonempty_calls<<'\t'<<frame_timing.world_native_prepared_draws
                <<'\t'<<frame_timing.world_native_record_calls<<'\t'<<frame_timing.world_native_title_prepared_draws
                <<'\t'<<frame_timing.world_native_shadow_generate_prepared_draws<<'\t'<<frame_timing.world_native_shadow_apply_prepared_draws
                <<'\t'<<frame_timing.world_native_light_prepared_draws<<'\t'<<frame_timing.world_storage_upload_calls
                <<'\t'<<frame_timing.world_storage_upload_completed_calls<<'\t'<<frame_timing.world_storage_uploaded_draws
                <<'\t'<<frame_timing.world_native_prepare_ms<<'\t'<<frame_timing.world_storage_upload_ms;
            const auto prefix=source_shadow_native_prefix_tu15_stats();
            row<<'\t'<<prefix.attempts-timing_previous_shadow_prefix.attempts
                <<'\t'<<prefix.admitted-timing_previous_shadow_prefix.admitted
                <<'\t'<<prefix.declined_reference-timing_previous_shadow_prefix.declined_reference
                <<'\t'<<prefix.declined_instruction-timing_previous_shadow_prefix.declined_instruction
                <<'\t'<<prefix.declined_view-timing_previous_shadow_prefix.declined_view
                <<'\t'<<prefix.declined_numeric-timing_previous_shadow_prefix.declined_numeric;
            // Append only: the original timing columns retain their order and
            // meaning. A missing caller packet is explicit, not measured zero.
            const RendererHostPreparationTiming absent;
            const auto &host=host_preparation?*host_preparation:absent;
            row<<'\t'<<bool(host_preparation)<<'\t'<<host.frame<<'\t'<<host.views
                <<'\t'<<host.tick_begin<<'\t'<<host.tick_end
                <<'\t'<<host.input_ms<<'\t'<<host.common_ms<<'\t'<<host.pre_render_ms;
            for(const auto &view:host.view)
                for(const auto value:{view.camera_lighting_ms,view.static_world_ms,view.objects_ms,
                    view.body_ms,view.first_person_ms,view.hud_ms})row<<'\t'<<value;
            const auto returned=[&](const RendererHostPreparationTiming::ReturnedCall &work) {
                row<<'\t'<<double(work.nanoseconds)*1.e-6<<'\t'<<work.calls;
            };
            returned(host.match_step);returned(host.state_projection);returned(host.post_step);
            row<<'\t'<<double(host.shared_pre_view_ns)*1.e-6;
            for(const auto &view:host.native_view) {
                returned(view.model_collection);returned(view.main_cull);returned(view.main_commands);
                returned(view.shadow_selection);returned(view.shadow_roots);
            }
            row<<'\t'<<host.texture_camera_prepare_ms;
            row<<'\t';
            if(host.common_thread_cpu_ms)row<<*host.common_thread_cpu_ms;
            row<<'\t'<<global_slots.size()
                <<'\t'<<std::accumulate(view_upload_count.begin(),view_upload_count.end(),std::size_t{})
                <<'\t'<<std::accumulate(view_upload_bytes.begin(),view_upload_bytes.end(),std::size_t{})
                <<'\t'<<draw_push_requested<<'\t'<<draw_push_bytes
                <<'\t'<<(object_draw_storage?object_draw_storage->requested_bytes():0)
                <<'\t'<<(object_draw_storage?object_draw_storage->uploaded_bytes():0)
                <<'\t'<<skin_transfer
                <<'\t'<<frame_timing.presentation_upload_bytes
                <<'\t'<<(presentation_copy_worker?presentation_copy_worker->retained_bytes():0)
                <<'\t'<<skin_prepare_ms<<'\t'<<owner_bind_ms<<'\t'<<view_material_ms<<'\t'<<shadow_bind_ms
                <<'\t'<<host.unit_skin_builds<<'\t'<<host.unit_skin_reuses;
            for(const auto& view:host.native_view)returned(view.main_draws);
            timing_previous_shadow_prefix=prefix;
            if(overlap_display) {
                if(!deferred)throw FormatError("Format renderer presentation timings");
                present_timing.emplace(PresentTiming{timing_interval,timing_start,cpu_done,std::move(deferred).str()});
            } else {
                timing_report<<'\n'<<std::flush;
                if(!timing_report)throw FormatError("Write renderer frame timings");
            }
        }
        return true;
    }
};

Renderer::Renderer(SDL_Window* window, const Mesh& mesh, bool validation,
    std::span<const SourceShadowPlanMaterial> shadow_materials,
    const SourceBspResidentPlan *bsp_resident_plan,
    const std::function<void()> &before_presentation,
    const Renderer *presentation_owner,const std::filesystem::path &shader_directory,
    std::span<const SourceShadowRawPlanMaterial> raw_shadow_materials,
    const Cache *scene_cache) : impl_(std::make_shared<Impl>()) {
    if(!shader_directory.empty()) {
        impl_->shader_directory=shader_directory;
        std::cout<<"Pinned renderer shaders: "<<impl_->shader_directory.string()<<'\n';
    }
    if(presentation_owner)impl_->presentation=presentation_owner->impl_->presentation;
    if(const auto *path=std::getenv("HALO2_RENDER_TIMINGS");path && *path) {
        impl_->timing_report.open(path);
        if(!impl_->timing_report)throw FormatError("Open renderer frame timings");
        impl_->timing_report<<"frame\tinterval_ms\trenderer_ms\tfence_ms\tglobal_ms\tview_ms\tpack_ms\tupload_ms\tdiagnostics_ms\tacquire_ms\tcommands_ms\tsubmit_ms\tpresent_ms\tscreenshot_ms\tmaterials\tvertices\trender_width\trender_height\tpresent_width\tpresent_height\tgeometry_plan_ms\tgeometry_bind_ms\tpresentation_copy_jobs\tpresentation_copy_bytes\tpresentation_copy_separate_thread\tpresentation_copy_ns\tpresentation_copy_overlap_ns\tpresentation_copy_wait_ns\tmodel_skin_gpu_jobs\tmodel_skin_gpu_vertices\tmodel_skin_gpu_deformed_vertices\tmodel_skin_gpu_verified_vertices\tmodel_skin_gpu_post_identity_vertices\tmodel_skin_cpu_fallback_jobs\tmodel_skin_cpu_fallback_vertices\tmodel_skin_cpu_fallback_deformed_vertices\tmodel_skin_cpu_fallback_post_identity_vertices\tmodel_skin_cpu_fallback_quota_jobs\tmodel_skin_cpu_fallback_allocation_jobs\tmodel_skin_cpu_fallback_mapping_jobs\tmodel_skin_cpu_fallback_vulkan_result\tmodel_skin_input_allocations\tmodel_skin_input_maps\tmodel_skin_input_unmaps\tmodel_skin_record_pack_bytes\tmodel_skin_record_upload_bytes\tmodel_skin_palette_upload_bytes\tmodel_skin_descriptor_writes\tmodel_skin_record_cache_hits"
            <<"\tworld_native_prepare_calls\tworld_native_prepare_completed_calls\tworld_native_prepare_nonempty_calls\tworld_native_prepared_draws\tworld_native_record_calls"
            <<"\tworld_native_title_prepared_draws\tworld_native_shadow_generate_prepared_draws\tworld_native_shadow_apply_prepared_draws\tworld_native_light_prepared_draws"
            <<"\tworld_storage_upload_calls\tworld_storage_upload_completed_calls\tworld_storage_uploaded_draws\tworld_native_prepare_ms\tworld_storage_upload_ms"
            <<"\tshadow_prefix_attempts\tshadow_prefix_admitted\tshadow_prefix_declined_reference"
            <<"\tshadow_prefix_declined_instruction\tshadow_prefix_declined_view\tshadow_prefix_declined_numeric"
            <<"\thost_timings_present\thost_frame\thost_views\thost_tick_begin\thost_tick_end"
            <<"\thost_input_ms\thost_common_ms\thost_pre_render_ms";
        for(unsigned view=0;view<4;++view)
            for(const auto *phase:{"camera_lighting_ms","static_world_ms","objects_ms","body_ms","first_person_ms","hud_ms"})
                impl_->timing_report<<"\thost_view"<<view<<'_'<<phase;
        for(const auto *phase:{"match_step","state_projection","post_step"})
            impl_->timing_report<<"\thost_"<<phase<<"_ms\thost_"<<phase<<"_calls";
        impl_->timing_report<<"\thost_shared_pre_view_ms";
        for(unsigned view=0;view<4;++view)
            for(const auto *phase:{"model_collection","main_cull","main_commands","shadow_selection","shadow_roots"})
                impl_->timing_report<<"\thost_view"<<view<<'_'<<phase<<"_ms\thost_view"<<view<<'_'<<phase<<"_calls";
        impl_->timing_report<<"\thost_texture_camera_prepare_ms\thost_common_thread_cpu_ms"
            "\tglobal_material_slots\tview_material_slots\tview_material_upload_bytes"
            "\tdraw_push_requested_bytes\tdraw_push_bytes"
            "\towner_constant_requested_bytes\towner_constant_upload_bytes"
            "\tskin_input_transfer_bytes\tpresentation_upload_bytes\tpresentation_retained_bytes"
            "\tskin_prepare_ms\towner_bind_ms\tview_material_ms\tpath_shadow_bind_ms"
            "\tunit_skin_builds\tunit_skin_reuses";
        for(unsigned view=0;view<4;++view)
            impl_->timing_report<<"\thost_view"<<view<<"_main_draws_ms\thost_view"<<view<<"_main_draws_calls";
        impl_->timing_report<<'\n';
        impl_->timing_previous_shadow_prefix=source_shadow_native_prefix_tu15_stats();
        impl_->measure_frames=true;
    }
    impl_->bsp_resident_plan=bsp_resident_plan;
    if(scene_cache)impl_->path_tracing_emissions=path_tracing::load_lightmap_emissions(*scene_cache);
    if(scene_cache && std::ranges::any_of(mesh.materials,[](const auto& material) {
        return pstencil::combined_visor_environment(material)!=nullptr;
    }))impl_->pstencil_visor_cube=pstencil::load_reference_visor_cube(*scene_cache);
    impl_->shadow_residency(mesh,shadow_materials);
    impl_->raw_shadow_residency(mesh,raw_shadow_materials);
    impl_->initialize(window, mesh, validation,before_presentation);
    if(ModelSkinGpu::supported(impl_->physical,impl_->source_world_device.instance_api_version) &&
       std::filesystem::is_regular_file(impl_->shader_directory/"model_skin.comp.spv")) {
        impl_->model_skin_gpu=ModelSkinGpu::create_optional(impl_->device,impl_->physical,
            impl_->source_world_device.instance_api_version,impl_->shader_directory/"model_skin.comp.spv");
    }

    const auto *serial=std::getenv("HALO2_REFERENCE_SERIAL_PRESENTATION_COPY");
    if(!(serial && *serial))try {
        impl_->presentation_copy_worker=std::make_unique<PresentationCopyWorker>();
    }catch(const std::system_error &error) {
        std::cerr<<"Presentation copy worker unavailable; using serial copy: "<<error.what()<<'\n';
    }
}
void Renderer::reload_bsp_scene(const Mesh& mesh,const SourceBspResidentPlan *bsp_resident_plan,
    std::size_t persistent_root_count,const Cache *scene_cache) {
    impl_->reload_bsp_scene(mesh,bsp_resident_plan,persistent_root_count,scene_cache);
}
bool Renderer::can_skin_models() const noexcept {
    return bool(impl_->model_skin_gpu) && !impl_->temporal_upscaler &&
        impl_->shared_display->upscaler==Upscaler::Off &&
        impl_->shared_display->graphics_mode==pstencil::GraphicsMode::Original &&
        !std::getenv("HALO2_GROUP_INPUT_DIAGNOSTICS") && !std::getenv("HALO2_VIEW_DIAGNOSTICS");
}
bool Renderer::object_motion_blur_requested() {
    static const bool enabled=[] {
        const auto* value=std::getenv("HALO2_OBJECT_MOTION_BLUR");
        return value && std::string_view(value)=="1";
    }();
    return enabled;
}
Renderer::~Renderer() {
    device_lease_.retire();
}
bool Renderer::draw_loading(unsigned base,std::span<const Material> materials,
    std::span<const Vertex> vertices,const std::filesystem::path& screenshot) {
    return impl_->draw_loading(base,materials,vertices,screenshot);
}
bool Renderer::draw_source_loading_wait(unsigned base,std::span<const Vertex> vertices,
    const std::filesystem::path& screenshot) {
    return impl_->draw_loading(base,{},vertices,screenshot,true);
}
bool Renderer::draw_network_transition(unsigned base,unsigned materials,std::span<const Vertex> vertices,
    const std::filesystem::path& screenshot) {
    if(!materials)throw FormatError("Network transition submission has no resident bank");
    return impl_->draw_loading(base,{},vertices,screenshot,true,materials);
}
void Renderer::prepare_loading(){impl_->prepare_loading();}
void Renderer::release_presentation(){
    impl_->finish_presentation();
    device_lease_.retire();
    check(vkDeviceWaitIdle(impl_->device),"retire presentation before renderer handoff");
    impl_->destroy_swapchain();impl_->dirty=true;
}
bool Renderer::draw(const Camera& camera, const std::filesystem::path& screenshot, std::span<const Vertex> debug, bool reticle, std::span<const Vertex> first_person, ScreenEffects effects, std::span<const Vertex> ui, std::span<const ModelView> views, std::span<const Vertex> background, std::span<const UiBackdrop> backdrops, const BspFogSample *mainmenu_fog, const MainmenuWorldDraw *mainmenu_world, bool ui_full_surface_bounds, const RendererHostPreparationTiming *host_preparation,
                    const std::function<void()> *overlap,bool overlap_presentation,
                    const WorldDrawable *prepared_drawable) {
    std::optional<RendererDeviceLease::Use> prepared_device;
    if(prepared_drawable) {
        const auto& sample=*prepared_drawable;
        auto ticket=sample.ticket_;
        if(!ticket || sample.owner_.lock()!=impl_ || !sample.device_.valid() ||
           !impl_->pending_drawable.compare_exchange_strong(ticket,0))
            throw FormatError("Foreign, expired or already consumed world drawable");
        prepared_device.emplace(sample.device_.acquire());
        if(sample.generation_!=impl_->target_generation || !impl_->swapchain || impl_->dirty ||
           sample.width!=impl_->world_drawable.width || sample.height!=impl_->world_drawable.height ||
           sample.polled_queries!=impl_->prepared_queries_polled || !impl_->frame_has_game_world ||
           mainmenu_world || mainmenu_fog || views.empty() ||
           std::ranges::any_of(views,[](const ModelView& view){return !view.full_surface;}))
            throw FormatError("Prepared world drawable does not match the selected world targets");
    } else impl_->pending_drawable.store(0);
    impl_->touch_lens_queries();
    if(impl_->source_coordinate_registers!=renderer_passthrough_registers)
        throw FormatError("Native texture coordinates differ from the retained programmable shader contract");
    const auto run=[&]{return impl_->draw(camera, screenshot, debug, reticle, first_person, effects, ui, views, background, backdrops, mainmenu_fog, mainmenu_world, ui_full_surface_bounds, host_preparation,nullptr,overlap_presentation,prepared_drawable);};
    if(!overlap || !*overlap)return run();
    bool submitted=false;
    native_overlap_run([&]{submitted=run();},*overlap);
    return submitted;
}
void Renderer::renew_texture_camera_frame(SourceTextureCameraFrameTu15 &frame) {
    if(frame.submission_->load()!=0u || !frame.completed_ || !frame.prefix_ || frame.targets_.owner_.lock().get()!=impl_.get() ||
       frame.targets_.serial_!=impl_->texture_camera_submit_serial)
        throw FormatError("Texture camera renewal requires its same unsubmitted renderer/frame");
    const auto unchanged=[&] {
        for(unsigned i=0;i<2;++i)if(frame.targets_.copies_[i]!=impl_->texture_camera_copies[i].get() ||
            frame.targets_.views_[i]!=Impl::observed_handle(impl_->texture_camera_bindings[i].view))
            throw FormatError("Texture camera renewal cannot replace its captured actual18/20 images");
    };
    unchanged();const auto &completed=*frame.prefix_;
    auto contexts=impl_->texture_camera_copy_contexts;
    for(auto &copy:contexts)if(copy) {
        copy->camera_rectangle=completed.copy_rectangle;
        copy->near_plane=std::bit_cast<float>(completed.copy_depth_bits[0]);
        copy->far_plane=std::bit_cast<float>(completed.copy_depth_bits[1]);
    }
    if(!contexts[0])throw FormatError("Texture camera renewal lost its exact1DE30 target18 context");
    // Existing native scene coordinate space, supplied by its owning prepare.
    auto renewed=prepare_texture_camera_targets(frame.before_,*contexts[0],impl_->texture_camera_coordinate_extent,contexts[1]);
    unchanged();frame.targets_=std::move(renewed);
}
bool Renderer::draw_texture_camera(const Camera &camera,const RendererTextureCameraSubmissionTu15 &texture_camera,
    std::span<const ModelView> views,const std::filesystem::path &screenshot,bool reticle,
    ScreenEffects effects,std::span<const Vertex> ui,std::span<const UiBackdrop> backdrops,
    const std::function<void()> *overlap,const RendererHostPreparationTiming *host_preparation) {
    if(!texture_camera.source)throw FormatError("Texture camera submission lost its source work receipt");
    impl_->pending_drawable.store(0);
    unsigned expected=0;
    if(!texture_camera.source->submission_->compare_exchange_strong(expected,1u))
        throw FormatError("Texture camera source work was already submitted or is being recorded");
    struct Submission {
        std::atomic<unsigned> &state;bool submitted{};
        ~Submission(){state.store(submitted?2u:0u);}
    } receipt{*texture_camera.source->submission_};
    impl_->touch_lens_queries();
    if(impl_->source_coordinate_registers!=renderer_passthrough_registers)
        throw FormatError("Native texture coordinates differ from the retained programmable shader contract");
    const auto run=[&]{return impl_->draw(camera,screenshot,{},reticle,{},effects,ui,views,{},backdrops,
        nullptr,nullptr,false,host_preparation,&texture_camera);};
    if(!overlap || !*overlap){receipt.submitted=run();return receipt.submitted;}
    native_overlap_run([&]{receipt.submitted=run();},*overlap);return receipt.submitted;
}
SourceTextureCameraNativeTargetsTu15 Renderer::prepare_texture_camera_targets(
    const SourceTextureCameraInputsTu15 &input,const SourceSceneCopyContext &copy18,
    std::array<std::int32_t,2> coordinates,const std::optional<SourceSceneCopyContext> &copy20) {
    const auto device=device_lease().acquire();
    if(std::this_thread::get_id()!=impl_->renderer_executor)
        throw FormatError("Texture camera preparation requires its actual renderer owner thread");
    // The producer can request a readable scene before any camera-textured
    // material is drawn. Realize its actual color attachment at native
    // resolution too, and retain that requirement across target recreation.
    if(!impl_->texture_camera_scene_required){impl_->texture_camera_scene_required=true;impl_->dirty=true;}
    if(!impl_->frame_has_game_world){impl_->frame_has_game_world=true;impl_->dirty=true;}
    const auto display=*impl_->shared_display;
    if(display.internal_width!=impl_->active_internal_width || display.internal_height!=impl_->active_internal_height ||
       display.upscaler!=impl_->active_upscaler || display.upscaling_quality!=impl_->active_upscaling_quality ||
       display.detail!=impl_->active_detail)impl_->dirty=true;
    if((impl_->dirty || !impl_->swapchain) && !impl_->create_swapchain())
        throw FormatError("Texture camera current native targets could not be realized");
    if(copy18.destination_width!=640 || copy18.destination_height!=480)
        throw FormatError("Texture camera18 allocation differs from exact original1DE30/640x480");
    if(impl_->scene_layout!=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL || (impl_->scene_targets.empty() && !impl_->can_capture))
        throw FormatError("Texture camera requires an actual readable native scene attachment");
    const bool needed=(input.cinematic_auxiliary && input.cinematic) ||
        (input.camera_words[0] && input.camera_words[0]!=0xffffffffu);
    const std::array<bool,2> allocate{needed,copy20.has_value()};
    static const bool reference_wait=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_INACTIVE_TEXTURE_CAMERA_WAIT");
        return value && *value;
    }();
    // An inactive-to-inactive camera touches no GPU resource. Leave unrelated
    // aliases for retirement after draw's existing frame fence, so campaign
    // view collection can overlap the preceding GPU submission.
    if(reference_wait || allocate[0] || allocate[1] ||
       impl_->texture_camera_copies[0] || impl_->texture_camera_copies[1]) {
        check(vkWaitForFences(impl_->device,1,&impl_->fence,VK_TRUE,UINT64_MAX),"wait texture-camera resources");
        impl_->retire_weather_aliases();
    }
    for(unsigned slot=0;slot<2;++slot) {
        if(!allocate[slot]) {
            impl_->texture_camera_copies[slot].reset();impl_->texture_camera_bindings[slot]={};
            impl_->texture_camera_copy_contexts[slot].reset();
            impl_->texture_camera_produced[slot]=false;continue;
        }
        auto &copy=impl_->texture_camera_copies[slot];
        if(copy && impl_->texture_camera_bindings[slot].format!=impl_->format) {
            copy.reset();impl_->texture_camera_produced[slot]=false;
        }
        if(!copy)copy=std::make_unique<SourceSceneCopyGpu>(SourceSceneCopyGpuContext{
            impl_->physical,impl_->device,impl_->queue_family,impl_->format,impl_->shader_directory});
        const auto context=slot?*copy20:copy18;
        const auto binding=copy->prepare({context,coordinates,impl_->extent});
        impl_->texture_camera_copy_contexts[slot]=context;
        if(binding.view!=impl_->texture_camera_bindings[slot].view)impl_->texture_camera_produced[slot]=false;
        impl_->texture_camera_bindings[slot]=binding;
        for(unsigned m=0;m<impl_->texture_camera_materials.size();++m)if(impl_->texture_camera_materials[m]) {
            const VkDescriptorImageInfo image{impl_->stage_samplers[m][0],binding.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.dstSet=impl_->texture_camera_descriptors[slot][m];
            write.dstBinding=0;write.descriptorCount=1;write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
            vkUpdateDescriptorSets(impl_->device,1,&write,0,nullptr);impl_->observe_descriptor_writes(&write,1);
        }
    }
    impl_->texture_camera_coordinate_extent=coordinates;
    const auto epoch=++impl_->texture_camera_epoch;const auto generation=impl_->target_generation;
    std::weak_ptr<Impl> weak=impl_;const auto lease=device_lease();
    const std::array<std::uint64_t,2> views{Impl::observed_handle(impl_->texture_camera_bindings[0].view),
        Impl::observed_handle(impl_->texture_camera_bindings[1].view)};
    const std::array<const void *,2> copies{impl_->texture_camera_copies[0].get(),impl_->texture_camera_copies[1].get()};
    return SourceTextureCameraNativeTargetsTu15(input,allocate[0],allocate[1],impl_,views,copies,
        impl_->texture_camera_submit_serial,[weak,lease,epoch,generation] {
        const auto use=lease.acquire();const auto owner=weak.lock();
        if(!owner || owner->dirty || owner->texture_camera_epoch!=epoch || owner->target_generation!=generation)
            throw FormatError("Texture camera native target capability is stale or retired");
    });
}
void Renderer::resized() { impl_->touch_lens_queries();impl_->dirty = true; }
void Renderer::theater_still(bool enabled) {
    if(impl_->theater_still_requested!=enabled) {
        impl_->theater_still_requested=enabled;
        impl_->dirty=true;
    }
}
void Renderer::upscale_world(bool enabled) {
    if(impl_->world_upscaling_enabled!=enabled){impl_->world_upscaling_enabled=enabled;impl_->dirty=true;}
}
const DisplaySettings& Renderer::display_settings() const { return *impl_->shared_display; }
void Renderer::display_settings(DisplaySettings value) {
    if(value.graphics_mode!=pstencil::GraphicsMode::PathTracing)impl_->release_path_tracing();
    *impl_->shared_display=value;
}
void Renderer::path_tracing_source(const Mesh& source) {
    if(impl_->path_tracing_source_mesh!=&source)impl_->release_path_tracing();
    impl_->path_tracing_source_mesh=&source;
}
RendererPathTracingResources Renderer::path_tracing_resources()const {
    RendererPathTracingResources usage;
    if(!impl_->path_tracing_state)return usage;
    usage.cpu_bytes=sizeof(Impl::PathTracingState);
    for(const auto& renderer:impl_->path_tracing_state->renderers)if(renderer) {
        ++usage.views;usage.gpu_bytes+=renderer->allocated_bytes();
        usage.cpu_bytes+=renderer->cpu_bytes();
    }
    for(const auto& storage:impl_->path_tracing_state->sky_storage)if(storage) {
        usage.gpu_bytes+=storage->allocated_bytes();usage.cpu_bytes+=storage->cpu_bytes();
    }
    for(const auto& storage:impl_->path_tracing_state->ambient_storage)if(storage) {
        usage.gpu_bytes+=storage->allocated_bytes();usage.cpu_bytes+=storage->cpu_bytes();
    }
    for(const auto& scene:impl_->path_tracing_state->scenes)if(scene) {
        usage.cpu_bytes+=path_tracing::material_alias_cpu_bytes(*scene);
        usage.cpu_bytes+=scene->nodes.capacity()*sizeof(path_tracing::GpuNode)+
            scene->triangles.capacity()*sizeof(path_tracing::GpuTriangle)+
            scene->materials.capacity()*sizeof(path_tracing::GpuMaterial)+
            scene->lights.capacity()*sizeof(path_tracing::GpuLight)+
            scene->downlights.capacity()*sizeof(path_tracing::Light)+
            scene->pixels.capacity()*sizeof(std::uint32_t)+
            scene->material_image_keys.capacity()*sizeof(scene->material_image_keys[0])+
            scene->material_texel_capacities.capacity()*sizeof(std::uint32_t)+
            scene->live_material_roots.capacity()*sizeof(scene->live_material_roots[0])+
            scene->material_environment_images.capacity()*sizeof(scene->material_environment_images[0])+
            scene->color_guide_pixels.capacity()*sizeof(std::uint32_t)+
            scene->color_guide_image_keys.capacity()*sizeof(scene->color_guide_image_keys[0]);
    }
    return usage;
}
void Renderer::share_display_settings(DisplaySettings& value) {
    if(value.graphics_mode!=pstencil::GraphicsMode::PathTracing)impl_->release_path_tracing();
    impl_->shared_display=&value;
}
void Renderer::measure_frames(bool enabled) { impl_->measure_frames=enabled || impl_->timing_report.is_open(); }
bool Renderer::writes_frame_timings() const noexcept { return impl_->timing_report.is_open(); }
void Renderer::finish_presentation() {
    impl_->finish_presentation();
    if(impl_->present_invalidated)impl_->dirty=true;
}
RendererFrameTiming Renderer::frame_timing() const {
    impl_->finish_presentation();
    return impl_->frame_timing;
}
std::size_t Renderer::resident_material_images() const {
    std::set<VkImage> images;
    const auto add=[&](const auto &bank) {for(const auto &texture:bank)if(texture.image)images.insert(texture.image);};
    add(impl_->textures);add(impl_->detail_textures);add(impl_->bump_textures);add(impl_->auxiliary_textures);
    for(const auto &material:impl_->animated_textures)for(const auto &stage:material)add(stage);
    return images.size();
}
void Renderer::update_image(unsigned material, const Texture& image) { impl_->update_image(material,image); }
void Renderer::update_palettized_image(unsigned material,unsigned stage,std::span<const std::byte> raw,
    unsigned width,unsigned height,bool swizzled,unsigned mips) {
    auto image=palette_factory().bound(stage).decode(raw,width,height,swizzled,mips);
    // update_image represents its sole resident level without a mip table.
    // Remove only that redundant descriptor; multi-level chains stay intact
    // and retain update_image's existing admission rules.
    if(image.mips.size()==1)image.mips.clear();
    update_image(material,image);
}
RendererPaletteFactory Renderer::palette_factory() {
    if(!palette_factory_.valid())palette_factory_=RendererPaletteFactory::issue(device_lease());
    return palette_factory_;
}
RendererConstantMode Renderer::constant_mode_control() {
    const std::weak_ptr<Impl> owner=impl_;
    return RendererConstantMode::issue(device_lease(),[owner](std::uint32_t mode) {
        auto impl=owner.lock();
        if(!impl || mode!=0x11)throw FormatError("Native renderer constant mode is unsupported");
        VkPhysicalDeviceProperties properties;vkGetPhysicalDeviceProperties(impl->physical,&properties);
        if(!impl->material_buffer || !impl->vertex_bank_buffer || !impl->material_mapping ||
           impl->material_uniforms.empty() || impl->vertex_bank_uniforms.empty() ||
           properties.limits.maxUniformBufferRange<sizeof(Impl::MaterialUniform) ||
           properties.limits.maxUniformBufferRange<sizeof(Impl::VertexBankUniform))
            throw FormatError("Native renderer lacks its live vertex constant storage");
        impl->source_constant_mode=mode;
        return RendererConstantConfiguration{impl->source_constant_mode,192,true,
            sizeof(Impl::MaterialUniform),sizeof(Impl::VertexBankUniform),
            NativeRuntimeAddress{std::uint64_t(reinterpret_cast<std::uintptr_t>(impl->material_mapping))},
            NativeRuntimeAddress{std::uint64_t(reinterpret_cast<std::uintptr_t>(impl->vertex_bank_uniforms.data()))}};
    });
}
bool Renderer::initial_lens_display_ready() const noexcept {
    // A new query owner retired the preceding ring at construction. Even a
    // completed or already harvested GPU ring here signals intervening use.
    return std::this_thread::get_id()==impl_->renderer_executor && device_lease_.valid() &&
        !impl_->lens_retirement_tokens && !impl_->lens_queries && !impl_->lens_reflections &&
        impl_->lens_query_results.empty() && !impl_->lens_queries_polled;
}
std::vector<SourceLensQueryResult> Renderer::take_lens_query_results() {
    const bool polled=impl_->lens_queries_polled;
    impl_->touch_lens_queries();
    if(!polled)impl_->poll_lens_queries();
    auto out=std::move(impl_->lens_query_results);impl_->lens_query_results.clear();return out;
}
void Renderer::retire_lens_queries() noexcept {
    try{impl_->finish_presentation();}
    catch(const std::exception& error){std::cerr<<"Presentation before lens retirement: "<<error.what()<<'\n';}
    impl_->touch_lens_queries();
    impl_->lens_queries.reset();impl_->lens_query_results.clear();
}
struct Renderer::LensQueryRetirementData {
    // Keep the actual device alive until after the retired GPU owner dies.
    RendererDeviceLease lease;
    RendererDeviceLease::Use use;
    Impl *owner;
    std::uint64_t revision;
    const std::thread::id executor=std::this_thread::get_id();
    bool committed{};
    std::unique_ptr<SourceLensQueryGpu> retired;
    std::vector<SourceLensQueryResult> results;
    LensQueryRetirementData(RendererDeviceLease l,RendererDeviceLease::Use u,Impl *p):
        lease(std::move(l)),use(std::move(u)),owner(p),revision(p->lens_query_revision) {
        // A standalone token can still retire the live ring. Its device
        // use pins this Impl until after destruction on the same executor.
        ++owner->lens_retirement_tokens;
    }
    ~LensQueryRetirementData(){
        if(std::this_thread::get_id()!=executor)std::terminate();
        --owner->lens_retirement_tokens;
    }
};
Renderer::PreparedLensQueryRetirement::PreparedLensQueryRetirement()=default;
Renderer::PreparedLensQueryRetirement::~PreparedLensQueryRetirement()=default;
Renderer::PreparedLensQueryRetirement::PreparedLensQueryRetirement(PreparedLensQueryRetirement &&) noexcept=default;
Renderer::PreparedLensQueryRetirement &Renderer::PreparedLensQueryRetirement::operator=(PreparedLensQueryRetirement &&) noexcept=default;
Renderer::PreparedLensQueryRetirement Renderer::prepare_lens_query_retirement() {
    impl_->finish_presentation();
    if(std::this_thread::get_id()!=impl_->renderer_executor||
       impl_->lens_query_revision==std::numeric_limits<std::uint64_t>::max())
        throw FormatError("Lens GPU retirement lacks its renderer executor/generation");
    auto lease=device_lease();auto use=lease.acquire();
    PreparedLensQueryRetirement prepared;
    prepared.data_=std::make_unique<LensQueryRetirementData>(std::move(lease),std::move(use),impl_.get());
    return prepared;
}
bool Renderer::lens_query_retirement_ready(const PreparedLensQueryRetirement &prepared) const noexcept {
    try {
        const auto *p=prepared.data_.get();
        return std::this_thread::get_id()==impl_->renderer_executor&&p&&!p->committed&&
            p->owner==impl_.get()&&p->revision==impl_->lens_query_revision&&
            p->revision!=std::numeric_limits<std::uint64_t>::max()&&p->lease.valid();
    } catch(...) {return false;}
}
bool Renderer::commit_lens_query_retirement(PreparedLensQueryRetirement &&prepared) noexcept {
    if(!lens_query_retirement_ready(prepared))return false;
    auto &p=*prepared.data_;p.retired.swap(impl_->lens_queries);p.results.swap(impl_->lens_query_results);
    p.committed=true;impl_->touch_lens_queries();return true;
}
void Renderer::require_lens_bitmap(unsigned material,const Texture &source)const {
    if(material>=impl_->textures.size())throw FormatError("Native lens bitmap slot is absent");
    const auto &image=impl_->textures[material];
    Texture shape{source.width,source.height,source.format,{},source.mips,source.layers,source.depth};
    if(!Impl::shadow_texture_equal(image.source_shape,shape) ||
       image.source_pixel_fingerprint!=Impl::texture_pixel_fingerprint(source) || image.source_mutated ||
       !image.source_image || !image.view || source.layers!=1 || source.depth || source.mips.empty())
        throw FormatError("Native lens bitmap publication lacks its actual uploaded source image");
}
RendererParticleView Renderer::prepare_particle_views(std::span<const RendererParticleViewInput> views) {
    const auto owner=device_lease().acquire();
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
    if(std::this_thread::get_id()!=impl_->renderer_executor)
        throw FormatError("Particle view preparation requires the renderer's owning thread");
    if(impl_->dirty)throw FormatError("Particle view preparation requires current realized render targets");
    std::array<bool,8> used{};
    for(const auto &v:views) {
        if(v.local_view>=4 || used[v.local_view*2+v.foreground])
            throw FormatError("Particle view preparation requires unique actual local-view/foreground contexts");
        used[v.local_view*2+v.foreground]=true;
    }
    impl_->finish_presentation();
    check(vkWaitForFences(impl_->device,1,&impl_->fence,VK_TRUE,UINT64_MAX),"wait prepared particle view resources");
    if(!impl_->particle_renderer)impl_->particle_renderer=std::make_unique<ParticleRenderer>(
        impl_->physical,impl_->device,impl_->queue,impl_->queue_family,impl_->render_pass,impl_->shader_directory,impl_->sampler_mirror_clamp);
    impl_->particle_renderer->prepare_views(views,impl_->extent.width,impl_->extent.height);
    auto control=particle_view_inputs();impl_->prepared_particle_views.clear();
    for(std::size_t n=0;n<views.size();++n)impl_->prepared_particle_views.push_back(control.acquire(n));
    return control;
#else
    (void)views;throw FormatError("Particle view preparation requires compiled original shaders");
#endif
}
RendererParticleView Renderer::particle_view_inputs() {
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
    if(std::this_thread::get_id()!=impl_->renderer_executor)
        throw FormatError("Particle view observation requires the renderer's owning thread");
#endif
    const std::weak_ptr<Impl> owner=impl_;
    return RendererParticleView::issue(device_lease(),[owner](std::size_t draw) {
        auto impl=owner.lock();if(!impl)throw FormatError("Particle view renderer has retired");
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
        if(!impl->particle_renderer)throw FormatError("Particle view has no prepared native subrenderer");
        auto state=impl->particle_renderer->view_inputs(draw);
        state.generation=impl->target_generation;state.surface_width=impl->extent.width;state.surface_height=impl->extent.height;
        return state;
#else
        (void)draw;throw FormatError("Particle view requires compiled original source shaders");
        return RendererParticleViewState{};
#endif
    },[owner](std::uint64_t generation,std::uint64_t revision) {
        auto impl=owner.lock();
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
        return impl && impl->target_generation==generation && impl->particle_renderer &&
            impl->particle_renderer->view_revision()==revision;
#else
        (void)generation;(void)revision;return false;
#endif
    },[owner](std::size_t draw,std::span<const ShaderVector,12> camera,ShaderVector clip) {
        auto impl=owner.lock();if(!impl)throw FormatError("Prepared particle view renderer has retired");
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
        if(!impl->particle_renderer)throw FormatError("Prepared particle view allocation has retired");
        impl->particle_renderer->publish_view(draw,camera,clip);
#else
        (void)draw;(void)camera;(void)clip;throw FormatError("Prepared particle view has no original shaders");
#endif
    });
}
RendererParticleProgram Renderer::particle_program_control() {
    const std::weak_ptr<Impl> owner=impl_;
    return RendererParticleProgram::issue(device_lease(),[owner](std::shared_ptr<const ParticleMaterial> material) {
        auto impl=owner.lock();if(!impl)throw FormatError("Native particle program renderer has retired");
        impl->finish_presentation();
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
        if(!impl->particle_renderer)impl->particle_renderer=std::make_unique<ParticleRenderer>(
            impl->physical,impl->device,impl->queue,impl->queue_family,impl->render_pass,impl->shader_directory,impl->sampler_mirror_clamp);
        auto program=impl->particle_renderer->program(std::move(material));
        program.target_generation=impl->target_generation;return program;
#else
        (void)material;throw FormatError("Native particle program requires its original compiled source shaders");
        return RendererParticleProgramConfiguration{};
#endif
    });
}
std::size_t Renderer::preload_particle_materials(
    std::span<const std::shared_ptr<const ParticleMaterial>> materials) {
    const auto owner=device_lease().acquire();
#ifdef HALO2_PARTICLE_GRAPHICS_AVAILABLE
    impl_->finish_presentation();
    if(std::this_thread::get_id()!=impl_->renderer_executor)
        throw FormatError("Particle resource preparation requires the renderer's owning thread");
    if(materials.empty())return 0;
    if(!impl_->particle_renderer)impl_->particle_renderer=std::make_unique<ParticleRenderer>(
        impl_->physical,impl_->device,impl_->queue,impl_->queue_family,impl_->render_pass,impl_->shader_directory,impl_->sampler_mirror_clamp);
    std::size_t admitted{};
    for(const auto& material:materials) {
        std::string diagnostic;
        admitted+=impl_->particle_renderer->try_program(material,diagnostic).has_value();
    }
    for(const auto& diagnostic:impl_->particle_renderer->take_resource_diagnostics())
        std::cerr<<"Particle resource: "<<diagnostic<<'\n';
    return admitted;
#else
    (void)materials;return 0;
#endif
}
RendererDepthMode Renderer::depth_mode_control() {
    const std::weak_ptr<Impl> owner=impl_;
    return RendererDepthMode::issue(device_lease(),[owner](RendererDepthSetting setting,std::uint32_t value) {
        auto impl=owner.lock();
        if(!impl || (setting==RendererDepthSetting::Mode && value!=2) ||
           (setting==RendererDepthSetting::WriteEnable && value!=1) ||
           (setting==RendererDepthSetting::Function && value!=0x203) ||
           (setting==RendererDepthSetting::Bias && value!=0))
            throw FormatError("Native renderer cold depth setting is unsupported");
        VkImageFormatProperties properties;
        if(impl->depth_format!=source_depth_format || !impl->depth || !impl->depth_memory ||
           !impl->depth_attachment_view || !impl->pipeline ||
           !source_depth_supported(impl->physical,properties))
            throw FormatError("Native renderer lacks its live integer W-depth attachment");
        // Only already-realized cold defaults are admitted. Nondefault
        // authored passes retain their existing independent pipeline states.
        switch(setting) {
            case RendererDepthSetting::Mode:impl->source_depth_mode=value;break;
            case RendererDepthSetting::WriteEnable:impl->source_depth_write=value;break;
            case RendererDepthSetting::Function:impl->source_depth_function=value;break;
            case RendererDepthSetting::Bias:impl->source_depth_bias=value;break;
        }
        return RendererDepthConfiguration{impl->source_depth_mode,std::uint32_t(impl->depth_format),24,8,
            std::bit_cast<std::uint64_t>(impl->depth),
            NativeRuntimeAddress{std::uint64_t(reinterpret_cast<std::uintptr_t>(&impl->source_depth_mode))},
            impl->source_depth_write,impl->source_depth_function,impl->source_depth_bias};
    });
}
RendererOutputState Renderer::output_state_control() {
    const std::weak_ptr<Impl> owner=impl_;
    return RendererOutputState::issue(device_lease(),[owner](RendererOutputSetting setting,std::uint32_t value) {
        auto impl=owner.lock();const auto index=unsigned(setting);
        if(!impl || index>=renderer_cold_output_values.size() || value!=renderer_cold_output_values[index])
            throw FormatError("Native renderer cold output setting is unsupported");
        if(!impl->pipeline || !impl->material_buffer || !impl->material_mapping || impl->material_uniforms.empty())
            throw FormatError("Native renderer lacks its live pipeline or material output storage");
        // These defaults are already realized in the main pipeline and shader
        // constants. Authored material passes keep their own output policies.
        impl->source_output_state[index]=value;
        return RendererOutputConfiguration{impl->source_output_state,std::bit_cast<std::uint64_t>(impl->pipeline),
            NativeRuntimeAddress{std::uint64_t(reinterpret_cast<std::uintptr_t>(impl->source_output_state.data()))},
            NativeRuntimeAddress{std::uint64_t(reinterpret_cast<std::uintptr_t>(impl->material_mapping))}};
    });
}
RendererTextureCoordinates Renderer::texture_coordinate_control() {
    const std::weak_ptr<Impl> owner=impl_;
    return RendererTextureCoordinates::issue(device_lease(),[owner](unsigned stage,std::uint32_t value) {
        auto impl=owner.lock();
        if(!impl || stage>=4 || value!=stage)
            throw FormatError("Native renderer cold texture-coordinate selection is unsupported");
        if(!impl->pipeline || !impl->material_buffer || !impl->material_mapping || impl->material_uniforms.empty())
            throw FormatError("Native renderer lacks its live programmable coordinate pipeline or storage");
        // Existing world_vertex.glsl reads vpOut[9+i] for programmable stages;
        // texgen is absent. Admit only that realized identity contract.
        impl->source_coordinate_registers[stage]=9+value;
        return RendererTextureCoordinateConfiguration{impl->source_coordinate_registers,
            std::bit_cast<std::uint64_t>(impl->pipeline),sizeof(Impl::MaterialUniform),
            NativeRuntimeAddress{std::uint64_t(reinterpret_cast<std::uintptr_t>(impl->source_coordinate_registers.data()))},
            NativeRuntimeAddress{std::uint64_t(reinterpret_cast<std::uintptr_t>(impl->material_mapping))}};
    });
}
RendererTargets Renderer::target_resources() {
    const std::weak_ptr<Impl> owner=impl_;
    if(!impl_)throw FormatError("Native renderer target owner has retired");
    const std::shared_ptr<const std::uint64_t> generation(impl_,&impl_->target_generation);
    return RendererTargets::issue(device_lease(),[owner] {
        auto impl=owner.lock();
        if(!impl || !impl->swapchain || impl->images.empty() || impl->images.size()!=impl->views.size() ||
           !impl->depth || !impl->depth_attachment_view || !impl->extent.width || !impl->extent.height)
            throw FormatError("Native renderer target attachments are unavailable");
        const auto address=[](const auto* p) {
            return NativeRuntimeAddress{std::uint64_t(reinterpret_cast<std::uintptr_t>(p))};
        };
        RendererTargetBank bank;bank.generation=impl->target_generation;
        bank.last_submitted_color=impl->last_submitted_color;
        bank.presentation_images=std::uint32_t(impl->presentation_images.size());
        bank.source_double_buffer=impl->source_double_buffer;
        bank.source_frames_submitted=impl->source_frames_submitted;
        bank.next_source_color=std::uint32_t(impl->source_frames_submitted&1u);
        const std::uint32_t color_usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|
            (!impl->scene_targets.empty()?VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT:
                impl->can_capture?VK_IMAGE_USAGE_TRANSFER_SRC_BIT:0)|(impl->source_double_buffer?VK_IMAGE_USAGE_SAMPLED_BIT:0);
        for(std::size_t i=0;i<impl->images.size();++i) {
            if(!impl->images[i] || !impl->views[i])throw FormatError("Native renderer color target is absent");
            bank.color.push_back({std::bit_cast<std::uint64_t>(impl->images[i]),std::bit_cast<std::uint64_t>(impl->views[i]),
                address(&impl->images[i]),address(&impl->views[i]),std::uint32_t(impl->format),
                impl->extent.width,impl->extent.height,color_usage,VK_SAMPLE_COUNT_1_BIT,1,1});
        }
        bank.depth_stencil={std::bit_cast<std::uint64_t>(impl->depth),std::bit_cast<std::uint64_t>(impl->depth_attachment_view),
            address(&impl->depth),address(&impl->depth_attachment_view),std::uint32_t(impl->depth_format),
            impl->extent.width,impl->extent.height,source_depth_usage,VK_SAMPLE_COUNT_1_BIT,1,1};
        return bank;
    },generation,[owner](std::uint32_t count) {
        const auto impl=owner.lock();
        if(!impl || count!=2)throw FormatError("Native source color-buffer configuration is unavailable");
        if(impl->source_double_buffer)return;
        int width{},height{};SDL_Vulkan_GetDrawableSize(impl->window,&width,&height);
        if(width<=0 || height<=0)throw FormatError("Native source color buffers require a live drawable");
        VkSurfaceCapabilitiesKHR capabilities;
        check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(impl->physical,impl->surface,&capabilities),"query native source presentation capabilities");
        if(!(capabilities.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT))
            throw FormatError("Native source color buffers require presentation transfer support");
        impl->source_double_buffer=true;impl->source_frames_submitted=0;
        if(!impl->create_swapchain())throw FormatError("Native source color buffers could not be realized");
    },[owner](std::uint32_t slot) {
        const auto impl=owner.lock();
        if(!impl)throw FormatError("Native source color readback owner has retired");
        return impl->source_color_pixels(slot);
    },[owner]() -> SourceWeatherDepthAlias& {
        const auto impl=owner.lock();
        if(!impl || !impl->source_double_buffer || impl->images.size()!=2 || !impl->depth ||
           impl->depth_format!=VK_FORMAT_D24_UNORM_S8_UINT)
            throw FormatError("Native source depth aliases lack their actual color/depth owner");
        if(!impl->source_framebuffer_depth_aliases) {
            auto aliases=std::make_unique<SourceWeatherDepthAlias>(SourceWeatherDepthAliasContext{
                impl->physical,impl->device,impl->queue_family,impl->shader_directory});
            aliases->prepare(impl->extent);
            impl->source_framebuffer_depth_aliases=std::move(aliases);
        }
        return *impl->source_framebuffer_depth_aliases;
    });
}
RendererTexturePairFactory Renderer::texture_pair_factory() {
    return RendererTexturePairFactory::issue(device_lease(),impl_->physical,impl_->queue_family);
}
RendererAuxTextureFactory Renderer::aux_texture_factory() {
    return RendererAuxTextureFactory::issue(device_lease(),impl_->physical,impl_->queue_family);
}
RendererDebugTextureFactory Renderer::debug_texture_factory() {
    return RendererDebugTextureFactory::issue(device_lease(),impl_->physical,impl_->queue_family);
}
void Renderer::update_material_constants(std::span<const Material> materials) { impl_->update_material_constants(materials); }
void Renderer::update_material_constants(std::span<const Material> materials,std::span<const unsigned> active) {
    impl_->update_material_constants(materials,active);
}
void Renderer::scene_clear_color(Vec3 color) {
    for(auto value:{color.x,color.y,color.z})
        if(!std::isfinite(value) || value<0 || value>1)
            throw std::runtime_error("invalid scene clear color");
    impl_->scene_clear=color;
}
void Renderer::scene_atmosphere(MenuAtmosphere fog,BspAtmosphere source) {
    impl_->set_atmosphere(std::move(fog),std::move(source));
}
void Renderer::scene_bsp_atmosphere(const BspAtmosphere &fog) { impl_->set_bsp_atmosphere(fog); }
void Renderer::source_fog_controls(SourceFogDrawControls controls) { impl_->fog_draw_controls=controls; }
std::optional<BspPostprocessState> Renderer::bsp_postprocess_state() const {
    if(impl_->bsp_postprocess)return impl_->bsp_postprocess->persistent_state();
    return impl_->bsp_postprocess_state;
}
void Renderer::restore_bsp_postprocess_state(const BspPostprocessState &state) {
    impl_->bsp_postprocess_state=state;
    if(impl_->bsp_postprocess)impl_->bsp_postprocess->restore_state(state);
}
void Renderer::scene_color_filter(std::optional<PixelProgram> program) {
    impl_->scene_filter=std::move(program);
}
void Renderer::scene_light_volumes(std::vector<LightVolumeInstance> instances,
    std::shared_ptr<const ShaderFunctionTables> tables) {
    if(instances.size()>1024 || (!instances.empty() && !tables))
        throw FormatError("invalid title light-volume scene");
    impl_->light_volumes=std::move(instances);impl_->light_volume_tables=std::move(tables);
}
void Renderer::scene_particles(std::vector<ParticleDraw> draws) {
#ifndef HALO2_PARTICLE_GRAPHICS_AVAILABLE
    if(!draws.empty())throw FormatError("native particle graphics requires the original disc vertex program at build time");
#endif
    unsigned boundary=0;
    for(const auto &draw:draws) {
        if(!draw.material || draw.before_light_volume<boundary)
            throw FormatError("particle scene must supply original ordered draw state");
        boundary=draw.before_light_volume;
    }
    impl_->particle_draws=std::move(draws);
}
void Renderer::scene_bloom_threshold(float threshold) {
    if(!std::isfinite(threshold))throw FormatError("nonfinite title bloom threshold");
    impl_->bloom_threshold=threshold;
}
void Renderer::campaign_cinematic_bloom(bool cinematic,const CinematicBloomOverride &override) {
    impl_->campaign_cinematic=cinematic;impl_->campaign_bloom=override;
}
void Renderer::campaign_cinematic_crossfade(const CinematicCrossfadeFrame &frame) {
    if(!impl_->can_capture)throw FormatError("Cinematic crossfade requires readable scene color targets");
    if(!impl_->cinematic_crossfade)
        impl_->cinematic_crossfade=std::make_unique<CinematicCrossfadeRender>(CinematicCrossfadeRenderContext{
            impl_->device,impl_->physical,impl_->format,impl_->fog_pass,impl_->shader_directory,impl_->extent});
    impl_->campaign_crossfade=frame;
}
bool Renderer::cinematic_crossfade_captured()const{return impl_->campaign_capture_completed;}
void Renderer::campaign_cinematic_letterbox_aspect(std::optional<float> aspect) {
    if(aspect && (!std::isfinite(*aspect) || !(*aspect>0)))
        throw FormatError("Cinematic letterbox requires its positive authored observer aspect");
    impl_->campaign_letterbox_aspect=aspect;
}
std::string Renderer::device_name() const { return impl_->gpu; }
SourceWorldDeviceState Renderer::source_world_device_state() const { return impl_->source_world_device; }
bool Renderer::prepare_world_targets(const std::function<void()>& while_rebuilding, WorldDrawable *drawable,
    bool poll_queries) {
    if(std::this_thread::get_id()!=impl_->renderer_executor)
        throw FormatError("World target preparation requires its actual Renderer thread");
    impl_->pending_drawable.store(0);
    if(drawable)*drawable={};
    const auto device=device_lease();
    const auto owned=device.acquire();
    if(SDL_GetWindowFlags(impl_->window)&SDL_WINDOW_MINIMIZED)return false;
    impl_->finish_presentation(false);
    if(impl_->present_invalidated)impl_->dirty=true;
    if(!impl_->frame_has_game_world){impl_->frame_has_game_world=true;impl_->dirty=true;}
    const auto display=*impl_->shared_display;
    if(display.internal_width!=impl_->active_internal_width || display.internal_height!=impl_->active_internal_height ||
       display.upscaler!=impl_->active_upscaler || display.upscaling_quality!=impl_->active_upscaling_quality ||
       display.detail!=impl_->active_detail)impl_->dirty=true;
    bool ready=!impl_->dirty && impl_->swapchain;
    if(!ready) {
        // Acquire target uses only after this join. A resize reported by the
        // callback must invalidate both the lease and this drawable sample.
        // Both swapchain construction and display validation use this one
        // SDL sample. The worker can run alongside the owner's event pump.
        const auto size=impl_->sample_drawable();
        const auto rebuild=[&]{ready=impl_->create_swapchain(false,&size);};
        if(while_rebuilding)native_overlap_run(rebuild,while_rebuilding);
        else rebuild();
    }
    if(ready && drawable) {
        drawable->width=impl_->world_drawable.width;
        drawable->height=impl_->world_drawable.height;
    }
    // Poll only the previous submission's Vulkan pools. The simulation
    // thread retains the WORLD metadata, generation validation and delivery.
    // Even VK_QUERY_RESULT_WITH_AVAILABILITY_BIT can enter a slow driver.
    // A submit, resize or retirement invalidates the one-use poll result.
    const bool poll=ready && poll_queries && while_rebuilding && impl_->lens_queries && impl_->lens_queries->pending();
    if(poll) {
        impl_->touch_lens_queries();
        if(drawable)drawable->polled_queries=true;
        native_overlap_run([&]{impl_->poll_lens_queries();},while_rebuilding);
        impl_->lens_queries_polled=true;
    }
    if(ready && drawable) {
        if(impl_->dirty || !impl_->swapchain || !device.valid())return false;
        if(impl_->issued_drawable==std::numeric_limits<std::uint64_t>::max())
            throw FormatError("World drawable ticket exhausted");
        drawable->owner_=impl_;
        drawable->device_=device;
        drawable->generation_=impl_->target_generation;
        drawable->ticket_=++impl_->issued_drawable;
        impl_->prepared_queries_polled=poll;
        impl_->pending_drawable.store(drawable->ticket_);
    }
    return ready;
}
RendererDeviceLease Renderer::device_lease() {
    if(!impl_->device || !impl_->physical || !impl_->queue || !impl_->render_pass || !impl_->depth_view ||
       impl_->depth_format!=VK_FORMAT_D24_UNORM_S8_UINT ||
       (impl_->format!=VK_FORMAT_B8G8R8A8_UNORM && impl_->format!=VK_FORMAT_R8G8B8A8_UNORM))
        throw FormatError("Source device binding requires the live native classic color/depth renderer");
    if(!device_lease_.valid())
        device_lease_=RendererDeviceLease::create(NativeRuntimeAddress{reinterpret_cast<std::uintptr_t>(impl_->device)},impl_);
    return device_lease_;
}
} // namespace halo2

namespace halo2 { std::string Renderer::validate_display_settings(const DisplaySettings &s) const { return impl_->prepare_display(s); } }
