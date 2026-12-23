// The driver extracts the selected SceneDevice hooks, caller references,
// intervening children and Phantom velocity setters from the matching units.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_frame_motion_vector_scope.hpp"
#include "physics/runtime/native_tu15_body_velocity_frame.hpp"
#include "physics/runtime/native_tu15_object_motion_tail.hpp"
#include "physics/runtime/native_tu15_double_exponent.hpp"
#include "physics/vehicles/native_tu15_vehicle_contact_updates.hpp"
#include "rendering/renderer/native_tu15_body_place_2e58f0.hpp"
#include "rendering/renderer/native_tu15_item_light_place.hpp"
#include "rendering/renderer/native_tu15_item_light_aim.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include <time.h>

namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
using halo2::physics_vehicle_motion_math_detail::MathState;
namespace motion = halo2::native_frame_motion_vector;
using Image = halo2::SourcePhysicsContactImage;
using Window = SourceRuntimeNativeWriteWindow;
using Base = halo2::physics_world_runtime_detail::WorldState;
std::function<void(Base &)> after_settled, wake;
#include "motion_scene.inc"

constexpr Word body = 0x10000600u, object = body+0x200u, table = body+0x400u;
enum class Mode {
    normal, watched, guard, interrupt, receipt, output_receipt, serial, stale, trace, moved, dflag,
    x87, wrong_site, shared, missing_table, stopped, alias, push_alias, bad_method, unaligned, cursor,
    changed, observed_change, late_change, late_trace, late_throw, refresh, invalid, nested, active,
    resets, caller, narrow, read_only, no_receipts, other_scope, no_masks,
    center_alias, center_unaligned, center_receipt, center_observed, center_missing, angle_exception, angle_policy_write
};
struct Outcome {
    Abi abi{};
    std::vector<Store> events, raw;
    inline static thread_local Outcome *current{};
    static void capture(Word at, const std::byte *original, std::span<const std::byte> changed) {
        Store item{0, at, {}, {}};
        item.before.assign(original, original + changed.size());
        item.written.assign(changed.begin(), changed.end());
        current->raw.push_back(item);
    }
    std::vector<std::pair<Word, std::size_t>> guards;

    std::vector<Word> dirty;
    SourceRuntimeMemory::Checkpoint memory;
    std::string error;
    Word pc{}, id{}, checked{}, callbacks{}, calls{}, direct{}, policy{}, target{}, source{}, refused{}, context{};
    Word angle_calls{}, angle_direct{}, angle_checked{}, angle_policy{}, angle_source{}, angle_refused{};
    Word center_calls{}, center_direct{}, center_checked{}, center_policy{}, center_source{}, center_refused{};
    std::array<Word,4> kinds{};
    std::uint64_t writes{};
    Mode mode{};
};
struct World {
    Outcome *out;
    const Services *services;
    unsigned execution_depth = 1;
    bool nested_caller_frame{}, body_pose_publication_active{};
    std::vector<Word> vehicle_input_resets;
    static bool valid_frame_transfer(const void *ctx, const motion::Owner &owner, const Services &active) noexcept {
        const auto &world = *static_cast<const World *>(ctx);
        return world.out->mode != Mode::invalid && world.services == &active && owner.receipts == world.out;
    }
    static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
        const auto *world = fn.target<World>();
        return world && world->out == ctx && world->out->mode != Mode::stale;
    }
    void operator()(SourcePhysicsContactMemory &bank, const SourcePhysicsContactRuntimeCall &call, Abi &abi,
                    const Observer &observer) const {
        if (call.tail) throw std::logic_error("unexpected tail");
        FpScope fp(*abi.floating_point);
        if ((call.target == 0x2e5810u && call.instruction == 0x2e590eu) ||
            (call.target == 0x32ccd8u && call.instruction == 0x2e59c8u)) {
            if (!timed) ++(call.target == 0x32ccd8u ? out->angle_checked : out->center_checked);
            WorldState state{bank, observer, *services, Image::TitleUpdate15};
            state.load(abi);
            try {
                if (call.target == 0x32ccd8u) run_32ccd8(state);
                else run_2e5810(state);
            } catch (...) {
                abi = state.save();
                throw;
            }
            abi = state.save();
            return;
        }
        if (!timed) ++out->checked;
        MathState child{bank, observer, *services, Image::TitleUpdate15};
        child.load(abi);
        try {
            if (call.target == 0x3239f0u) run_3239f0(child);
            else if (call.target == 0x323a00u) run_323a00(child);
            else throw std::runtime_error("changed method");
        } catch (...) {
            abi = child.save();
            throw;
        }
        abi = child.save();
    }
    inline static bool timed{};
};
struct Summary {
    unsigned raw{}, compared{}, guarded{}, interrupted{}, physical{}, stores{}, checked{}, exceptions{};
    unsigned callbacks{}, calls{}, direct{}, policy{}, target{}, source{}, refused{}, observed_context{};
    unsigned angle_calls{}, angle_direct{}, angle_checked{}, angle_policy{}, angle_source{}, angle_refused{};
    unsigned center_calls{}, center_direct{}, center_checked{}, center_policy{}, center_source{}, center_refused{};
    std::array<unsigned,4> kinds{};
};

