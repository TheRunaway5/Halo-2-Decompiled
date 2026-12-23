// Use real particle, lightmap, weapon and occlusion callers at 16C620. Existing
// geometry replays cover the interior. Here the child can change every
// register or stop after a store, including after a guard replaced inputs.
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"
#include "physics/runtime/native_tu15_frame_particle_root.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include "rendering/models/native_tu15_lightmap_probes.hpp"
#include "rendering/effects/native_tu15_particle_contact_query.hpp"
#include "rendering/effects/native_tu15_particle_swarm_apply_collision_avoidance.hpp"
#include "gameplay/weapons/native_tu15_frame_aim.hpp"
#include "gameplay/weapons/native_tu15_projectile_launch_frame.hpp"
#include "physics/runtime/native_tu15_update_occlusion_service.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
namespace rays = native_frame_collision_ray;
namespace sweep = native_particle_contact_query_detail;
namespace flock = native_particle_swarm_apply_collision_avoidance_detail;
using rays::State;
using rays::Services;
using rays::Word;
using rays::Arguments;
using Snapshot = native_object_tick_detail::Registers<State>;
using Image = SourcePhysicsContactImage;
constexpr Word low = 0x600e0000, high = low + 12288, particle = 0x10000000;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
constexpr Word target_ray = 0x1adac2, muzzle = 0x16d672;
constexpr Word offset = 0xd96fe, shifted = 0xd9791, center = 0xd980c;
enum class Mode {
    ordinary, fault, crossing, split, short_frame, stopped, replaced, trace, observer, foreign,
    cursor, service, policy, other_image, direction_flag, fp, mmx, distinct_bank, nested, total
};
void check(bool ok, const char *what) { if (!ok) throw std::logic_error(what); }
struct Result {
    Snapshot entry{}, exit{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::array<Word, 7> packet{};
    Word pc{}, children{}, typed{};
    std::string error;
};
struct World {
    Result *out;
    Mode mode;
    Word site, entry;
    static bool matches(const Services::RequiredOwner &fn, const void *context) noexcept {
        const auto *owner = fn.target<World>();
        return owner && owner->out == context;
    }
    void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &,
                    SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsContactRecordObserver &) const {
        throw std::logic_error("unexpected reentry");
    }
};
struct Live : State {
    using rays::State::State;
    rays::PreparedArguments::Slot primary_ray;
};
void child(State &s, const Arguments &a) {
    const auto &world = *s.services.required_owner.target<World>();
    Result &out = *world.out;
    ++out.children;
    out.entry = Snapshot::capture(s);
    out.packet = {a.entry_esp, a.mask, a.origin, a.displacement, a.ignore_first, a.ignore_second, a.result};
    out.pc = 0x16c654;
    physics_step_detail::w(s.memory, s.observe, out.pc, a.entry_esp + 4u, 4, a.mask | 0x200);
    s.gp[4] += 28;
    s.gp[0] = (a.displacement & ~255u) | (s.fs_base & 1u);
    s.gp[1] ^= a.result;
    s.gp[2] ^= a.ignore_second;
    s.flags.logic(a.mask, 4);
    s.xmm[3] = _mm_castsi128_ps(_mm_set1_epi32(int(a.origin)));
    s.fp.status ^= 0x4100u;
    _mm_setcsr(_mm_getcsr() | 0x20u);
    if (world.mode == Mode::fault) throw std::runtime_error("interrupted ray");
    out.pc = 0x16ce98;
}
bool enter(State &s, const Arguments &args) {
    return rays::deliver<Live>(s, args, [](Live &live) {
        const auto *packet = live.primary_ray.take();
        check(packet && !live.primary_ray.take(), "candidate was not consumed exactly once");
        ++live.services.required_owner.target<World>()->out->typed;
        child(live, packet->value());
    });
}
bool valid(const void *context, const rays::Owner &, const Services &live) noexcept {
    return World::matches(live.required_owner, context);
}

