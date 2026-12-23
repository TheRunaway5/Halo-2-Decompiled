#pragma once
#include "halo2/tags/types.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include <cstdio>
#include <cstdlib>

namespace halo2::private_cpu_bitmap {
class WorldProjection;

// One lookup on one projection. Consume before staging callbacks so that
// nested lookups cannot borrow the caller's authority. A cache miss and
// every observed or unproved stamp use the regular publication sequence.
class StampScope {
    friend class WorldProjection;
    using Owner=native_frame_tick::Owner;
    inline static thread_local StampScope *active{};
    StampScope *previous=active;
    const WorldProjection *projection;
    Owner owner;
    bool written{};

    static StampScope *take(const WorldProjection &target) noexcept {
        if(!active || active->projection!=&target)return nullptr;
        active->projection=nullptr;
        return active;
    }
    struct Counts {
        std::uint64_t direct{},ordinary{};
        ~Counts() {
            std::fprintf(stderr,"Native bitmap stamps: direct=%llu ordinary=%llu\n",
                (unsigned long long)direct,(unsigned long long)ordinary);
        }
    };
public:
    StampScope(const WorldProjection &target,Owner frame):projection(&target),owner(frame) {
        static const bool reference=std::getenv("HALO2_REFERENCE_BITMAP_STAMPS")!=nullptr;
        if(!reference)active=this;
    }
    StampScope(const StampScope&)=delete;
    StampScope &operator=(const StampScope&)=delete;
    ~StampScope() {
        active=previous;
        static const bool measure=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
        if(measure && !projection) {
            thread_local Counts counts;
            if(written)++counts.direct;
            else ++counts.ordinary;
        }
    }
    bool published() const noexcept {return written;}
};

// D563B's authenticated first-row provider passes this grant by argument.
// It cannot escape to nested loads, resource-only predictions or D5506.
class InlineBitmapStamp {
    friend class WorldProjection;
public:
    enum class Caller { model, combat };
    struct Result { unsigned row; bool direct; };
    static Result read(WorldProjection&,TagHandle,unsigned root,
                       const native_frame_tick::Owner&,Caller,bool eligible);
private:
    const native_frame_tick::Owner& owner;
    Caller caller;
    bool eligible,written{};
    InlineBitmapStamp(const native_frame_tick::Owner& frame,Caller source,bool admitted)
        :owner(frame),caller(source),eligible(admitted){}
};
} // namespace halo2::private_cpu_bitmap
