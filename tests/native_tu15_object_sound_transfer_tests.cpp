// See tools/validate_native_object_sound_transfer_tu15.py. The four prepared
// owners, weapon dispatcher and caller blocks come from production sources.
#include "audio/native_tu15_object_sound_transfer_kernel.hpp"
#include "audio/native_tu15_sound_object_loop.hpp"
#include "gameplay/weapons/native_tu15_frame_marker_kernel.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_player_relation.hpp"
#include "rendering/models/native_tu15_model_light_source.hpp"
#include "halo2/native_tu15_render_object_ownership_binding.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace halo2::native_tu15_sound {
#include "object_sound_caller.inc"
}

namespace halo2 {
namespace {
using namespace physics_world_runtime_detail;
struct LiveState : physics_world_runtime_detail::WorldState {
    using physics_world_runtime_detail::WorldState::WorldState;
    native_object_sound_transfer::RelationEntry initial_relation{};
    const native_object_sound_transfer::ChannelInputs *initial_channel{};
};
using WorldState = LiveState;
std::uint32_t selected(std::uint32_t value, SourcePhysicsContactImage) {return value;}
void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    s.required(site, target, tail);
}
#include "object_sound_owners.inc" // Ends the anonymous namespace before the prepared exports.
} // namespace halo2

