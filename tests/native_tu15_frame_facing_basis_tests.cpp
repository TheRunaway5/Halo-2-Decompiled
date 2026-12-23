// CE074's actual CDF30 caller and the normal 143860 vehicle motion owner.
// Check the private route and re-run its body under a store recorder to
// compare even the three zeroes overwritten by the position copy.
#include "physics/runtime/native_tu15_frame_facing_basis_scope.hpp"
#include "physics/runtime/native_tu15_unit_facing_clamp.hpp"
#include "physics/vehicles/native_tu15_vehicle_motion_updates.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
namespace facing = native_frame_facing_basis;
namespace clamp = native_unit_facing_clamp_detail;
using facing::State;
using facing::Services;
using facing::Word;
using Snapshot = native_object_tick_detail::Registers<State>;
using Image = SourcePhysicsContactImage;
using Store = SourcePhysicsContactRecordStore;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Serial = SourceRuntimeWriteSerial;
constexpr Word low = 0x600d0000, high = low + 0x2000, point = 0x4f4800, one = 0x46a0d0;
enum class Path { dispatch, candidate, record_motion, record_body };
enum class Mode {
    ordinary, special, dual_nan, across_page, exact, wrong_up, wrong_forward, wrong_matrix, alias,
    no_owner, revoked, foreign, trace, other_trace, service, wrong_cursor, watched,
    serial, observed, direction, active_mmx, depth, fp_top, short_low, short_high,
    split, read_only, missing_one, missing_point, missing_axis, guard, change, stop, end
};
struct Result {
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> stores;
    std::vector<Word> guards;
    Snapshot exit{};
    Word cursor{}, routed{}, control{};
    std::uint64_t writes{};
    std::string error;
};
void check(bool ok, const char *why) {
    if (!ok) throw std::runtime_error(why);
}
struct World {
    Result *out;
    Mode mode;
    static bool matches(const Services::RequiredOwner &fn, const void *context) noexcept {
        const auto *w = fn.target<World>();
        return w && w->out == context;
    }
    static bool valid(const void *context, const facing::Owner &, const Services &s) noexcept {
        return matches(s.required_owner, context) && s.required_owner.target<World>()->mode != Mode::revoked;
    }
    void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                    Abi &abi, const SourcePhysicsContactRecordObserver &observer) const {
        check(!call.tail && call.target == 0x144bf0 && call.instruction == 0xce074, "unexpected dispatch");
        ++out->routed;
        Services remapped;
        remapped.instruction = [&](Word pc) { out->cursor = pc + 0x1390; };
        SourcePhysicsContactRecordObserver stores;
        if (observer) stores = [&](auto event) { event.instruction += 0x1390; observer(event); };
        physics_step_detail::FpScope controls(*abi.floating_point);
        physics_vehicle_motion_detail::MotionState s{memory, stores, remapped, Image::TitleUpdate15};
        s.load(abi);
        try { native_vehicle_motion_updates::Matrix{{s}}.basis(); }
        catch (...) { abi = s.save(); throw; }
        abi = s.save();
    }
};

