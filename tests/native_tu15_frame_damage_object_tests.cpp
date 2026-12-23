// Physical BE554 through D835D and the selected populated continuation.
// The actual frame object, routed caller, D8330 prefix and D80A0 run with
// controlled required services, including deliberate changes at the boundary.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_tick_kernel.hpp"
#include "gameplay/units/native_tu15_damage_descriptor_refresh.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include <ctime>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &s) { s.immutable_instruction_cursor.services_=&s; }
};
}
namespace {
using namespace halo2;
namespace tick = native_frame_tick;
namespace entry = native_damage_update_entry_detail;
namespace detail_state = physics_world_runtime_detail;
using State = detail_state::WorldState;
using Word = std::uint32_t;
using Json = nlohmann::json;
using Bytes = std::vector<std::byte>;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Services = SourcePhysicsWorldRuntimeServices;
using Observer = SourcePhysicsContactRecordObserver;
using Store = SourcePhysicsContactRecordStore;
using Serial = SourceRuntimeWriteSerial;
using Bank = SourceRuntimeMemory;
std::uint64_t thread_ns() {
    timespec t{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)) throw std::runtime_error("Missing thread CPU clock");
    return std::uint64_t(t.tv_sec)*1000000000u+t.tv_nsec;
}

void require(bool ok, const char *text) { if (!ok) throw std::runtime_error(text); }
Bytes decode(const std::string &s) {
    const auto digit=[](char c) { return c>='a' ? c-'a'+10 : c-'0'; };
    Bytes b;
    b.reserve(s.size()/2);
    for (std::size_t i=0; i<s.size(); i+=2) b.push_back(std::byte(16*digit(s[i])+digit(s[i+1])));
    return b;
}
void floating(Abi &a, const Json &f) {
    a.floating_point=SourcePhysicsFactoryFloatingPoint{f[0].get<std::uint16_t>(),f[2].get<Word>()};
    a.x87_status=f[1];
}
bool same(const Abi &a, const Abi &b) {
    if (a.gp!=b.gp || a.xmm!=b.xmm || a.eflags!=b.eflags || a.fs_base!=b.fs_base ||
        a.x87_depth!=b.x87_depth || a.x87_status!=b.x87_status || a.active_mmx || b.active_mmx ||
        bool(a.floating_point)!=bool(b.floating_point)) return false;
    if (a.floating_point && (a.floating_point->x87_control_word!=b.floating_point->x87_control_word ||
        a.floating_point->mxcsr!=b.floating_point->mxcsr)) return false;
    for (unsigned n=0; n<a.x87_depth; ++n) if (std::memcmp(&a.x87[n],&b.x87[n],10)) return false;
    return true;
}
void physical(const Abi &a, const Abi &initial, const Json &expected) {
    Abi b=initial;
    b.gp=expected.at("gp");
    b.xmm=expected.at("xmm");
    b.eflags=expected.at("eflags");
    floating(b,expected.at("fp"));
    if (!same(a,b)) {
        std::cerr<<"GP "<<Json{a.gp}<<'/'<<Json{b.gp}<<" flags "<<a.eflags<<'/'<<b.eflags
                 <<" x87 "<<a.x87_status<<'/'<<b.x87_status<<" XMM "<<(a.xmm==b.xmm)<<'\n';
        throw std::runtime_error("Original damage registers differ");
    }
}