namespace {
using namespace halo2;
namespace transfer = native_object_sound_transfer;
using Word = std::uint32_t;
using Observer = SourcePhysicsContactRecordObserver;
using Store = SourcePhysicsContactRecordStore;
using Services = SourcePhysicsContactRuntimeServices;
using Abi = SourcePhysicsContactRuntimeAbi;
using Call = transfer::Call;
using Serial = SourceRuntimeWriteSerial;
using Access = SourceRuntimeMemory::Access;
constexpr SourcePhysicsFactoryFloatingPoint fp{0x27fu, 0x1f80u};
constexpr std::array service_sites{0x38846eu,0x21f590u,0x33b595u};
constexpr Word none = 0xffffffffu, root = 0x600f0000u, sp = root - 0x90u;
constexpr Word data = 0x61000000u, rows = data + 0x600u, body = data + 0x800u;
constexpr Word output = 0x62000000u, alternate = output + 0x100u;
constexpr Word object = 0x140001u, unit = 0x230002u;
void require(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}
bool same(const Abi &a, const Abi &b) {
    if (a.gp != b.gp || a.xmm != b.xmm || a.eflags != b.eflags || a.fs_base != b.fs_base ||
        a.x87_status != b.x87_status || a.x87_depth != b.x87_depth ||
        bool(a.active_mmx) != bool(b.active_mmx) || bool(a.floating_point) != bool(b.floating_point)) return false;
    for (unsigned i = 0; i < a.x87_depth; ++i)
        if (std::memcmp(&a.x87[i], &b.x87[i], 10)) return false;
    if (a.active_mmx && (a.active_mmx->known_mask != b.active_mmx->known_mask ||
        a.active_mmx->physical != b.active_mmx->physical)) return false;
    return !a.floating_point || (a.floating_point->x87_control_word == b.floating_point->x87_control_word &&
                                a.floating_point->mxcsr == b.floating_point->mxcsr);
}

enum class Case {
    ordinary, selected, default_channel, mapped_default, invalid_index, missing_data, missing_globals,
    unflagged, no_players, unrelated, reverse, redirected, trace_after_type, trace_after_first, trace_after_second,
    guard_after_type, fault_after_type, fault_after_return, fault_late_flag, policy_after_type, changed_instruction,
    // From here on every initial admission must refuse.
    observer, observe_redirect, throw_observer, bank_observer, guard, reject_arg, reject_ret, reject_output,
    guard_on_second, guard_on_third, stale, wrong_services, wrong_executor, wrong_policy, wrong_owner, no_owner,
    wrong_stack, wrong_cursor, wrong_receipt, nested, wrong_depth, trace, other_trace, stale_cursor, extra_service,
    every_store, absent_fp, direction, x87, mmx, anchor_stack, anchor_output, busy, split_stack, read_only,
    alias, wrap, marker_parent, marker_redirect, marker_trace, marker_guard, marker_fault, marker_emit_fault,
    marker_inherited, marker_readonly_di, marker_reflect, marker_split_save, marker_pc_alias,
    marker_reject_save, marker_reject_di, marker_readonly_si,
    leaf_reject_spill, leaf_reject_blue, leaf_reject_high, leaf_parent_fault, leaf_split_constants, leaf_split_input
};
enum class Leaf { none, direction, location };
struct Outcome {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint bytes;
    std::vector<Word> events;
    std::vector<Store> records;
    std::uint64_t writes{};
    Word cursor{}, ordinary{}, types{}, ancestry{}, parents{}, groups{}, emissions{};
    std::string failure;
};
struct Fixture {
    Call call;
    Case test;
    Leaf leaf;
    bool literal{};
    LiveState *active{};
    Word execution_depth = 1;
    bool nested_caller_frame{}, trace{}, other_trace{}, guarded{}, watched{}, current = true;
    std::shared_ptr<std::array<Word,1024>> mapped;
    Word storage=0x18fd15u, &pc, other{}, ret, out;
    SourceRuntimeMemory bank;
    Services services;
    Abi initial{};
    Observer observer;
    std::optional<Serial> serial, extra;
    std::optional<SourceRuntimePolicyHold> busy;
    Outcome result;
    struct Receipt { Word denied{}; } receipt;
    struct Required {
        Fixture *owner;
        bool replaced{};
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &child,
                        Abi &abi, const Observer &observe) const {
            auto &f = *owner;
            require(&memory == &f.bank && !child.tail, "Wrong object sound call");
            const auto target = child.target;
            if (f.call == Call::marker) {
                f.marker_child(child,abi,observe);
                return;
            }
            if (target == 0x158290u) {
                ++f.result.types;
                native_tu15_render_object_ownership_run(memory, target, abi, observe);
                if (f.test == Case::trace_after_type) f.trace = true;
                if (f.test == Case::fault_after_type) throw std::runtime_error("type fault");
                if (f.test == Case::guard_after_type) f.guard();
                if (f.test == Case::redirected) f.put(sp-12u, unit);
                if (f.test == Case::changed_instruction)
                    f.services.instruction = [owner = &f](Word site) {
                        owner->pc = site;
                        owner->result.events.push_back(site);
                    };
                if (f.test == Case::policy_after_type) f.services.required_owner_policy.owner = nullptr;
                if (f.test == Case::redirected || f.test == Case::trace_after_first ||
                    f.test == Case::trace_after_second || f.test == Case::fault_after_return ||
                    f.test == Case::fault_late_flag)
                    f.current = false;
                return;
            }
            std::optional<native_player_relation_transfer::Scope> ancestry;
            if (target == 0x1902e0u || target == 0xbc200u || target == 0x18bbc0u || target == 0xbc330u) {
                require(child.instruction == f.ret - 5u, "Wrong recovered PC");
                ++f.result.ordinary;
                if (!observe && target == 0x1902e0u)
                    ancestry.emplace(f.owner(), f.services, &f, valid_frame_transfer);
            } else if (target == 0xbcfe0u) {
                ++f.result.ancestry;
                if (f.test == Case::redirected)
                    require(abi.gp[0] == unit && abi.gp[6] == unit, "Stale object after 158290");
            }
            physics_step_detail::FpScope controls(fp);
            LiveState s{memory, observe, f.services, SourcePhysicsContactImage::TitleUpdate15};
            s.load(abi);
            f.active = &s;
            try {
                switch(target) {
                case 0x18bbc0u:
                    if (f.literal) native_frame_misc_reference_18bbc0(s);
                    else run_18bbc0(s);
                    break;
                case 0xbc330u:
                    if (f.literal) literal_bc330(s);
                    else run_bc330(s);
                    break;
                case 0xbc200u: run_bc200(s); break;
                case 0x1902e0u: run_1902e0(s); break;
                case 0xbcfe0u: run_bcfe0(s); break;
                case 0x1d8c80u: case 0x1d8d80u: model_light_source_detail::bridge(s,target); break;
                default: throw std::runtime_error("Unknown object-sound child");
                }
            } catch (...) { f.active=nullptr; abi = s.save(); throw; }
            f.active=nullptr;
            abi = s.save();
            if (target == 0xbcfe0u) {
                if ((f.test == Case::trace_after_first && child.instruction == 0x19035eu) ||
                    (f.test == Case::trace_after_second && child.instruction == 0x19036bu)) f.other_trace = true;
                if (f.test == Case::fault_after_return) throw std::runtime_error("ancestry fault");
                if (f.test == Case::redirected) {
                    f.put(sp-4u, alternate);
                    f.put(sp-8u, alternate+4u);
                }
                if (f.test == Case::fault_late_flag) f.put(sp-8u, 0x7ff00000u);
            }
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *p = fn.target<Required>();
            return p && !p->replaced && p->owner == expected;
        }
    };
    void put(Word address, Word value) { bank.write(address, std::as_bytes(std::span(&value, 1))); }
    Word get(Word address) const {return native_tu15_sound::u32(bank, address);}
    void marker_child(const SourcePhysicsContactRuntimeCall &child,Abi &abi,const Observer &observe) {
        auto &g=abi.gp;
        switch(child.target) {
        case 0xbad60u:
            ++result.ordinary;
            require(child.instruction==0x18fcecu,"Wrong marker call PC");
            native_weapon_effect_dispatch_tu15_run(bank,child.target,abi,services,observe);
            return;
        case 0xbacd0u:
            ++result.parents;
            require(child.instruction==0xbad73u && get(g[4])==0xbad78u,"Wrong marker parent");
            if(test==Case::marker_fault)throw std::runtime_error("marker parent interrupted");
            native_weapon_effect_dispatch_tu15_run(bank,child.target,abi,services,observe);
            if(test==Case::marker_guard)guard();
            if(test==Case::marker_trace)trace=true;
            if(test==Case::marker_redirect || test==Case::marker_emit_fault)put(sp-8u,0x12348276u);
            return;
        // Mutating services must see the original call frames. The lookup
        // revises capacity, then the emission requests a different fallback.
        case 0x1e11b0u:
            ++result.groups;
            require(child.instruction==0xbadffu && get(g[4])==0xbae04u && g[7]==0x12348276u,
                    "Stale marker at BADF0");
            put(sp-4u,0x12348001u);
            g[0]=1u;g[4]+=4u;
            return;
        case 0x1e1200u:
            ++result.emissions;
            require(child.instruction==0xbae18u && get(g[4])==0xbae1du && get(g[4]+24u)==0xffff8001u,
                    "Stale capacity at BAE04");
            if(test==Case::marker_emit_fault)throw std::runtime_error("marker emission interrupted");
            put(sp-12u,unit);put(sp-8u,0u);
            g[0]=0u;g[4]+=28u;
            return;
        default:throw std::runtime_error("Unknown marker child");
        }
    }
    void guard() {
        source_runtime_register_write_guard(bank, this, [this](Word address, std::size_t bytes) {
            result.events.insert(result.events.end(), {pc, address, Word(bytes)});
            const Word call_pc = leaf != Leaf::none ? sp-4u : call == Call::channel ? sp-8u : sp-16u;
            if ((test == Case::reject_arg && address == sp-4u) || (test == Case::reject_ret && address == call_pc) ||
                (test == Case::reject_output && address == out) ||
                (test == Case::guard_on_second && address == sp-8u) ||
                (test == Case::guard_on_third && address == sp-12u) ||
                (test == Case::leaf_reject_spill && address == sp-20u) ||
                (test == Case::leaf_reject_blue && address == sp-16u) ||
                (test == Case::leaf_reject_high && address == out+4u) ||
                (test == Case::marker_reject_save && address == sp-32u) ||
                (test == Case::marker_reject_di && address == sp-36u))
                throw std::runtime_error("denied write");
        });
        guarded = true;
    }
    static bool valid_frame_transfer(const void *context, const transfer::Owner &permit,
                                     const Services &services) noexcept {
        const auto &f = *static_cast<const Fixture *>(context);
        return f.current && &f.services == &services && &permit.bank == &f.bank && &permit.serial == &*f.serial &&
               permit.receipts == &f.receipt && &permit.cursor == &f.pc;
    }
    transfer::Owner owner() {
        return {bank,*serial,test == Case::wrong_receipt ? static_cast<const void *>(&bank) : &receipt,
                test == Case::wrong_cursor ? other : pc,root-4096u,root,
                [](const void *owner, Word addr, std::size_t bytes) noexcept {
                    return static_cast<const Receipt *>(owner)->denied - addr >= bytes;
                }};
    }

