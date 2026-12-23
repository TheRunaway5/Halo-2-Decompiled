// Included inside pair_test. Compare the retained TU1.5 caller plus
// 303800, the ordinary native caller, and the direct result at 30418B.
namespace weld_checks {
namespace world = native_world_leaves_detail;
namespace weld = native_frame_weld;
namespace logic = native_world_leaves::contact_weld;
using Selected = collection_checks::Selected;
using Outcome = collection_checks::Outcome;
using Mode = collection_checks::Mode;
using Policy = native_collection_exchange::Scope;
enum class Case {
    ordinary, random, receipt, foreign, trace, record, observer, guard, serial, stale, traversal,
    no_authority, wrong_scope, unaligned, first_alias, second_alias, result_alias, no_self,
    short_first, short_second, short_parameter, short_threshold, image_threshold, missing, df, fp, services
};
struct Receipt {
    Word at;
    bool anchors(Word start, std::size_t n) const { return at >= start && at - start < n; }
};
Outcome trial(Mode mode, Case kind, unsigned id) {
    using enum Case;
    const auto sp = top + 4 * (kind == unaligned);
    const auto base = sp + 0xd0;
    const auto a = kind == first_alias ? sp - 48 : kind == result_alias ? sp + 16 :
                   kind == short_first ? arena + 4080 : arena + 0x40;
    const auto b = kind == second_alias ? sp - 32 : kind == short_second ? arena + 4080 :
                   kind == missing ? arena + 8192 : arena + 0xc0;
    const auto arg = kind == short_parameter ? arena + 4080 : arena + 0x200;
    _mm_setcsr(0x1f80u | ((id % 4) << 13) | (id & 4 ? 0x40 : 0) | (id & 8 ? 0x8000 : 0) | (id & 63));
    std::mt19937 rng(id);
    SourceRuntimeMemory memory;
    const auto mount = [&](Word p, Word size) {
        std::vector<std::byte> bytes(size);
        for (auto &v : bytes) v = std::byte(rng() & 255);
        memory.mount(p, std::move(bytes), Access::ReadWrite, "weld");
    };
    const auto put = [&](Word p, Word v) { memory.write(p, std::as_bytes(std::span(&v, 1))); };
    mount(top - 4096, 4096);
    mount(top, kind == no_self ? 44u : 4096u);
    if (kind == no_self) mount(base, 48);
    mount(arena, 4096);
    if (kind == image_threshold || kind == short_threshold) {
        const auto bits = std::bit_cast<std::array<std::byte, 4>>(Word(rng()));
        memory.mount(0x41d018, std::vector<std::byte>(bits.begin(), bits.end() - (kind == short_threshold)),
                     Access::ReadOnly, "image threshold");
        require(!memory.direct_page(0x41d018, 4), "weld tests require the bounded image view");
    } else {
        mount(0x41d000, 4096);
        put(0x41d018, 0);
    }
    if (kind != random) {
        // Negative distance and low agreement terminate at different
        // comparisons. Otherwise exercise both signs of the separation.
        if (kind != short_first && kind != first_alias && kind != result_alias) {
            for (Word i = 0; i < 32; i += 4) put(a + i, 0);
            put(a + 16, 0x3f800000);
        }
        if (kind != missing && kind != second_alias) {
            for (Word i = 0; i < (kind == short_second ? 16u : 32u); i += 4) put(b + i, 0);
            put(b, id % 4 == 2 ? 0xbf800000 : 0x3f800000);
            put(b + 12, kind == ordinary && id % 4 == 0 ? 0xbf800000 : 0x3f800000);
            if (kind != short_second && kind == ordinary && id % 4 == 1) put(b + 16, 0x3f800000);
        }
        put(arg + 12, 0);
        if (kind != short_parameter) put(arg + 16, 0x3f000000);
    }
    put(base + 8, a);
    put(base + 24, arg);
    Outcome out{};
    Services service;
    bool trace_active = kind == trace;
    const std::array sites{kind == services ? 0x38846du : 0x38846eu, 0x21f590u, 0x33b595u};
    service.instruction = [&](Word pc) { out.cursor = pc; };
    service.instruction_cursor = {&out.cursor, &trace_active, nullptr, sites, std::this_thread::get_id(),
                                  &service.instruction.target_type(), true, true};
    service.required_owner = Child{&service, Test::normal, &out};
    service.required_owner_policy = {&service.required_owner.target_type(), std::this_thread::get_id(),
                                      &service, Child::matches};
    SourcePhysicsContactRecordObserver observe;
    if (kind == record) observe = [&](const auto &event) { out.events.push_back(event); };
    Selected s(memory, observe, service, Image::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &r : abi.gp) r = rng();
    abi.gp[4] = sp;
    abi.gp[5] = base;
    abi.gp[6] = b - 0x50 - 128;
    abi.gp[7] = 128;
    abi.eflags = (kind == df ? 0x602u : 0x202u) | (rng() & 0x8d5);
    abi.x87_status = std::uint16_t(id & 63);
    if (kind == fp) { abi.x87_depth = 1; abi.x87[0] = -7.5L; }
    s.load(abi);
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    auto watch = [&](Word address, std::size_t n) {
        out.policy.push_back({address, Word(n)});
        if (out.policy.size() == id) throw std::runtime_error("interrupted weld");
    };
    if (kind == guard) source_runtime_register_write_guard(memory, &watch, watch);
    if (kind == observer) source_runtime_register_write_observer(memory, &watch, watch);
    SourceRuntimeWriteSerial counter(memory, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if (kind == serial) watched.emplace(memory);
    Word other{};
    seed::Owner owner{memory, counter, &out, kind == stale ? other : out.cursor, top - 0x200, top + 0x500,
                      [](const void *, Word, std::size_t) noexcept { return true; }};
    const Receipt receipts{kind != receipt ? 0u : id ? sp - 48 : sp + 19};
    try {
        std::optional<Policy> collection;
        std::optional<weld::Scope> authority;
        if (mode == Mode::bound) {
            if (kind != wrong_scope)
                collection.emplace(memory, counter, service, receipts, Policy::Access::collection,
                    kind == traversal ? Policy::TraversalCalls::routed : Policy::TraversalCalls::world);
            if (kind != no_authority)
                authority.emplace(owner, kind == foreign ? nullptr : &service,
                    [](const void *context, const seed::Owner &, const Services &live) noexcept {
                        return &live == context && Child::matches(live.required_owner, &live);
                    });
        }
        if (mode == Mode::original) {
            source::weld_call(s);
        } else {
            auto route = [](State &v, Word fn, Word pc) { source::dispatch(v, fn, pc, false); };
            auto kernel = [&](world::Port<Selected> &port) {
                using enum logic::Access;
                world::WeldAbi frame(port, route, sp + 12, base);
                world::Memory access{port, frame};
                const auto params = access.load32(parameter_argument, base + 24);
                const auto contact = access.load32(contact_argument, base + 8);
                const auto second = port.gp[7] + port.gp[6] + 0x50;
                if (!frame.try_verdict(contact, second, params)) {
                    const auto self = access.load32(self_reload, frame.local.self);
                    const auto at = frame.test(self, frame.local.verdict, contact, second, params);
                    (void)access.load8(verdict, at);
                }
                port.publish(0x30418b);
            };
            world::run_kernel(s, world::Publication{&out.cursor, {}}, kernel);
        }
    } catch (const std::out_of_range &e) {
        out.error = e.what();
    } catch (const std::runtime_error &e) {
        out.error = e.what();
    }
    if (kind == guard) source_runtime_unregister_write_guard(memory, &watch);
    if (kind == observer) source_runtime_unregister_write_observer(memory, &watch);
    out.exit = Snapshot::capture(s);
    out.writes = counter.load();
    out.memory = memory.checkpoint();
    return out;
}
void compare_all(bool enabled) {
    auto &c = *weld::counts();
    unsigned tests{}, accepted{}, faults{};
    const auto check = [&](Case kind, unsigned n) {
        const auto before = c.calls, writes = c.stores;
        const auto source = trial(Mode::original, kind, n);
        const auto ordinary = trial(Mode::ordinary, kind, n);
        const auto bound = trial(Mode::bound, kind, n);
        const bool direct = enabled && (kind == Case::ordinary || kind == Case::random || kind == Case::image_threshold);
        const bool failure = (n && (kind == Case::observer || kind == Case::guard)) ||
            kind == Case::no_self || kind == Case::short_first || kind == Case::short_second ||
            kind == Case::short_parameter || kind == Case::short_threshold || kind == Case::missing;
        const bool same = collection_checks::equal(source, ordinary);
        const bool matches = collection_checks::equal(ordinary, bound);
        if (!same || !matches || bound.error.empty() == failure || c.calls - before != direct ||
            c.stores - writes != (direct ? bound.writes : 0u)) {
            std::cerr << "weld case=" << int(kind) << " sample=" << n << " source=" << same << " direct="
                      << matches << " admit=" << c.calls - before << "/" << direct << " writes="
                      << source.writes << "/" << ordinary.writes << "/" << bound.writes << " pc=" << std::hex
                      << source.cursor << "/" << ordinary.cursor << "/" << bound.cursor << std::dec
                      << " error=" << bound.error << '\n';
            throw std::logic_error("contact predicate transfer mismatch");
        }
        ++tests;
        accepted += direct;
        faults += failure;
    };
    for (unsigned i = 0; i < 64; ++i) {
        check(Case::ordinary, i);
        check(Case::random, i);
        check(Case::image_threshold, i);
    }
    for (auto test : {Case::receipt, Case::foreign, Case::trace, Case::record, Case::serial, Case::stale,
                      Case::traversal, Case::no_authority, Case::wrong_scope, Case::unaligned, Case::first_alias,
                      Case::second_alias, Case::result_alias, Case::no_self, Case::short_first, Case::short_second,
                      Case::short_parameter, Case::short_threshold, Case::missing, Case::df, Case::fp, Case::services})
        check(test, 0);
    check(Case::receipt, 1);
    for (auto test : {Case::observer, Case::guard})
        for (unsigned i = 0; i <= 10; ++i) check(test, i);
    require(c.calls == accepted && c.stores == c.calls * 8 + c.normal + c.separation, "weld stack transfer counts");
    require(!enabled || (c.rejected && c.rejected < c.calls && c.separation && c.separation < c.normal &&
                         c.normal < c.calls), "weld branches");
    std::cout << "weld comparisons=" << tests << " direct=" << accepted << " faults=" << faults << '\n';
}
} // namespace weld_checks