[[gnu::noinline]] void run(WorldState &s, Word entry) {
    switch (entry) {
    case 0x2e58f0: return run_2e58f0(s);
    case 0x1d9080: return run_1d9080(s);
    case 0x1d9100: return run_1d9100(s);
    case 0x2e59c4: {
        s.instruction_literal(0x2e59c4u);
        const auto bits = r(s.memory,s.gp[4]+0x1cu);
        if (motion::measure(s,s.services.instruction_cursor.position,bits)) return;
        s.fp.push(ext(f(bits)));
        s.instruction_literal(0x2e59c8u);
        s.push(0x2e59c8u,0x2e59cdu);
        return s.required(0x2e59c8u,0x32ccd8u,false);
    }
    default: throw std::logic_error("unexpected caller");
    }
}
std::uint64_t now_ns() {
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return std::uint64_t(ts.tv_sec) * 1000000000ull + ts.tv_nsec;
}
Outcome execute(const Json &row, Mode mode, bool candidate, unsigned cutoff = 0, Json *cost = nullptr) {
    Outcome out;
    out.mode = mode;
    out.id = row.at("id");
    auto &abi = out.abi;
    abi.gp = row.at("gp");
    abi.xmm = row.at("xmm");
    abi.eflags = row.at("eflags");
    floating(abi, row.at("before_fp"));
    abi.fs_base = 0x60704000;
    const Word entry = row.at("entry");
    const Word top = abi.gp[4];
    const bool placement = entry == 0x2e58f0u, angular = entry == 0x1d9100u;
    const Word stack_at_call = ((top-4)&~15u) - (placement ? 0x50 : 0x20);
    const Word offset = angular ? 0x50 : 0x40;
    const Word slot = angular ? 0x54 : 0x50;
    if (mode == Mode::x87) {
        abi.x87_depth = 1;
        abi.x87[0] = -7.0L;
    }
    if (mode == Mode::dflag)
        abi.eflags |= 0x400;
    SourceRuntimeMemory bank;
    for (const auto &region : row.at("banks")) {
        const Word address = region.at("address");
        if (mode == Mode::shared && address == stack) {
            auto data = std::make_shared<std::vector<std::byte>>(decode(region.at("before")));
            auto watch = [&](Word at, std::size_t width) { out.guards.emplace_back(at, width); };
            bank.mount(stack, std::make_shared<SourceRuntimeMemoryBacking>(data,*data,watch),
                       Access::ReadWrite, "watched shared stack");
        } else {
            const bool ro = mode == Mode::read_only && address == 0x10000000u;
            bank.mount(address, decode(region.at("before")), ro ? Access::ReadOnly : Access::ReadWrite, "scene");
        }
    }
    auto put = [&bank](Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value,1))); };
    std::shared_ptr<std::array<Word,32>> origin;
    if (mode == Mode::cursor) {
        origin = std::make_shared<std::array<Word,32>>();
        bank.mount(0x11000000u, std::make_shared<SourceRuntimeMemoryBacking>(
            origin, std::as_writable_bytes(std::span(*origin))), Access::ReadWrite, "instruction alias");
        put(body+0x3c,0x11000000u);
        put(0x11000000u,table);
    }
    if (mode == Mode::changed) {
        put(table+0x50,0x323a00u);
        put(table+0x54,0x3239f0u);
    }
    if (mode == Mode::missing_table) put(object,0x11010000u);
    if (mode == Mode::stopped) put(table+slot, 0x70000000u);
    if (mode == Mode::push_alias) put(object,stack_at_call-4-slot);
    if (mode == Mode::bad_method) put(object,object+offset-slot);
    if (mode == Mode::bad_method) put(object+offset,angular ? 0x323a00u : 0x3239f0u);
    if (mode == Mode::unaligned) {
        put(body+0x3c,object+1);
        put(object+1,table);
    }
    if (mode == Mode::alias) {
        put(body+0x3c,stack_at_call+16-offset);
        put(stack_at_call+16-offset,table);
    }
    if (mode == Mode::angle_exception) put(0x48d4f4u,0u);
    if (mode == Mode::center_alias) {
        put(top+8,stack_at_call+48);
        put(stack_at_call+60,0x3f800000u);
    }
    if (mode == Mode::center_missing) put(top+8,0x11000000u);
    if (mode == Mode::center_unaligned) put(top+8,0x10000121u);
    if (mode == Mode::center_observed) put(0x1000016c,0x3f800000u);
    bool tracing = mode == Mode::trace;
    Word &pc = origin ? (*origin)[offset/4] : out.pc;
    Services live;
    live.reciprocal_sqrt = [](Word x) { return u(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(f(x))))); };
    live.instruction = [&](Word site) { pc = site; };
    std::array<Word, 3> sites = literal_sites;
    if (mode == Mode::wrong_site) sites[0] = entry+6;
    live.instruction_cursor = {
        &pc, &tracing, nullptr, sites, std::this_thread::get_id(), &live.instruction.target_type(), true, true};
    World world{&out, &live};
    if (mode == Mode::nested) ++world.execution_depth;
    if (mode == Mode::active) world.body_pose_publication_active = true;
    if (mode == Mode::resets) world.vehicle_input_resets.push_back(1);
    if (mode == Mode::caller) world.nested_caller_frame = true;
    live.required_owner = world;
    live.required_owner_policy = {&live.required_owner.target_type(), std::this_thread::get_id(), &out, World::matches};
    if (mode != Mode::moved)
        PhysicsLiveWorldTu15::seal(live);
    Observer observe;
    if (mode == Mode::watched || mode == Mode::observed_change || mode == Mode::interrupt ||
        mode == Mode::center_observed || mode == Mode::angle_policy_write)
        observe = [&](const Store &e) {
            out.events.push_back(e);
            if (e.instruction == 0x3239f7u) {
                require(source_velocity_observation_stack == stack_at_call-8 &&
                        source_velocity_observation_registers[1] == object, "velocity context");
                ++out.context;
            }
            if (mode == Mode::angle_policy_write && e.instruction == 0x32ccdbu) {
                ++out.callbacks;
                put(0x48d4f4u,0u);
            }
            if (mode == Mode::center_observed && e.instruction == 0x2e5909u) {
                ++out.callbacks;
                put(e.address,0x10000160u);
            }
            if (mode == Mode::observed_change &&
                (e.instruction == 0x2e596cu || e.instruction == 0x1d90f2u || e.instruction == 0x1d9180u)) {
                ++out.callbacks;
                put(table+slot,angular ? 0x3239f0u : 0x323a00u);
            }
            if (mode == Mode::interrupt && out.events.size() == cutoff)
                throw std::runtime_error("Observed store");
        };
    if (mode == Mode::refresh) {
        put(body+0x44,object+0x100);
        put(object+0x400,table);
        put(object+0x43c,0x3f800000u);
        wake = [&](Base &s) {
            ++out.callbacks;
            put(body+0x3c,object+0x400);
            (void)s.pop();
        };
    }
    if (mode == Mode::late_change || mode == Mode::late_trace || mode == Mode::late_throw) {
        after_settled = [&](Base &) {
            if (++out.callbacks != row.at("sites").size()) return;
            if (mode == Mode::late_change)
                put(table+(placement ? 0x54 : slot), (placement || angular) ? 0x3239f0u : 0x323a00u);
            if (mode == Mode::late_trace) tracing = true;
            if (mode == Mode::late_throw) throw std::runtime_error("after prior child");
        };
    }
    if (mode == Mode::guard)
        source_runtime_register_write_guard(bank, &live, [&](Word at, std::size_t width) {
            out.guards.emplace_back(at, width);
            if (out.guards.size() == cutoff)
                throw std::runtime_error("Rejected store");
        });
    Serial serial(bank, mode == Mode::serial ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    FpScope fp(*abi.floating_point);
    motion::Owner owner{bank, serial, mode == Mode::no_receipts ? nullptr : &out, pc,
                        mode == Mode::narrow ? stack_at_call : stack, stack+0x4000,
                        [](const void *ctx, Word at, std::size_t bytes) noexcept {
                            const auto m = static_cast<const Outcome *>(ctx)->mode;
                            return !(m == Mode::center_receipt && bytes == 36) && m != Mode::receipt && (m != Mode::output_receipt || at >= stack);
                        }};
    constexpr auto provider = [] { return motion::Provider::current; };
    require(!provider() && !source_velocity_observation_stack, "scope leak");
    auto controls = *abi.floating_point;
    if (mode == Mode::no_masks) controls.mxcsr &= ~0x80u;
    std::optional<motion::Scope<World>> scope;
    if (candidate || cost) scope.emplace(owner,live,world,controls);
    World other = world;
    other.execution_depth = 2;
    std::optional<motion::Scope<World>> nested;
    const auto *binding = provider();
    if (candidate && mode == Mode::other_scope) nested.emplace(owner,live,other,controls);
    WorldState s{bank, observe, live, Image::TitleUpdate15};
    s.load(abi);
    const auto *stats = motion::counts();
    require(stats, "missing motion counters");
    if (cost) {
        const auto initial = s.save();
        for (bool on : {true,false}) {
            out.angle_checked = out.checked = out.center_checked = 0;
            s.load(initial);
            motion::Provider::current = on ? binding : nullptr;
            run(s,entry);
            require(out.angle_checked == unsigned(row.at("angle").get<bool>() &&
                                                  (!on || !binding->angle || !row.at("eligible").get<bool>())),
                    "unexpected angle timing route");
            require(out.center_checked == unsigned(placement && (!on || !binding->center)),
                    "unexpected center timing route");
            require(out.checked == (on && mode == Mode::normal ? 0 : row.at("sites").size()),
                    "unexpected timing route");
        }
        World::timed = true;
        const auto batch = [&](bool on, unsigned reps) {
            motion::Provider::current = on ? binding : nullptr;
            const auto begin = now_ns();
            for (unsigned i = 0; i < reps; ++i) {
                s.load(initial);
                run(s,entry);
            }
            return double(now_ns() - begin) / reps;
        };
        batch(false, 200);
        batch(true, 200);
        auto &samples = (*cost)[std::to_string(out.id)+(mode == Mode::normal ? "-setter" : "-changed")];
        for (unsigned i = 0; i < 33; ++i) {
            const bool alt = i % 2;
            double a = batch(alt, 700), b = batch(!alt, 700);
            samples.push_back({alt ? b : a, alt ? a : b});
        }
        World::timed = false;
        return out;
    }
    const auto read_counts = [&] {
        return std::array{stats->calls,stats->direct,stats->policy,stats->target,stats->source,stats->refused,
                          stats->place_linear,stats->place_angular,stats->object_linear,stats->object_angular,
                          stats->center_calls,stats->center_direct,stats->center_policy,stats->center_source,
                          stats->center_refused,stats->angle_calls,stats->angle_direct,stats->angle_policy,
                          stats->angle_source,stats->angle_refused};
    };
    const auto before = read_counts();
#ifdef MOTION_DIRECT_TRACE
    Outcome::current = &out;
    Window::probe = Outcome::capture;
#endif
    try {
        run(s,entry);
    } catch (const std::runtime_error &e) {
        out.error = e.what();
    } catch (const std::out_of_range &e) {
        out.error = e.what();
    }
#ifdef MOTION_DIRECT_TRACE
    Outcome::current = nullptr;
    Window::probe = nullptr;
#endif
    const auto now = read_counts();
    nested.reset();
    require(provider() == binding && !source_velocity_observation_stack,"scope restore");
    wake = {};
    after_settled = {};
    out.pc = pc;
    out.calls = now[0]-before[0];
    out.direct = now[1]-before[1];
    out.policy = now[2]-before[2];
    out.target = now[3]-before[3];
    out.source = now[4]-before[4];
    out.refused = now[5]-before[5];
    for (int i = 0; i < 4; ++i) out.kinds[i] = now[i+6]-before[i+6];
    out.center_calls = now[10]-before[10];
    out.center_direct = now[11]-before[11];
    out.center_policy = now[12]-before[12];
    out.center_source = now[13]-before[13];
    out.center_refused = now[14]-before[14];
    out.angle_calls = now[15]-before[15];
    out.angle_direct = now[16]-before[16];
    out.angle_policy = now[17]-before[17];
    out.angle_source = now[18]-before[18];
    out.angle_refused = now[19]-before[19];
    abi = s.save();
    out.writes = serial.load();
    out.memory = bank.checkpoint();
    dirty.drain([&](Word address) { out.dirty.push_back(address); });
    if (mode == Mode::guard)
        source_runtime_unregister_write_guard(bank, &live);
    return out;
}
void physical(const Json &row, const Outcome &out) {
    Abi expected{};
    expected.gp = row.at("final_gp");
    expected.xmm = row.at("final_xmm");
    expected.eflags = row.at("final_eflags");
    expected.fs_base = out.abi.fs_base;
    floating(expected, row.at("final_fp"));
    if (row.contains("final_x87")) {
        const auto lane = decode(row.at("final_x87").at(0));
        expected.x87_depth = 1;
        std::memcpy(&expected.x87[0],lane.data(),10);
    }
    if (!same(expected, out.abi) || !out.error.empty()) {
        std::cerr << out.error << "\n";
        differences(expected, out.abi);
        throw std::logic_error("physical ABI");
    }
    if (out.mode == Mode::watched) {
        std::size_t i = 0;
        for (const auto &w : row.at("writes")) {
            const auto &e = out.events.at(i++);
            if (!(w[0] == e.instruction && w[1] == e.address && decode(w[2]) == e.before &&
                  decode(w[3]) == e.written)) {
                std::cerr << i << " events " << std::hex << e.instruction << " " << e.address << " " << w << "\n";
                throw std::logic_error("store preimages");
            }
        }
        require(i == out.events.size() && i == out.writes, "event count");
    }
}

