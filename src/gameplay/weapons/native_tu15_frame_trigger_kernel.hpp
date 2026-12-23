#pragma once

#include "gameplay/weapons/native_tu15_frame_trigger.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_trigger {
using Owner=native_frame_tick::Owner;
using Range=SourceRuntimeNativeWriteRange;
using Window=SourceRuntimeNativeWriteWindow;

struct Stats {
    std::uint64_t calls{},inactive{},held{},clears{},refused{};
    ~Stats() {
        if (calls || refused)
            std::fprintf(stderr,"Native frame trigger: calls=%llu inactive=%llu held=%llu clears=%llu refused=%llu\n",
                (unsigned long long)calls,(unsigned long long)inactive,(unsigned long long)held,
                (unsigned long long)clears,(unsigned long long)refused);
    }
};
inline Stats* counters() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if (!enabled) return nullptr;
    thread_local Stats stats;
    return &stats;
}

struct Header {
    std::uint16_t salt;
    std::byte type[4];
    std::uint16_t bytes;
    Word data;
};
struct Record {
    std::byte unused;
    std::uint8_t mode;
    std::byte reserved[2];
    std::uint8_t bits;
};
static_assert(sizeof(Header)==12 && offsetof(Header,data)==8 && sizeof(Record)==5);

// 108040 reads exactly one of the two embedded records. Resolve the
// original handle once, before publishing any observable stack residue.
struct Input {
    std::uint16_t index;
    Word datum,body{},offset{},address{};
    Record record{};
    bool active() const {return index<2;}
    bool clear() const {return active() && record.mode!=1;}
    bool resolve(const SourceRuntimeMemory& bank,Word scratch) {
        if (!active()) return true;
        const auto load=[&](std::uint64_t at,auto& result) {
            if (at+sizeof result>0x100000000ull ||
                (at<std::uint64_t(scratch)+4 && scratch<at+sizeof result)) return false;
            const auto data=bank.try_read_view(Word(at),sizeof result);
            if (!data) return false;
            std::memcpy(&result,data->data(),sizeof result);
            return true;
        };
        Word pool,headers;
        Header header;
        if (!load(0x4ecbd0u,pool) || !load(std::uint64_t(pool)+0x44u,headers) ||
            !load(std::uint64_t(headers)+(datum&0xffffu)*sizeof(Header),header) ||
            header.salt!=(datum>>16) || !header.data) return false;
        body=header.data;
        offset=index*0x34u;
        const auto field=0x1a4u+offset;
        if (field+sizeof(Record)>header.bytes || !load(std::uint64_t(body)+field,record)) return false;
        address=body+field;
        return true;
    }
};

inline bool release(const Owner& owner,State& state,Word resume) {
    auto* stats=counters();
    const auto decline=[&]{if (stats) ++stats->refused;return false;};
    const auto* pc=state.live_instruction_cursor();
    const auto sp=state.gp[4];
    if (std::endian::native!=std::endian::little || !pc || pc->position!=&owner.cursor ||
        !State::has_literal_service_sites(*pc) ||
        (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
        state.image!=SourcePhysicsContactImage::TitleUpdate15 || state.observe || state.active_mmx ||
        &state.memory!=&owner.bank || !owner.receipts || !owner.unwatched ||
        (sp&3u) || sp<4 || sp-4<owner.low || sp>owner.high) return decline();
    Input input{std::uint16_t(state.gp[1]),state.gp[0]};
    if (!input.resolve(owner.bank,sp-4)) return decline();

    // The continuation word survives in the caller's scratch. There is
    // no virtual push, return-address fetch or register frame to reconstruct.
    const std::array ranges{Range{sp-4,4},Range{input.address+Word(offsetof(Record,bits)),1}};
    const auto writes=std::span(ranges).first(input.clear()?2u:1u);
    for (const auto& range:writes)
        if (!owner.unwatched(owner.receipts,range.address,range.bytes)) return decline();
    Window output(owner.bank,writes,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if (!output) return decline();
    if (!output.store(sp-4,std::as_bytes(std::span(&resume,1)))) std::terminate();

    auto& flags=state.flags;
    if (input.active()) {
        state.gp[0]=input.address;
        state.gp[1]=input.offset;
        state.gp[2]=input.body;
        flags.minus(input.record.mode,1,1);
        if (input.clear()) {
            const std::uint8_t updated=std::uint8_t(flags.logic(input.record.bits&0xbfu,1));
            if (!output.store(ranges[1].address,std::as_bytes(std::span(&updated,1)))) std::terminate();
        }
    } else {
        flags.logic(input.index,2);
        if (input.index<0x8000u) flags.minus(input.index,2,2);
    }
    owner.cursor=0x108077u;
    if (stats) {
        ++stats->calls;
        if (!input.active()) ++stats->inactive;
        else if (input.clear()) ++stats->clears;
        else ++stats->held;
    }
    return true;
}

class Scope final {
    Owner owner_;
    const Provider* previous_=Provider::current;
    Provider provider_{this,[](const void* p,State& state,Word resume) {
        return release(static_cast<const Scope*>(p)->owner_,state,resume);
    }};
public:
    explicit Scope(Owner owner):owner_(owner) {
        static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_TRIGGER")!=nullptr;
        if (!reference) Provider::current=&provider_;
    }
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    ~Scope(){Provider::current=previous_;}
};
}
