#include "halo2/source_world_draw_storage.hpp"
#include "halo2/cache.hpp"
#include "rendering/renderer/renderer_shadow_bitmap_pages.hpp"
#include <cstring>
#include <iostream>
#include <map>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace {
template<class T>T handle(std::uintptr_t value) {
    if constexpr(std::is_pointer_v<T>)return reinterpret_cast<T>(value);
    else return static_cast<T>(value);
}
template<class T>std::uintptr_t key(T value) {
    if constexpr(std::is_pointer_v<T>)return reinterpret_cast<std::uintptr_t>(value);
    else return value;
}
using ImageKey=std::pair<unsigned,unsigned>;
struct Driver {
    std::uintptr_t next=100;
    unsigned updates{},copies{},resets{},allocations{},uniform_writes{};
    bool fail_pool{},fail_allocation{},fail_map{};
    std::map<std::uintptr_t,VkDeviceSize> buffers;
    std::map<std::uintptr_t,std::uintptr_t> backing;
    std::map<std::uintptr_t,std::vector<std::byte>> memory;
    std::map<std::uintptr_t,std::map<ImageKey,VkDescriptorImageInfo>> images;
    std::map<std::pair<std::uintptr_t,unsigned>,VkDescriptorBufferInfo> uniforms;
} driver;
void check(bool value,const char* message) {if(!value)throw std::runtime_error(message);}
bool same(const VkDescriptorImageInfo& a,const VkDescriptorImageInfo& b) {
    return a.sampler==b.sampler && a.imageView==b.imageView && a.imageLayout==b.imageLayout;
}
template<class F>void rejects(F&& fn) {
    const auto calls=driver.updates;
    try{fn();}catch(const halo2::FormatError&){check(driver.updates==calls,"rejected frame changed live descriptors");return;}
    throw std::runtime_error("invalid per-draw image bank was accepted");
}
void metadata() {
    using halo2::detail::shadow_bitmap_page_matches;
    halo2::Texture source{1,1,11,{std::byte{1},std::byte{2},std::byte{3},std::byte{4}},{{1,1,0,4}}};
    auto shape=source;shape.pixels.clear();const auto pin=source.pixels.fingerprint();
    const auto matches=[&](const auto& value,std::uint64_t hash,unsigned mips=1,bool authored=true,bool mutated=false) {
        return shadow_bitmap_page_matches(source,value,hash,mips,authored,mutated);
    };
    check(matches(shape,pin),"actual uploaded source page rejected");
    check(!matches(shape,pin^1),"another object's bitmap pixels were accepted");
    check(!matches(shape,pin,2),"different mip count accepted");
    check(!matches(shape,pin,1,false),"fallback image accepted as authored frame");
    check(!matches(shape,pin,1,true,true),"mutated uploaded frame accepted");
    auto wrong=shape;wrong.mips[0].offset=1;check(!matches(wrong,pin),"different mip layout accepted");
    wrong=shape;wrong.layers=6;check(!matches(wrong,pin),"different image dimensions accepted");
    wrong=shape;wrong.depth=1;check(!matches(wrong,pin),"different volume owner accepted");
    wrong=shape;wrong.pixels={std::byte{1}};check(!matches(wrong,pin),"unretired CPU pixels accepted as uploaded shape");
    source.pixels[0]^=std::byte{1};check(!matches(shape,pin),"stale source frame identity accepted");
}
void isolation(bool reuse) {
    using namespace halo2;
    const auto device=handle<VkDevice>(1);
    const auto physical=handle<VkPhysicalDevice>(2);
    const auto resident=handle<VkDescriptorSet>(3);const auto sampler=handle<VkSampler>(4);
    auto& original=driver.images[key(resident)];
    for(unsigned table=0;table<3;++table)for(unsigned stage=0;stage<4;++stage)
        original[{table?table+4:stage,table?stage:0}]={sampler,handle<VkImageView>(10+table*4+stage),VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    const auto snapshot=original;
    const auto initial_copies=driver.copies,initial_resets=driver.resets,initial_allocations=driver.allocations;
    const auto initial_uniform_writes=driver.uniform_writes;
    SourceWorldDrawDescriptorStats stats;
    SourceWorldDrawStorage storage({device,physical,handle<VkDescriptorSetLayout>(5),32,reuse,&stats});
    std::array<std::byte,32> uniform{};
    std::array<SourceWorldDrawUpload,2> draws;
    for(auto& draw:draws){draw.resident=resident;draw.material_uniform=uniform;draw.vertex_bank.range={34,158,0,0};}
    const auto selected=[&](unsigned frame) {
        return SourceWorldDrawStageImages{sampler,handle<VkImageView>(50+frame),handle<VkImageView>(60),handle<VkImageView>(61)};
    };
    draws[0].stage_images[0]=selected(0);draws[1].stage_images[0]=selected(1);
    auto upload=storage.upload(draws);std::vector<VkDescriptorSet> first(upload.begin(),upload.end());
    check(first.size()==2 && first[0]!=first[1],"same-material owners shared a mutable descriptor");
    for(unsigned owner=0;owner<2;++owner) {
        const auto& bank=driver.images.at(key(first[owner]));
        check(bank.at({0,0}).imageView==handle<VkImageView>(50+owner),"selected owner frame was not bound");
        check(bank.at({5,0}).imageView==handle<VkImageView>(60) && bank.at({6,0}).imageView==handle<VkImageView>(61),
              "inactive cube/volume fallbacks were lost");
        for(unsigned stage=1;stage<4;++stage)for(unsigned table=0;table<3;++table) {
            const ImageKey index{table?table+4:stage,table?stage:0};
            check(same(bank.at(index),snapshot.at(index)),"another stage's resident image changed");
        }
    }
    check(driver.uniforms.at({key(first[0]),4}).offset!=driver.uniforms.at({key(first[1]),4}).offset,
          "per-owner material constants shared a UBO slice");
    for(const auto& [index,image]:snapshot)check(same(driver.images.at(key(resident)).at(index),image),"global resident set changed");
    // A completed fence permits the next upload to recycle storage; the
    // selected images reverse without carrying either previous owner forward.
    draws[0].stage_images[0]=selected(1);draws[1].stage_images[0]=selected(0);
    const auto new_resident_view=handle<VkImageView>(80);
    original.at({2,0}).imageView=new_resident_view;
    check(storage.upload({}).empty(),"empty frame exposed a retired draw");
    upload=storage.upload(draws);
    check((first[0]==upload[0] && first[1]==upload[1])==reuse,"descriptor set reuse policy was not selected");
    check(driver.images.at(key(upload[0])).at({0,0}).imageView==handle<VkImageView>(51) &&
          driver.images.at(key(upload[1])).at({0,0}).imageView==handle<VkImageView>(50),"reused per-owner frame selection leaked");
    check(driver.images.at(key(upload[0])).at({2,0}).imageView==new_resident_view,
          "resident descriptor updated in place did not refresh the draw set");
    auto invalid=draws[0];invalid.stage_images[0]->cube=VK_NULL_HANDLE;rejects([&]{storage.upload({&invalid,1});});
    invalid=draws[0];invalid.stage_images[0]->sampler=VK_NULL_HANDLE;rejects([&]{storage.upload({&invalid,1});});
    invalid=draws[0];invalid.target_view=handle<VkImageView>(70);invalid.target_sampler=sampler;
    rejects([&]{storage.upload({&invalid,1});});
    invalid.stage_images[0].reset();invalid.stage_images[1]=selected(1);upload=storage.upload({&invalid,1});
    check(upload.size()==1,"shrunk frame exposed a retired descriptor");
    check(driver.images.at(key(upload[0])).at({0,0}).imageView==handle<VkImageView>(70),"external target was displaced by another stage");
    check(driver.images.at(key(upload[0])).at({1,0}).imageView==handle<VkImageView>(51),"independent animated stage was not selected");
    check(driver.copies-initial_copies==6*5 && driver.resets-initial_resets==(reuse?0u:3u) &&
          driver.allocations-initial_allocations==(reuse?1u:3u),"unexpected upload ownership/lifecycle calls");
    // Reactivate the second slot after a single external-target draw. No
    // selected image or retired target may survive in either slot.
    auto second_uniform=uniform;
    uniform.front()=std::byte{11};second_uniform.back()=std::byte{22};
    draws[1].material_uniform=second_uniform;
    draws[0].vertex_bank.constants.front()[1]=3.5f;
    draws[1].vertex_bank.constants.back()[2]=-4.5f;
    for(auto& draw:draws)draw.stage_images[0].reset();
    upload=storage.upload(draws);
    check(upload.size()==2 && (!reuse || (first[0]==upload[0] && first[1]==upload[1])),
          "retained descriptor slots were not restored after shrinking");
    for(unsigned owner=0;owner<2;++owner) {
        const auto set=key(upload[owner]);
        for(const auto& [index,image]:original)
            check(same(driver.images.at(set).at(index),image),"regrown draw retained a stale target or image");
        const auto payload=[&](unsigned binding,std::span<const std::byte> expected) {
            const auto& slice=driver.uniforms.at({set,binding});
            const auto& bytes=driver.memory.at(driver.backing.at(key(slice.buffer)));
            check(slice.range==expected.size() && slice.offset<=bytes.size() &&
                  expected.size()<=bytes.size()-slice.offset &&
                  std::memcmp(bytes.data()+slice.offset,expected.data(),expected.size())==0,
                  "retired uniform slice retained stale payload");
        };
        payload(4,draws[owner].material_uniform);
        payload(7,std::as_bytes(std::span{&draws[owner].vertex_bank,1}));
    }
    check(stats.pools==1 && stats.uploads==4 && stats.uploaded_sets==7 && stats.reused_sets==(reuse?5u:0u) &&
          stats.allocated_sets==(reuse?2u:7u) && stats.resets==(reuse?0u:4u) && stats.allocation_calls==(reuse?1u:4u),
          "descriptor reuse counters included empty, rejected or retired draws");
    check(driver.copies-initial_copies==6*7 && driver.resets-initial_resets==stats.resets &&
          driver.allocations-initial_allocations==stats.allocation_calls &&
          driver.uniform_writes-initial_uniform_writes==2*stats.allocated_sets,"descriptor counters differ from driver calls");
    if(reuse) {
        const std::array expanded{draws[0],draws[1],draws[0]};
        const auto old_material=driver.uniforms.at({key(first[0]),4}).buffer;
        const auto fails=[&] {
            try{storage.upload(expanded);}catch(const std::runtime_error&){return;}
            throw std::runtime_error("Vulkan allocation failure was not propagated");
        };
        driver.fail_pool=true;fails();
        driver.fail_allocation=true;fails();
        driver.fail_map=true;fails(); // Allocated sets without initialized uniform descriptors.
        upload=storage.upload(expanded);
        check(upload.size()==3 && upload[0]!=first[0],"growth did not publish all new sets after retry");
        check(stats.pools==2 && stats.allocation_calls==2 && stats.allocated_sets==5 &&
              stats.uploads==5 && stats.uploaded_sets==10 && stats.reused_sets==5,
              "failed or uninitialized upload counted as retained descriptors");
        const auto material=driver.uniforms.at({key(upload[0]),4}).buffer;
        check(material!=old_material && driver.uniforms.at({key(upload[2]),4}).buffer==material &&
              driver.uniforms.at({key(upload[2]),4}).offset==64,"growth failed to bind the new per-draw uniform slices");
    }
}
}

