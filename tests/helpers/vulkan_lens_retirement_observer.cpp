#include "vulkan_lens_retirement_observer.hpp"
#include <atomic>
#include <cstddef>
#include <vulkan/vulkan.h>

namespace {
thread_local bool observing{};
thread_local VulkanLensRetirementCalls calls;
#ifdef HALO2_VULKAN_LENS_POLL_CONTROL
std::atomic_bool defer{};
std::atomic<unsigned> pending{},reads{},waits{};
#endif
void on_wait(){
    if(observing)++calls.waits;
#ifdef HALO2_VULKAN_LENS_POLL_CONTROL
    if(defer)++waits;
#endif
}
}
#ifdef HALO2_VULKAN_LENS_POLL_CONTROL
void begin_vulkan_lens_deferred_poll() noexcept {
    pending=0;reads=0;waits=0;defer=true;
}
VulkanLensDeferredCalls end_vulkan_lens_deferred_poll() noexcept {
    defer=false;
    return {pending.load(),reads.load(),waits.load()};
}
#endif
void begin_vulkan_lens_retirement_observation() noexcept {calls={};observing=true;}
VulkanLensRetirementCalls end_vulkan_lens_retirement_observation() noexcept {observing=false;return calls;}
extern "C" {
VKAPI_ATTR VkResult VKAPI_CALL __real_vkDeviceWaitIdle(VkDevice);
VKAPI_ATTR VkResult VKAPI_CALL __real_vkQueueWaitIdle(VkQueue);
VKAPI_ATTR VkResult VKAPI_CALL __real_vkWaitForFences(VkDevice,std::uint32_t,const VkFence*,VkBool32,std::uint64_t);
VKAPI_ATTR VkResult VKAPI_CALL __real_vkGetFenceStatus(VkDevice,VkFence);
VKAPI_ATTR VkResult VKAPI_CALL __wrap_vkGetFenceStatus(VkDevice device,VkFence fence){
#ifdef HALO2_VULKAN_LENS_POLL_CONTROL
    if(defer) {
        VkFenceCreateInfo info{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        VkFence unsignaled{};
        const auto created=vkCreateFence(device,&info,nullptr,&unsignaled);
        if(created!=VK_SUCCESS)return created;
        const auto status=__real_vkGetFenceStatus(device,unsignaled);
        vkDestroyFence(device,unsignaled,nullptr);
        if(status==VK_NOT_READY)++pending;
        return status;
    }
#endif
    const auto status=__real_vkGetFenceStatus(device,fence);
    if(observing){++calls.fence_checks;calls.fence_ready+=status==VK_SUCCESS;}
    return status;
}
VKAPI_ATTR void VKAPI_CALL __real_vkDestroyBuffer(VkDevice,VkBuffer,const VkAllocationCallbacks *);
VKAPI_ATTR void VKAPI_CALL __real_vkFreeMemory(VkDevice,VkDeviceMemory,const VkAllocationCallbacks *);
VKAPI_ATTR void VKAPI_CALL __real_vkDestroyPipeline(VkDevice,VkPipeline,const VkAllocationCallbacks *);
VKAPI_ATTR void VKAPI_CALL __real_vkDestroyPipelineLayout(VkDevice,VkPipelineLayout,const VkAllocationCallbacks *);
VKAPI_ATTR void VKAPI_CALL __real_vkDestroyQueryPool(VkDevice,VkQueryPool,const VkAllocationCallbacks *);
VKAPI_ATTR VkResult VKAPI_CALL __real_vkGetQueryPoolResults(VkDevice,VkQueryPool,std::uint32_t,std::uint32_t,
    std::size_t,void *,VkDeviceSize,VkQueryResultFlags);
VKAPI_ATTR VkResult VKAPI_CALL __wrap_vkDeviceWaitIdle(VkDevice device){
    on_wait();return __real_vkDeviceWaitIdle(device);
}
VKAPI_ATTR VkResult VKAPI_CALL __wrap_vkQueueWaitIdle(VkQueue queue){
    on_wait();return __real_vkQueueWaitIdle(queue);
}
VKAPI_ATTR VkResult VKAPI_CALL __wrap_vkWaitForFences(VkDevice device,std::uint32_t n,
    const VkFence *fences,VkBool32 all,std::uint64_t timeout){
    on_wait();return __real_vkWaitForFences(device,n,fences,all,timeout);
}
VKAPI_ATTR void VKAPI_CALL __wrap_vkDestroyBuffer(VkDevice device,VkBuffer buffer,const VkAllocationCallbacks *allocator){
    if(observing)++calls.buffers;__real_vkDestroyBuffer(device,buffer,allocator);
}
VKAPI_ATTR void VKAPI_CALL __wrap_vkFreeMemory(VkDevice device,VkDeviceMemory memory,const VkAllocationCallbacks *allocator){
    if(observing)++calls.memory;__real_vkFreeMemory(device,memory,allocator);
}
VKAPI_ATTR void VKAPI_CALL __wrap_vkDestroyPipeline(VkDevice device,VkPipeline pipeline,const VkAllocationCallbacks *allocator){
    if(observing)++calls.pipelines;__real_vkDestroyPipeline(device,pipeline,allocator);
}
VKAPI_ATTR void VKAPI_CALL __wrap_vkDestroyPipelineLayout(VkDevice device,VkPipelineLayout layout,const VkAllocationCallbacks *allocator){
    if(observing)++calls.layouts;__real_vkDestroyPipelineLayout(device,layout,allocator);
}
VKAPI_ATTR void VKAPI_CALL __wrap_vkDestroyQueryPool(VkDevice device,VkQueryPool pool,const VkAllocationCallbacks *allocator){
    if(observing)++calls.pools;__real_vkDestroyQueryPool(device,pool,allocator);
}
VKAPI_ATTR VkResult VKAPI_CALL __wrap_vkGetQueryPoolResults(VkDevice device,VkQueryPool pool,std::uint32_t first,
    std::uint32_t count,std::size_t bytes,void *data,VkDeviceSize stride,VkQueryResultFlags flags){
#ifdef HALO2_VULKAN_LENS_POLL_CONTROL
    if(defer)++reads;
#endif
    if(observing)++calls.query_reads;return __real_vkGetQueryPoolResults(device,pool,first,count,bytes,data,stride,flags);
}
}