Result run(Mode mode, Word seed, Path path) {
    Result out;
    SourceRuntimeMemory bank;
    using Access = SourceRuntimeMemory::Access;
    std::mt19937 rng(seed + 0xce074);
    const Word top = low + (mode == Mode::across_page ? 0xfd4 : 0x400 + 4 * (seed % 23));
    const Word missing = top + 0x14 + 4 * (seed % 6);
    const auto mount = [&](Word start, Word bytes, Access access = Access::ReadWrite) {
        std::vector<std::byte> data(bytes);
        for (auto &b : data) b = std::byte(rng());
        bank.mount(start, data, access, "facing");
    };
    if (mode == Mode::missing_axis || mode == Mode::split) {
        const Word resume = missing + (mode == Mode::split ? 0 : 4);
        mount(low, missing - low);
        mount(resume, high - resume);
    } else if (mode == Mode::read_only) {
        mount(low, top + 0x2c - low);
        mount(top + 0x2c, high - top - 0x2c, Access::ReadOnly);
    } else mount(low, high - low);
    const auto put = [&](Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); };
    if (mode != Mode::missing_one) { mount(one, 4); put(one, 0x3f800000u ^ (seed & 63)); }
    if (mode != Mode::missing_point) mount(point, 12);
    else if (seed % 3) mount(point, 4 * (seed % 3));
    constexpr Word special[]{0x7fc10203, 0xffc10204, 0x7f810205, 0xff810206, 0x7f800000, 0xff800000,
                             0, 0x80000000, 1, 0x807fffff, 0x7f7fffff, 0x00800000};
    if (mode == Mode::special)
        for (Word i = 0; i < 6; ++i) put(top + 0x14 + 4 * i, special[(seed + i * (1 + seed / 12)) % 12]);
    // In original PC order, (destination axis, memory axis, output lane).
    // Each pair alone gets two distinct NaNs. The other product for that
    // output lane is 1 * 1, so its subtraction preserves the chosen payload.
    constexpr Word products[][3]{{3,1,2}, {4,0,2}, {5,0,1}, {2,4,0}, {2,3,1}, {5,1,0}};
    const auto &product = products[seed % 6];
    const Word destination = special[(seed / 6) % 4];
    if (mode == Mode::dual_nan) {
        for (Word i = 0; i < 6; ++i) put(top + 0x14 + 4 * i, 0x3f800000);
        put(top + 0x14 + 4 * product[0], destination);
        put(top + 0x14 + 4 * product[1], special[(seed / 6 + 1) % 4]);
    }

    Services services;
    bool trace = mode == Mode::trace, other = mode == Mode::other_trace;
    const std::array sites{mode == Mode::service ? 0x144c01u : 0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction = [&](Word pc) { out.cursor = pc; };
    services.instruction_cursor = {&out.cursor, &trace, &other, sites, std::this_thread::get_id(),
                                   &services.instruction.target_type(), true, true};
    services.required_owner = World{&out, mode};
    services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                      &out, World::matches};
    if (mode == Mode::foreign) services.required_owner_policy.executor = {};
    SourcePhysicsContactRecordObserver observer;
    if (mode == Mode::observed || path == Path::record_motion || path == Path::record_body)
        observer = [&](const auto &store) { out.stores.push_back(store); };
    Serial serial(bank, Serial::Visibility::CallBoundary);
    std::optional<Serial> watch;
    if (mode == Mode::serial) watch.emplace(bank);
    auto guard = [&](Word address, std::size_t bytes) {
        check(bytes == 4, "wide store");
        out.guards.insert(out.guards.end(), {out.cursor, address});
        if (mode == Mode::stop && out.guards.size() == 2 * (1 + seed % 20))
            throw std::runtime_error("stopped store");
        if (mode == Mode::change && out.cursor == 0x144c11 && address == top + 0x38)
            put(top + 0x20, 0x7fcaa55a);
    };
    if (mode >= Mode::guard) source_runtime_register_write_guard(bank, &guard, guard);
    const bool exact = mode == Mode::exact;
    facing::Owner owner{bank, serial, &mode, out.cursor,
        mode == Mode::short_low ? top - 15 : exact ? top - 16 : low,
        mode == Mode::short_high ? top + 0x5f : exact ? top + 0x60 : high,
        [](const void *p, Word, std::size_t) noexcept { return *static_cast<const Mode *>(p) != Mode::watched; }};
    std::optional<facing::Scope> scope;
    if (path == Path::candidate && mode != Mode::no_owner)
        scope.emplace(owner, services, &out, World::valid);

    Abi abi{};
    for (auto &r : abi.gp) r = rng();
    for (auto &x : abi.xmm) for (auto &v : x) v = static_cast<std::remove_reference_t<decltype(v)>>(rng());
    abi.gp[4] = top;
    abi.gp[6] = mode == Mode::alias ? top + 0x50 : point;
    abi.eflags = 0x202 | (rng() & 0x8d5u) | (mode == Mode::direction ? 0x400 : 0);
    abi.fs_base = rng();
    abi.x87_status = std::uint16_t((seed & 63u) | (mode == Mode::fp_top ? 0x800 : 0));
    if (mode == Mode::depth) { abi.x87_depth = 1; abi.x87[0] = 0.75L; }
    if (mode == Mode::active_mmx) abi.active_mmx.emplace();
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{
        std::uint16_t((seed & 1 ? 0x27fu : 0x37fu) | ((seed & 3) << 10)),
        0x1f80u | ((seed & 3) << 13) | ((seed & 4) << 13) | ((seed & 8) << 3) | (seed & 63)};
    physics_step_detail::FpScope controls(*abi.floating_point);
    State s{bank, observer, services, Image::TitleUpdate15};
    s.load(abi);
    auto child = [&](State &v, Word target, Word site) {
        check(site == 0xce074 && target == 0x144bf0 && v.gp[4] == top - 4, "wrong caller frame");
        if (mode == Mode::wrong_up) v.gp[0] += 4;
        if (mode == Mode::wrong_forward) v.gp[1] -= 4;
        if (mode == Mode::wrong_matrix) v.gp[2] -= 4;
        if (mode == Mode::wrong_cursor) out.cursor = 0xce070;
        if (path == Path::record_body) {
            facing::Prepared{v, &out.cursor, nullptr}.compose(bank.view(v.gp[0], 24).data());
            return;
        }
        if (!facing::invoke(v, target, site)) v.required(site, target, false);
    };
    auto spill = [](long double x, std::uint16_t &) { return physics_step_detail::u(physics_step_detail::spill(x)); };
    clamp::Adapter<State, decltype(child), decltype(spill)> port{s, &out.cursor, nullptr, child, spill, false};
    clamp::Kept kept{};
    port.load();
    try {
        port.build_basis_144bf0(kept);
        port.publish(out.cursor);
    } catch (const std::exception &e) { out.error = e.what(); }
    if (mode >= Mode::guard) source_runtime_unregister_write_guard(bank, &guard);
    if (mode == Mode::dual_nan)
        check(physics_step_detail::r(bank, top + 0x3c + 4 * product[2], 4) == (destination | 0x400000u),
              "144BF0 changed the original MULSS destination payload");
    out.exit = Snapshot::capture(s);
    out.control = s.save().floating_point->x87_control_word;
    out.memory = bank.checkpoint();
    out.writes = serial.load();
    return out;
}