bool center_enabled{},angle_enabled{};
void compare(const Json &row, Mode mode, unsigned cutoff, Summary &s, bool enabled) {
    const auto base = execute(row, mode, false, cutoff);
    const auto fast = execute(row, mode, true, cutoff);
    const auto fail = [&](const char *what) {
        std::cerr << "row " << row.at("id") << " mode " << unsigned(mode) << " cutoff " << cutoff << " " << what
                  << " " << base.error << " / " << fast.error << " calls " << fast.calls << ", direct " << fast.direct
                  << ", center " << fast.center_direct << "/" << fast.center_calls
                  << ", changed targets " << fast.target << ", pc " << std::hex << base.pc << "/" << fast.pc << std::dec << '\n';
        differences(base.abi,fast.abi);
        throw std::logic_error(what);
    };
    if (!same(base.abi, fast.abi) || base.error != fast.error || base.pc != fast.pc ||
        base.dirty != fast.dirty || base.writes != fast.writes || base.events != fast.events ||
        base.guards != fast.guards || base.memory != fast.memory || base.callbacks != fast.callbacks || base.context != fast.context)
        fail("state");
    const unsigned n = row.at("sites").size();
    unsigned expected = 0;
    if (enabled) {
        if (mode == Mode::normal || mode == Mode::refresh || mode == Mode::center_receipt ||
            mode == Mode::center_alias || mode == Mode::center_unaligned) expected = n;
        if (mode == Mode::late_change || mode == Mode::late_trace || mode == Mode::late_throw) expected = n-1;
    }
    if (base.calls || base.direct || fast.direct != expected || fast.direct+fast.checked != base.checked ||
        fast.calls != fast.direct+fast.policy+fast.target+fast.source+fast.refused ||
        (!enabled && fast.calls) || fast.direct != fast.kinds[0]+fast.kinds[1]+fast.kinds[2]+fast.kinds[3])
        fail("route or accounting");
    const bool may_rotate = n == 2 && center_enabled && (
        mode == Mode::normal || mode == Mode::refresh || mode == Mode::missing_table || mode == Mode::stopped ||
        mode == Mode::push_alias || mode == Mode::changed || mode == Mode::late_change || mode == Mode::late_throw ||
        mode == Mode::late_trace || mode == Mode::read_only || mode == Mode::output_receipt);
    if (fast.center_direct != unsigned(may_rotate) || base.center_calls || base.center_direct ||
        fast.center_checked + fast.center_direct != base.center_checked || (!center_enabled && fast.center_calls) ||
        fast.center_calls != fast.center_direct + fast.center_policy + fast.center_source + fast.center_refused)
        fail("center route or accounting");
    if (base.angle_direct || base.angle_calls || fast.angle_direct+fast.angle_checked != base.angle_checked ||
        fast.angle_direct + fast.angle_policy + fast.angle_source + fast.angle_refused != fast.angle_calls ||
        (!angle_enabled && fast.angle_calls)) fail("angle route");
    if (mode == Mode::normal && fast.angle_direct != unsigned(angle_enabled && row.at("eligible").get<bool>()))
        fail("angle activation");
    if ((mode == Mode::watched || mode == Mode::interrupt || mode == Mode::guard) && fast.angle_direct)
        fail("guarded angle activated");
    s.angle_policy += fast.angle_policy;
    s.angle_source += fast.angle_source;
    s.angle_refused += fast.angle_refused;
    if (mode == Mode::angle_exception && (fast.angle_direct || fast.error != "changed method" ||
                                          fast.pc != 0x33206bu)) fail("precision error route");
    if (mode == Mode::angle_policy_write && (fast.angle_direct || fast.callbacks != 1 ||
            fast.abi.gp[1] != 0x46e514u || (fast.abi.gp[0]&0xffffu) != 0x27fu)) fail("angle policy change");
    if (mode == Mode::center_observed && fast.callbacks != 1) fail("changed quaternion");
    if (mode == Mode::center_missing && fast.error.empty()) fail("missing quaternion");
    s.center_policy += fast.center_policy;
    s.center_source += fast.center_source;
    s.center_refused += fast.center_refused;
    if (mode == Mode::normal || mode == Mode::watched) {
        if (fast.checked+fast.direct != n || fast.writes != row.at("writes").size()) fail("missed setter");
        physical(row,fast);
        ++s.physical;
        s.stores += fast.events.size();
        s.observed_context += fast.context;
        if (mode == Mode::normal) {
            s.angle_calls += fast.angle_calls;
            s.angle_direct += fast.angle_direct;
            s.angle_checked += fast.angle_checked;
            s.center_calls += fast.center_calls;
            s.center_direct += fast.center_direct;
            s.center_checked += fast.center_checked;
            s.calls += fast.calls;
            s.direct += fast.direct;
            s.checked += fast.checked;
            for (int i = 0; i < 4; ++i) s.kinds[i] += fast.kinds[i];
#ifdef MOTION_DIRECT_TRACE
            unsigned raw = 0;
            if (enabled) for (const auto &w : row.at("writes")) {
                const Word pc = w[0];
                const bool rotation = may_rotate && ((pc >= 0x2e5908u && pc <= 0x2e590eu) ||
                                                       (pc >= 0x2e5810u && pc <= 0x2e58e2u));
                const bool angle = fast.angle_direct && (pc == 0x2e59c8u || (pc >= 0x32ccd8u && pc < 0x32ccfau));
                if (!angle && !rotation && pc != 0x3239f7u && pc != 0x323a07u &&
                    std::none_of(row.at("sites").begin(), row.at("sites").end(), [pc](const Json &site) {
                        return pc == site.get<Word>() || pc+1 == site.get<Word>();
                    })) continue;
                const auto &e = fast.raw.at(raw++);
                if (w[1] != e.address || decode(w[2]) != e.before || decode(w[3]) != e.written)
                    fail("direct store preimage or order");
            }
            if (fast.raw.size() != raw || raw != 4*expected + 15*unsigned(may_rotate) + 6*fast.angle_direct) fail("missing direct store");
            s.raw += raw;
#endif
        }
    }
    if (mode == Mode::guard) {
        if (fast.guards.size() != cutoff || fast.error != "Rejected store") fail("guard");
        ++s.guarded;
    }
    if (mode == Mode::interrupt) {
        if (fast.events.size() != cutoff || fast.error != "Observed store") fail("observer stop");
        ++s.interrupted;
    }
    if (mode == Mode::shared && fast.guards.empty()) fail("shared callback");
    if (mode == Mode::late_throw && fast.error != "after prior child") fail("child stop");
    if (mode == Mode::refresh && (fast.callbacks != n || fast.abi.gp[1] != object+0x400u)) fail("wake reread");
    if (mode == Mode::late_change && fast.target != 1) fail("late method reread");
    if (mode == Mode::observed_change && fast.callbacks != 1) fail("observer method change");
    if ((mode == Mode::push_alias || mode == Mode::stopped) && fast.error != "changed method") fail("changed call");
    if (mode == Mode::changed && fast.target != n) fail("changed method count");
    if ((mode == Mode::missing_table || mode == Mode::read_only) && fast.error.empty()) fail("access fault");
    s.policy += fast.policy;
    s.target += fast.target;
    s.source += fast.source;
    s.refused += fast.refused;
    s.exceptions += !fast.error.empty();
    s.callbacks += fast.callbacks;
    ++s.compared;
}
} // namespace