extern "C" {
VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceProperties(VkPhysicalDevice,VkPhysicalDeviceProperties* p) {
    *p={};p->limits.maxUniformBufferRange=65536;p->limits.minUniformBufferOffsetAlignment=16;
}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateBuffer(VkDevice,const VkBufferCreateInfo* p,const VkAllocationCallbacks*,VkBuffer* out) {
    *out=handle<VkBuffer>(driver.next++);driver.buffers[key(*out)]=p->size;return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL vkGetBufferMemoryRequirements(VkDevice,VkBuffer b,VkMemoryRequirements* p) {
    *p={driver.buffers.at(key(b)),16,1};
}
VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceMemoryProperties(VkPhysicalDevice,VkPhysicalDeviceMemoryProperties* p) {
    *p={};p->memoryTypeCount=1;p->memoryTypes[0].propertyFlags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
}
VKAPI_ATTR VkResult VKAPI_CALL vkAllocateMemory(VkDevice,const VkMemoryAllocateInfo* p,const VkAllocationCallbacks*,VkDeviceMemory* out) {
    *out=handle<VkDeviceMemory>(driver.next++);driver.memory[key(*out)].resize(p->allocationSize);return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL vkBindBufferMemory(VkDevice,VkBuffer b,VkDeviceMemory m,VkDeviceSize offset) {
    check(offset==0,"unexpected mock buffer offset");driver.backing[key(b)]=key(m);return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateDescriptorPool(VkDevice,const VkDescriptorPoolCreateInfo*,const VkAllocationCallbacks*,VkDescriptorPool* out) {
    if(driver.fail_pool){driver.fail_pool=false;return VK_ERROR_OUT_OF_DEVICE_MEMORY;}
    *out=handle<VkDescriptorPool>(driver.next++);return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL vkResetDescriptorPool(VkDevice,VkDescriptorPool,VkDescriptorPoolResetFlags){++driver.resets;return VK_SUCCESS;}
VKAPI_ATTR VkResult VKAPI_CALL vkAllocateDescriptorSets(VkDevice,const VkDescriptorSetAllocateInfo* p,VkDescriptorSet* out) {
    if(driver.fail_allocation){driver.fail_allocation=false;return VK_ERROR_OUT_OF_POOL_MEMORY;}
    ++driver.allocations;
    for(unsigned n=0;n<p->descriptorSetCount;++n)out[n]=handle<VkDescriptorSet>(driver.next++);return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL vkMapMemory(VkDevice,VkDeviceMemory m,VkDeviceSize at,VkDeviceSize,VkMemoryMapFlags,void** out) {
    if(driver.fail_map){driver.fail_map=false;return VK_ERROR_MEMORY_MAP_FAILED;}
    *out=driver.memory.at(key(m)).data()+at;return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL vkUnmapMemory(VkDevice,VkDeviceMemory){}
VKAPI_ATTR void VKAPI_CALL vkDestroyDescriptorPool(VkDevice,VkDescriptorPool,const VkAllocationCallbacks*){}
VKAPI_ATTR void VKAPI_CALL vkDestroyBuffer(VkDevice,VkBuffer b,const VkAllocationCallbacks*) {
    driver.buffers.erase(key(b));driver.backing.erase(key(b));
}
VKAPI_ATTR void VKAPI_CALL vkFreeMemory(VkDevice,VkDeviceMemory m,const VkAllocationCallbacks*){driver.memory.erase(key(m));}
VKAPI_ATTR void VKAPI_CALL vkUpdateDescriptorSets(VkDevice,unsigned count,const VkWriteDescriptorSet* writes,unsigned copies,const VkCopyDescriptorSet* copy) {
    ++driver.updates;driver.copies+=copies;
    for(unsigned n=0;n<copies;++n)for(unsigned j=0;j<copy[n].descriptorCount;++j)
        driver.images[key(copy[n].dstSet)][{copy[n].dstBinding,copy[n].dstArrayElement+j}]=
            driver.images.at(key(copy[n].srcSet)).at({copy[n].srcBinding,copy[n].srcArrayElement+j});
    for(unsigned n=0;n<count;++n) {
        const auto& write=writes[n];
        if(write.pImageInfo)for(unsigned j=0;j<write.descriptorCount;++j)
            driver.images[key(write.dstSet)][{write.dstBinding,write.dstArrayElement+j}]=write.pImageInfo[j];
        else if(write.pBufferInfo) {
            ++driver.uniform_writes;
            driver.uniforms[{key(write.dstSet),write.dstBinding}]=*write.pBufferInfo;
        }
    }
}
}
int main(){try{metadata();isolation(false);isolation(true);std::cout<<"per-owner frame descriptors and uploaded image identity passed\n";return 0;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
