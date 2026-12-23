#pragma once
// Shared controlled audio World. The two harnesses run either the
// standalone request owner or its entire 18EE50 caller.
#include "audio/native_tu15_object_sound_transfer_kernel.hpp"
#include "audio/native_tu15_sound_object_loop.hpp"
#include "halo2/source_execution_inputs.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "runtime/source_runtime_object_lookup.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace original {
using namespace halo2::physics_world_runtime_detail;
struct LiveState : halo2::physics_world_runtime_detail::WorldState {
    using halo2::physics_world_runtime_detail::WorldState::WorldState;
    const halo2::SourceObjectAudioViewsTu15 *native_audio_views{};
};
using WorldState = LiveState;
void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    s.required(site, target, tail);
}
#include "audio_original.inc"
} // namespace original

namespace {
using namespace halo2;
namespace transfer = native_object_sound_transfer;
using Word = std::uint32_t;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Memory = SourcePhysicsContactMemory;
using Services = SourcePhysicsWorldRuntimeServices;
using Observer = SourcePhysicsContactRecordObserver;
using Store = SourcePhysicsContactRecordStore;
using Call = SourcePhysicsContactRuntimeCall;
using Request = SourceLoopSoundRequestTu15;
using Serial = SourceRuntimeWriteSerial;
constexpr SourcePhysicsFactoryFloatingPoint fp{0x27fu, 0x1f80u};
constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
constexpr Word none = ~0u, root = 0x600f0000u, stack_low = root - 4096u;
constexpr Word sp = root - 0xbcu, request_sp = sp - 36u, lookup_sp = request_sp - 0x4cu - 12u;
constexpr Word data = 0x61000000u, pool = data, rows = data + 0x100u, row = rows + 24u;
constexpr Word tags = data + 0x200u, definition = data + 0x300u, mixer = data + 0x400u;
constexpr Word object_pool = data + 0x600u, object_rows = data + 0x700u;
constexpr Word loop = 0x230001u, object = 0x450002u, tag = 0x340003u, hole = 0x74000000u;
constexpr Word emitter = 0x18f9b0u, update = 0x18d5a0u, submit = 0x220c60u;
#include "audio_word.inc"

void require(bool ok, const char *why) {
    if (!ok) throw std::logic_error(why);
}

enum class Test {
    ordinary, no_definition, no_sound, second_disabled, third_disabled, finished, no_completion,
    grouped, detached, stale_salt, bad_owner, bad_pool, bad_tags, missing_state, missing_location,
    changed_arguments, service_fault, second_fault, changed_save, missing_return, guard_after_service,
    deny_after_service, observer_after_service, completion_fault, notification_fault, voice, voice_source,
    particle, projectile, static_gain,
    // Admission controls.
    no_mixer, observer, observe_change, observe_fault, bank_observer, guard, deny_first, deny_last,
    deny_return, deny_save, deny_lookup, split, read_only, wrong_world, wrong_policy, wrong_services,
    stale_cursor, changed_instruction, extra_service, no_owner, wrong_thread, trace, second_trace, depth,
    nested, every_store, anchor, held, df, x87, mmx, absent_fp, bad_destination, late_policy
};
enum class Mode { ordinary, direct, original };
struct Outcome {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint bytes;
    std::vector<Word> events;
    std::vector<Store> records;
    std::string error, cause;
    Word cursor{}, ordinary{}, lookups{}, allocations{}, answers{}, notifications{}, instructions{};
    std::uint64_t writes{};
};
struct World {
    Word entry;
    Test test;
    Mode mode;
    SourceRuntimeMemory bank;
    Services services;
    std::optional<Serial> serial, extra;
    std::optional<SourceRuntimePolicyHold> busy;
    Observer observe;
    std::function<void(const Request &)> loop_sound_request_observer;
    std::function<bool(const Request &)> loop_sound_finished;
    Outcome result;
    Word last_instruction = 0x153a10u, execution_depth{}, denied{};
    bool nested_caller_frame{}, trace{}, second_trace{}, current = true, guard{}, watched{}, after_relation{};
    struct Required {
        World *world;
        void operator()(Memory &m, const Call &c, Abi &a, const Observer &o) const {
            world->required(m,c,a,o);
        }
        static bool matches(const Services::RequiredOwner &owner, const void *context) noexcept {
            auto *p = owner.target<Required>();
            return p && p->world == context;
        }
    };
    static bool valid_frame_transfer(const void *context, const transfer::Owner &frame,
                                     const Services &services) noexcept {
        const auto &w = *static_cast<const World *>(context);
        return w.current && &w.services == &services && &w.bank == &frame.bank &&
               &*w.serial == &frame.serial && &w.last_instruction == &frame.cursor && frame.receipts == &w;
    }
    transfer::Owner owner() {
        return {bank,*serial,this,last_instruction,stack_low,root+4096u,
                [](const void *ctx, Word at, std::size_t n) noexcept {
                    return static_cast<const World *>(ctx)->denied - at >= n;
                }};
    }
    void put(Word at, Word value, unsigned bytes = 4u) {
        bank.write(at,std::as_bytes(std::span(&value,1)).first(bytes));
    }
    void install_guard() {
        source_runtime_register_write_guard(bank,this,[this](Word address,std::size_t size) {
            result.events.insert(result.events.end(), {0x101u,address,Word(size)});
            const bool publish = entry==emitter;
            if ((publish || after_relation) && (
                (test==Test::deny_first && address==(publish ? root-0x84u : sp-4u)) ||
                (test==Test::deny_last && address==(publish ? root-0x90u : sp-32u)) ||
                (test==Test::deny_return && address==request_sp) ||
                (test==Test::deny_save && address==request_sp-0x4cu) ||
                (test==Test::deny_lookup && address==lookup_sp) || test==Test::deny_after_service))
                throw std::runtime_error("denied audio write");
        });
        guard = true;
    }
    void install_observer() {
        source_runtime_register_write_observer(bank,&watched,[this](Word at,std::size_t size) {
            result.events.insert(result.events.end(),{0x102u,at,Word(size)});
        });
        watched = true;
    }
    void notify(const Request &request, bool completion) {
        // Both mixer callbacks must see the pre-submit data and the
        // completed serial, even after the lookup changes its own arguments.
        std::optional<SourceRuntimePolicyHold> hold;
        if (!busy) hold.emplace(bank);
        const Word attached=test==Test::detached || test==Test::stale_salt ? none : object;
        require(request.emitter_owner==attached && request.arguments[2]==loop &&
                request.arguments[4]==sp+0x34u && request.arguments[7]==0u,"Lost pre-submit emitter");
        if (test==Test::changed_arguments)
            require(request.arguments[1]==1u && request.arguments[3]==none &&
                    std::bit_cast<Word>(std::array{request.location[4],request.location[5],
                        request.location[6],request.location[7]})==0x3f200000u,"Stale location capture");
        result.events.insert(result.events.end(),{completion ? 0xaau : 0xbbu, Word(serial->load()),
                                                  request.emitter_owner});
        result.events.insert(result.events.end(),request.arguments.begin(),request.arguments.end());
        for (auto byte : request.location) result.events.push_back(std::to_integer<unsigned>(byte));
        if (completion) ++result.answers;
        else ++result.notifications;
        if (test==Test::completion_fault && completion) throw std::runtime_error("completion fault");
        if (test==Test::notification_fault && !completion) throw std::runtime_error("notification fault");
    }
#include "audio_world.inc"

