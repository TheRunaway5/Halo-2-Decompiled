#pragma once

#include "rendering/effects/native_tu15_frame_particle_direction.hpp"
#include "rendering/effects/native_tu15_vector3_normalize.hpp"
#include "physics/runtime/native_tu15_live_support_systems.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <functional>

namespace halo2::native_frame_particle_direction {
using Owner=native_frame_tick::Owner;
using Services=SourcePhysicsWorldRuntimeServices;
using Range=SourceRuntimeNativeWriteRange;
using Window=SourceRuntimeNativeWriteWindow;
using Bytes=std::span<const std::byte>;
namespace detail=native_vector3_normalize_detail;
namespace logic=native_vector3_normalize;
using logic::Access;

inline bool reference() {
    static const bool enabled=[] {
        for(const auto *name:{"HALO2_REFERENCE_FRAME_PARTICLE_DIRECTION",
                "HALO2_REFERENCE_EFFECT_OWNERS","HALO2_VERIFY_EFFECT_OWNERS",
                "HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_EVALUATE_PARTICLE_PROPERTY_INPUT",
                "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_EVALUATE_PARTICLE_PROPERTY_INPUT"})
            if(const auto *p=std::getenv(name);p && *p)return true;
        return detail::reference_mode() || detail::verify_mode() || native_motion_transfer::reference();
    }();
    return enabled;
}

struct Counts {
    unsigned long long calls{},animation{},rotation{},scaled{},stores{},policy{},inputs{},outputs{};
    ~Counts() {
        std::fprintf(stderr,"Native particle direction: calls=%llu animation=%llu rotation=%llu scaled=%llu "
            "stores=%llu policy=%llu inputs=%llu outputs=%llu\n",calls,animation,rotation,scaled,
            stores,policy,inputs,outputs);
    }
};
inline Counts *metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counts counts;
    return &counts;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
struct Spill {
    Word operator()(long double x,std::uint16_t &status)const {
        const auto stored=native_live_support::x87::store_single(x);
        status=std::uint16_t((status&~0x200u)|(stored.rounded_up?0x200u:0u));
        return Word(stored.bits);
    }
};
inline constexpr Spill spill_value;

// Reuse 4EFA0's ordered SSE multiplications, comparison, x87 square
// root, reciprocal and three FSTP roundings. Keep the spilled length
// locally. POP ECX returns those bits even on the no-scale path.
struct Direction : detail::Adapter<State,const Spill> {
    std::array<Word,3> values;
    Word zero,one,length{};
    bool scaled{};

    Direction(State &s,Bytes vector,const std::array<Word,2> &constants)
            :detail::Adapter<State,const Spill>(s,nullptr,nullptr,spill_value),
             zero(constants[1]),one(constants[0]) {
        std::memcpy(values.data(),vector.data(),sizeof(values));
        logic::normalize(*this,*this,0u);
    }
    void open_frame(){}
    Word scratch_slot()const{return 0;}
    Word load32(Access role,Word offset) {
        if(role==Access::load_zero)return zero;
        if(role==Access::load_one)return one;
        if(role==Access::reload_squared_length)return length;
        const auto value=values[offset/4u];
        this->loaded(role,offset,value);
        return value;
    }
    void store32(Access role,Word offset,Word value) {
        if(role==Access::spill_squared_length)length=value;
        else {values[offset/4u]=value;scaled=true;}
    }
    void finish(){}
    template<class Store>
    void write(Word site,Word top,Store store)const {
        store(site,top-4u,site+5u);
        store(0x4efa0u,top-8u,top+4u);
        store(0x4efd4u,top-8u,length);
        if(scaled) {
            store(0x4efecu,top+4u,values[0]);
            store(0x4eff3u,top+8u,values[1]);
            store(0x4eff9u,top+12u,values[2]);
        }
    }
};
#endif

template<class World>
class Scope final {
    Owner owner_;
    const Services &services_;
    World &world_;
    const Provider *previous_=Provider::current;
    const Provider provider_{this,[](const void *self,State &s,Word *pc,Registers &gp,Flags &flags,
                                     Word site,Word next) {
        return static_cast<const Scope *>(self)->run(s,pc,gp,flags,site,next);
    }};
    bool run(State &s,Word *pc,Registers &gp,Flags &flags,Word site,Word next) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats=metrics();
        if(stats)++stats->calls;
        const auto decline=[&](auto reason) {
            if(stats)++(stats->*reason);
            return false;
        };
        const auto controls=native_motion_transfer::admit(world_,owner_,services_,s,pc);
        if(!controls || std::endian::native!=std::endian::little ||
           (site!=0x252289u && site!=0x2523afu) || next!=site+5u)return decline(&Counts::policy);
        auto &bank=owner_.bank;
        const auto top=gp[4];
        if(top<8u || (top&3u) || top-8u<owner_.low || std::uint64_t(top)+16u>owner_.high ||
           gp[1]!=top+4u || !owner_.unwatched(owner_.receipts,top-8u,8u) ||
           !owner_.unwatched(owner_.receipts,top+4u,12u))return decline(&Counts::outputs);
        const auto frame=bank.try_write_extent(top-8u,24u);
        if(!frame)return decline(&Counts::outputs);
        const auto constants=native_motion_transfer::constants<
            logic::one_constant,logic::zero_constant>(bank,*frame,pc);
        if(!constants)return decline(&Counts::inputs);

        const auto fp=s.fp;
        const auto exceptions=physics_contact_runtime_detail::source_x87_exception_flags();
        const auto x0=s.xmm[0],x1=s.xmm[1],x2=s.xmm[2],x3=s.xmm[3];
        const Direction direction(s,frame->subspan(12u,12u),*constants);
        const std::array ranges{Range{top-8u,8u},Range{top+4u,12u}};
        Window writes(bank,std::span(ranges).first(direction.scaled?2u:1u),owner_.serial,
                      std::array{owner_.receipts},Window::PinPhysicalPages{});
        if(!writes) {
            // Restore both units, including the exceptions accumulated by
            // MULSS and UCOMISS before the first x87 instruction.
            s.xmm[0]=x0;s.xmm[1]=x1;s.xmm[2]=x2;s.xmm[3]=x3;
            s.fp=fp;
            physics_contact_runtime_detail::source_load_x87_exception_flags(exceptions);
            _mm_setcsr(controls->mxcsr);
            return decline(&Counts::outputs);
        }
        direction.write(site,top,[&](Word,Word at,Word value) {
            if(!writes.store(at,std::as_bytes(std::span(&value,1))))
                throw std::logic_error("4EFA0 store outside admitted particle frame");
        });
        gp[0]=gp[1];gp[1]=direction.length;
        flags=direction.flags;
        *pc=0x4effdu;
        s.fp.status=s.fp.word();
        if(stats) {
            ++(site==0x252289u?stats->animation:stats->rotation);
            stats->scaled+=direction.scaled;
            stats->stores+=writes.writes();
        }
        return true;
#else
        (void)s;(void)pc;(void)gp;(void)flags;(void)site;(void)next;
        return false;
#endif
    }
public:
    Scope(Owner owner,const Services &services,World &world):owner_(owner),services_(services),world_(world) {
        Provider::current=previous_ || reference()?nullptr:&provider_;
    }
    ~Scope(){Provider::current=previous_;}
    Scope(const Scope &)=delete;
    Scope &operator=(const Scope &)=delete;
};
} // namespace halo2::native_frame_particle_direction