    void prepare_leaf(Word seed, const std::vector<std::byte> &page) {
        initial.gp[7]=output;
        initial.x87[0]=-3.25L;
        initial.x87_status=Word((seed & 7u)<<11u) | 0x4200u | (seed & 0x3fu);
        initial.floating_point->x87_control_word=0x7fu | ((seed & 3u)<<10u) | (seed & 4u ? 0x300u : 0x200u);
        initial.floating_point->mxcsr|=((seed>>2u & 3u)<<13u) | (seed & 16u ? 0x8040u : 0u);
        if (leaf==Leaf::direction) {
            ret=0x18fd1au;
            out=output+0x18u;
            // A caller can redirect EAX to its own future spill words.
            initial.gp[0]=test==Case::alias ? sp-20u : test==Case::wrap ? sp+0x20u : sp+0x5cu;
            // TU1.5 low, high and the two packed direction scales.
            put(0x46a0dcu,0xbf800000u);put(0x46a0d0u,0x3f800000u);
            if(test!=Case::missing_globals)put(0x46a338u,0x43ffc000u);
            if(test!=Case::missing_globals && test!=Case::missing_data)put(0x46a33cu,0x447fe000u);
            constexpr Word values[]{
                0xbf800000u,0x3f800000u,0x00000000u,0x80000000u,0x3f800001u,0xbf800001u,
                0x3f000000u,0xbe700000u,0x7fc01234u,0x7f800123u,0xff800000u,0x7f800000u,
                0x80000001u,0x00000001u,0x3eaaaaabu,0xbf7fffffu};
            for (Word lane=0;lane<3u;++lane)
                put(initial.gp[0]+4u*lane,values[seed ? (seed+5u*lane)%std::size(values) : 0u]);
            return;
        }
        ret=0x18fd4du;
        if(test==Case::alias)initial.gp[7]=sp-8u-0x28u;
        if(test==Case::reverse)initial.gp[7]=body+4u;
        if(test==Case::wrap)initial.gp[7]=0xfffffff0u;
        out=initial.gp[7]+0x28u;
        initial.gp[6]=data+0xf80u;
        put(initial.gp[6]+3u,test==Case::mapped_default || test==Case::invalid_index ? 2u : 1u);
        put(initial.gp[6]+0x10u,object);
        put(body+0x28u,0x10111111u);put(body+0x2cu,0x10222222u);
        put(body+0x128u,0x20111111u);put(body+0x12cu,0x20222222u);
        put(body+0x14u,test==Case::selected || test==Case::leaf_parent_fault ? unit : none);
        put(body+0x114u,none);
        if(test==Case::leaf_parent_fault) put(rows+0x20u,0x75000000u);
        if(test==Case::mapped_default) {
            bank.mount(data+0xc0000u,page,Access::ReadWrite,"FFFF root location row");
            put(rows+0xffffu*12u+8u,body+0x100u);
        }
        if(test==Case::missing_data) {
            constexpr Word last=data+4096u-0x2cu;
            put(rows+0x14u,last);put(last+0x14u,none);put(last+0x28u,0xfeedd00du);
        }
    }