enum class Mode {
    clean, observe, entry_observer, trace, no_seal, anchor, every, guard, remount, handle, address,
    frame, replaced, update, missing, alias, stale, callback_fault, late_guard, late_observer, wrapped, replay,
    refresh, zero, invalid_count, nested, late_trace, late_entry, changed_edi, changed_flags
};
struct Result {
    Abi entered{}, model{}, final{};
    Word cursor{}, stop{}, calls{}, lookups{};
    std::uint64_t serial{}, activity{}, resolved{};
    std::vector<Store> observed;
    std::vector<Word> events, pages;
    Bank::Checkpoint memory;
    std::string fault;
    double ns{};
};
struct Fixture {
    Mode mode;
    Word ordinal;
    Result out;
    Bank bank;
    Services services;
    Observer observe;
    Abi initial{};
    bool trace{}, guarded{}, watching{}, measured{};
    static constexpr std::array<Word,3> sites{0x38846eu,0x21f590u,0x33b595u};
    struct Required {
        Fixture *f;
        void operator()(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &obs) const {
            require(&m==&f->bank && call.instruction==0xbe557u && call.target==0xd8330u && !call.tail,
                    "Changed World call");
            f->enter(abi,obs);
        }
        static bool matches(const Services::RequiredOwner &fn,const void *ctx) noexcept {
            const auto *p=fn.target<Required>();
            return p && p->f==ctx;
        }
    };
    void put(Word a,Word v) { bank.write(a,std::as_bytes(std::span(&v,1))); }
    void guard() {
        source_runtime_register_write_guard(bank,&guarded,[this](Word a,std::size_t n){
            out.events.insert(out.events.end(),{out.cursor,a,Word(n)});
            if (out.events.size()==3u*ordinal) throw std::runtime_error("Guard stopped store");
        });
        guarded=true;
    }
    void watch() {
        source_runtime_register_write_observer(bank,&watching,[this](Word a,std::size_t n){
            out.events.insert(out.events.end(),{out.cursor,a,Word(n)});
        });
        watching=true;
    }
    explicit Fixture(const Json &row,Mode test,Word cut=0) : mode(test),ordinal(cut) {
        for (const auto &r : row.at("banks")) {
            const auto b=decode(r.at("before"));
            bank.mount(r.at("address"),b,Bank::Access::ReadWrite,"damage");
        }
        initial.gp=row.at("gp");
        initial.xmm=row.at("xmm");
        initial.eflags=row.at("eflags");
        initial.x87_depth=row.at("live_x87").size();
        for (unsigned i=0;i<initial.x87_depth;++i) {
            const auto bytes=decode(row.at("live_x87")[i]);
            std::memcpy(&initial.x87[i],bytes.data(),10);
        }
        floating(initial,row.at("before_fp"));
        services.instruction=[this](Word pc){out.cursor=pc;if(trace)out.events.push_back(pc);};
        services.instruction_cursor={&out.cursor,&trace,nullptr,sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        if (mode!=Mode::no_seal) PhysicsLiveWorldTu15::seal(services);
        if (mode==Mode::wrapped)
            services.required_owner=[next=services.required_owner](auto &m,const auto &c,auto &a,const auto &o){
                next(m,c,a,o);
            };
        if (mode==Mode::trace) trace=true;
        if (mode==Mode::observe) observe=[this](const auto &event){out.observed.push_back(event);};
        if (mode==Mode::guard) guard();
    }
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(bank,&guarded);
        if (watching) source_runtime_unregister_write_observer(bank,&watching);
    }

