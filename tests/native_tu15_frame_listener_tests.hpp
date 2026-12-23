#pragma once

// Compare complete 315990 calls. The original four shape targets and
// listener loop come from the pinned World and LiveSupport units. Stand in
// for the next agent at its real call boundary, where it can change the
// collector, the saved dispatcher and the list before the next iteration.
namespace listener_checks {
constexpr Word list = arena + 0x300, first = arena + 0x600, second = arena + 0x800;
struct Outcome : Result {
    std::vector<Snapshot> calls;
    std::vector<std::array<Word, 6>> arguments;
    unsigned returns{};
};
} // namespace listener_checks

inline void source::listener_dispatch(State &s, Word target, Word site) {
    using namespace listener_checks;
    const auto &owner = *s.services.required_owner.target<Child>();
    auto &out = *static_cast<Outcome *>(owner.result);
    const auto set = [&](Word at, Word value) { physics_step_detail::w(s.memory, s.observe, site, at, 4, value); };
    if (site == 0x3159c0) {
        ++out.returns;
        switch (target) {
        case 0xadb50: case 0xa9520: return s.required(site, target, false);
        case 0xad710: return run_ad710(s);
        case 0x31cae0: return run_31cae0(s);
        case 0xab4b0:
            // A valid type elsewhere, outside this listener's proven set.
            set(top + 4, 0x88888888);
            set(top - 4, second - 0x218c);
            set(s.gp[6], 0x77777777);
            return s.required(site, target, false);
        default: throw std::logic_error("unexpected listener type target");
        }
    }
    require(site == 0x3159dc, "wrong listener callback");
    if (target != 0x2f20f0 && target != 0x2f6390) throw std::logic_error("wrong agent target");
    out.calls.push_back(Snapshot::capture(s));
    auto &args = out.arguments.emplace_back();
    args[0] = target;
    for (Word i = 1; i < args.size(); ++i)
        args[i] = physics_step_detail::r(s.memory, s.gp[4] + (i - 1) * 4, 4);
    require(args[1] == 0x3159e3 && args[2] == arena + 12, "wrong listener argument packet");
    if (owner.test == Test::policy) owner.services->required_owner_policy.executor = {};
    if (owner.test == Test::replaced) throw std::runtime_error("interrupted listener");
    set(top + 4, args[5] + 8);
    set(top - 4, second - 0x218c);
    set(arena + 0xc0, list + 0x10);
    s.gp[4] += 4;
}

namespace listener_checks {
inline Outcome trial(bool direct, Test test, Word id) {
    Outcome out{};
    SourceRuntimeMemory bank;
    std::mt19937 rng(id);
    bank.mount(arena, std::vector<std::byte>(4096), Access::ReadWrite, "listeners");
    // A cursor using the same physical word as the leaf return must
    // retain the original cursor writes and decline the native store.
    std::shared_ptr<std::array<Word, (frame_end - stack) / 4>> shared;
    if (test == Test::private_stack) {
        shared = std::make_shared<std::array<Word, (frame_end - stack) / 4>>();
        auto bytes = std::make_shared<SourceRuntimeMemoryBacking>(shared, std::as_writable_bytes(std::span(*shared)));
        bank.mount(stack, bytes, Access::ReadWrite, "listener stack with cursor alias");
    } else bank.mount(stack, std::vector<std::byte>(frame_end - stack), Access::ReadWrite, "listener stack");
    Word &cursor = shared ? (*shared)[(top - 24 - stack) / 4] : out.cursor;
    const auto set = [&](Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); };
    set(top, 0x185157); set(top + 4, top + 16);
    set(arena + 8, arena + 0x100); set(arena + 0x1cc, arena + 0x200);
    set(arena + 0x200, first - 0x218c);
    set(arena + 0xc0, list); set(arena + 0xc4, test == Test::zero ? 0 : 4);
    constexpr Word types[]{0xadb50, 0xa9520, 0xad710, 0x31cae0};
    for (Word i = 0; i < 4; ++i) {
        const Word body = arena + 0x400 + i * 0x40;
        set(list + i * 4, body);
        set(list + 0x10 + i * 4, body + 4);
        set(body, body + 8); set(body + 4, body + 8); set(body + 8, body + 12);
        set(body + 12 + 0x14, test == Test::unsupported && i == 3 ? 0xab4b0 : types[(i + id) % 4]);
    }
    for (Word value : {9u, 10u, 20u, 23u, 24u}) {
        set(first + 4 * value, 0x2f20f0);
        set(second + 4 * value, 0x2f6390);
    }
    bool trace = test == Test::trace;
    const std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    Services services;
    services.instruction = [&](Word pc) { cursor = pc; };
    services.instruction_cursor = {&cursor, &trace, nullptr, sites, std::this_thread::get_id(),
                                   &services.instruction.target_type(), true, true};
    services.required_owner = Child{&services, test, &out};
    services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                      &services, Child::matches};
    SourcePhysicsContactRecordObserver events;
    if (test == Test::record) events = [&](const auto &event) { out.events.push_back(event); };
    State s(bank, events, services, Image::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &r : abi.gp) r = rng();
    abi.gp[1] = arena; abi.gp[4] = top;
    abi.eflags = 0x202 | (rng() & 0x8d5);
    abi.x87_status = id & 63;
    if (test == Test::float_stack) { abi.x87_depth = 1; abi.x87[0] = 4.25L; }
    s.load(abi);
    // Host exception bits can change between a vehicle call and the next
    // cross-unit save. A direct LiveSupport call retains the logical word.
    s.fp.status ^= 0x21;
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    auto watch = [&](Word at, std::size_t width) {
        out.policy.push_back({at, Word(width)});
        if (out.policy.size() == id) throw std::runtime_error("interrupted listener store");
    };
    if (test == Test::guard) source_runtime_register_write_guard(bank, &watch, watch);
    if (test == Test::observed) source_runtime_register_write_observer(bank, &watch, watch);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    seed::Owner owner{bank, serial, &test, cursor, test == Test::bounds ? top - 20 : stack, frame_end,
        [](const void *ctx, Word, std::size_t) noexcept { return *static_cast<const Test *>(ctx) != Test::anchor; }};
    try {
        std::optional<seed::Scope> grant;
        if (direct && test != Test::missing)
            grant.emplace(owner, services, &out, [](const void *context, const seed::Owner &, const Services &live) noexcept {
                const auto *child = live.required_owner.target<Child>();
                return child && child->result == context && Child::matches(live.required_owner, &live);
            });
        if (!direct || native_update_motion::bridge<0x315990u>(
                s, source::run_315990, source::listener_dispatch) == native_update_motion::none)
            source::run_315990(s);
    } catch (const std::runtime_error &e) {
        out.error = e.what();
    }
    if (test == Test::guard) source_runtime_unregister_write_guard(bank, &watch);
    if (test == Test::observed) source_runtime_unregister_write_observer(bank, &watch);
    out.cursor = cursor;
    out.exit = Snapshot::capture(s);
    out.writes = serial.load();
    out.memory = bank.checkpoint();
    return out;
}