    Fixture(Call which, Case variant, Word seed = 0, Leaf role = Leaf::none)
        : call(which), test(variant), leaf(role),
          mapped(test==Case::marker_pc_alias ? std::make_shared<std::array<Word,1024>>() : nullptr),
          pc(test==Case::marker_pc_alias ? (*mapped)[(4096u-0x90u-12u)/4u] : storage),
          ret(which == Call::channel ? 0x18fd38u : which==Call::marker ? 0x18fcf1u : 0x18fd6bu),
          out(which == Call::channel ? output : sp+0x13u) {
        const auto rw = Access::ReadWrite;
        const std::vector<std::byte> page(4096);
        for (auto base : {0x46a000u,0x474000u,0x4ec000u,0x4f5000u,0x52b000u,data}) {
            if (test == Case::leaf_split_constants && base == 0x46a000u) {
                bank.mount(base,std::span(page).first(0x338u),rw,"packed direction endpoints");
                bank.mount(base+0x338u,std::span(page).subspan(0x338u),rw,"packed direction scales");
                continue;
            }
            const auto size = leaf == Leaf::direction && base == 0x46a000u ?
                (test == Case::missing_data ? 0x33cu : test == Case::missing_globals ? 0x338u : 4096u) : 4096u;
            bank.mount(base, std::span(page).first(size), rw, "object sound data");
        }
        if (mapped) {
            auto backing=std::as_writable_bytes(std::span(*mapped));
            bank.mount(root-4096u,std::make_shared<SourceRuntimeMemoryBacking>(mapped,backing),rw,"cursor in stack");
        } else if (test==Case::marker_split_save) {
            bank.mount(root-4096u,std::span(page).first(4096u-0xa8u),rw,"separate BP/SI saves");
            bank.mount(sp-24u,std::span(page).last(0xa8u),rw,"contiguous caller words");
        } else if (test==Case::marker_readonly_si || test==Case::marker_readonly_di) {
            const auto bytes=0x90u+(test==Case::marker_readonly_di ? 32u : 28u);
            bank.mount(root-4096u,std::span(page).first(4096u-bytes),Access::ReadOnly,"protected lower stack");
            bank.mount(root-bytes,std::span(page).last(bytes),rw,"upper stack");
        } else if (test == Case::leaf_split_input) {
            bank.mount(root-4096u,std::span(page).first(4096u-0x30u),rw,"stack and first direction lane");
            bank.mount(sp+0x60u,std::span(page).last(0x30u),rw,"remaining direction lanes");
        } else if (test == Case::split_stack) {
            bank.mount(root-4096u,std::span(page).first(4096u-0x94u),rw,"lower stack");
            bank.mount(sp-4u,std::span(page).last(0x94u),rw,"upper stack");
        } else {
            bank.mount(root-4096u,page,test == Case::read_only && which != Call::channel ? Access::ReadOnly : rw,
                       "object sound stack");
        }
        bank.mount(output,page,test == Case::read_only && which == Call::channel ? Access::ReadOnly : rw,
                   "object sound output");
        const auto mode = test == Case::selected || test == Case::mapped_default ||
                          test == Case::default_channel || test == Case::invalid_index || test == Case::missing_data;
        put(0x4ecbd0u, test == Case::missing_globals && which == Call::channel ? 0x75000000u : data);
        put(data+0x44u, rows);
        put(rows+0x14u,body); put(rows+0x20u,body+0x100u);
        const bool reverse = test == Case::reverse || test == Case::trace_after_second;
        put(body+0x14u, which == Call::channel || reverse || test == Case::unrelated || test == Case::redirected
                         ? none : unit);
        put(body+0x114u, reverse ? object : none);
        put(body+0xb4u, mode ? 0u : none);
        put(body+0xc0u, test == Case::default_channel ? 0x100u : 0u);
        put(0x52be5cu, data+0xa00u); put(data+0xa44u,data+0xb00u);
        put(data+0xb18u, test == Case::invalid_index ? 0x80u : 0u);
        put(data+0xb74u,1); put(data+0xb70u,data+0xc00u);
        put(data+0xc40u,data+0xd00u); put(data+0xd40u,test == Case::mapped_default ? 1u : 0u);
        put(data+0xd3cu, test == Case::missing_data ? 0x74000000u : data+0xe00u);
        put(0x474d04u, data+0xf00u);
        for (Word i = 0; i != 3; ++i) {
            put(body+0x88u+i*4u, 0x80000000u+seed+i);
            put(body+0x94u+i*4u, 0x33000000u+seed+i);
            put(data+0xe40u+i*4u, 0x7fc01234u+seed+i);
            put(data+0xf00u+i*4u, 0x3f800000u+seed+i);
        }
        put(0x4f54f0u, test == Case::missing_globals ? 0x75000000u : data+0x100u);
        put(0x4f54f4u,data+0x200u); put(data+0x244u,data+0x300u); put(data+0x32cu,unit);
        for (Word i = 0; i != 4; ++i) {
            put(data+0x10cu+i*4u, test != Case::no_players && i == seed%4 ? 0x610000u : none);
            put(0x4f5520u+320u*i, seed%2 == 0 ? 0x245ea0u : 0x245400u);
        }
        if(test == Case::redirected) {put(alternate,none); put(alternate+4u,1u);}
        if(test == Case::alias) {out=sp-4u;put(body+0x88u,alternate);}
        if(test == Case::wrap) out=0xfffffff8u;
        initial.gp = {object,0x7f123456u,seed,0x12340001u,sp,0x56feacafu,0xf003456bu,out-0x1cu};
        if (call==Call::marker) {
            initial.gp[1]=object;
            initial.gp[0]=seed;
            bank.mount(0x4f0000u,page,rw,"marker tag globals");
            put(0x4f0414u,data+0x100u);
            put(data+0x108u,data+0x240u);
            put(data+0x278u,test==Case::marker_redirect || test==Case::marker_emit_fault ? 1u : none);
            put(data+0x118u,data+0x300u);
            put(data+0x304u,unit);
            put(0x46a0d0u,0x3f800000u);
            for(auto at:{body,body+0x100u}) {
                put(at,0u);put(at+4u,test==Case::marker_reflect ? 0x400u : 0u);
                put(at+0x14u,none);
                put(at+0x114u,0x02400034u);put(at+0x118u,0x02800000u);
                for(Word j=0;j<13u;++j)put(at+0x240u+4u*j,0x3f000000u+(at-body)+j);
            }
            if(test==Case::missing_globals)put(0x4ecbd0u,0x75000000u);
            if(test==Case::missing_data)put(body+0x114u,0x64000034u);
            if(test==Case::marker_inherited) {put(body+0x14u,unit);put(data+0x240u,0x00100000u);}
        }
        if(test == Case::unflagged) initial.gp[3] = 0;
        initial.eflags = 0x202u | (seed & 0x8d5u);
        initial.fs_base = 0x60200000u;
        initial.floating_point = SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u | (seed & 63u)};
        initial.x87_status = seed & 63u;
        if (leaf!=Leaf::none) prepare_leaf(seed,page);
        for (auto &v : initial.xmm) for (auto &lane : v) lane = seed = seed*1664525u + 1013904223u;
        services.instruction = [this](Word at) {
            pc = at;
            if(trace || other_trace) result.events.push_back(at);
            if (leaf==Leaf::location && test==Case::changed_instruction && active) {
                if (at==0xbc333u) active->gp[1]=unit;
                if (at==0xbc370u) active->gp[0]=alternate;
            }
        };
        services.instruction_cursor = {&pc,&trace,&other_trace,service_sites,std::this_thread::get_id(),
                                       &services.instruction.target_type(),true,true};
        services.required_owner = Required{this,test == Case::wrong_owner};
        services.required_owner_policy = {&services.required_owner.target_type(),std::this_thread::get_id(),
                                          this,&Required::matches};
        if (test == Case::stale) current=false;
        if (test == Case::wrong_executor) services.required_owner_policy.executor={};
        if (test == Case::wrong_policy) services.required_owner_policy.owner=&bank;
        if (test == Case::no_owner) services.required_owner={};
        if (test == Case::nested) nested_caller_frame=true;
        if (test == Case::wrong_depth) execution_depth=2;
        if (test == Case::trace) trace=true;
        if (test == Case::changed_instruction && leaf==Leaf::location) trace=true;
        if (test == Case::other_trace) other_trace=true;
        if (test == Case::stale_cursor) services.instruction_cursor.executor={};
        if (test == Case::extra_service) services.instruction_cursor.literal_service_sites=false;
        if (test == Case::absent_fp) initial.floating_point.reset();
        if (test == Case::direction) initial.eflags|=0x400u;
        if (test == Case::x87) {initial.x87_depth=1;initial.x87[0]=1.L;}
        if (test == Case::mmx) {initial.x87_status=0;initial.active_mmx.emplace();}
        if (test == Case::anchor_stack) receipt.denied=sp-4u;
        if (test == Case::anchor_output) receipt.denied=leaf==Leaf::direction ? sp+0x61u : out;
        if (test == Case::observer || test == Case::observe_redirect || test == Case::throw_observer) {
            observer=[this](const Store &store) {
                result.records.push_back(store);
                if (test == Case::observe_redirect) {
                    if (store.instruction == 0xbad63u) put(sp-12u,unit);
                    if (store.instruction == 0xbc301u) put(sp-4u,alternate);
                    if (store.instruction == 0x18fd62u) put(sp-8u,alternate);
                    if (store.instruction == 0x18bc37u) put(sp-16u,0x1a2u);
                    if (store.instruction == 0xbc36eu) put(body+0x2cu,0xabcddcbau);
                }
                if (test == Case::throw_observer && (store.instruction == ret-5u ||
                    store.instruction==0x18bc37u || store.instruction==0xbc36eu))
                    throw std::runtime_error("observer fault");
            };
        }
        if (test == Case::bank_observer) {
            source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t size){
                result.events.insert(result.events.end(),{pc,at,Word(size)});
            });
            watched=true;
        }
        if ((test >= Case::guard && test <= Case::guard_on_third) ||
            (test >= Case::leaf_reject_spill && test <= Case::leaf_reject_high) ||
            test==Case::marker_reject_save || test==Case::marker_reject_di) guard();
        serial.emplace(bank,Serial::Visibility::CallBoundary);
        if (test == Case::every_store) extra.emplace(bank);
        if (test == Case::busy) busy.emplace(bank);
    }
    ~Fixture() {
        busy.reset();
        if (guarded) source_runtime_unregister_write_guard(bank,this);
        if (watched) source_runtime_unregister_write_observer(bank,this);
    }
    Outcome run(bool direct, unsigned iterations=1) {
        auto copy = services;
        native_tu15_sound::LoopContext c{bank,fp,observer,services,nullptr};
        {
            std::optional<transfer::Scope> scope;
            if(direct) scope.emplace(owner(),test==Case::wrong_services ? copy : services,*this,
                                     test==Case::wrong_stack ? root+4u : root,fp);
            const auto permitted=owner();
            native_frame_marker::Provider parent{&permitted,[](const void *context,SourcePhysicsContactMemory &,
                                                             Abi &abi,const Services &,Word *,
                                                             native_frame_marker::ParentCounts *counts) {
                return native_frame_marker::select(*static_cast<const transfer::Owner *>(context),abi,nullptr,false,counts);
            }};
            const bool provided=test==Case::marker_parent || test==Case::marker_inherited;
            if(provided) native_frame_marker::Provider::current=&parent;
            try {
                for (unsigned i=0; i<iterations; ++i) {
                    result.abi=initial;
                    if(leaf==Leaf::direction)native_tu15_sound::test_direction(c,result.abi);
                    else if(leaf==Leaf::location)native_tu15_sound::test_location(c,result.abi);
                    else if(call==Call::channel)native_tu15_sound::test_channel(c,result.abi);
                    else if(call==Call::marker)native_tu15_sound::test_marker(c,result.abi);
                    else native_tu15_sound::test_relation(c,result.abi);
                }
            } catch(const std::exception &e) {result.failure=e.what();}
            if(provided) native_frame_marker::Provider::current=nullptr;
        }
        require(!transfer::Provider::current && !native_player_relation_transfer::Provider::current,"Leaked owner");
        result.writes=serial->load();
        result.cursor=pc;
        result.bytes=bank.checkpoint();
        return std::move(result);
    }
};

