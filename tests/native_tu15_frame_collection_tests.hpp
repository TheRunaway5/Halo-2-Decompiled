// Included inside pair_test after the pinned caller and shared test types.
// Keep the 2F4990 calls independent. A virtual can replace a stack
// cell before the next child and may throw after changing the live ABI.
namespace collection_checks {
namespace native = native_frame_collection;
namespace world = native_world_leaves_detail;
enum class Method { filter, shape, bounds, query };
enum class Mode { original, ordinary, bound };
enum class Scenario {
    normal, rebound, empty, child_fault, downstream_fault, target_alias,
    field_alias, target_changed, anchor, trace, guard, observer, record,
    serial, foreign, fp, df, misaligned, no_scope, missing, service,
    radius_alias, physical_alias, missing_margin, missing_slot, missing_radius, low_stack, missing_min, new_box
};
using enum Scenario;
constexpr Word body_a = arena + 0x100, body_b = arena + 0x200, object = arena + 0x300;
constexpr Word filter_object = arena + 0x400, input = arena + 0x500, tree = arena + 0x600;
constexpr Word rebound_buffer = arena + 0x700, answer = arena + 0x800;
constexpr Word classes = arena + 0x900, key_cell = arena + 0xa00;
struct Selected : State {
    using WorldState::WorldState;
    bool selected_observation_pcs = true;
};
struct Outcome : Result {
    Scenario scenario;
    std::vector<Snapshot> calls;
    std::vector<Word> sites;
    Word sp, key;
    std::uint16_t x87_control{}, x87_status{};
    bool special;
};
Outcome &context(State &s) {
    return static_cast<Outcome &>(*s.services.required_owner.target<Child>()->result);
}
void capture(State &s, Word site) {
    auto &result = context(s);
    result.calls.push_back(Snapshot::capture(s));
    result.sites.push_back(site);
    result.sites.push_back(result.cursor);
}
Word read(State &s, Word address) { return physics_step_detail::r(s.memory, address, 4); }
void write(State &s, Word address, Word data, Word size = 4) {
    physics_step_detail::w(s.memory, s.observe, context(s).cursor, address, size, data);
}
void interrupt(State &s) {
    s.gp[0] = 0x7ff01;
    s.gp[4] -= 8;
    s.flags.logic(0u, 4);
    s.xmm[3] = _mm_castsi128_ps(_mm_set1_epi32(0x7030));
    throw std::runtime_error("collection child exit");
}
void dispatch(Selected &s, Word target, Word site) {
    capture(s, site);
    auto &result = context(s);
    auto &sp = s.gp[4];
    if (site == 0x1cbebd - 0x5240) {
        require(target == 0x1f7c10 && read(s, sp) == 0x1cbec0 && read(s, sp + 4) == result.key,
                "collection child key or return");
        if (result.scenario == rebound) write(s, result.sp - 24, rebound_buffer);
        if (result.scenario == child_fault) interrupt(s);
        s.gp[0] = answer;
        sp += 12;
    } else {
        require(target == 0x2e8d20 && s.gp[1] == answer, "unexpected shape query");
        s.gp[0] = 24;
        sp += 4;
    }
}
void groups(Selected &s) {
    capture(s, 0x2e98d0);
    auto &result = context(s);
    const Word sp = s.gp[4], out = read(s, sp + 4);
    require(read(s, sp) == 0x1cbfa3 && s.gp[1] == filter_object - 12, "mask call ABI");
    require(out == (result.scenario == rebound ? rebound_buffer : result.sp + 0x17), "late filter output");
    write(s, out, result.scenario != empty, 1);
    if (result.scenario == downstream_fault) interrupt(s);
    s.gp[0] = out;
    s.gp[4] += 16;
}
void accepts(Selected &s) {
    capture(s, 0x1f76a0);
    auto &result = context(s);
    require(read(s, s.gp[4]) == 0x1f7c21 && s.gp[1] == object && s.gp[2] == result.key,
            "shape filter ABI");
    if (result.scenario == rebound) write(s, result.sp - 4, rebound_buffer);
    if (result.scenario == empty) write(s, result.sp - 4, 0);
    if (result.scenario == child_fault || result.scenario == downstream_fault) interrupt(s);
    s.gp[0] = 0;
    s.gp[4] += 4;
}
void unreachable(Selected &) { throw std::logic_error("unexpected shape admission"); }
auto children() { return world::ChildShapeChildren{accepts, unreachable, unreachable, dispatch}; }
auto queries() {
    return world::AabbQueryChildren{[](State &s) { source::query_callback(s, 0x2e9670); },
        [](State &s) { source::query_callback(s, 0x1f6fa0); }, unreachable, source::query_obb};
}
bool enter(State &s, const seed::Owner &owner, const native::Registers &gp, const native::Flags &flags,
           const native::Arguments &args) {
    return native::run<Selected>(s, owner, gp, flags, args, dispatch, groups, children(), queries());
}
void retained(State &s, Word target, Word site) {
    if (site == 0x2f4a56) {
        if (target == 0x1f6d10) return source::run_1f2420(s);
        // The alternate virtual receives the same box and hit list.
        if (target != 0x2e9670) throw std::runtime_error("redirected query target");
        capture(s, target);
        const Word sp = s.gp[4];
        require(read(s, sp) == 0x2f4a59 && read(s, sp + 4) == sp + 12 + 0x30 &&
                read(s, sp + 8) == sp + 12 + 0x90, "alternate shape arguments");
        s.gp[4] += 12;
        return;
    }
    const bool filtering = site == 0x2f4adc;
    if (target != (filtering ? 0x1cbe70u : 0x1f7c10u))
        throw std::runtime_error("redirected collection target");
    Selected child{s.memory, s.observe, s.services, s.image};
    native_frame_simplex::copy_pair_state(child, s);
    auto route = dispatch;
    auto mask = groups;
    auto calls = children();
    auto kernel = [&](world::Port<Selected> &port) {
        if (filtering) native_collection_filter_world_detail::Frame{port, route, mask}.run();
        else world::kernel_1f7c10(port, calls);
    };
    try {
        world::run_kernel(child, world::Publication{s.services.instruction_cursor.position, {}}, kernel);
    } catch (...) {
        native_frame_simplex::copy_pair_state(s, child);
        throw;
    }
    native_frame_simplex::copy_pair_state(s, child);
}

Outcome trial(Mode mode, Method method, Scenario scenario, Word id) {
    _mm_setcsr(0x1f80u | ((id % 4) << 13) | (id & 4 ? 0x40 : 0) | (id & 8 ? 0x8000 : 0) | (id & 63));
    const bool filtering = method == Method::filter;
    const bool bounds = method == Method::bounds;
    const bool querying = method == Method::query;
    const Word sp = top + 4u * (scenario == misaligned);
    const Word target = filtering ? 0x1cbe70u : 0x1f7c10u;
    const bool special = filtering && (scenario == rebound || scenario == child_fault ||
                                        (scenario == normal && (id & 1)));
    Outcome result{};
    result.scenario = scenario;
    result.sp = sp;
    result.special = special;
    result.key = !filtering && scenario == field_alias ? sp + 0x2a0 : 0x120000u + id;
    std::mt19937 random(id);
    SourceRuntimeMemory bank;
    const auto mount = [&](Word start, Word size) {
        std::vector<std::byte> bytes(size);
        for (auto &v : bytes) v = std::byte(random() & 0xff);
        bank.mount(start, std::move(bytes), Access::ReadWrite, "collection");
    };
    const auto put = [&](Word at, Word v) { bank.write(at, std::as_bytes(std::span(&v, 1))); };
    mount(0x48b860, 4);
    mount(arena, 4096);
    std::shared_ptr<std::array<Word, 0x700 / 4>> shared;
    if (scenario == physical_alias) {
        shared = std::make_shared<std::array<Word, 0x700 / 4>>();
        auto backing = std::make_shared<SourceRuntimeMemoryBacking>(shared, std::as_writable_bytes(std::span(*shared)));
        bank.mount(top - 0x200, backing, Access::ReadWrite, "bounds frame");
    } else mount(top - 0x200, 0x700);
    // The cursor itself can overlap the callee save even though the bank
    // forbids publishing two regions with overlapping native storage.
    Word &cursor = shared ? (*shared)[(0x200 - 20) / 4] : result.cursor;
    put(0x48b860, special ? 53 : 42);
    put(sp + 12, object);
    put(sp + 0x20c, body_b);
    put(input + 4, filter_object);
    put(filter_object, scenario == target_alias ? sp - 4 : classes);
    put(object, scenario == target_alias && !filtering ? sp - 0x38 : classes + 0x40);
    put(classes, scenario == target_changed ? 0x211200u : 0x1cbe70u);
    put(classes + 0x74, scenario == target_changed ? 0x112233u : 0x1f7c10u);
    put(answer, classes);
    put(classes + 0x14, 0x2e8d20);
    put(body_a + 12, (id & 2) ? tree : 0);
    put(tree + 12, 0);
    put(body_a + 32, 53);
    put(tree + 32, 53);
    put(body_b + 12, 0);
    put(key_cell, result.key);
    if (scenario == target_alias) put(sp - 4, target);
    if (filtering && scenario == field_alias) {
        // [EBP+12] is read after the second push. Capture the collection
        // object's parent too, so a speculative pre-push read would differ.
        put(sp - 8, body_b);
        put(object + 12, 0);
    }
    if (scenario == missing) put(body_a + 12, arena + 0x2000);
    if (querying) {
        const Word shape = scenario == field_alias ? sp + 0x3ac : object;
        const Word slot = scenario == target_alias ? sp - 8 : classes + 0x30;
        put(body_b, shape);
        put(shape, slot - 0x30);
        put(slot, scenario == target_changed ? 0x2e9670u : 0x1f6d10u);
        if (scenario == rebound || scenario == missing_min || scenario == new_box) {
            mount(0x4ecc18, 4);
            put(0x4ecc18, arena);
            put(arena + 0x144, arena + 0xb00);
            put(arena + 0x13c, arena + 0xc00);
            put(arena + 0xb34, 0);
            put(arena + 0xc98, 1);
            if (scenario == missing_min) {
                mount(arena + 0x2010, 16);
                mount(0x46a0cc, 4);
                put(0x46a0cc, 0x3f000000u);
            } else if (scenario == new_box) {
                mount(arena + 0x2000, 32);
                for (unsigned i = 0; i < 16; i += 4) {
                    put(arena + 0x2000 + i, 0x3f800000u);
                    put(arena + 0x2010 + i, 0x40a00000u);
                }
                mount(0x46a0cc, 8);
                put(0x46a0cc, 0x3f000000u);
                put(0x46a0d0, 0x3f800000u);
                put(arena + 0xcb4, arena + 0xd00);
                put(arena + 0xd50, arena + 0xe00);
                put(arena + 0xe2c, 0x2e9640u);
            }
        }
    }
    if (bounds) {
        const Word shape = scenario == radius_alias ? sp - 16 : scenario == missing_radius ? arena + 4092 : object;
        const Word slot = scenario == target_alias ? sp - 4 : scenario == missing_slot ? arena + 4096 : classes;
        const Word margin = scenario == field_alias ? sp - 4 : scenario == missing_margin ? arena + 4096 : input + 8;
        put(body_a, shape);
        put(sp + 0x210, margin - 8);
        put(shape, slot - 0x18);
        if (scenario != missing_slot) put(slot, scenario == target_changed ? 0x112233u : 0x2e8d90u);
        if (scenario != missing_margin) put(margin, id % 7 == 0 ? 0x33000000u : Word(random()));
        if (scenario != missing_radius) put(shape + 12, id % 7 == 0 ? 0x3f800000u : Word(random()));
        if (scenario == normal && id % 13 == 0) {
            put(margin, 0x7fcabcdeu);
            put(sp + 0x80, 0x7fc12345u);
        }
    }
    Services services;
    bool traced = scenario == trace;
    const std::array sites{scenario == service ? 0x1cbe87u : 0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction = [&](Word pc) { cursor = pc; };
    services.instruction_cursor = {&cursor, &traced, nullptr, sites, std::this_thread::get_id(),
                                    &services.instruction.target_type(), true, true};
    services.required_owner = Child{&services, Test::normal, &result};
    services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                      &services, Child::matches};
    if (scenario == foreign) services.required_owner_policy.executor = {};
    SourcePhysicsContactRecordObserver observe;
    if (scenario == record) observe = [&](const auto &event) { result.events.push_back(event); };
    State s(bank, observe, services, Image::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &r : abi.gp) r = random();
    abi.gp[3] = body_a;
    abi.gp[4] = sp;
    abi.gp[5] = filtering && scenario == field_alias ? sp - 20 : sp + 0x200;
    abi.gp[6] = !filtering && scenario == field_alias ? sp - 4 : key_cell;
    if (querying) abi.gp[6] = body_b;
    abi.gp[7] = input;
    abi.eflags = (scenario == df ? 0x602u : 0x202u) | (random() & 0x8d5);
    abi.fs_base = random();
    abi.x87_status = std::uint16_t(id & 63);
    if (scenario == fp) { abi.x87_depth = 1; abi.x87[0] = -7.5L; }
    std::optional<physics_step_detail::FpScope> host;
    if (bounds) {
        constexpr Word precision[]{0x7f, 0x27f, 0x37f};
        const auto cw = std::uint16_t(precision[id % 3] | ((id & 0x30) << 6));
        abi.floating_point = SourcePhysicsFactoryFloatingPoint{cw, _mm_getcsr()};
        host.emplace(*abi.floating_point);
    }
    s.load(abi);
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
    auto watch = [&](Word address, std::size_t n) {
        result.policy.push_back({address, Word(n)});
        if (result.policy.size() == id) throw std::runtime_error("collection stack write");
    };
    if (scenario == guard) source_runtime_register_write_guard(bank, &watch, watch);
    if (scenario == observer) source_runtime_register_write_observer(bank, &watch, watch);
    SourceRuntimeWriteSerial counter(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if (scenario == serial) watched.emplace(bank);
    seed::Owner owner{bank, counter, &scenario, cursor, scenario == low_stack ? top - 20 : top - 0x200, top + 0x500,
        [](const void *ctx, Word, std::size_t) noexcept { return *static_cast<const Scenario *>(ctx) != anchor; }};
    try {
        std::optional<seed::Scope> scope;
        if (mode == Mode::bound && scenario != no_scope)
            scope.emplace(owner, services, &result, [](const void *context, const seed::Owner &,
                                                        const Services &live) noexcept {
                const auto *child = live.required_owner.target<Child>();
                return child && child->result == context && Child::matches(live.required_owner, &live);
            }, enter);
        if (mode == Mode::original) {
            if (bounds) source::bounds_call(s);
            else if (querying) source::query_call(s);
            else if (filtering) source::filter_call(s);
            else source::shape_call(s);
        } else {
            auto route = [](State &v, Word addr, Word pc) { source::dispatch(v, addr, pc, false); };
            native_object_motion_tail::pairs::CollisionPairs<State, decltype(route)> caller(
                s, &cursor, nullptr, route);
            caller.load();
            if (bounds) caller.shape_bounds();
            else if (querying) caller.query_bounds();
            else if (filtering) caller.filter();
            else caller.fetch_shape();
            s.gp = caller.gp;
            s.flags = caller.flags;
        }
    } catch (const std::out_of_range &e) {
        if (!(querying && (scenario == field_alias || scenario == rebound || scenario == missing_min)) &&
            scenario != missing && scenario != missing_margin && scenario != missing_slot &&
            scenario != missing_radius) throw;
        result.error = e.what();
    } catch (const std::runtime_error &e) {
        result.error = e.what();
    }
    require(!seed::Provider::current, "leaked collection scope");
    if (scenario == guard) source_runtime_unregister_write_guard(bank, &watch);
    if (scenario == observer) source_runtime_unregister_write_observer(bank, &watch);
    result.cursor = cursor;
    if (bounds) {
        const auto saved = s.save();
        result.x87_control = saved.floating_point->x87_control_word;
        result.x87_status = saved.x87_status;
    }
    result.exit = Snapshot::capture(s);
    result.writes = counter.load();
    result.memory = bank.checkpoint();
    return result;
}
bool equal(const Outcome &a, const Outcome &b) {
    if (a.sites != b.sites || a.calls.size() != b.calls.size()) return false;
    for (std::size_t i = 0; i < a.calls.size(); ++i)
        if (!a.calls[i].same(b.calls[i])) return false;
    return a.x87_control == b.x87_control && a.x87_status == b.x87_status &&
           a.exit.same(b.exit) && a.writes == b.writes && a.memory == b.memory &&
           a.cursor == b.cursor && a.policy == b.policy && a.events == b.events && a.error == b.error;
}
void compare_bounds(bool enabled) {
    auto &stats = *seed::sphere_counts();
    unsigned checks{}, accepted{}, stops{};
    const auto check = [&](Scenario test, Word id) {
        const auto original = trial(Mode::original, Method::bounds, test, id);
        const auto calls = stats.calls, writes = stats.stores;
        const auto actual = trial(Mode::bound, Method::bounds, test, id);
        const bool admit = enabled && test == normal;
        const bool stop = test == target_alias || test == target_changed || test == missing_margin ||
            test == missing_slot || test == missing_radius || ((test == guard || test == observer) && id);
        if (!equal(original, actual) || actual.error.empty() == stop || stats.calls - calls != admit ||
            stats.stores - writes != (admit ? 10u : 0u) ||
            actual.accesses.virtuals + admit != original.accesses.virtuals) {
            std::cerr << "bounds case=" << int(test) << " id=" << id << " accepted=" << stats.calls - calls
                      << " stores=" << stats.stores - writes << " exit=" << original.exit.same(actual.exit)
                      << " memory=" << (original.memory == actual.memory) << " error=" << actual.error << '\n';
            throw std::logic_error("sphere bounds transfer mismatch");
        }
        ++checks;
        accepted += admit;
        stops += stop;
    };
    for (unsigned id = 0; id < 768; ++id) check(normal, id);
    for (const auto test : {target_alias, field_alias, radius_alias, physical_alias, target_changed, anchor,
                            trace, record, serial, foreign, fp, df, misaligned, no_scope, service,
                            missing_margin, missing_slot, missing_radius, low_stack}) check(test, 3);
    for (const auto test : {guard, observer})
        for (unsigned n = 0; n <= 10; ++n) check(test, n);
    std::cout << "sphere bounds comparisons=" << checks << " typed=" << accepted << " stops=" << stops << '\n';
}
void compare_all(bool enabled) {
    auto &stats = *native::metrics();
    unsigned checks{}, stopped{}, accepted{};
    for (const auto method : {Method::filter, Method::shape, Method::query}) {
        const bool filtering = method == Method::filter;
        const bool querying = method == Method::query;
        const auto check = [&](Scenario test, unsigned n) {
            const auto ordinary = trial(Mode::ordinary, method, test, n);
            const auto original = trial(Mode::original, method, test, n);
            const auto count = [&] { return filtering ? stats.filters : querying ? stats.queries : stats.shapes; };
            const auto before = count(), writes = stats.stores, faults = stats.faults;
            const auto actual = trial(Mode::bound, method, test, n);
            const bool admit = enabled && (test == normal || test == rebound || test == empty ||
                                          test == child_fault || test == downstream_fault || test == missing ||
                                          test == missing_min || test == new_box);
            const bool fail = test == child_fault || test == downstream_fault || test == missing ||
                              test == target_alias || test == missing_min ||
                              (querying ? test == field_alias || test == rebound : test == target_changed) ||
                              ((test == guard || test == observer) && n > 0);
            const bool source_ok = equal(original, ordinary);
            const bool bound_ok = equal(ordinary, actual);
            if (!source_ok || !bound_ok || actual.error.empty() == fail || count() - before != admit ||
                stats.stores - writes != (admit ? (filtering ? 12u : querying ? 7u : 5u) : 0u) ||
                stats.faults - faults != (admit && fail) ||
                (querying && test == rebound && actual.cursor != 0x1f6dabu) ||
                (test == missing_min && actual.cursor != 0x1f6e5fu)) {
                std::cerr << "collection method=" << int(method) << " case=" << int(test) << " n=" << n
                          << " source=" << source_ok << " bound=" << bound_ok << " admit=" << count() - before
                          << "/" << admit << " stores=" << stats.stores - writes << " pc=" << std::hex
                          << original.cursor << "/" << ordinary.cursor << "/" << actual.cursor << std::dec
                          << " gp=" << (original.exit.gp == actual.exit.gp)
                          << " flags=" << (original.exit.flags.bits() == actual.exit.flags.bits())
                          << " xmm=" << (original.exit.xmm == actual.exit.xmm)
                          << " memory=" << (original.memory == actual.memory)
                          << " sites=" << (original.sites == actual.sites)
                          << " error=" << actual.error << "\n";
                throw std::logic_error("collection transfer mismatch");
            }
            ++checks;
            accepted += admit;
            stopped += fail;
        };
        for (unsigned n = 0; n < 64; ++n) check(normal, n);
        for (const auto test : {rebound, empty, child_fault, downstream_fault, target_alias, field_alias,
                                target_changed, anchor, trace, record, serial, foreign, fp, df, misaligned,
                                no_scope, service}) check(test, 3);
        if (filtering) check(missing, 2);
        if (querying) {
            check(physical_alias, 3);
            check(low_stack, 3);
            check(missing_min, 3);
            check(new_box, 3);
        }
        for (const auto test : {guard, observer})
            for (unsigned n = 0; n <= (filtering ? 12u : querying ? 18u : 5u); ++n) check(test, n);
    }
    std::cout << "collection comparisons=" << checks << " typed=" << accepted << " stops=" << stopped << '\n';
}
} // namespace collection_checks
void source::collection_child(State &s, Word target, Word site) {
    collection_checks::retained(s, target, site);
}
void source::query_callback(State &s, Word target) {
    using namespace collection_checks;
    auto &result = context(s);
    capture(s, target);
    const Word sp = s.gp[4], hits = result.sp + 0x90;
    const bool replace = result.scenario == rebound || result.scenario == missing_min || result.scenario == new_box;
    if (target == 0x2e9670) {
        require(read(s, sp) == 0x1f6d32 && read(s, sp + 4) == result.sp + 0x30 &&
                read(s, sp + 8) == hits && s.gp[1] == object, "structure query arguments");
        if (result.scenario == child_fault) interrupt(s);
        if (result.scenario == normal || replace) {
            write(s, hits + 4, 2);
            write(s, hits + 12, 0);
            write(s, hits + 16, result.scenario == normal ? 1u : 0x40000000u);
        }
        s.gp[4] += 12;
    } else {
        require(target == 0x1f6fa0 && read(s, sp) == 0x1f6d38 && read(s, sp + 4) == object &&
                s.gp[6] == hits, "query key filter arguments");
        if (result.scenario == downstream_fault) interrupt(s);
        // The second key is an instance. Test the exact stops on the
        // replaced box's maximum at 1F6DAB and minimum at 1F6E5F.
        if (replace) write(s, result.sp - 8, arena + 0x2000);
        s.gp[4] += 8;
    }
}
void source::query_obb(State &s, Word target, Word site) {
    using namespace collection_checks;
    capture(s, site);
    const Word sp = s.gp[4];
    require(context(s).scenario == new_box && site == 0x1f262e && target == 0x2e9640 &&
            s.gp[1] == arena + 0xd50 && read(s, sp) == 0x1f6f21 &&
            read(s, read(s, sp + 8)) == 0x40000000u, "reloaded box half extents");
    s.gp[4] += 20;
}
