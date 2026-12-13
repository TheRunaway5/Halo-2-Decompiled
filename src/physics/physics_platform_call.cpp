#include "halo2/physics_platform_call.hpp"
#include "platform/source_process_heap_platform_bindings.hpp"
#include <algorithm>

namespace halo2 {
namespace {
// MapPack11's heap and CRT use their own selected-image return addresses.
constexpr std::array<physics_platform_call_detail::Binding,14> mappack11_lock_bindings{{
    {0x2db43eu,0x80000115u,0x2db444u,0},
    {0x2db577u,0x80000126u,0x2db57du,0},
    {0x2db5c6u,0x80000126u,0x2db5ccu,0},
    {0x32d146u,0x80000115u,0x32d14cu,0},
    {0x32d079u,0x80000126u,0x32d07fu,0},
    {0x32ebd3u,0x80000123u,0x32ebd9u,0},
    {0x32b381u,0x80000115u,0x32b387u,0},
    {0x32b3d3u,0x80000126u,0x32b3d9u,0},
    {0x32b35eu,0x80000115u,0x32b364u,0},
    {0x32b3b0u,0x80000126u,0x32b3b6u,0},
    {0x32cc0du,0x80000115u,0x32cc13u,0},
    {0x32cc43u,0x80000126u,0x32cc49u,0},
    {0x32cd02u,0x80000115u,0x32cd08u,0},
    {0x32cd0fu,0x80000126u,0x32cd15u,0},
}};
constexpr std::array<physics_platform_call_detail::Binding,11> tu15_crt_lock_bindings{{
    {0x330cb6u,0x80000115u,0,0x330cbcu},
    {0x330be9u,0x80000126u,0,0x330befu},
    {0x332743u,0x80000123u,0,0x332749u},
    {0x32eef1u,0x80000115u,0,0x32eef7u},
    {0x32ef43u,0x80000126u,0,0x32ef49u},
    {0x32eeceu,0x80000115u,0,0x32eed4u},
    {0x32ef20u,0x80000126u,0,0x32ef26u},
    {0x33077du,0x80000115u,0,0x330783u},
    {0x3307b3u,0x80000126u,0,0x3307b9u},
    {0x330872u,0x80000115u,0,0x330878u},
    {0x33087fu,0x80000126u,0,0x330885u},
}};
}

bool source_try_native_physics_lock_call(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsContactImage image, PhysicsPlatformLocks &locks,
    const PhysicsPlatformLockServices &services, const PhysicsPlatformLockObserver &observe) {
    if(image!=SourcePhysicsContactImage::MapPack11 && image!=SourcePhysicsContactImage::TitleUpdate15)
        throw std::runtime_error("Unverified native physics platform call image");
    const auto &bindings=physics_platform_call_detail::bindings;
    const auto matches=[&](const auto &b) {
        return b.instruction==call.instruction && b.target==call.target;
    };
    const auto found=std::ranges::find_if(bindings,matches);
    const auto &initializer=physics_platform_call_detail::heap_initializer_binding;
    const auto *binding=found!=bindings.end()?&*found:(matches(initializer)?&initializer:nullptr);
    if(!binding && image==SourcePhysicsContactImage::MapPack11) {
        const auto lock_call=std::ranges::find_if(mappack11_lock_bindings,matches);
        if(lock_call!=mappack11_lock_bindings.end())binding=&*lock_call;
    }
    if(!binding && image==SourcePhysicsContactImage::TitleUpdate15) {
        const auto crt_call=std::ranges::find_if(tu15_crt_lock_bindings,matches);
        if(crt_call!=tu15_crt_lock_bindings.end())binding=&*crt_call;
    }
    if(!binding) return false;
    const auto expected=image==SourcePhysicsContactImage::MapPack11?binding->return11:binding->return15;
    if(call.tail) throw std::runtime_error("Native physics platform call requires original pushed return");
    std::array<std::byte,8> stack;
    memory.read(abi.gp[4],stack);
    const auto word=[&](unsigned offset) {
        std::uint32_t result=0;
        for(unsigned k=0;k<4;++k) result|=std::to_integer<std::uint32_t>(stack[offset+k])<<(k*8);
        return result;
    };
    if(word(0)!=expected) throw std::runtime_error("Native physics platform call return owner mismatch");
    const auto pointer=word(4);
    if(call.target==0x80000123u) locks.initialize(memory,pointer,observe);
    else if(call.target==0x80000115u) locks.enter(memory,pointer,services,observe);
    else locks.leave(memory,pointer,services,observe);
    abi.gp[4]+=8u;
    return true;
}
void source_run_physics_world_with_native_platform(SourcePhysicsContactMemory &memory,
    std::uint32_t entry, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsContactImage image,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    PhysicsPlatformLocks &locks, const PhysicsPlatformLockServices &platform,
    const SourcePhysicsContactRecordObserver &observe, const PhysicsPlatformLockObserver &platform_observe) {
    auto joined=services;
    joined.required_owner=[&](auto &bank,const auto &call,auto &state,const auto &original_observer) {
        if(source_try_native_physics_lock_call(bank,call,state,image,locks,platform,platform_observe)) return;
        if(!services.required_owner)
            throw std::runtime_error("Required original physics world callee unavailable after native platform join");
        services.required_owner(bank,call,state,original_observer);
    };
    source_run_physics_world_runtime(memory,entry,abi,image,fp,joined,observe);
}
} // namespace halo2
