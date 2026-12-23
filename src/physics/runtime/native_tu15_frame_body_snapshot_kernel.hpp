#pragma once

#include "physics/runtime/native_tu15_frame_body_snapshot.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"

#if defined(HALO2_NATIVE_FRAME_MOTION_VECTOR) && defined(__x86_64__) && !defined(_MSC_VER)
#include "physics/runtime/native_tu15_frame_acceleration.hpp"
#endif

#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <functional>

namespace halo2::native_frame_body_snapshot {
using Owner=native_frame_tick::Owner;
using Services=SourcePhysicsWorldRuntimeServices;
using Range=SourceRuntimeNativeWriteRange;
using Window=SourceRuntimeNativeWriteWindow;
using Bytes=std::span<const std::byte>;
using Vector=std::array<Word,3>;

inline bool reference() {
    static const bool enabled=[] {
        for(const auto *name:{"HALO2_REFERENCE_FRAME_BODY_SNAPSHOT","HALO2_REFERENCE_PHYSICS_WORLD_LEAVES",
                "HALO2_VERIFY_PHYSICS_WORLD_LEAVES","HALO2_REFERENCE_OBJECT_TICK","HALO2_VERIFY_OBJECT_TICK",
                "HALO2_REFERENCE_OBJECT_COMPONENT_TICK"})
            if(const auto *p=std::getenv(name);p && *p)return true;
        return native_motion_transfer::reference();
    }();
    return enabled;
}
struct Counts {
    unsigned long long calls{},moving{},fixed{},stores{},policy{},composed{},inputs{},alias{},outputs{};
    ~Counts() {
        std::fprintf(stderr,"Native body snapshot: calls=%llu moving=%llu fixed=%llu stores=%llu "
                     "policy=%llu composed=%llu inputs=%llu alias=%llu outputs=%llu\n",
                     calls,moving,fixed,stores,policy,composed,inputs,alias,outputs);
    }
};
inline Counts *metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counts counts;
    return &counts;
}

// 1D7260 calls 1D8B20. With component bit 6 clear the child contains
// only ordinary loads, three position stores and the return. There is no
// floating-point arithmetic. All vectors are raw words, including sNaNs.
struct Sample {
    Word slot;
    Vector position,linear,angular;
    bool moving;

    template<class Store>
    void write(const State &s,Input input,Store store) const {
        const auto top=s.gp[4],frame=top-0x3cu;
        store(0x1d71e8u,top-4u,input.component);
        store(0x1d71ebu,top-8u,0x1d71f0u);
        store(0x1d7263u,frame+12u,s.gp[3]);
        store(0x1d7264u,frame+8u,s.gp[5]);
        store(0x1d726cu,frame+4u,s.gp[6]);
        store(0x1d7270u,frame,s.gp[7]);
        store(0x1d727cu,frame-4u,0x1d7281u);
        store(0x1d8b78u,frame+0x28u,position[0]);
        store(0x1d8b7au,frame+0x2cu,position[1]);
        store(0x1d8b7fu,frame+0x30u,position[2]);
        if(moving) {
            store(0x1d72a0u,frame+0x10u,linear[0]);
            store(0x1d72afu,frame+0x14u,linear[1]);
            store(0x1d72bau,frame+0x18u,linear[2]);
            store(0x1d72e3u,frame+0x1cu,angular[0]);
            store(0x1d72eeu,frame+0x20u,angular[1]);
            store(0x1d7301u,frame+0x24u,angular[2]);
        } else {
            store(0x1d72ccu,frame+0x14u,linear[1]);
            store(0x1d72d0u,frame+0x18u,linear[2]);
        }
        store(0x1d731bu,slot,position[0]);
        store(0x1d7321u,slot+4u,position[1]);
        store(0x1d7328u,slot+8u,position[2]);
        store(0x1d732eu,slot+12u,linear[0]);
        store(0x1d7334u,slot+16u,linear[1]);
        store(0x1d733eu,slot+20u,linear[2]);
        store(0x1d7342u,slot+24u,angular[0]);
        store(0x1d7345u,slot+28u,angular[1]);
        store(0x1d7349u,slot+32u,angular[2]);
    }

    void finish(State &s) const {
        // POPs restore EBX, ESI, EDI and EBP. ADD ESP,24h precedes RET 4.
        s.gp[0]=angular[0];s.gp[1]=angular[1];s.gp[2]=angular[2];
        s.flags.plus(s.gp[4]-0x2cu,0x24u,4);
        const auto scalar=[](Word x) { return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(x))); };
        s.xmm[0]=scalar(moving?angular[2]:position[2]);
        s.xmm[1]=scalar(position[1]);
        s.fp.status=s.fp.word();
    }
};

inline bool overlaps(Bytes a,Bytes b) {
    const std::less<const std::byte *> before;
    return before(a.data(),b.data()+b.size()) && before(b.data(),a.data()+a.size());
}
template<class T> inline T read(Bytes bytes,std::size_t offset=0) {
    T value;
    std::memcpy(&value,bytes.data()+offset,sizeof(value));
    return value;
}