int main(int argc, char **argv) {
    Json rows, cost;
    std::ifstream(argv[1]) >> rows;
    Summary s{};
    const bool enabled = std::stoi(argv[2]);
    center_enabled = std::stoi(argv[3]);
    angle_enabled = std::stoi(argv[4]);
    for (const auto &row : rows) {
        const auto id = row.at("id").get<unsigned>();
        try {
            compare(row,Mode::normal,0,s,enabled);
            if (!enabled) continue;
            compare(row,Mode::watched,0,s,enabled);
            for (unsigned i = 1; i <= row.at("writes").size(); ++i) {
                compare(row,Mode::guard,i,s,enabled);
                compare(row,Mode::interrupt,i,s,enabled);
            }
            if (id == 71) compare(row,Mode::angle_policy_write,0,s,enabled);
            if (id == 87) compare(row,Mode::angle_exception,0,s,enabled);
            if (id < 48 && id % 16 < 2) {
                for (auto m : {Mode::receipt, Mode::output_receipt, Mode::serial, Mode::stale, Mode::trace,
                               Mode::moved, Mode::dflag, Mode::x87, Mode::wrong_site, Mode::shared,
                               Mode::missing_table, Mode::stopped, Mode::push_alias, Mode::changed,
                               Mode::observed_change, Mode::late_change, Mode::late_trace, Mode::late_throw,
                               Mode::refresh, Mode::invalid, Mode::nested, Mode::active, Mode::resets,
                               Mode::caller, Mode::narrow, Mode::read_only, Mode::no_receipts, Mode::other_scope,
                               Mode::no_masks})
                    compare(row,m,0,s,enabled);
                if (id < 16) for (auto m : {Mode::center_alias,Mode::center_unaligned,Mode::center_missing,
                                           Mode::center_receipt,Mode::center_observed})
                    compare(row,m,0,s,enabled);
                if (id >= 16) for (auto m : {Mode::alias,Mode::bad_method,Mode::unaligned,Mode::cursor})
                    compare(row,m,0,s,enabled);
            }
            if (((id < 48 && id % 16 == 0) || id==8 || id==55 || id==71 || id==87) && argc > 5)
                for (auto m : {Mode::normal,Mode::changed}) (void)execute(row,m,true,0,&cost);
        } catch (const std::exception &e) {
            std::cerr << "case " << id << ": " << e.what() << "\n";
            return 1;
        }
    }
    std::cout << Json{{"compared",s.compared},{"physical",s.physical},{"guarded",s.guarded},
                      {"interrupted",s.interrupted},{"callbacks",s.callbacks},{"exceptions",s.exceptions},
                      {"stores",s.stores},{"direct_stores",s.raw},{"contexts",s.observed_context},
                      {"calls",s.calls},{"direct",s.direct},{"kinds",s.kinds},{"checked",s.checked},
                      {"policy",s.policy},{"target",s.target},{"source",s.source},{"refused",s.refused},
                      {"center_calls",s.center_calls},{"center_direct",s.center_direct},{"center_checked",s.center_checked},
                      {"center_policy",s.center_policy},{"center_source",s.center_source},{"center_refused",s.center_refused},
                      {"angle_calls",s.angle_calls},{"angle_direct",s.angle_direct},{"angle_checked",s.angle_checked},
                      {"angle_policy",s.angle_policy},{"angle_source",s.angle_source},{"angle_refused",s.angle_refused},
                      {"timing",cost}} << '\n';
}