    void enter(Abi &abi,const Observer &observer) {
        ++out.calls;
        if (!measured) out.entered=abi;
        const auto sp=abi.gp[4];
        std::optional<SourcePhysicsEntryObserverBinding> late;
        switch(mode) {
        case Mode::remount: bank.restore(bank.checkpoint()); break;
        case Mode::handle: put(sp+4u,abi.gp[7]^0x10000u); break;
        case Mode::address: put(sp,0x43211234u); break;
        case Mode::frame: abi.gp[5]^=0x40u; break;
        case Mode::replaced: put(0x61000208u,0x61000480u); put(0x61000480u,2u); break;
        case Mode::update: put(0x61001864u,0x61002a00u); put(0x61002abcu,0); break;
        case Mode::missing: put(0x61001038u,0x73ab0000u); break;
        case Mode::alias: put(0x61001038u,sp-0x60u-0x60u); break;
        case Mode::stale: services.required_owner_policy.owner=&bank; break;
        case Mode::late_guard: guard(); break;
        case Mode::late_observer: watch(); break;
        case Mode::zero: put(0x61001864u,0); break;
        case Mode::invalid_count: put(0x61001860u,0x80000001u); break;
        case Mode::late_trace: trace=true; break;
        case Mode::late_entry:
            late.emplace(bank,[this](bool start,Word at,const auto&){out.events.push_back(at+start);});
            break;
        case Mode::changed_edi: abi.gp[7]^=0x40000u; break;
        case Mode::changed_flags: abi.eflags|=0x400u; break;
        default: break;
        }
        State s{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        s.load(abi);
        auto describe=[&](State &child) {
            ++out.lookups;
            detail_state::damage_model_lookup_native_tu15(child,[&](Word,Word at){services.instruction(at);});
        };
        auto select=[](Word key)->Word {
            switch (key) {
            case 0x4e78d0u: return 0x4ecbd0u;
            case 0x4edf18u: return 0x4f3218u;
            case 0x4fcdbcu: return 0x5020bcu;
            case 0xd7160u: return 0xd80a0u;
            default: throw std::runtime_error("Unknown D8330 field");
            }
        };
        auto next=entry::Resume::retained;
        native_object_tick_detail::Trace<State> tape;
        entry::Frame<State,decltype(describe),decltype(select)> first{
            s,&out.cursor,mode==Mode::replay?&tape:nullptr,describe,select,next};
        first.load();
        try {
            if (measured) first.run();
            else {
                first.load_object();
                out.model=s.save();
                if (entry::ObjectInput::current && !out.lookups) {
                    const auto *p=entry::ObjectInput::current;
                    entry::ObjectInput::Lookup extra;
                    require(!p->load(p->context,s,&out.cursor,extra),"Consumed one offer twice");
                }
                first.update_immunity_timer();
                first.select_sections();
                if (mode==Mode::refresh) {
                    // A pending-response service can replace this word.
                    // The later D8539 read must consume the replacement.
                    require(next==entry::Resume::validate,"Expected descriptor refresh");
                    put(sp+4u,0x21760031u);
                    auto unexpected=[](State &){throw std::runtime_error("Unexpected refresh child");};
                    using Lookup=decltype(unexpected);
                    native_damage_descriptor_refresh_detail::Frame<State,Lookup,Lookup,Lookup> tail{
                        s,&out.cursor,nullptr,unexpected,unexpected,unexpected};
                    tail.load();
                    tail.pending_refresh();
                    require(tail.gp[7]==0x21760031u,"Stale handle after service");
                    tail.publish(0xd854eu);
                }
            }
        } catch (...) {
            s.gp=first.gp;
            s.flags=first.flags;
            abi=s.save();
            throw;
        }
        out.stop=Word(next);
        abi=s.save();
        if (mode==Mode::callback_fault) {
            abi.gp[2]=0x135bu;
            throw std::runtime_error("Damage callback");
        }
    }

    Result run(bool offer,unsigned iterations=1) {
        measured=iterations>1;
        std::optional<SourcePhysicsEntryObserverBinding> binding;
        if (mode==Mode::entry_observer) binding.emplace(bank,[this](bool start,Word at,const auto&){
            out.events.push_back(at+start);
        });
        std::optional<Serial> every;
        if (mode==Mode::every) every.emplace(bank);
        Serial serial(bank,Serial::Visibility::CallBoundary);
        detail::SourceRuntimeDirtyPages dirty(bank);
        const auto top=initial.gp[4];
        const tick::Owner owner{bank,serial,this,out.cursor,top-256u,top+16u,
            [](const void *ctx,Word,std::size_t) noexcept {
                return static_cast<const Fixture*>(ctx)->mode!=Mode::anchor;
            }};
        State state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        tick::Execution execution{owner,nullptr,offer?&services:nullptr};
        tick::Actions<State> actions{};
        actions.dispatch=[](State &s,Word target,Word pc){s.required(pc,target,false);};
        const auto calls=detail_state::damage_model_native_calls.load();
        const auto resolved=detail_state::damage_model_resolved.load();
        const entry::ObjectInput previous{nullptr,[](void *,const State &,Word *,entry::ObjectInput::Lookup &) noexcept {
            return false;
        }};
        if (mode==Mode::nested) entry::ObjectInput::current=&previous;
        const auto begin=thread_ns();
        try {
            for (unsigned i=0;i<iterations;++i) {
                state.load(initial);
                const auto &g=initial.gp;
                tick::Object<State> parent(execution,state,actions,g[7],0xbe55cu,false);
                tick::Object<State>::Update update{g[7],0,g[5],~0u,std::uint8_t(g[0]|g[3])};
                parent.damage(update);
            }
        } catch (const std::exception &e) { out.fault=e.what(); }
        out.ns=double(thread_ns()-begin)/iterations;
        out.activity=detail_state::damage_model_native_calls.load()-calls;
        out.resolved=detail_state::damage_model_resolved.load()-resolved;
        if (mode==Mode::nested) {
            require(entry::ObjectInput::current==&previous,"Nested scope replaced a pending input");
            entry::ObjectInput::current=nullptr;
        }
        require(!entry::ObjectInput::current,"Lost damage scope");
        out.final=state.save();
        _mm_setcsr(0x1f80u);
        out.serial=serial.load();
        out.memory=bank.checkpoint();
        dirty.drain([this](Word page){out.pages.push_back(page);});
        return std::move(out);
    }
};


void compare(const Result &a,const Result &b,unsigned direct) {
    require(same(a.entered,b.entered),"Different D8330 entry");
    require(same(a.model,b.model),"Different D835D return");
    require(same(a.final,b.final),"Different continuation");
    require(a.fault==b.fault && a.stop==b.stop && a.cursor==b.cursor,"Different failure or stop");
    require(a.events==b.events && a.observed==b.observed,"Different events");
    require(a.memory==b.memory && a.pages==b.pages && a.serial==b.serial,"Different memory");
    require(a.calls==b.calls && a.activity==b.activity && a.resolved==b.resolved &&
            a.lookups==b.lookups+direct,"Different calls");
}
std::vector<Store> ordered(const Json &row) {
    std::vector<Store> expected;
    for (const auto &w : row.at("writes")) {
        expected.push_back({w.at("instruction"),w.at("address"),decode(w.at("before")),decode(w.at("written"))});
    }
    return expected;
}

void check(const Json &rows) {
    auto *stats=tick::damage::metrics();
    require(stats,"Missing damage counts");
    const bool enabled=!tick::damage::reference() && !tick::damage::reference_object() &&
        !std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") && !std::getenv("HALO2_REFERENCE_SCALAR_VECTOR_READS");
    unsigned successful=0, count=0, negatives=0, cuts=0;
    for (const auto &row : rows) {
        const auto before=stats->direct;
        Fixture original(row,Mode::clean), candidate(row,Mode::clean);
        const auto a=original.run(false);
        const auto b=candidate.run(true);
        if (!a.fault.empty() || !b.fault.empty()) throw std::runtime_error("Physical fault "+a.fault+"/"+b.fault);
        const unsigned accepted=enabled && row.at("direct").get<bool>();
        if (stats->direct-before!=accepted)
            throw std::runtime_error("Unexpected admission "+row.at("name").get<std::string>());
        compare(a,b,accepted);
        physical(b.entered,candidate.initial,row.at("entered"));
        physical(b.model,candidate.initial,row.at("model"));
        physical(b.final,candidate.initial,row.at("final"));
        const auto stores=ordered(row);
        require(b.calls==1 && b.activity==1 && b.resolved==1 &&
                b.stop==row.at("stop_before_entries")[0].get<Word>() && b.serial==stores.size(),"Original continuation");
        for (const auto &r : row.at("banks")) {
            const auto bytes=decode(r.at("after"));
            const auto view=candidate.bank.view(r.at("address"),bytes.size());
            require(std::ranges::equal(view,bytes),"Original bank changed");
        }
        const auto observed=Fixture(row,Mode::observe).run(true);
        require(observed.observed==stores && observed.fault.empty() && observed.lookups==1 &&
                observed.memory==b.memory && same(observed.final,b.final),"Original stores");
        count+=stores.size();
        successful+=accepted;
    }
    const auto &row=rows.at(0);
    for (auto mode : {Mode::entry_observer,Mode::trace,Mode::no_seal,Mode::anchor,Mode::every,Mode::remount,
                      Mode::handle,Mode::address,Mode::frame,Mode::replaced,Mode::update,Mode::missing,Mode::alias,
                      Mode::stale,Mode::callback_fault,Mode::late_observer,Mode::wrapped,Mode::replay,
                      Mode::refresh,Mode::zero,Mode::invalid_count,Mode::nested,Mode::late_trace,Mode::late_entry,
                      Mode::changed_edi,Mode::changed_flags}) {
        const auto before=stats->direct;
        const auto &source=mode==Mode::refresh?rows.at(1):row;
        const auto a=Fixture(source,mode).run(false);
        const auto b=Fixture(source,mode).run(true);
        const unsigned accepted=enabled && (mode==Mode::remount || mode==Mode::update || mode==Mode::callback_fault ||
                                           mode==Mode::refresh);
        if (stats->direct-before!=accepted)
            throw std::runtime_error("Unexpected control "+std::to_string(int(mode))+" admission "+std::to_string(stats->direct-before));
        compare(a,b,accepted);
        if (mode==Mode::update) require(b.model.gp[0]==0x61002a00u && b.stop==0xd84f4u,"Stale parameters");
        if (mode==Mode::refresh) require(b.fault.empty() && b.final.gp[7]==0x21760031u,"Refresh mutation lost");
        if (mode==Mode::zero || mode==Mode::invalid_count)
            require(b.fault.empty() && !b.model.gp[0] && b.stop==0xd8b9fu,"Stale damage branch");
        if (mode==Mode::entry_observer || mode==Mode::late_entry)
            require(b.events==std::vector<Word>{0xd80a1u,0xd80a0u},"Missing notifications");
        if (mode==Mode::missing) require(!b.fault.empty(),"Missing fault");
        if (mode==Mode::callback_fault) require(b.fault=="Damage callback","Callback failure");
        if (mode==Mode::late_observer) require(b.events.size()==3u*(b.serial-2u),"Late observer");
        ++negatives;
    }
    const auto &immunity=rows.at(2);
    const auto writes=ordered(immunity);
    for (auto mode : {Mode::guard,Mode::late_guard}) {
        const auto first=mode==Mode::guard?0u:2u;
        for (unsigned i=first; i<writes.size(); ++i) {
            const auto ordinal=i-first+1;
            const auto a=Fixture(immunity,mode,ordinal).run(false);
            const auto b=Fixture(immunity,mode,ordinal).run(true);
            compare(a,b,0);
            require(b.fault=="Guard stopped store" && b.serial==i && b.cursor==writes[i].instruction,
                    "Guard did not stop the expected store");
            ++cuts;
        }
    }
    require(stats->posted==stats->direct+stats->missed && stats->calls>=stats->posted,"Unbalanced offer");
    std::cout<<Json{{"physical",rows.size()},{"ordered",count},{"physical_direct",successful},
                    {"negative_cases",negatives},{"guard_stops",cuts},{"direct",stats->direct},
                    {"calls",stats->calls},{"posted",stats->posted},{"missed",stats->missed}}<<'\n';
}

void bench(const Json &rows) {
    constexpr unsigned iterations=25000;
    Json result=Json::array();
    for (unsigned i : {0,1}) {
        const auto a=Fixture(rows.at(i),Mode::clean).run(true,iterations);
        require(a.fault.empty() && a.calls==iterations && a.activity==iterations && a.resolved==iterations &&
                a.serial==rows.at(i).at("writes").size()*iterations &&
                a.lookups==(tick::damage::reference_object()?iterations:0),"Invalid benchmark");
        result.push_back(a.ns);
    }
    std::cout<<result<<'\n';
}
}
int main(int argc,char **argv) {
    try {
        require(argc==3,"Expected records and test mode");
        std::ifstream f(argv[1]);
        const auto rows=Json::parse(f);
        if (std::string_view(argv[2])=="bench") bench(rows);
        else check(rows);
    } catch (const std::exception &e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
