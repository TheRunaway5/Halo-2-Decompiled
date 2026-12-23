#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include "halo2/native_weapon_zoom_reset_tu15.hpp"

namespace halo2::native_frame_tick { struct Owner; }
namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_effect_reset {
using Word=std::uint32_t;
using Abi=SourcePhysicsContactRuntimeAbi;
using Services=SourcePhysicsContactRuntimeServices;
using Observer=SourcePhysicsContactRecordObserver;
enum class Entry {event,components,range};
enum class Creation {create,allocate,restart,placement,locations,handles};
enum class Request {directions,attached,sound,zoom};
struct Zoom {
    const NativeWeaponZoomResetObserverTu15& notify;
    Word unit;
    Word& player;
    std::uint8_t &previous,&request;
    bool& scoped;
};
struct Integer {
    std::array<Word,8>& gp;
    Word& eflags;
};
using Direct=void (*)(SourcePhysicsContactMemory&,Word,Abi&,const Services&,const Observer&);

// The two part emitters pass an interval by value. They select separate
// mask bits but share the seed and modifier layout.
struct Interval {
    enum class Part { velocity, offset };
    Part part;
    Word seed, lower, upper;
};
using SampleInterval=bool (*)(const native_frame_tick::Owner&,physics_world_runtime_detail::WorldState&,Interval);

// Keep ordinary, observed, and imported callers on their existing contract.
// The live executor supplies its current bank and write authority for one call.
struct Provider {
    inline static thread_local const Provider* current{};
    const void* context;
    bool (*reset)(const void*,Entry,SourcePhysicsContactMemory&,Abi&,const Services&,const Observer&,bool*);
    Word (*create)(const void*,Creation,SourcePhysicsContactMemory&,Abi&,const Services&,const Observer&,Direct);
    Word (*request)(const void*,Request,SourcePhysicsContactMemory&,Abi&,const Services&,const Observer&,Direct,Zoom*){};
    bool (*local)(const void*,SourcePhysicsContactMemory&,Integer,const Services&,const Observer&){};
    const native_frame_tick::Owner* frame{};
    SampleInterval sample{};
    static bool run(Entry entry,SourcePhysicsContactMemory& memory,Abi& abi,const Services& services,
                    const SourcePhysicsContactRecordObserver& observer,bool* components=nullptr) {
        return current && current->reset(current->context,entry,memory,abi,services,observer,components);
    }
    // Zero completes the owner. All bits set leaves it untouched. Other
    // values resume at a source label after one or more committed calls.
    static Word begin(Creation entry,SourcePhysicsContactMemory& memory,Abi& abi,const Services& services,
                      const Observer& observer,Direct direct) {
        return current ? current->create(current->context,entry,memory,abi,services,observer,direct) : ~Word{};
    }
    static Word begin(Request entry,SourcePhysicsContactMemory& memory,Abi& abi,const Services& services,
                      const Observer& observer,Direct direct,Zoom* zoom=nullptr) {
        return current && current->request ?
            current->request(current->context,entry,memory,abi,services,observer,direct,zoom) : ~Word{};
    }
    static bool local_sound(SourcePhysicsContactMemory& memory,Integer registers,const Services& services,
                            const Observer& observer) {
        return current && current->local && current->local(current->context,memory,registers,services,observer);
    }
};
}