Result run(bool enabled, Word site, Mode mode, unsigned seed) {
    Result out;
    SourceRuntimeMemory bank, other;
    using Access = SourceRuntimeMemory::Access;
    auto mount = [&](Word p, Word n) {
        bank.mount(p, std::vector<std::byte>(n), Access::ReadWrite, "particle");
    };
    if (mode == Mode::split) {
        mount(low, 4096);
        mount(low + 4096, 8192);
    } else mount(low, high - low);
    mount(particle, 512);
    mount(sweep::collision_scale, 4);
    std::mt19937 rng(seed);
    const Word sp = low + 4096 + (mode == Mode::split || mode == Mode::crossing ? 12u : 1024u + seed % 4);
    const Word entry = sp - 28;
    const auto put = [&](Word at, Word value) { bank.write(at, std::as_bytes(std::span{&value, 1})); };
    put(sweep::collision_scale, 0x41400000);
    for (Word i = 0; i < 256; i += 4) put(particle + i, rng());
    for (Word i = 0; i < 512; i += 4)
        put(sp + i, site == target_ray ? physics_step_detail::u(float(int(rng() % 127) - 63)) : rng());
    if (site == target_ray) {
        mount(0x46a270, 4);
        put(0x46a270, 0x43000000);
    } else if (site == muzzle) {
        mount(0x46a18c, 4);
        put(0x46a18c, 0x3c23d70a);
    }
    Services services;
    bool trace = false;
    services.instruction = [&](Word p) { out.pc = p; };
    services.instruction_cursor = {&out.pc, &trace, nullptr, sites, std::this_thread::get_id(),
                                   &services.instruction.target_type(), true, true};
    services.required_owner = World{&out, mode, site, entry};
    services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                       &out, World::matches};
    SourcePhysicsContactRecordObserver observer;
    if (mode == Mode::observer)
        observer = [&](const auto &event) { out.events.push_back(event.instruction); };
    State s{bank, observer, services, mode == Mode::other_image ? Image::MapPack11 : Image::TitleUpdate15};
    SourcePhysicsWorldRuntimeAbi abi{};
    for (Word &v : abi.gp) v = rng();
    abi.eflags = (rng() & 0x8d5) | (mode == Mode::direction_flag ? 0x602 : 0x202);
    abi.gp[4] = sp;
    abi.gp[5] = abi.gp[1] = particle;
    abi.fs_base = rng();
    if (site == muzzle) {
        abi.gp[4] += 0x70;
        abi.gp[6] = particle;
        abi.gp[7] = particle + 32;
        put(sp + 0x74, particle + 256);
    }
    if (site == offset || site == shifted || site == center) {
        abi.gp[3] = abi.gp[1] = ~0u;
        abi.gp[6] = particle + 128;
        abi.gp[7] = particle + 48;
    }
    abi.x87_status = seed & 63;
    if (mode == Mode::fp) { abi.x87_depth = 1; abi.x87[0] = 2.5L; }
    if (mode == Mode::mmx) { abi.x87_status = 0; abi.active_mmx.emplace(); }
    s.load(abi);
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    _mm_setcsr(0x1f80 | ((seed % 4) << 13) | (seed & 63));
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    rays::Owner owner{mode == Mode::distinct_bank ? other : bank, serial, &out, out.pc,
                      mode == Mode::short_frame ? sp : low, high};
    std::optional<rays::Scope> scope, nested;
    if (enabled) {
        scope.emplace(owner, &out, valid, enter);
        if (mode == Mode::nested) nested.emplace(owner, &other, valid, enter);
    }
    auto intercept = [&](Word at, std::size_t n) {
        out.events.insert(out.events.end(), {at, Word(n)});
        if (at != entry) return;
        if (mode == Mode::replaced) put(entry + 4 + (seed % 6) * 4, seed + 11);
        if (mode == Mode::stopped) throw std::runtime_error("interrupted push");
        if (mode == Mode::trace) trace = true;
        if (mode == Mode::cursor) services.instruction_cursor.position = nullptr;
        if (mode == Mode::service) services.instruction = [](Word) {};
        if (mode == Mode::foreign) services.required_owner_policy.executor = {};
        if (mode == Mode::policy) services.required_owner_policy.owner = nullptr;
    };
    if (mode != Mode::ordinary) source_runtime_register_write_guard(bank, &intercept, intercept);
    auto dispatch = [](State &parent, Word target, Word pc, bool tail = false) {
        const auto &world = *parent.services.required_owner.target<World>();
        if (target == 0xbcfb0 || target == 0xbbe00 || target == 0x30bd0) {
            check(!tail && parent.pop() == pc + 5, "wrong preliminary call");
            parent.gp[0] = 0x123a0009;
            return;
        }
        check(!tail && pc == world.site && target == 0x16c620u, "wrong caller");
        const auto entry = world.entry;
        const auto word = [&](Word offset) { return physics_step_detail::r(parent.memory, entry + offset, 4); };
        check(parent.gp[4] == entry && word(0) == pc + 5, "wrong return packet");
        // required_owner transports guest exception flags via save/load.
        parent.load(parent.save());
        child(parent, {entry, word(4), word(8), word(12), word(16), word(20), word(24)});
        parent.load(parent.save());
    };
    try {
        if (site == muzzle) {
            native_tu15_projectile_launch_frame::LaunchFrame<State, decltype(dispatch)> caller{s, dispatch};
            caller.adjust_muzzle_for_contact();
        } else if (site == target_ray) {
            const auto spill = [](long double v, std::uint16_t &) {
                return physics_step_detail::u(physics_step_detail::spill(v));
            };
            native_frame_firing::Aim<State, decltype(dispatch), decltype(spill), std::nullptr_t> aim{
                {s, &out.pc, nullptr}, dispatch, spill, nullptr, nullptr};
            aim.project_motion();
        } else if (site == offset || site == shifted || site == center) {
            native_move_queries::Frame<State> frame{s, &out.pc, nullptr};
            native_update_common::actions::OcclusionService<0xd94e0, State, decltype(dispatch)> caller{{{frame, dispatch}}};
            if (site == offset) caller.offset_point();
            else if (site == shifted) caller.test_offset();
            else caller.test_center();
        } else if (rays::is_probe(site)) {
            native_model_bitmap::LightmapProbes<State> caller{{s}};
            if (site == rays::probe) caller.primary_query(dispatch);
            else caller.secondary_query(dispatch);
        } else if (site == rays::contact) {
            native_world_leaves_detail::Port<State> port{s, {&out.pc, {}}, nullptr};
            sweep::ContactQuery<State, decltype(dispatch)> caller{port, dispatch};
            caller.prepare_query();
            caller.trace_collision();
        } else {
            flock::Adapter<State, decltype(dispatch)> caller{s, &out.pc, nullptr, dispatch};
            caller.load();
            caller.scale_ray_and_push_args(0x3f800000, 0x14, 0xffffffff, 0x1c, 0x800005);
            caller.call_raycast(0x16c620);
        }
    } catch (const native_move_queries::Resume &r) {
        check(r.pc == site + 5, "wrong continuation after callback");
        out.events.push_back(r.pc);
    } catch (const std::runtime_error &err) { out.error = err.what(); }
    if (mode != Mode::ordinary) source_runtime_unregister_write_guard(bank, &intercept);
    out.exit = Snapshot::capture(s);
    out.memory = bank.checkpoint();
    return out;
}
#include "native_tu15_frame_particle_root_tests.hpp"
} // namespace