    void run_body(Word target, Abi &a, const Observer &o) {
        if (mode==Mode::original) {
            physics_step_detail::FpScope controls(fp);
            original::LiveState s(bank,o,services,SourcePhysicsContactImage::TitleUpdate15);
            s.load(a);
            try {
                if (target==emitter) original::run_18f9b0(s);
                else if (target==submit) original::run_220c60(s);
                else original::run_18d5a0(s);
            } catch (...) { a=s.save(); throw; }
            a=s.save();
        } else {
            native_tu15_sound::LoopContext c{bank,fp,o,services,nullptr};
            native_tu15_sound::object_loop_call(c,a,target);
        }
    }
    void remove_return(Word address) {
        // Force RET to check actual coverage again after a service.
        auto before=bank.view(stack_low,8192u);
        std::vector<std::byte> copy(before.begin(),before.end());
        bank.release(stack_low);
        bank.mount(stack_low,std::span(copy).first(address-stack_low),SourceRuntimeMemory::Access::ReadWrite,"below");
        bank.mount(address+4u,std::span(copy).subspan(address-stack_low+4u),
                   SourceRuntimeMemory::Access::ReadWrite,"above");
    }
    void required(Memory &m,const Call &c,Abi &a,const Observer &o) {
        require(&m==&bank && !c.tail,"Unowned audio service");
        if (c.target==submit && c.instruction==0x18d7fau) ++result.ordinary;
#include "audio_ordinary.inc"
        if (c.target==submit) return run_body(submit,a,o);
        auto &g=a.gp;
        const auto at=g[4];
        require(word(bank,at)==c.instruction+5u,"Wrong service return");
        result.events.insert(result.events.end(),{c.instruction,c.target,Word(serial->load())});
        result.events.insert(result.events.end(),g.begin(),g.end());
        const auto pop=[&](Word bytes) {g[4]+=4u+bytes;};
        switch (c.target) {
        case 0xbcb70u:
            if (entry==emitter) {
                current=false;
                if (test==Test::service_fault) throw std::runtime_error("scale fault");
                if (test==Test::guard_after_service || test==Test::deny_after_service) install_guard();
                if (test==Test::observer_after_service) install_observer();
            }
            put(word(bank,at+12u),0x3f200000u);
            g[0]=1u; pop(12u); return;
        case 0xbad60u:
            put(g[3]+0x60u,0x43350000u);
            put(g[3]+0x64u,0x42000000u);
            put(g[3]+0x68u,0xbf000000u);
            g[0]=1u; pop(12u); return;
        case 0x18bbc0u: g[0]=0x75a2c088u; pop(0); return;
        case 0xbc200u: pop(4); return;
        case 0xbc330u: pop(0); return;
        case 0x1902e0u:
            put(word(bank,at+8u),1u,1u);
            pop(12);
            after_relation=true;
            if (entry==emitter) {
                if (test==Test::changed_save) put(root-0x88u,0x99abcd01u);
                if (test==Test::missing_return) remove_return(root);
                if (test==Test::second_fault) throw std::runtime_error("relation fault");
            } else {
                if (test==Test::bad_owner) {
                    put(pool+0x44u,rows+0x800u);
                    put(row+0x800u,0x01000023u); put(row+0x80cu,tag+1u);
                }
                if (test==Test::bad_pool) put(0x4f9b5cu,hole);
                if (test==Test::bad_tags) put(0x4f0414u,hole);
                if (test==Test::late_policy) services.required_owner_policy.owner=nullptr;
            }
            return;
        case 0x230b10u: pop(12); return;
        case 0x17e160u: g[0]=0u; pop(8); return;
        case 0x11e600u: pop(0); return;
        case 0x223990u:
            ++result.lookups;
            require(c.instruction==0x220cf5u && at==lookup_sp,"Wrong first sound service");
            require(word(bank,at+4u)==tag && word(bank,at+8u)==(test==Test::grouped ? tag|0x6000u : loop),
                    "Wrong channel selector");
            for (Word address=at;address<sp;address+=4u) result.events.push_back(word(bank,address));
            if (test==Test::service_fault) throw std::runtime_error("lookup fault");
            if (test==Test::guard_after_service || test==Test::deny_after_service) install_guard();
            if (test==Test::observer_after_service) install_observer();
            if (test==Test::changed_arguments) {
                put(request_sp+8u,0x12345678u); put(request_sp+16u,0x87654321u);
                put(sp+0x38u,0xbfa00000u); put(row+0x10u,none);
            }
            if (test==Test::voice || test==Test::voice_source) {
                put(request_sp+28u,0x10u);
                if (test==Test::voice_source) put(request_sp+20u,hole);
                g[0]=2u;
            } else g[0]=none;
            pop(8); return;
        case 0x2218c0u:
            ++result.allocations;
            if (test==Test::changed_arguments)
                require(word(bank,at+4u)==0x12345678u && word(bank,at+12u)==0x87654321u,
                        "Channel allocation used stale arguments");
            for (Word k=1;k<=3;++k) result.events.push_back(word(bank,at+4*k));
            if (test==Test::second_fault) throw std::runtime_error("allocation fault");
            if (test==Test::changed_save) put(request_sp-0x4cu,0x1234bcd1u);
            if (test==Test::missing_return) remove_return(request_sp);
            g[0]=none; pop(12); return;
        case 0x223a70u:
            require(test==Test::voice,"Unexpected channel");
            throw std::runtime_error("existing channel boundary");
        default:
            std::cerr<<"Unexpected child "<<std::hex<<c.target<<" at "<<c.instruction<<std::dec<<"\n";
            throw std::logic_error("Unexpected audio child");
        }
    }