template<class World>
class Scope final {
    Owner owner_;
    const Services &services_;
    World &world_;
    const Provider *previous_=Provider::current;
    static auto acceleration() -> decltype(Provider::accelerate) {
#if defined(HALO2_NATIVE_FRAME_MOTION_VECTOR) && defined(__x86_64__) && !defined(_MSC_VER)
        if (!native_frame_acceleration::reference())
            return [](const void *context,State &s,Word *cursor,Acceleration input) {
                const auto &scope=*static_cast<const Scope *>(context);
                const auto &owner=scope.owner_;
                return native_frame_acceleration::apply(owner,scope.world_,scope.services_,s,cursor,input,
                    [&](const std::array<Range,4> &ranges) {
                        // Same four-range pin as the stationary body snapshot.
                        return Window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::StationarySnapshot{});
                    });
            };
#endif
        return nullptr;
    }
    const Provider provider_{this,[](const void *self,State &s,Word *cursor,Input input) {
        return static_cast<const Scope *>(self)->run(s,cursor,input);
    },acceleration()};

    bool run(State &s,Word *cursor,Input input) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats=metrics();
        if(stats)++stats->calls;
        const auto decline=[&](auto reason) {
            if(stats)++(stats->*reason);
            return false;
        };
        if(!native_motion_transfer::admit(world_,owner_,services_,s,cursor) ||
           input.component!=s.gp[7] || input.index!=s.gp[5] || std::endian::native!=std::endian::little)
            return decline(&Counts::policy);
        auto &bank=owner_.bank;
        const auto top=s.gp[4];
        if(top<64u || (top&3u) || top-64u<owner_.low || top>owner_.high ||
           !owner_.unwatched(owner_.receipts,top-64u,64u))return decline(&Counts::outputs);

        // Validate the whole chain before writing either caller word. The
        // checked path still resolves outputs, aliases and faults in order.
        const auto stack=bank.try_write_extent(top-64u,64u);
        if(!stack)return decline(&Counts::outputs);
        const auto pc=std::as_bytes(std::span(cursor,1));
        const auto valid=[&](Bytes input_bytes) {
            return !overlaps(*stack,input_bytes) && !overlaps(pc,input_bytes);
        };
        if(overlaps(*stack,pc))return decline(&Counts::alias);
        const auto component=bank.try_read_view(input.component,0x74u);
        if(!component)return decline(&Counts::inputs);
        if(!valid(*component))return decline(&Counts::alias);
        if(read<Word>(*component,4u)&0x40u)return decline(&Counts::composed);
        const auto row=std::uint64_t(read<Word>(*component,0x70u))+std::uint64_t(input.index)*0x60u;
        if(row>0xffffffffu-0x43u)return decline(&Counts::inputs);
        const Word slot=Word(row);
        const auto object=bank.try_read_view(slot+0x40u,4u);
        if(!object)return decline(&Counts::inputs);
        if(!valid(*object))return decline(&Counts::alias);
        const auto body=bank.try_read_view(read<Word>(*object),0x41u);
        if(!body)return decline(&Counts::inputs);
        if(!valid(*body))return decline(&Counts::alias);
        const auto motion=bank.try_read_view(read<Word>(*body,0x3cu),0xbcu);
        const auto zero=bank.try_read_view(0x474d04u,4u);
        if(!motion || !zero)return decline(&Counts::inputs);
        if(!valid(*motion) || !valid(*zero))return decline(&Counts::alias);

        Sample sample{slot,read<Vector>(*motion,0xb0u),{},{},(*body)[0x40u]==std::byte{}};
        if(sample.moving) {
            sample.linear=read<Vector>(*motion,0x40u);
            sample.angular=read<Vector>(*motion,0x50u);
        } else {
            const auto stationary=bank.try_read_view(read<Word>(*zero),sizeof(Vector));
            if(!stationary)return decline(&Counts::inputs);
            if(!valid(*stationary))return decline(&Counts::alias);
            sample.linear=sample.angular=read<Vector>(*stationary);
        }
        // All input reads precede the nine slot stores. The only remaining
        // reads in the original are local reloads and saved registers, so
        // the output must be physically distinct from the entire stack.
        const auto output=bank.try_write_extent(slot,36u);
        if(!output || !owner_.unwatched(owner_.receipts,slot,36u))return decline(&Counts::outputs);
        if(!valid(*output))return decline(&Counts::alias);

        const auto commit=[&](const auto &ranges,auto permission) {
            Window writes(bank,ranges,owner_.serial,std::array{owner_.receipts},permission);
            if(!writes)return decline(&Counts::outputs);
            sample.write(s,input,[&](Word,Word at,Word value) {
                if(!writes.store(at,std::as_bytes(std::span(&value,1))))
                    throw std::logic_error("1D7260 write outside admitted snapshot");
            });
            sample.finish(s);
            *cursor=0x1d7350u;
            if(stats) {
                ++(sample.moving?stats->moving:stats->fixed);
                stats->stores+=writes.writes();
            }
            return true;
        };
        if(sample.moving)
            return commit(std::array{Range{top-64u,64u},Range{slot,36u}},Window::PinPhysicalPages{});
        // The stationary path never writes linear.x or the angular locals.
        return commit(std::array{Range{top-64u,20u},Range{top-40u,8u},Range{top-20u,20u},Range{slot,36u}},
                      Window::StationarySnapshot{});
#else
        (void)s;(void)cursor;(void)input;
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
} // namespace halo2::native_frame_body_snapshot
