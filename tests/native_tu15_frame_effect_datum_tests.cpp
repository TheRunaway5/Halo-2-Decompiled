// The driver pins and extracts the native weapon datum owner and checks
// these five original CALLs on physical i386 before compiling this fixture.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_frame_effect_datum_scope.hpp"
#include "rendering/effects/native_tu15_particle_birth_prefix.hpp"
#include "rendering/effects/native_tu15_particle_location_emitters.hpp"
#include "gameplay/units/native_tu15_effect_runtime.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include <time.h>

namespace halo2::datum_test_owner {
#include "datum-owner.inc"
using namespace physics_world_runtime_detail;
#include "datum-caller.inc"
}

namespace {
using namespace motion_transfer_test;
using WorldState = halo2::datum_test_owner::WorldState;
namespace datum = halo2::native_frame_effect_datum;
namespace leaf = halo2::native_world_leaves_detail;
using Image = SourcePhysicsContactImage;

constexpr Word pool = 0x1000100, records = 0x1001000, bitmap = 0x1000500;
enum class Mode {
    normal, guard, interrupt, observed, replace, trace, dflag, x87, read_only, missing_pool,
    missing_record, missing_bitmap, guard_trace, guard_fp, guard_throw, watched, other,
    nested, reset, caller, masks, stale, receipt, short_stack, no_receipts, cursor,
    other_table, unsupported, wrong_pool, late_policy, effect_trace, raw_return, wrong_pc,
    late_observer, late_throw, lost_after_push, mmx, other_image, executor, no_cursor, count
};
struct Outcome {
    Abi abi{};
    Word id{}, pc{}, handle{}, checked{}, resume{}, calls{}, direct{}, policy{}, layout{}, stopped{};
    Mode mode{};
    std::array<Word,5> kinds{};
    std::uint64_t writes{};
    std::vector<Store> events;
    std::vector<std::pair<Word, std::size_t>> guards;
    std::vector<Word> dirty;
    SourceRuntimeMemory::Checkpoint memory;
    std::string error;
};
struct World {
    Outcome *out;
    const Services *services;
    unsigned execution_depth = 1;
    bool nested_caller_frame{}, reset{};
    std::vector<Word> vehicle_input_resets;
    static bool valid_frame_transfer(const void *ctx, const datum::Owner &owner, const Services &active) noexcept {
        const auto &w = *static_cast<const World *>(ctx);
        return w.services == &active && owner.receipts == w.out && !w.reset;
    }
    static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
        const auto *w = fn.target<World>();
        return w && w->out == ctx && w->out->mode != Mode::stale;
    }
    void operator()(SourcePhysicsContactMemory &bank, const SourcePhysicsContactRuntimeCall &call, Abi &abi,
                    const Observer &observer) const {
        require(!call.tail && call.target == 0x16e6a0u, "allocator target");
        ++out->checked;
        halo2::datum_test_owner::native_weapon_effect_datum_allocate_tu15_run(
            bank, abi.gp, abi.eflags, *services, observer);
    }
};

void checked(WorldState &s, Word target, Word pc) { s.required(pc, target, false); }

template<Word Entry, Word End>
Word effect(WorldState &s, Word site, Outcome &out, bool baseline) {
    using Frame = native_effect_runtime::Call<Entry, End, WorldState, decltype(&checked)>;
    Frame frame{s, nullptr, nullptr, checked};
    frame.cursor = s.services.instruction_cursor.position;
    frame.load();
    try {
        if (baseline) {
            frame.child(site,0x16e6a0u);
            return frame.gp[0];
        }
        return frame.allocate_handle(site);
    } catch (typename Frame::Resume after) {
        out.resume = after.next;
        return s.gp[0];
    } catch (...) {
        if (!frame.in_child) { s.gp = frame.gp; s.flags = frame.flags; }
        throw;
    }
}