int main() try {
    roots::exercise();
    unsigned cases = 0, direct = 0, interrupted = 0;
    for (auto site : {rays::contact, rays::swarm, rays::probe, rays::secondary_probe,
                      target_ray, muzzle, offset, shifted, center})
        for (unsigned m = 0; m < unsigned(Mode::total); ++m)
            for (unsigned seed = 0; seed < 32; ++seed) {
                const auto mode = Mode(m);
                // These two callers revalidate at earlier child returns. An
                // invalid state there never reaches the ray call.
                if ((site == target_ray || site == center) &&
                    (mode == Mode::mmx || mode == Mode::observer || mode == Mode::other_image)) continue;
                const auto baseline = run(false, site, mode, seed);
                const auto result = run(true, site, mode, seed);
                const bool typed = !rays::reference(site) &&
                    (mode == Mode::ordinary || mode == Mode::fault || mode == Mode::crossing);
                if (result.typed != unsigned(typed) || baseline.typed ||
                    result.children != unsigned(mode != Mode::stopped) || baseline.children != result.children ||
                    !result.entry.same(baseline.entry) || !result.exit.same(baseline.exit) ||
                    result.packet != baseline.packet || result.pc != baseline.pc ||
                    result.events != baseline.events || result.memory != baseline.memory ||
                    result.error != baseline.error ||
                    !result.error.empty() != (mode == Mode::fault || mode == Mode::stopped)) {
                    std::cerr << std::hex << "site=" << site << std::dec << " mode=" << m << " seed=" << seed
                              << " typed=" << result.typed << " entry=" << result.entry.same(baseline.entry)
                              << " exit=" << result.exit.same(baseline.exit) << " error=" << result.error << '\n';
                    return 1;
                }
                ++cases; direct += result.typed; interrupted += !result.error.empty();
            }
    std::cout << "TU1.5 particle, lightmap and gameplay rays cases=" << cases << " typed=" << direct
              << " interrupted=" << interrupted << '\n';
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