void compare(const Result &a, const Result &b, Mode mode, Word seed) {
    if (a.memory != b.memory || a.cursor != b.cursor || !a.exit.same(b.exit) || a.control != b.control ||
        a.stores != b.stores || a.writes != b.writes || a.guards != b.guards || a.error != b.error) {
        std::cerr << "mode=" << unsigned(mode) << " seed=" << seed << " memory=" << (a.memory == b.memory)
                  << " state=" << a.exit.same(b.exit) << " stores=" << (a.stores == b.stores)
                  << " pc=" << std::hex << a.cursor << '/' << b.cursor
                  << " mxcsr=" << a.exit.mxcsr << '/' << b.exit.mxcsr
                  << " expected=" << a.error << " actual=" << b.error << '\n';
        throw std::runtime_error("facing basis differs");
    }
}
} // namespace

int main() try {
    Word delivered{}, refused{}, stopped{}, records{};
    for (Word i = 0; i < Word(Mode::end); ++i) {
        const auto mode = Mode(i);
        const bool eligible = mode <= Mode::exact;
        for (Word seed = 0; seed < (eligible ? 192u : 24u); ++seed) {
            const auto expected = run(mode, seed, Path::dispatch);
            const auto actual = run(mode, seed, Path::candidate);
            compare(expected, actual, mode, seed);
            const bool direct = eligible && !facing::reference();
            check(expected.routed == actual.routed + direct, "unexpected admission");
            const bool fault = mode == Mode::active_mmx || mode == Mode::stop ||
                (mode >= Mode::read_only && mode <= Mode::missing_axis);
            check(fault == !actual.error.empty(), "unexpected fault");
            if (direct) ++delivered;
            else ++refused;
            if (fault) ++stopped;
            if (!eligible) continue;
            check(actual.cursor == 0x144ca1 && actual.writes == 20, "wrong return or store count");
            const auto motion = run(mode, seed, Path::record_motion);
            const auto body = run(mode, seed, Path::record_body);
            compare(motion, body, mode, seed);
            check(motion.stores.size() == 20, "missing original store");
            records += motion.stores.size();
        }
    }
    check(bool(delivered) != facing::reference(), "no direct coverage");
    std::cout << "facing basis direct=" << delivered << " refused=" << refused << " faults=" << stopped
              << " ordered stores=" << records << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