void timing() {
    constexpr unsigned calls=50000;
    for (const auto [call, leaf] : {std::pair{Call::channel, Leaf::none}, std::pair{Call::relation, Leaf::none},
                                   std::pair{Call::marker, Leaf::none}, std::pair{Call::channel, Leaf::direction},
                                   std::pair{Call::channel, Leaf::location}}) {
        const auto test=call==Call::marker ? Case::marker_parent : Case::ordinary;
        Fixture warm(call, test, 17u, leaf);
        warm.run(true, 400);
        Fixture fixture(call, test, 17u, leaf);
        const auto start = std::chrono::steady_clock::now();
        auto result=fixture.run(true,calls);
        const auto elapsed=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count();
        require(result.failure.empty() && result.ordinary == (transfer::reference()?calls:0u),
                "Unexpected benchmark route");
        std::cout<<(leaf==Leaf::direction?",\"direction\":" : leaf==Leaf::location?",\"location\":" :
                    call==Call::channel?"{\"channel\":" : call==Call::marker?",\"marker\":" : ",\"relation\":")
                 <<elapsed/calls;
    }
    std::cout<<"}\n";
}
struct Checks {
    bool direct;
    unsigned total{},accepted{},faults{},ordered{},redirected{},ancestry{},markers{},marker_faults{};
    unsigned leaves{},directions{},locations{},leaf_faults{},spills{},literal{};
    void compare_leaf(Leaf leaf, Case test, Word seed) {
        namespace child=transfer::leaves;
        const bool pack=leaf==Leaf::direction;
        const bool enabled=direct && !(pack ? child::reference_direction() : child::reference_location());
        const bool eligible=test==Case::ordinary || test==Case::missing_data || test==Case::missing_globals ||
            test==Case::selected || test==Case::mapped_default || test==Case::invalid_index ||
            test==Case::reverse || test==Case::leaf_parent_fault || test==Case::leaf_split_constants ||
            (pack && test==Case::read_only);
        const bool typed=enabled && eligible;
        const bool inside=test==Case::missing_data || test==Case::missing_globals ||
            test==Case::invalid_index || test==Case::leaf_parent_fault;
        const bool failure=inside || test==Case::read_only || test==Case::throw_observer ||
            test==Case::no_owner || (!pack && test==Case::wrap) ||
            (test>=Case::reject_arg && test<=Case::guard_on_third) ||
            (test>=Case::leaf_reject_spill && test<=Case::leaf_reject_high);
        // Exercise distinct host and guest x87 sticky flags, including
        // flags that are present only in the calling thread.
        physics_step_detail::FpScope host(fp);
        const auto incoming=std::uint16_t(seed&1u ? 0x3fu : seed&2u ? 0u : seed&0x3fu);
        physics_contact_runtime_detail::source_load_x87_exception_flags(incoming);
        const auto run=[&](Fixture &fixture,bool active) {
            auto result=fixture.run(active);
            require(physics_contact_runtime_detail::source_x87_exception_flags()==incoming &&
                    _mm_getcsr()==fp.mxcsr,"Object sound leaf changed host exception flags");
            return result;
        };
        Fixture ordinary(Call::channel,test,seed,leaf);
        const auto expected=run(ordinary,false);
        Fixture probe(Call::channel,test,seed,leaf);
        const auto actual=run(probe,true);
        const auto identical=[&](const Outcome &other) {
            return same(other.abi,actual.abi) && !std::memcmp(&other.abi.x87[0],&actual.abi.x87[0],10) &&
                   other.bytes==actual.bytes && other.events==actual.events &&
                   other.records==actual.records && other.writes==actual.writes && other.cursor==actual.cursor &&
                   other.failure==actual.failure;
        };
        const auto mismatch=[&](const char *which,const Outcome &other) {
            std::cerr<<which<<" leaf="<<int(leaf)<<" variant="<<int(test)<<" seed="<<seed<<" typed="<<typed
                     <<" ordinary="<<other.ordinary<<"/"<<actual.ordinary
                     <<" abi="<<same(other.abi,actual.abi)<<" gp="<<(other.abi.gp==actual.abi.gp)
                     <<" xmm="<<(other.abi.xmm==actual.abi.xmm)
                     <<" memory="<<(other.bytes==actual.bytes)<<" writes="<<other.writes<<"/"<<actual.writes
                     <<" records="<<(other.records==actual.records)<<" events="<<(other.events==actual.events)
                     <<" pc="<<std::hex<<other.cursor<<"/"<<actual.cursor
                     <<" x87="<<other.abi.x87_status<<"/"<<actual.abi.x87_status
                     <<" eflags="<<other.abi.eflags<<"/"<<actual.abi.eflags<<std::dec
                     <<" fault="<<other.failure<<"/"<<actual.failure<<'\n';
            throw std::runtime_error("Object sound leaf mismatch");
        };
        if(!identical(expected) || expected.ordinary!=actual.ordinary+typed || failure!=!actual.failure.empty())
            mismatch("prepared",expected);
        // Compare the original body independently on successful direct paths.
        // For 18BBC0 the prepared owner's native GP commit occurs only at RET.
        if((eligible && !failure) || (!pack && (inside || test==Case::changed_instruction))) {
            Fixture reference(Call::channel,test,seed,leaf);
            reference.literal=true;
            const auto source=run(reference,false);
            if(!identical(source))mismatch("literal",source);
            ++literal;
        }
        if(!failure) {
            require(actual.abi.gp[4]==sp,"Wrong leaf RET cleanup");
            if(test!=Case::marker_pc_alias && (pack || test!=Case::alias))require(probe.get(sp-4u)==probe.ret,"Wrong leaf return residue");
            if(pack) {
                require(probe.get(probe.out)==actual.abi.gp[0],"Packed output not stored by caller");
                if(test==Case::observe_redirect)
                    require((actual.abi.gp[0]>>22u)==0x1a2u,"Stale rounded direction");
            } else if(test==Case::ordinary || test==Case::reverse) {
                require(probe.get(probe.out)==0x10111111u &&
                        probe.get(probe.out+4u)==(test==Case::reverse ? 0x10111111u : 0x10222222u),
                        "Wrong source of ordered location fields");
            } else if(test==Case::selected || test==Case::mapped_default) {
                require(probe.get(probe.out)==0x20111111u && probe.get(probe.out+4u)==0x20222222u,
                        "Root selection failed");
            } else if(test==Case::observe_redirect) {
                require(probe.get(probe.out+4u)==0xabcddcbau,"Stale root field after first write");
            } else if(test==Case::changed_instruction) {
                require(probe.get(probe.out)==0x20111111u && probe.get(alternate+4u)==0x20222222u,
                        "Retained callback changed arguments without reloading them");
            }
        } else if(!pack && test==Case::missing_data) {
            require(actual.cursor==0xbc370u && probe.get(probe.out)==0xfeedd00du && probe.get(probe.out+4u)==0,
                    "Lost first location word on second load failure");
        } else if(pack && inside) {
            require(actual.cursor==(test==Case::missing_data ? 0x18bc3bu : 0x18bc27u) &&
                    actual.writes==(test==Case::missing_data ? 3u : 1u),"Wrong interrupted packed direction");
        }
        ++total;
        ++leaves;
        directions+=typed && pack;
        locations+=typed && !pack;
        leaf_faults+=typed && inside;
        spills+=typed && pack ? (inside ? unsigned(test==Case::missing_data) : 6u) : 0u;
        ordered+=!actual.records.empty() || !actual.events.empty();
        faults+=failure;
    }
    void compare(Call call, Case test, Word seed) {
        const auto expected = Fixture(call,test,seed).run(false);
        Fixture probe(call,test,seed);
        const auto actual = probe.run(true);
        const bool marker=call==Call::marker;
        const bool typed=direct && (!marker || !transfer::reference_marker()) &&
            (test < Case::observer || (test>=Case::marker_parent && test<=Case::marker_reflect));
        if (!same(expected.abi,actual.abi) || actual.bytes!=expected.bytes ||
            actual.events!=expected.events || actual.records!=expected.records ||
            actual.writes!=expected.writes || actual.cursor!=expected.cursor ||
            actual.failure!=expected.failure || actual.types!=expected.types ||
            actual.ancestry!=expected.ancestry || expected.ordinary!=actual.ordinary+typed ||
            actual.parents!=expected.parents || actual.groups!=expected.groups ||
            actual.emissions!=expected.emissions) {
            std::cerr<<"variant "<<int(test)<<" target "<<int(call)<<" seed "<<seed
                     <<" abi="<<same(expected.abi,actual.abi)<<" memory="<<(expected.bytes==actual.bytes)
                     <<" events="<<(expected.events==actual.events)<<" records="<<(expected.records==actual.records)
                     <<" writes="<<expected.writes<<"/"<<actual.writes<<" pc="<<std::hex<<expected.cursor<<"/"<<actual.cursor
                     <<" ordinary="<<expected.ordinary<<"/"<<actual.ordinary<<" typed="<<typed
                     <<" fault="<<expected.failure<<"/"<<actual.failure<<"\n";
            throw std::runtime_error("Object-sound transfer changed an observable result");
        }
        const bool fault = test==Case::missing_globals || test==Case::missing_data || test==Case::read_only ||
            test==Case::fault_after_return || test==Case::fault_late_flag || test==Case::fault_after_type ||
            (test==Case::mmx && call==Call::relation) ||
            test==Case::no_owner || test==Case::throw_observer || test==Case::wrap ||
            (test>=Case::reject_arg && test<=Case::guard_on_third) || test==Case::marker_fault ||
            test==Case::marker_emit_fault || test==Case::marker_reject_save || test==Case::marker_reject_di ||
            test==Case::marker_pc_alias || test==Case::marker_readonly_si || test==Case::marker_readonly_di;
        if (fault != !actual.failure.empty()) {
            std::cerr<<"Unexpected fault status for test "<<int(test)<<" target "<<int(call)
                     <<" seed "<<seed<<" error "<<actual.failure<<"\n";
            throw std::runtime_error("Missing or unexpected exception");
        }
        if (!fault) require(actual.abi.gp[4]==sp,"Wrong RET cleanup");
        if (marker) {
            if (test==Case::marker_parent || test==Case::marker_inherited)
                require(actual.parents==0 && probe.get(sp-40u)==(test==Case::marker_parent?object:unit) &&
                        probe.get(sp-44u)==0xbad78u,
                        "Original by-value parent was lost");
            if (test==Case::marker_trace || test==Case::marker_guard)
                require(!actual.events.empty(),"Lost resumed parent observation");
            if (test==Case::marker_redirect || test==Case::observe_redirect)
                require(probe.get(sp+0x58u)==0x3f000100u,"Stale marker fallback object");
            if (test==Case::marker_redirect)
                require(actual.groups==1 && actual.emissions==1 && actual.abi.gp[0]==1u,"Stale fallback name");
            if (test==Case::marker_reject_save || test==Case::marker_readonly_si)
                require(actual.abi.gp[4]==sp-28u && actual.cursor==0xbad64u,"Faulting SI push committed ESP");
            if (test==Case::marker_reject_di || test==Case::marker_readonly_di)
                require(actual.abi.gp[4]==sp-32u && actual.cursor==0xbad6du && actual.abi.gp[6]==object,
                        "Lost object or committed ESP on faulting DI push");
            if (test==Case::ordinary)
                require(actual.parents==1 && probe.get(sp-16u)==0x18fcf1u && probe.get(sp-12u)==object &&
                        probe.get(sp-8u)==seed && probe.get(sp-4u)==1u,"Marker argument residue lost");
        }
        if (test==Case::alias || (test==Case::observe_redirect && call==Call::channel))
            require(probe.get(alternate)==0x33000000u+seed,"Missing secondary output");
        if (test==Case::redirected) {
            require(actual.types==1 && actual.ancestry==1 && probe.get(alternate)==seed%4 &&
                    probe.get(alternate+4u)==0u && (probe.get(sp+0x13u)&255u)==1u,"Stale player arguments");
            ++redirected;
        }
        if (test==Case::guard_after_type) require(!actual.events.empty(),"Lease escaped across 158290");
        if (test==Case::trace_after_type || test==Case::trace_after_first || test==Case::trace_after_second ||
            test==Case::changed_instruction)
            require(!actual.events.empty(),"Missing continuation after trace enable");
        if (test==Case::ordinary && call==Call::relation)
            require(actual.types==1 && (probe.get(sp+0x13u)&255u)==0u,"Relation did not clear the flag");
        ++total;
        accepted+=typed && !marker;
        markers+=typed && marker;
        marker_faults+=typed && marker && fault;
        faults+=fault;
        ordered+=!actual.records.empty() || !actual.events.empty();
        ancestry+=actual.ancestry;
    }
};
} // namespace