    World(Word target, Test variant, Mode path, Word seed):entry(target),test(variant),mode(path) {
        const auto rw=SourceRuntimeMemory::Access::ReadWrite;
        const bool publish=entry==emitter;
        execution_depth=publish;
        std::array<std::byte,4096> page{};
        for (auto at : {0x44e000u,0x474000u,0x4ec000u,0x4f0000u,0x4f2000u,0x4f9000u,
                        0x50e000u,0x51d000u,0x52d000u,data}) bank.mount(at,page,rw,"audio records");
        std::array<std::byte,8192> stack;
        for (auto &byte:stack) byte=std::byte((seed=seed*1664525u+1013904223u)>>24u);
        const auto stack_word=[&](Word at,Word value) {std::memcpy(stack.data()+(at-stack_low),&value,4);};
        stack_word(root,0x60300000u);
        stack_word(root+4u,loop);
        if (test==Test::split || test==Test::missing_location) {
            auto cut=test==Test::missing_location ? sp+0x74u : publish ? root-0x88u : sp-12u;
            bank.mount(stack_low,std::span(stack).first(cut-stack_low),rw,"lower");
            if (test==Test::missing_location) cut+=4u;
            bank.mount(cut,std::span(stack).subspan(cut-stack_low),rw,"upper");
        } else bank.mount(stack_low,stack,test==Test::read_only ? SourceRuntimeMemory::Access::ReadOnly : rw,"stack");
        put(0x4f9b5cu,publish && test==Test::bad_pool ? hole : pool);
        put(pool+0x24u,24u); put(pool+0x38u,2u); put(pool+0x44u,rows);
        const Word spatial=test==Test::particle ? 2u : test==Test::projectile ? 3u :
                           test==Test::static_gain || test==Test::detached ? 4u : 1u;
        put(row,(spatial<<24u)|(seed&2u ? 0x20000u : 0u)|(test==Test::stale_salt ? 12u : 0x23u));
        put(row+4u,0xffff0000u|(test==Test::static_gain ? 1u : ((seed&0x90u)|0x10u)));
        put(row+8u,0x3f800000u); put(row+0xcu,test==Test::no_definition ? none : tag);
        put(row+0x10u,object); put(row+0x14u,0x1234u);
        put(0x4f0414u,publish && test==Test::bad_tags ? hole : tags);
        put(tags+56u,definition);
        if (test==Test::no_definition) {
            bank.mount(tags+0xffff0u,page,rw,"sentinel tag");
            put(tags+0xffff8u,definition);
        }
        put(definition,test==Test::grouped ? 0xc0u : 0x40u);
        put(0x4ecbd0u,object_pool); put(object_pool+0x44u,object_rows);
        put(object_rows+24u,0x03000045u);
        if (spatial==4u) bank.mount(object_rows+12u*65535u,page,rw,"no object header");
        put(0x52d68cu,pool); put(0x4f2c50u,test==Test::missing_state ? hole : mixer);
        put(mixer+0x78u,test==Test::no_sound ? 0u : test==Test::second_disabled ? 1u :
                          test==Test::third_disabled ? 0x101u : 0x10101u);
        put(0x50ebe8u,data+0x900u); put(data+0x944u,data+0xa00u);
        auto &a=result.abi;
        a.gp={loop,root+(test==Test::bad_destination ? 0x200u : 0x100u),0x12545678u,0x234abcd1u,
              root,0x4412301au,seed,0x99881123u};
        a.eflags=2u|(seed&0x8d5u);
        a.fs_base=0x60200000u;
        a.floating_point=SourcePhysicsFactoryFloatingPoint{std::uint16_t(0x27fu|((seed&3u)<<10u)),
                                                           0x1f80u|(seed&63u)|((seed&3u)<<13u)};
        a.x87_status=(seed&63u)|((seed&7u)<<11u);
        for (auto &reg:a.xmm) for (auto &lane:reg) lane=seed=seed*1664525u+1013904223u;
        services.instruction=[this](Word at) {
            last_instruction=at;
            ++result.instructions;
        };
        services.instruction_cursor={&last_instruction,&trace,&second_trace,service_sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        if (test!=Test::no_mixer) loop_sound_request_observer=[this](const Request &r) {notify(r,false);};
        if (test!=Test::no_completion) loop_sound_finished=[this](const Request &r) {
            notify(r,true); return test==Test::finished;
        };
        if (test==Test::observer || test==Test::observe_change || test==Test::observe_fault)
            observe=[this](const Store &s) {
                result.records.push_back(s);
                const auto trigger=entry==emitter ? 0x18f9b7u : 0x220c63u;
                if (s.instruction!=trigger) return;
                if (test==Test::observe_fault) throw std::runtime_error("record fault");
                if (test==Test::observe_change) {
                    if (entry==emitter) put(root-0x84u,0x3344c2eeu);
                    else put(request_sp+4u,none);
                }
            };
        if (test==Test::wrong_world) current=false;
        if (test==Test::wrong_policy) services.required_owner_policy.owner=&bank;
        if (test==Test::wrong_thread) services.required_owner_policy.executor={};
        if (test==Test::stale_cursor) services.instruction_cursor.executor={};
        if (test==Test::extra_service) services.instruction_cursor.literal_service_sites=false;
        if (test==Test::changed_instruction) services.instruction=[this](Word at) {last_instruction=at;};
        if (test==Test::no_owner) services.required_owner={};
        if (test==Test::trace) trace=true;
        if (test==Test::second_trace) second_trace=true;
        if (test==Test::depth) ++execution_depth;
        if (test==Test::nested) nested_caller_frame=true;
        if (test==Test::absent_fp) a.floating_point.reset();
        if (test==Test::x87) {a.x87_depth=1;a.x87[0]=0.25L;}
        if (test==Test::mmx) {a.x87_status=0;a.active_mmx.emplace();}
        if (test==Test::df) a.eflags|=0x400u;
        if (test==Test::anchor) denied=publish ? root-0x8fu : lookup_sp+1u;
        if (test==Test::bank_observer) install_observer();
        if (test>=Test::guard && test<=Test::deny_lookup) install_guard();
        serial.emplace(bank,Serial::Visibility::CallBoundary);
        if (test==Test::every_store) extra.emplace(bank);
        if (test==Test::held) busy.emplace(bank);
    }
    ~World() {
        busy.reset();
        if (watched) source_runtime_unregister_write_observer(bank,&watched);
        if (guard) source_runtime_unregister_write_guard(bank,this);
    }
    Outcome run() {
        auto &a=result.abi;
        auto copy=services;
        auto &active=test==Test::wrong_services ? copy : services;
        try {
            if (entry==emitter) {
                try {
                    std::optional<transfer::Scope> grant;
                    if (mode==Mode::direct && !observe) grant.emplace(owner(),active,*this,root,fp);
                    if (!grant || !grant->emitter(a)) {
                        ++result.ordinary;
                        run_body(entry,a,observe);
                    }
                } catch (const std::exception &e) {
                    result.cause=e.what();
                    report_actual_root_failure(entry,a,e);
                }
            } else {
                std::optional<transfer::RequestScope<World>> grant;
                if (mode==Mode::direct && loop_sound_request_observer) grant.emplace(owner(),active,*this,fp);
                run_body(entry,a,observe);
            }
        } catch (const std::exception &e) {result.error=e.what();}
        if (result.error.empty() && test==Test::finished)
            require(word(bank,row+2u,1)==3u && (word(bank,row+4u,1)&2u),"Mixer completion lost at 18D7FF");
        require(!transfer::Provider::current && !transfer::RequestProvider::current,"Leaked audio provider");
        result.cursor=last_instruction;
        result.writes=serial->load();
        result.bytes=bank.checkpoint();
        return std::move(result);
    }
};

bool same(const Abi &a,const Abi &b,bool literal) {
    if (a.gp!=b.gp || a.xmm!=b.xmm || a.fs_base!=b.fs_base || (!literal && a.eflags!=b.eflags) ||
        a.x87_status!=b.x87_status || a.x87_depth!=b.x87_depth || bool(a.active_mmx)!=bool(b.active_mmx) ||
        bool(a.floating_point)!=bool(b.floating_point)) return false;
    for (unsigned i=0;i<a.x87_depth;++i) if (std::memcmp(&a.x87[i],&b.x87[i],10)) return false;
    if (a.active_mmx && (a.active_mmx->known_mask!=b.active_mmx->known_mask ||
                         a.active_mmx->physical!=b.active_mmx->physical)) return false;
    return !a.floating_point || (a.floating_point->mxcsr==b.floating_point->mxcsr &&
                                 a.floating_point->x87_control_word==b.floating_point->x87_control_word);
}
} // anonymous namespace