[[gnu::noinline]] Word run(WorldState &s, Word site, Outcome &out, bool baseline) {
    switch (site) {
    case 0x251937: return effect<0x251930,0x2519e0>(s,site,out,baseline);
    case 0x17b45e: return effect<0x17b450,0x17b575>(s,site,out,baseline);
    case 0x176ec8: return effect<0x176e70,0x17701b>(s,site,out,baseline);
    }
    leaf::Publication p{s.services.instruction_cursor.position, {}};
    leaf::Port<WorldState> port{s,p,nullptr};
    auto local = [](WorldState &) { throw std::logic_error("unexpected local child"); };
    auto dispatch = &checked;
    try {
        if (site == 0x250cb0) {
            native_particle_birth_prefix_detail::Entry entry{port,dispatch,local};
            if (baseline) {
                auto child = [](WorldState &v) { checked(v,0x16e6a0,0x250cb0); };
                entry.call(0x250cb0,0x250cb5,0x16e6a0,child);
                return entry.gp[0];
            }
            return entry.allocate_handle();
        }
        require(site == 0x251e73, "emitter caller");
        native_particle_location_emitters_detail::Tail entry{port,dispatch,local};
        if (baseline) {
            auto child = [](WorldState &v) { checked(v,0x16e6a0,0x251e73); };
            entry.call(0x251e73,0x251e78,0x16e6a0,child);
            return entry.gp[0];
        }
        return entry.allocate_handle();
    } catch (...) {
        port.abandon();
        throw;
    }
}

std::uint64_t elapsed() {
    timespec value{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &value);
    return std::uint64_t(value.tv_sec)*1000000000ull + value.tv_nsec;
}

auto snapshot() {
    auto *c = datum::metrics();
    require(c, "counters");
    return std::array{c->calls, c->direct, c->policy, c->stack, c->stopped, c->particles, c->emitters,
                      c->parts, c->elements, c->locations};
}