inline void compare_all(bool enabled) {
    auto &counts = *seed::transform_metrics();
    const bool activation_control = native_small_queries_detail::flag("HALO2_REFERENCE_UPDATE_COMMON") ||
                                    native_small_queries_detail::flag("HALO2_VERIFY_UPDATE_COMMON");
    unsigned cases{}, calls{}, faults{};
    const auto check = [&](Test test, Word id) {
        const auto original = trial(false, test, id);
        const auto before = counts.types, stores = counts.stores;
        const auto actual = trial(true, test, id);
        auto accepted = !enabled ? 0u : test == Test::normal ? 4u : test == Test::unsupported ? 3u :
                        test == Test::policy || test == Test::replaced ? 1u : 0u;
        const bool first_is_activation = (id + 3) % 4 == 2;
        if (activation_control && accepted &&
            (test == Test::normal || (test == Test::unsupported ? !first_is_activation : first_is_activation)))
            --accepted;
        if (counts.types - before != accepted || counts.stores - stores != accepted ||
            original.returns != actual.returns + accepted || actual.arguments != original.arguments ||
            !actual.exit.same(original.exit) || actual.cursor != original.cursor || actual.writes != original.writes ||
            actual.memory != original.memory || actual.events != original.events ||
            actual.policy != original.policy || actual.error != original.error) {
            std::cerr << "listener test=" << int(test) << " id=" << id << " accepted=" << counts.types - before
                      << " expected=" << accepted << " error=" << actual.error << '/' << original.error << '\n';
            throw std::logic_error("listener type mismatch");
        }
        for (Word i = 0; i < actual.calls.size(); ++i)
            require(actual.calls[i].same(original.calls[i]), "listener agent register mismatch");
        ++cases;
        calls += accepted;
        faults += !actual.error.empty();
    };
    for (Word id = 0; id < 64; ++id) check(Test::normal, id);
    for (Word id = 1; id <= 43; ++id) { check(Test::guard, id); check(Test::observed, id); }
    for (auto test : {Test::zero, Test::record, Test::missing, Test::trace, Test::anchor, Test::policy,
                      Test::replaced, Test::float_stack, Test::bounds, Test::unsupported, Test::private_stack})
        for (Word id = 0; id < 4; ++id) check(test, id);
    require(faults && (enabled == bool(calls)), "listener coverage");
    std::cout << "listener comparisons=" << cases << " direct=" << calls << " faults=" << faults << '\n';
}
} // namespace listener_checks
