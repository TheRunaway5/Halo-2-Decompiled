// The original caller intervals come from Death's 30AA70. Dispatch their
// two methods to the selected World and LiveSupport image bodies. Intervene
// only in those methods' children and compare their entry states as well.
namespace mopp_checks {
namespace native = native_frame_mopp_ray;
namespace stage = native_mopp_ray_collector_detail;
namespace shape = collection_checks;
using shape::Selected;
using shape::object;
using shape::classes;
using shape::rebound_buffer;
constexpr Word cache = arena + 0x40, parent = arena + 0x100, motion = arena + 0x200;
constexpr Word collector = arena + 0x400, cast_method = 0x309000, add_method = 0x316000;
enum class Case {
    normal, rebound, miss, interrupt, report_fault, redirected, slot_alias, physical_alias, body_alias,
    local_alias, anchor, local_anchor, guard, observer, record, serial, wrong_world, trace, misaligned,
    malformed_bp, floating, direction, services, no_scope, bound, permission, replaced
};
using enum Case;
struct Outcome : shape::Outcome { Case test; };
void notify(State &s, Word target, Word site) {
    auto &result = static_cast<Outcome &>(*s.services.required_owner.target<Child>()->result);
    result.calls.push_back(Snapshot::capture(s));
    result.sites.insert(result.sites.end(), {site, result.cursor});
    const Word top = result.sp, sp = s.gp[4];
    const auto read = [&](Word p) { return physics_step_detail::r(s.memory, p, 4); };
    const auto write = [&](Word at, Word v, unsigned bytes = 4) {
        physics_step_detail::w(s.memory, s.observe, site, at, bytes, v);
    };
    if (result.test == interrupt || (site == 0x2e91bf && result.test == report_fault)) {
        s.gp[0] = 0x4008;
        s.gp[4] -= 8;
        s.flags.logic(0, 4);
        s.xmm[4] = _mm_castsi128_ps(_mm_set1_epi32(0x2040));
        throw std::runtime_error("MOPP child interrupted");
    }
    if (site == 0x1f7c1c) {
        require(target == 0x1f76a0 && read(sp) == 0x1f7c21 && s.gp[1] == object &&
                s.gp[2] == result.key, "MOPP shape arguments");
        if (result.test == rebound) write(top - 4, rebound_buffer);
        if (result.test == miss) write(top - 4, 0);
        s.gp[4] += 4;
        s.gp[0] = 0;
    } else if (site == 0x2e9164) {
        require(target == cast_method && read(sp) == 0x2e9167 && s.gp[1] == object &&
                read(sp + 8) == cache + 0x20, "MOPP cast arguments");
        const Word flag = read(sp + 4), output = read(sp + 12);
        write(flag, result.test != miss, 1);
        for (Word i = 0; i < 4; ++i) write(output + 4*i, 0x3f000000u + 123456u * i);
        if (result.test == rebound) {
            write(top - 8, rebound_buffer);
            write(rebound_buffer + 4, 0x330122u);
            write(rebound_buffer + 8, motion);
        }
        if (result.test == replaced) {
            auto &bank = static_cast<SourceRuntimeMemory &>(s.memory);
            std::vector<std::byte> image(4096);
            bank.read(arena, image);
            bank.release(arena);
            bank.mount(arena, image, Access::ReadWrite, "rebound MOPP inputs");
        }
        s.gp[4] += 16;
        s.gp[0] = flag;
    } else {
        const Word body = result.test == rebound ? rebound_buffer : top + 0x60;
        require(site == 0x2e91bf && target == add_method && read(sp) == 0x2e91c1 &&
                read(sp + 4) == body && read(read(sp + 8) + 16) == read(body + 4),
                "MOPP cast rereads the returned body and key");
        s.gp[4] += 12;
    }
}
bool enter_shape(State &s, const seed::Owner &owner, const native_frame_collection::Registers &g,
                 const native_frame_collection::Flags &f, const native_frame_collection::Arguments &a) {
    auto calls = native_world_leaves_detail::ChildShapeChildren{
        [](Selected &v) { notify(v, 0x1f76a0, 0x1f7c1c); }, shape::unreachable, shape::unreachable, shape::dispatch};
    return native_frame_collection::run<Selected>(s, owner, g, f, a, shape::dispatch, shape::groups,
                                                  calls, shape::queries());
}
bool enter_cast(State &s, const seed::Owner &owner, bool &reloaded) {
    return native::run_collector<State>(s, owner, reloaded, notify);
}
Outcome trial(bool direct, bool first, Case test, Word id) {
    _mm_setcsr(0x1f80u | ((id % 4) << 13) | (id & 4 ? 0x40 : 0) | (id & 8 ? 0x8000 : 0) | (id & 63));
    const Word sp = top + 4u * (test == misaligned);
    std::mt19937 random(id);
    Outcome result{};
    result.test = test;
    result.sp = sp;
    result.key = 0x120000u + id;
    SourceRuntimeMemory bank;
    auto memory = std::make_shared<std::array<Word, 1024>>();
    for (auto &v : *memory) v = random();
    const Word base = top - 0x400u;
    auto bytes = std::as_writable_bytes(std::span(*memory));
    // The cursor may be backed by the same bytes as the first child save.
    // This overlap has no corresponding guest pointer to compare.
    Word &cursor = test == physical_alias ? (*memory)[(sp - 20 - base) / 4] : result.cursor;
    if (test == physical_alias) {
        bank.mount(base, std::make_shared<SourceRuntimeMemoryBacking>(memory, bytes),
                   Access::ReadWrite, "aliased MOPP stack");
    } else bank.mount(base, bytes, Access::ReadWrite, "MOPP stack");
    bank.mount(arena, std::vector<std::byte>(4096), Access::ReadWrite, "MOPP inputs");
    auto put = [&](Word p, Word v) { bank.write(p, std::as_bytes(std::span(&v, 1))); };
    const Word target = first ? 0x1f7c10u : 0x2e9140u;
    const Word offset = first ? 0x34u : 0x24u;
    const Word slot = test == slot_alias ? sp - 4 : test == body_alias ? sp + 0x64 : classes + offset;
    const Word actual_collector = test == local_alias ? sp - 36 : collector;
    put(cache + 0x64, object);
    put(cache + 0x60, parent);
    put(parent + 8, motion);
    put(cache + 0x5c, actual_collector);
    put(actual_collector, classes + 0x80);
    put(actual_collector + 4, 0x3f400000);
    put(object, slot - offset);
    put(slot, test == redirected ? 0xfeedu : target);
    put(classes + 0x20, cast_method);
    put(classes + 0x80, add_method);
    for (unsigned i = 0; i < 12; ++i) put(motion + 0x20 + i*4, 0x3e123456u + 31357u * i);
    Services live;
    bool traced = test == trace;
    const std::array sites{test == services ? 0x2e914cu : 0x38846eu, 0x21f590u, 0x33b595u};
    live.instruction = [&](Word pc) { cursor = pc; };
    live.instruction_cursor = {&cursor, &traced, nullptr, sites, std::this_thread::get_id(),
                               &live.instruction.target_type(), true, true};
    live.required_owner = Child{&live, Test::normal, &result};
    live.required_owner_policy = {&live.required_owner.target_type(), std::this_thread::get_id(), &live, Child::matches};
    if (test == permission) live.required_owner_policy.executor = {};
    SourcePhysicsContactRecordObserver observe;
    if (test == record) observe = [&](const auto &event) { result.events.push_back(event); };
    State s(bank, observe, live, Image::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &v : abi.gp) v = random();
    abi.gp[0] = first ? cache : object;
    abi.gp[2] = slot - offset;
    abi.gp[4] = sp;
    abi.gp[5] = top + 0x1a0 + (id & 12) + 0x10u * (test == malformed_bp);
    abi.gp[6] = cache;
    abi.gp[7] = result.key;
    abi.fs_base = random();
    abi.eflags = (test == direction ? 0x602u : 0x202u) | (random() & 0x8d5u);
    abi.x87_status = std::uint16_t(id & 63);
    if (test == floating) { abi.x87_depth = 1; abi.x87[0] = -7.5L; }
    s.load(abi);
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
    auto watch = [&](Word p, std::size_t n) {
        result.policy.push_back({p, Word(n)});
        if (result.policy.size() == id) throw std::runtime_error("MOPP write interrupted");
    };
    if (test == guard) source_runtime_register_write_guard(bank, &watch, watch);
    if (test == observer) source_runtime_register_write_observer(bank, &watch, watch);
    SourceRuntimeWriteSerial counter(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if (test == serial) watched.emplace(bank);
    seed::Owner owner{bank, counter, &result, cursor, top - 0x200, test == bound ? top + 32 : top + 0x300,
        [](const void *ctx, Word at, std::size_t) noexcept {
            const auto test = static_cast<const Outcome *>(ctx)->test;
            return test != anchor && !(test == local_anchor && at == top - 20);
        }};
    try {
        std::optional<native::Scope> scope;
        if (direct && test != no_scope) scope.emplace(owner, &result,
            [](const void *context, const seed::Owner &, const Services &services) noexcept {
                const auto *child = services.required_owner.target<Child>();
                return child && child->result == context &&
                       static_cast<const Outcome *>(context)->test != wrong_world;
            }, enter_shape, enter_cast);
        const auto step = !direct ? stage::Continuation::original :
            first ? stage::collector<stage::Part::shape_call>(s) : stage::collector<stage::Part::collector_call>(s);
        if (step == stage::Continuation::original) {
            if (first) source::mopp_shape(s);
            else source::mopp_collector(s);
        } else if (step == stage::Continuation::done) {
            require(first ? stage::dispatch_call<true>(s, source::mopp_dispatch) :
                            stage::dispatch_call<false>(s, source::mopp_dispatch), "unhandled MOPP dispatch");
        } else require(step == stage::Continuation::returned, "unexpected MOPP continuation");
    } catch (const std::runtime_error &e) {
        result.error = e.what();
    }
    require(!native::Provider::current, "MOPP scope leak");
    if (test == guard) source_runtime_unregister_write_guard(bank, &watch);
    if (test == observer) source_runtime_unregister_write_observer(bank, &watch);
    result.cursor = cursor;
    result.exit = Snapshot::capture(s);
    result.writes = counter.load();
    result.memory = bank.checkpoint();
    return result;
}
void compare_all(bool enabled) {
    auto &stats = *native::counts();
    unsigned checks{}, accepted{}, faults{};
    for (bool first : {true, false}) {
        const auto check = [&](Case test, unsigned id) {
            const auto completed = [&] { return first ? stats.shapes : stats.collectors; };
            const auto before = completed(), stopped = stats.faults, reloads = stats.reloaded;
            const auto original = trial(false, first, test, id);
            const auto actual = trial(true, first, test, id);
            const bool fault = test == interrupt || test == report_fault;
            const bool reload = test == local_alias || test == local_anchor;
            const bool admit = enabled && (test == normal || test == rebound || test == miss ||
                                           test == replaced || fault || reload);
            const bool fail = fault || test == redirected || test == slot_alias ||
                              test == body_alias || ((test == guard || test == observer) && id != 0);
            if (!shape::equal(original, actual) || actual.error.empty() == fail ||
                completed() - before != (admit && !fault) || stats.faults - stopped != (admit && fault) ||
                stats.reloaded - reloads != (admit && reload)) {
                std::cerr << "MOPP shape=" << first << " test=" << int(test) << " id=" << id
                          << " entry=" << completed() - before << " faults=" << stats.faults - stopped
                          << " reloaded=" << stats.reloaded - reloads << " pc=" << std::hex
                          << original.cursor << "/" << actual.cursor << std::dec
                          << " states=" << original.exit.same(actual.exit) << " memory=" << (original.memory == actual.memory)
                          << " writes=" << original.writes << "/" << actual.writes << " error=" << actual.error << "\n";
                throw std::logic_error("MOPP argument mismatch");
            }
            ++checks;
            accepted += admit;
            faults += fail;
        };
        for (unsigned i = 0; i < 64; ++i) check(normal, i);
        for (const auto test : {rebound, miss, interrupt, redirected, slot_alias, physical_alias, anchor, record,
                                serial, wrong_world, trace, misaligned, malformed_bp, floating, direction,
                                services, no_scope, bound, permission}) check(test, 3);
        if (!first) for (const auto test : {body_alias, local_alias, local_anchor, replaced, report_fault}) check(test, 3);
        for (const auto test : {guard, observer})
            for (unsigned n = 0; n <= (first ? 6 : 15); ++n) check(test, n);
    }
    std::cout << "MOPP arguments checked=" << checks << " accepted=" << accepted << " stopped=" << faults << "\n";
}
} // namespace mopp_checks

void source::mopp_dispatch(State &s, Word target, Word site, bool tail) {
    require(!tail, "MOPP method cannot tail-call");
    if (site == 0x30b634 || site == 0x30b696) {
        if (site == 0x30b634 && target == 0x1f7c10) return source::run_1f3320(s);
        if (site == 0x30b696 && target == 0x2e9140) return source::run_2e9140(s);
        throw std::runtime_error("redirected MOPP virtual method");
    }
    mopp_checks::notify(s, target, site);
}