Outcome execute(const Json &row, Mode mode, bool candidate, unsigned cutoff = 0, Json *cost = nullptr) {
    Outcome out;
    out.mode = mode;
    out.id = row.at("id");
    auto &a = out.abi;
    a.gp = row.at("gp");
    a.xmm = row.at("xmm");
    a.eflags = row.at("eflags");
    a.fs_base = 0x60704000;
    floating(a,row.at("before_fp"));
    const Word site = row.at("entry");
    const Word top = a.gp[4];
    if (mode == Mode::x87) { a.x87_depth = 1; a.x87[0] = -3.5L; }
    if (mode == Mode::dflag) a.eflags |= 0x400u;
    if (mode == Mode::missing_pool) a.gp[2] = 0x23000000;
    SourceRuntimeMemory bank;
    for (const auto &region : row.at("banks")) {
        const Word address = region.at("address");
        const auto access = mode == Mode::read_only && address != stack ? Access::ReadOnly : Access::ReadWrite;
        bank.mount(address, decode(region.at("before")), access, "datum");
    }
    auto put = [&](Word at, Word value) { bank.write(at,std::as_bytes(std::span(&value,1))); };
    if (mode == Mode::missing_bitmap) put(pool+0x48,0x23000000);
    if (mode == Mode::missing_record) put(pool+0x44,0x23000000);
    bool tracing = mode == Mode::trace;
    Services live;
    live.instruction = [&](Word pc) { out.pc = pc; };
    std::array<Word, 3> sites = literal_sites;
    if (mode == Mode::cursor) ++sites[0];
    live.instruction_cursor = {&out.pc,&tracing,nullptr,sites,std::this_thread::get_id(),
                               &live.instruction.target_type(),true,true};
    if (mode == Mode::executor) live.instruction_cursor.executor = {};
    if (mode == Mode::no_cursor) { live.instruction_cursor = {}; live.instruction = {}; }
    World world{&out,&live};
    if (mode == Mode::nested) ++world.execution_depth;
    if (mode == Mode::reset) world.vehicle_input_resets.push_back(1);
    if (mode == Mode::caller) world.nested_caller_frame = true;
    live.required_owner = world;
    live.required_owner_policy = {&live.required_owner.target_type(),std::this_thread::get_id(),&out,World::matches};
    if (mode != Mode::other_table) PhysicsLiveWorldTu15::seal(live);
    Observer observe;
    if (mode == Mode::observed || mode == Mode::interrupt || mode == Mode::replace) {
        observe = [&](const Store &event) {
            out.events.push_back(event);
            if (mode == Mode::interrupt && out.events.size() == cutoff)
                throw std::runtime_error("observed store");
            if (mode == Mode::replace && event.instruction == 0x16e70e) {
                put(pool+0x40, 0xe345u);
                put(top-8,0xa012abcd);
            }
        };
    }
    const bool guard = mode == Mode::guard || mode == Mode::guard_trace || mode == Mode::guard_fp ||
                       mode == Mode::guard_throw || mode == Mode::late_policy || mode == Mode::watched ||
                       mode == Mode::late_observer || mode == Mode::late_throw || mode == Mode::lost_after_push;
    if (guard)
        source_runtime_register_write_guard(bank, &live, [&](Word at, std::size_t bytes) {
            out.guards.emplace_back(at,bytes);
            if (mode == Mode::guard && out.guards.size() == cutoff)
                throw std::runtime_error("guard stop");
            if (mode == Mode::late_policy && out.guards.size() == 1) world.reset = true;
            if (mode == Mode::guard_trace && out.guards.size() == 3) tracing = true;
            if (mode == Mode::lost_after_push && out.guards.size() == 1) tracing = true;
            if ((mode == Mode::late_observer || mode == Mode::late_throw) && out.guards.size() == 6)
                observe = [&](const Store &item) {
                    out.events.push_back(item);
                    if (mode == Mode::late_throw && item.instruction == 0x16e743u)
                        throw std::runtime_error("observer installed by guard");
                };
            if ((mode == Mode::guard_fp || mode == Mode::guard_throw) && out.guards.size() == 4) {
                _mm_setcsr(0x5fa5);
                const std::uint16_t cw = 0x67f;
                asm volatile("fnclex\n\tfldcw %0" :: "m"(cw) : "memory");
                if (mode == Mode::guard_throw) throw std::runtime_error("guard FP");
            }
        });
    Serial serial(bank,Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    halo2::physics_step_detail::FpScope fp(*a.floating_point);
    datum::Owner owner{bank,serial,mode==Mode::no_receipts?nullptr:&out,out.pc,
                       mode==Mode::short_stack ? top-16u : stack,stack+0x2000u,
                       [](const void *ctx, Word, std::size_t) noexcept {
                           return static_cast<const Outcome *>(ctx)->mode != Mode::receipt;
                       }};
    auto controls = *a.floating_point;
    if (mode == Mode::masks) controls.mxcsr &= ~0x80u;
    auto &provider = datum::Provider::current;
    require(!provider,"provider leak");
    std::optional<datum::Scope<World>> scope, nested;
    if (candidate || cost) scope.emplace(owner,live,world,controls);
    const auto *binding = provider;
    if (mode == Mode::other && candidate) nested.emplace(owner,live,world,controls);
    WorldState s{bank,observe,live,mode == Mode::other_image ? Image::MapPack11 : Image::TitleUpdate15};
    s.load(a);
    if (mode == Mode::mmx) s.begin_mmx();
    if (cost) {
        require(binding,"inactive benchmark");
        auto batch = [&](bool direct, unsigned count) {
            provider = direct ? binding : nullptr;
            const auto begin = elapsed();
            for (unsigned i=0; i<count; ++i) {
                s.load(a);
                if (out.id%12 == 0) {
                    put(pool+0x34,0);
                    put(pool+0x38,3);
                    put(bitmap,3);
                }
                out.handle = run(s,site,out,!direct);
            }
            return double(elapsed()-begin) / count;
        };
        batch(false,400);
        batch(true,400);
        auto &samples = (*cost)[std::to_string(out.id)];
        for (unsigned i=0;i<16;++i) {
            const double left=batch(i%2,3200),right=batch(!(i%2),3200);
            samples.push_back({i%2?right:left,i%2?left:right});
        }
        provider = binding;
        return out;
    }
    const auto before = snapshot();
    try {
        if (mode==Mode::unsupported || mode==Mode::wrong_pool || mode==Mode::effect_trace || mode==Mode::raw_return || mode==Mode::wrong_pc) {
            const auto pc = mode==Mode::unsupported ? 0x17b000u : site;
            live.instruction(mode==Mode::wrong_pc ? pc-2u : pc);
            s.push(pc,mode==Mode::raw_return ? 0x55aabbccu : pc+5u);
            auto dispatch = &checked;
            const datum::Request input{mode==Mode::unsupported ? 0x17b000u : site,
                                       mode==Mode::wrong_pool ? a.gp[2]+4u : a.gp[2]};
            out.handle=datum::allocate(s,input,dispatch,mode==Mode::effect_trace);
        } else out.handle = run(s,site,out,!candidate);
    } catch (const std::exception &error) { out.error = error.what(); }
    const auto after = snapshot();
    nested.reset();
    require(provider == binding,"nested scope");
    out.calls=after[0]-before[0]; out.direct=after[1]-before[1];out.policy=after[2]-before[2];
    out.layout=after[3]-before[3]; out.stopped=after[4]-before[4];
    for (unsigned i=0;i<5;++i) out.kinds[i]=after[i+5]-before[i+5];
    a=s.save();
    out.writes=serial.load();
    out.memory=bank.checkpoint();
    dirty.drain([&](Word at){out.dirty.push_back(at);});
    if(guard) source_runtime_unregister_write_guard(bank,&live);
    return out;
}

void physical(const Json &row, const Outcome &out) {
    Abi expected{};
    expected.gp=row.at("final_gp");
    expected.xmm=row.at("final_xmm");
    expected.fs_base=out.abi.fs_base;
    expected.eflags=row.at("final_eflags");
    floating(expected,row.at("final_fp"));
    if (!same(expected,out.abi) || out.handle!=expected.gp[0] || !out.error.empty() || out.pc!=0x16e760u) {
        std::cerr << "physical row " << out.id << " " << out.error << " pc " << out.pc << "\n";
        differences(expected,out.abi);
        throw std::logic_error("physical ABI");
    }
    if (out.mode==Mode::observed) {
        std::size_t n=0;
        for (const auto &w : row.at("writes")) {
            const auto &e=out.events.at(n++);
            require(w[0]==e.instruction && w[1]==e.address && decode(w[2])==e.before && decode(w[3])==e.written,
                    "physical ordered store");
        }
        require(n==out.events.size() && out.writes==n,"store count");
    }
}
struct Totals {
    unsigned comparisons{}, physical{}, checked{}, direct{}, stopped{}, guards{}, interruptions{}, writes{}, failures{};
    std::array<unsigned,5> sites{};
};
void compare(const Json &row,Mode mode,unsigned cutoff,Totals &totals,bool enabled) {
    const auto ref=execute(row,mode,false,cutoff);
    const auto test=execute(row,mode,true,cutoff);
    const auto fail=[&](const char *why) {
        std::cerr << "datum caller " << test.id << " mode " << unsigned(mode) << " cutoff " << cutoff
                  << " " << why << " errors " << ref.error << "/" << test.error
                  << " direct " << test.direct << " policy " << test.policy << " layout " << test.layout
                  << " checked " << ref.checked << "/" << test.checked << " PC " << ref.pc << "/" << test.pc
                  << " writes " << ref.writes << "/" << test.writes << "\n";
        differences(ref.abi,test.abi);
        throw std::logic_error(why);
    };
    if (!same(ref.abi,test.abi) || ref.error!=test.error || ref.pc!=test.pc || ref.handle!=test.handle ||
        ref.resume!=test.resume || ref.events!=test.events || ref.guards!=test.guards ||
        ref.writes!=test.writes || ref.memory!=test.memory || ref.dirty!=test.dirty)
        fail("boundary");
    const bool direct=enabled && (mode==Mode::normal || (mode==Mode::guard && cutoff>1) ||
        mode==Mode::read_only || mode==Mode::missing_pool || mode==Mode::missing_record ||
        mode==Mode::missing_bitmap || mode==Mode::guard_trace || mode==Mode::guard_fp ||
        mode==Mode::guard_throw || mode==Mode::watched || mode==Mode::late_observer || mode==Mode::late_throw);
    if (ref.calls || test.direct!=unsigned(direct) || test.calls!=test.direct+test.policy+test.layout ||
        test.direct+test.checked!=ref.checked || test.stopped!=unsigned(direct&&!test.error.empty()) ||
        (!enabled && test.calls)) fail("route");
    const bool fault=mode==Mode::mmx || mode==Mode::guard || mode==Mode::interrupt || mode==Mode::missing_pool ||
        (mode==Mode::read_only && row.at("writes").size()>5) || mode==Mode::guard_throw;
    if (fault && test.error.empty()) fail("expected interruption");
    if (mode==Mode::guard_trace && test.id/12>=2 && test.resume!=row.at("entry").get<Word>()+5u)
        fail("post-child policy");
    if ((mode==Mode::late_observer || mode==Mode::late_throw) && row.at("writes").size()>5 &&
        (test.events.empty() || !test.events[0].before.empty() ||
         (mode==Mode::late_throw && test.error.empty()))) fail("guard-installed observer");
    if (mode==Mode::normal || mode==Mode::observed) {
        if (enabled) physical(row,test);
        if (mode==Mode::normal) {
            ++totals.physical;
            totals.writes+=test.writes;
            for (unsigned i=0;i<5;++i) {
                if (test.kinds[i]!=unsigned(direct && i==test.id/12)) fail("family");
                totals.sites[i]+=test.kinds[i];
            }
        }
    }
    totals.guards+=mode==Mode::guard;
    totals.interruptions+=mode==Mode::interrupt;
    totals.failures+=!test.error.empty();
    totals.checked+=test.checked;
    totals.direct+=test.direct;
    totals.stopped+=test.stopped;
    ++totals.comparisons;
}
}
int main(int argc,char **argv) {
    try {
        require(argc>=3,"usage");
        const bool enabled=std::string_view(argv[2])=="1";
        const auto rows=Json::parse(std::ifstream(argv[1]));
        Totals totals;
        Json samples=Json::object();
        for (const auto &row:rows) {
            compare(row,Mode::normal,0,totals,enabled);
            if(!enabled)continue;
            for (unsigned i=unsigned(Mode::observed);i<unsigned(Mode::count);++i)
                if (i!=unsigned(Mode::dflag) || row.at("id").get<unsigned>()%12==0)
                    compare(row,Mode(i),0,totals,enabled);
            for (unsigned n=1;n<=row.at("writes").size();++n) {
                compare(row,Mode::guard,n,totals,enabled);
                compare(row,Mode::interrupt,n,totals,enabled);
            }
            if (argc>3 && row.at("id").get<unsigned>()%12<2)
                execute(row,Mode::normal,true,0,&samples);
        }
        require(!datum::Provider::current,"scope leak");
        std::cout<<Json{{"cases",totals.physical},{"ordered",totals.writes},{"comparisons",totals.comparisons},
            {"direct",totals.direct},{"checked",totals.checked},{"stopped",totals.stopped},{"sites",totals.sites},
            {"guards",totals.guards},{"interrupts",totals.interruptions},{"faults",totals.failures},{"ns",samples}}<<"\n";
        return 0;
    } catch(const std::exception &e) {
        std::cerr<<e.what()<<"\n";
        return 1;
    }
}
