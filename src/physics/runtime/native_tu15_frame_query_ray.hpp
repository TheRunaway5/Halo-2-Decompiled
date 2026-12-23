#pragma once

#include "halo2/physics_world_runtime.hpp"
#include <array>
#include <cstdint>
#include <span>

namespace halo2::native_frame_query_ray {
using Word=std::uint32_t;
using Registers=std::array<Word,8>;
using Memory=SourcePhysicsContactMemory;
using Services=SourcePhysicsWorldRuntimeServices;
using Bytes=std::span<const std::byte>;

// Only the offset pair retains the four arguments in ECX, EDI, EAX and
// EDX through the call. 16DE93 has a different register assignment.
struct Input {
    Word features,origin,direction,output;
    bool operator==(const Input&)const=default;
    static Input from(const Registers& g){return {g[1],g[7],g[0],g[2]};}
};
struct Offer {
    inline static thread_local const Offer* current{};
    const Offer* previous=current;
    Memory& memory;
    const Services& services;
    Word site,entry;
    Input input;
    Offer(Memory& m,const Services& s,Word pc,const Registers& g)
        :memory(m),services(s),site(pc),entry(g[4]-4u),input(Input::from(g)){current=this;}
    ~Offer(){current=previous;}
    Offer(const Offer&)=delete;
};

struct Counts {
    unsigned long long calls{},direct{},declined{},positive{},negative{},finished{},interrupted{};
    unsigned long long features{},origins{},directions{},outputs{};
};

// The selected World owns the stack policy. Merely running either
// generated library, even on an identical address, gives no permission.
struct Binding {
    inline static thread_local Binding* current{};
    const Offer* caller{};
    const void* state{};
    Counts* counts{};
    bool (*begin)(Binding&,const Registers&,Word,Word*,Bytes,Bytes){};
    void (*release)(Binding&,bool) noexcept{};
    bool consumed{},active{};
};

class Arguments {
    Binding* binding_{};
public:
    template<class Frame> explicit Arguments(Frame& frame) {
        auto* b=Binding::current;
        auto& s=frame.s;
        if(!b || b->consumed || !b->caller || b->caller!=Offer::current ||
           &b->caller->memory!=&s.memory || &b->caller->services!=&s.services ||
           s.image!=SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
           s.fp.count || frame.trace || !frame.cursor)return;
        b->consumed=true;
        if(!b->begin(*b,frame.gp,s.other_flags,frame.cursor,
                     std::as_bytes(std::span(&s,1)),std::as_bytes(std::span(&frame,1))))return;
        binding_=b;b->state=&s;b->active=true;
    }
    Arguments(const Arguments&)=delete;
    ~Arguments(){end(true);}
    void end(bool interrupted=false) noexcept {
        if(binding_ && binding_->active)binding_->release(*binding_,interrupted);
    }
    // 30BD0 is an external service. Once entered, subsequent instructions
    // must observe any remap, argument mutation or new observer on return.
    static void service(const void* state) noexcept {
        auto* b=Binding::current;
        if(b && b->active && b->state==state)b->release(*b,true);
    }
    template<Word Index,class Frame>
    Word load(Frame& q,Word pc,Word offset) {
        static_assert(Index>=1 && Index<=4);
        auto* b=binding_;
        if(!b || !b->active || q.gp[4]+offset!=b->caller->entry+4u*Index)
            return q.slot(pc,offset);
        q.at(pc);
        const auto& args=b->caller->input;
        if constexpr(Index==1){if(b->counts)++b->counts->features;return args.features;}
        if constexpr(Index==2){if(b->counts)++b->counts->origins;return args.origin;}
        if constexpr(Index==3){if(b->counts)++b->counts->directions;return args.direction;}
        if constexpr(Index==4){if(b->counts)++b->counts->outputs;return args.output;}
    }
};
} // namespace halo2::native_frame_query_ray