int main(int argc,char **argv) try {
    require(argc==2,"Need direct, disabled, control or timing");
    const std::string_view mode=argv[1];
    if(mode=="timing"){timing();return 0;}
    Checks checks{mode=="direct" || mode=="nested" || mode=="marker" || mode=="leaf"};
    const bool full=mode=="direct" || mode=="disabled";
    require(checks.direct != transfer::reference(),"Force-off control mismatch");
    for (auto call : {Call::channel,Call::relation}) {
        for (int index = 0; index<=int(Case::wrap); ++index) {
            const auto test=Case(index);
            if (!full && test!=Case::ordinary) continue;
            if (call==Call::channel && test>=Case::unflagged && test<=Case::changed_instruction) continue;
            if (call==Call::relation && ((test>=Case::selected && test<=Case::missing_data) ||
                                         test==Case::alias || test==Case::wrap)) continue;
            for (unsigned seed=0; seed<4; ++seed) checks.compare(call,test,seed*0x1234567u);
        }
    }
    for (auto test : {Case::ordinary,Case::missing_data,Case::missing_globals,Case::marker_parent,
                      Case::marker_trace,Case::marker_guard,Case::marker_fault,Case::marker_emit_fault,
                      Case::marker_redirect,Case::marker_reflect,Case::marker_split_save,Case::marker_pc_alias,
                      Case::marker_reject_save,Case::marker_reject_di,Case::marker_inherited,
                      Case::marker_readonly_si,Case::marker_readonly_di,Case::observer,Case::observe_redirect,
                      Case::throw_observer,Case::bank_observer,Case::guard,Case::reject_arg,Case::reject_ret,
                      Case::guard_on_second,Case::guard_on_third,Case::stale,Case::wrong_services,
                      Case::wrong_executor,Case::wrong_policy,Case::wrong_owner,Case::no_owner,Case::wrong_stack,
                      Case::wrong_cursor,Case::wrong_receipt,Case::nested,Case::wrong_depth,Case::trace,
                      Case::other_trace,Case::stale_cursor,Case::extra_service,Case::every_store,Case::absent_fp,
                      Case::direction,Case::x87,Case::mmx,Case::anchor_stack,Case::busy,Case::split_stack,
                      Case::read_only}) {
        if (!full && test!=Case::ordinary)continue;
        for (unsigned seed=0; seed<4; ++seed) checks.compare(Call::marker,test,seed*0x1234567u);
    }
    for (auto leaf:{Leaf::direction, Leaf::location}) {
        for (Word seed=0;seed<(full?64u:4u);++seed)
            checks.compare_leaf(leaf,Case::ordinary,seed);
        if (!full) continue;
        for (auto test : {Case::missing_globals,Case::missing_data,Case::observer,Case::observe_redirect,
                          Case::throw_observer,Case::bank_observer,Case::guard,Case::reject_ret,Case::reject_output,
                          Case::guard_on_second,Case::guard_on_third,Case::stale,Case::wrong_services,
                          Case::wrong_executor,Case::wrong_policy,Case::wrong_owner,Case::no_owner,Case::wrong_stack,
                          Case::wrong_cursor,Case::wrong_receipt,Case::nested,Case::wrong_depth,Case::trace,
                          Case::other_trace,Case::stale_cursor,Case::extra_service,Case::every_store,Case::absent_fp,
                          Case::direction,Case::x87,Case::mmx,Case::anchor_stack,Case::anchor_output,Case::busy,
                          Case::split_stack,Case::read_only,Case::alias,Case::wrap,Case::marker_pc_alias})
            for (Word seed=0;seed<4u;++seed) checks.compare_leaf(leaf,test,seed*0x1234567u);
    }
    if(full) {
        for(auto test:{Case::leaf_reject_spill,Case::leaf_reject_blue,Case::leaf_split_constants,Case::leaf_split_input})
            for (Word seed=0;seed<4u;++seed) checks.compare_leaf(Leaf::direction,test,seed*0x1234567u);
        for(auto test:{Case::selected,Case::reverse,Case::mapped_default,Case::invalid_index,Case::changed_instruction,
                       Case::leaf_reject_high,Case::leaf_parent_fault})
            for (Word seed=0;seed<4u;++seed) checks.compare_leaf(Leaf::location,test,seed*0x1234567u);
    }
    const auto *leaves=transfer::leaves::metrics();
    require(leaves && leaves->direction==checks.directions && leaves->location==checks.locations &&
            leaves->stores==leaves->calls && leaves->calls==leaves->direction+leaves->location &&
            leaves->inputs==leaves->direction+2u*leaves->location &&
            leaves->faults==checks.leaf_faults && leaves->spills==checks.spills,"Wrong sound leaf statistics");
    if(mode=="direct")
        require(leaves->declined && leaves->faults && checks.literal &&
                (native_packed_color_detail::coverage().load()&0x1ffu)==0x1ffu,"Missing sound leaf coverage");
    if(mode=="leaf")
        require(transfer::leaves::reference_direction() || transfer::leaves::reference_location(),
                "Leaf control ignored");
    const auto *marker=transfer::marker_metrics();
    require(marker && checks.markers==marker->calls && marker->stores==4*marker->calls &&
            marker->inputs==marker->calls && marker->faults==checks.marker_faults,"Wrong marker statistics");
    if(mode=="direct") require(checks.markers==48 && marker->declined && marker->faults==20,
                               "Missing marker coverage");
    if(mode=="marker") require(!marker->calls && transfer::reference_marker(),"Marker control ignored");
    const auto *stats=transfer::metrics();
    require(stats && checks.accepted==stats->calls && stats->calls==stats->channel+stats->relation &&
            stats->stores==2*stats->channel+5*stats->relation && stats->faults<=stats->calls &&
            stats->inputs<=stats->channel+2*stats->relation,"Wrong transfer statistics");
    if(mode=="nested")require(checks.ancestry==4 && stats->inputs==12,"Nested ancestry control was ignored");
    if(mode=="direct")require(stats->inputs==stats->channel+2*stats->relation-8 && stats->faults==24,
                             "Delayed input counted before a failed load");
    std::cout<<"{\"comparisons\":"<<checks.total<<",\"typed\":"<<checks.accepted<<",\"faults\":"<<checks.faults
             <<",\"ordered\":"<<checks.ordered<<",\"redirected\":"<<checks.redirected
             <<",\"ancestry_calls\":"<<checks.ancestry<<",\"markers\":"<<checks.markers
             <<",\"marker_faults\":"<<checks.marker_faults<<",\"leaf_cases\":"<<checks.leaves
             <<",\"directions\":"<<checks.directions<<",\"locations\":"<<checks.locations
             <<",\"leaf_faults\":"<<checks.leaf_faults<<",\"spills\":"<<checks.spills
             <<",\"literal\":"<<checks.literal<<"}\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr<<error.what()<<'\n';return 1;
}
