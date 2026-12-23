// 1D7224 through 1D723A and the return at 1D723F. The test uses the same
// checked component caller with either an installed World scope or no scope.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_body_updates.hpp"
#include "physics/runtime/native_tu15_update_queries_frame.hpp"
#include "physics/runtime/native_tu15_frame_motion_vector_scope.hpp"
#include "rendering/renderer/native_tu15_item_light_place.hpp"
#include "physics/runtime/native_tu15_frame_body_snapshot_kernel.hpp"
#include "velocity_tick.inc"

namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
using halo2::physics_vehicle_motion_math_detail::MathState;
namespace query = native_frame_body_snapshot;
namespace motion = native_frame_motion_vector;
using Owner = native_frame_tick::Owner;
using Caller = query::State;
#include "velocity_scene.inc"
#ifdef HALO2_TEST_ACCELERATION_STORES
// Link-wrap the storage copy in the release fixture. This records direct
// writes without installing a callback that would disqualify the transfer.
struct Step {
    Word pc, at, width;
    std::uint64_t before, after;
};
struct View {
    const std::byte *data{};
    Word address{}, size{};
};
struct Record {
    Word *pc{};
    View stack{}, motion{};
    std::array<Step, 21> entries{};
    unsigned n{};
    static std::uint64_t value(const void *ptr, std::size_t n) {
        const auto *b = static_cast<const unsigned char *>(ptr);
        if (n > 8) std::terminate();
        std::uint64_t val{};
        for (unsigned i = 0; i < n; ++i) val |= std::uint64_t(b[i]) << (i * 8);
        return val;
    }
    void capture(void *target, const void *from, std::size_t bytes) {
        for (const auto &block : {stack, motion}) {
            const auto offset =
                reinterpret_cast<std::uintptr_t>(target) - reinterpret_cast<std::uintptr_t>(block.data);
            if (offset >= block.size) continue;
            if (n >= entries.size() || offset + bytes > block.size) std::terminate();
            entries[n++] = {*pc, block.address + Word(offset), Word(bytes), value(target, bytes),
                            value(from, bytes)};
            break;
        }
    }
};
thread_local Record *probe{};
extern "C" void *__real_memmove(void *, const void *, std::size_t) noexcept;
extern "C" void *__wrap_memmove(void *target, const void *from, std::size_t n) noexcept {
    if (probe) probe->capture(target, from, n);
    return __real_memmove(target, from, n);
}
unsigned direct_stores{};
#endif
unsigned refusals{};
struct Result {
    Abi abi;
    Word cursor, calls;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::vector<Store> stores;
    std::string fault;
};
enum class Mode {
    normal,
    observed,
    before,
    after,
    stop,
    missing,
    readonly,
    split,
    watched,
    every_store,
    wrong_executor,
    unsealed,
    stale,
    nested,
    reset,
    depth,
    other,
    foreign,
    changed,
    tracing,
    replacement,
    mutation,
    descending,
    active_x87,
    bad_extent,
    first,
    parking,
    cursor,
    wrong_parent,
    shadow,
    split_return,
    guard,
    corrupted,
    platform,
    platform_stop,
    alias,
    no_vector,
    zero_island,
    stale_table,
    new_body,
    stale_fixed,
    bad_slot,
    body_pose,
    split_output,
    dirty_row,
    missing_method,
    motion_guard,
    output_watched,
    vector_copy,
    vector_nested,
    vector_span,
    vector_cursor,
    vector_output,
    vector_service,
    vector_mask,
    bad_state,
    bad_branch,
    output_readonly,
    sticky_flags,
    count
};
struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
#ifdef HALO2_TEST_ACCELERATION_STORES
    std::vector<Store> expected;
#endif
    Observer observer;
    const Serial *serial{};
    Mode mode;
    Word site = 0x1d723a, pc{}, calls{}, stop, ordinal{}, gap{};
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{}, body_pose_publication_active{};
    unsigned execution_depth{1};
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call, Abi &a,
                        const Observer &o) const {
            require(&m == &self->bank && !call.tail, "unexpected bank");
            physics_step_detail::FpScope fp(*a.floating_point);
            if (call.target == 0x1d92c0u && call.instruction == self->site) {
                ++self->calls;
                WorldState child{m, o, self->services, SourcePhysicsContactImage::TitleUpdate15};
                child.load(a);
                try {
                    run_1d92c0(child);
                } catch (...) {
                    a = child.save();
                    throw;
                }
                a = child.save();
                return;
            }
            require(call.instruction == 0x1d90f3, "unexpected target");
            MathState child{m, o, self->services, SourcePhysicsContactImage::TitleUpdate15};
            child.load(a);
            try {
                if (call.target == 0x3239f0)
                    run_3239f0(child);
                else if (call.target == 0x323a00)
                    run_323a00(child);
                else
                    throw std::runtime_error("unexpected setter");
            } catch (...) {
                a = child.save();
                throw;
            }
            a = child.save();
        }
        static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
            const auto *p = fn.target<Required>();
            return p && p->self == ctx;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &active) noexcept {
        const auto &self = *static_cast<const Fixture *>(ctx);
        return self.mode != Mode::stale && &active == &self.services && owner.receipts == &self &&
               &owner.bank == &self.bank && &owner.cursor == &self.pc && &owner.serial == self.serial &&
               active.immutable_instruction_cursor.identifies(active) &&
               Required::matches(active.required_owner, &self);
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    Fixture(const Json &row, Mode test, Word interrupt = 0) : mode(test), stop(interrupt) {
        body_pose_publication_active = mode == Mode::body_pose;
        if (mode == Mode::missing_method) gap = 0x61000950;
        if (mode == Mode::split_output) gap = 0x61000748;
#ifdef HALO2_TEST_ACCELERATION_STORES
        for (const auto &e : row.at("stores")) expected.push_back({e[0], e[1], decode(e[2]), decode(e[3])});
#endif
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000;
        floating(input, row.at("before_fp"));
        if (mode == Mode::active_x87) {
            input.x87_depth = 1;
            input.x87[0] = 3.25L;
        }
        if (mode == Mode::descending) input.eflags |= 0x400;
        if (mode == Mode::missing) gap = stop;
        const bool readonly = mode == Mode::readonly || mode == Mode::output_readonly;
        if (mode == Mode::readonly) gap = input.gp[4] - 16;
        if (mode == Mode::output_readonly) gap = 0x61000748;
        if (mode == Mode::split) gap = input.gp[4] - 12;
        if (mode == Mode::split_return) gap = input.gp[4] - 4;
        for (const auto &p : row.at("banks")) {
            const Word base = p.at("address");
            auto bytes = decode(p.at("before"));
            if (base == stack && (mode == Mode::platform || mode == Mode::platform_stop || mode == Mode::alias)) {
                auto holder = std::make_shared<std::vector<std::byte>>(bytes);
                SourceRuntimeMemoryBacking::WriteGuard guarded;
                if (mode != Mode::alias)
                    guarded = [this](Word a, std::size_t n) {
                        events.insert(events.end(), {pc, a, Word(n)});
                        if (mode == Mode::platform_stop && pc == 0x1d92c7)
                            throw std::runtime_error("platform guard");
                    };
                bank.mount(base,
                           std::make_shared<SourceRuntimeMemoryBacking>(holder, std::span(*holder), guarded),
                           Access::ReadWrite, "physical");
                if (mode == Mode::alias) {
                    bool refused = false;
                    try {
                        bank.mount(0x61100000,
                                   std::make_shared<SourceRuntimeMemoryBacking>(holder, std::span(*holder)),
                                   Access::ReadWrite, "physical alias");
                    } catch (const std::logic_error &e) {
                        refused =
                            std::string_view(e.what()) == "Native runtime allocations overlap their backing";
                    }
                    require(refused, "physical alias accepted by bank");
                    put(0x61000240, input.gp[4] - 0xa0);
                }
            } else if (gap >= base && gap - base < bytes.size()) {
                const Word n = gap - base;
                if (n) bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "prefix");
                if (mode != Mode::missing && mode != Mode::missing_method)
                    bank.mount(gap, std::span(bytes).subspan(n, readonly ? 4 : bytes.size() - n),
                               readonly ? Access::ReadOnly : Access::ReadWrite, "tail");
                if (mode == Mode::missing || mode == Mode::missing_method || readonly) {
                    const Word k = n + (readonly ? 4 : 1);
                    if (k < bytes.size())
                        bank.mount(base + k, std::span(bytes).subspan(k), Access::ReadWrite, "rest");
                }
            } else
                bank.mount(base, bytes, Access::ReadWrite, "acceleration");
        }
        if (mode == Mode::observed || mode == Mode::after)
            observer = [this](const Store &e) {
                stores.push_back(e);
                if (mode == Mode::after && ++ordinal == stop) throw std::runtime_error("after-store");
            };
        if (mode == Mode::reset) vehicle_input_resets.push_back(0);
        if (mode == Mode::depth) execution_depth = 2;
        if (mode == Mode::wrong_parent) nested_caller_frame = true;
        trace = mode == Mode::first || mode == Mode::stop;
        services.instruction = [this](Word p) {
            pc = p;
            events.push_back(pc);
            if (mode == Mode::stop && pc == stop) throw std::runtime_error("stop");
        };
        services.instruction_cursor = {&pc,
                                       &trace,
                                       &second_trace,
                                       literal_sites,
                                       std::this_thread::get_id(),
                                       &services.instruction.target_type(),
                                       true,
                                       true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::foreign) services.required_owner_policy.owner = &events;
        if (mode == Mode::wrong_executor) services.required_owner_policy.executor = {};
        if (mode == Mode::before || mode == Mode::guard || mode == Mode::motion_guard) {
            source_runtime_register_write_guard(bank, &guarding, [this](Word a, std::size_t n) {
                events.insert(events.end(), {pc, a, Word(n)});
                if (mode == Mode::motion_guard && a == 0x61000748) throw std::runtime_error("setter guard");
                if (mode == Mode::before && ++ordinal == stop) throw std::runtime_error("before-store");
            });
            guarding = true;
        }
        if (mode == Mode::replacement || mode == Mode::changed || mode == Mode::tracing ||
            mode == Mode::mutation || mode == Mode::cursor || mode == Mode::corrupted ||
            mode == Mode::zero_island || mode == Mode::stale_table || mode == Mode::new_body ||
            mode == Mode::stale_fixed || mode == Mode::dirty_row) {
            source_runtime_register_write_observer(bank, &watching, [this](Word a, std::size_t n) {
                events.insert(events.end(), {pc, a, Word(n)});
                if (a != input.gp[4] - 4) return;
                if (mode == Mode::replacement)
                    services.required_owner = [r = Required{this}](auto &b, auto &c, auto &packet, auto &o) {
                        r(b, c, packet, o);
                        packet.gp[0] = 0x12345678;
                    };
                if (mode == Mode::tracing) second_trace = true;
                if (mode == Mode::changed)
                    services.instruction = [this](Word p) {
                        pc = p;
                        events.push_back(p);
                    };
                if (mode == Mode::mutation) put(0x61000744, 0xabcdef12);
                if (mode == Mode::corrupted) {
                    if (++ordinal == 1) put(a, 0);
                }
                if (mode == Mode::cursor) pc = 0x444444;
                if (mode == Mode::zero_island) put(0x61000584, 0);
                if (mode == Mode::stale_table) put(0x61000950, 0x323a00);
                if (mode == Mode::stale_fixed) put(0x61000580, 1);
                if (mode == Mode::new_body) {
                    put(0x61000c3c, 0x61000700);
                    put(0x61000c40, 0);
                    put(0x61000c44, 0);
                    put(0x61000240, 0x61000c00);
                }
                if (mode == Mode::dirty_row) put(0x610000f0, 0x61000fff);
            });
            watching = true;
        }
        if (mode == Mode::sticky_flags) {
            // Rejected after reading an sNaN, before the first ADDSS.
            input.floating_point->mxcsr = 0x1f80;
            put(0x61000740, 0x7f800111);
        }
        if (mode == Mode::bad_slot) put(0x61000950, 0xdeadbeef);
    }
    ~Fixture() {
        if (guarding) source_runtime_unregister_write_guard(bank, &guarding);
        if (watching) source_runtime_unregister_write_observer(bank, &watching);
    }
    Owner owner(const Serial &sn) {
        serial = &sn;
        return {bank,
                sn,
                mode == Mode::parking ? nullptr : this,
                pc,
                mode == Mode::bad_extent ? input.gp[4] - 12 : stack,
                stack + 4096,
                [](const void *p, Word a, std::size_t) noexcept {
                    auto m = static_cast<const Fixture *>(p)->mode;
                    return m != Mode::watched && m != Mode::sticky_flags &&
                           (m != Mode::output_watched || a != 0x61000740);
                }};
    }
    bool attempt(Caller &s, Word *cursor, query::Acceleration a) {
        const auto entry = s.save();
        const auto before = bank.checkpoint();
        const Word was = pc;
        const auto count = serial->load();
        const auto fp = native_motion_transfer::controls();
        std::uint16_t status;
        asm volatile("fnstsw %0" : "=m"(status)::"memory");
#ifdef HALO2_TEST_ACCELERATION_STORES
        Record stream{&pc};
        if (auto bytes = bank.try_read_view(stack, 4096)) stream.stack = {bytes->data(), stack, 4096};
        if (auto bytes = bank.try_read_view(0x61000000, 4096)) stream.motion = {bytes->data(), 0x61000000, 4096};
        probe = &stream;
#endif
        const bool ok = query::accelerate(s, cursor, a);
#ifdef HALO2_TEST_ACCELERATION_STORES
        probe = nullptr;
#endif
        if (!ok) {
            ++refusals;
#ifdef HALO2_TEST_ACCELERATION_STORES
            require(stream.n == 0, "declined after stores");
#endif
            const auto final_fp = native_motion_transfer::controls();
            std::uint16_t final_status;
            asm volatile("fnstsw %0" : "=m"(final_status)::"memory");
            require(status == final_status && fp.mxcsr == final_fp.mxcsr &&
                        fp.x87_control_word == final_fp.x87_control_word,
                    "declined after floating-point arithmetic");
            require(same(entry, s.save()) && before == bank.checkpoint() && pc == was && count == serial->load(),
                    "refusal mutated");
        }
#ifdef HALO2_TEST_ACCELERATION_STORES
        else {
            require(expected.size() == 21 && stream.n == 21 && count + 21 == serial->load(), "direct save count");
            for (unsigned i = 0; i < stream.n; ++i) {
                const auto &e = stream.entries[i];
                const auto &d = expected[i];
                require(d.instruction == e.pc && d.address == e.at && e.width == d.before.size() &&
                            e.width == d.written.size() && e.before == Record::value(d.before.data(), e.width) &&
                            e.after == Record::value(d.written.data(), e.width),
                        "direct store differs");
                ++direct_stores;
            }
        }
#endif
        return ok;
    }
    void invoke(Caller &state) {
        auto dispatch = [](Caller &s, Word entry, Word site, bool tail) { s.required(site, entry, tail); };
        native_object_component_tick::Frame<Caller, decltype(dispatch)> frame(
            state, dispatch, nullptr, trace || observer ? nullptr : &pc);
        frame.acceleration_slice([&](Caller &s, Word *cursor, query::Acceleration input) {
            return attempt(s, cursor, input);
        });
    }
    Result run(bool candidate) {
        Serial sn(bank,
                  mode == Mode::every_store ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
        auto permit = owner(sn);
        const auto before = sn.load();
        physics_step_detail::FpScope fp(*input.floating_point);
        Caller state{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);
        if (mode == Mode::bad_state) state.gp[0] = 6;
        if (mode == Mode::bad_branch) state.flags.zf = true;
        if (mode == Mode::shadow) services.required_owner_policy.matches = nullptr;
        if (mode == Mode::other) services.instruction_cursor.executor = {};
        std::string fault;
        {
            std::optional<motion::Scope<Fixture>> vectors, second;
            auto motion_owner = permit;
            Word alternate{};
            auto altered = *input.floating_point;
            Services replacement;
            if (mode == Mode::vector_span) motion_owner.low++;
            if (mode == Mode::vector_output)
                motion_owner.unwatched = [](const void *, Word, std::size_t) noexcept { return true; };
            if (mode == Mode::vector_mask) altered.mxcsr = 0;
            if (mode == Mode::vector_cursor) {
                Owner m{bank, sn, permit.receipts, alternate, permit.low, permit.high, permit.unwatched};
                vectors.emplace(m, services, *this, altered);
            } else if (mode != Mode::no_vector)
                vectors.emplace(motion_owner, mode == Mode::vector_service ? replacement : services, *this,
                                altered);
            if (mode == Mode::vector_nested) second.emplace(permit, services, *this, altered);
            std::optional<motion::Provider> copy;
            if (mode == Mode::vector_copy && motion::Provider::current) {
                copy = *motion::Provider::current;
                motion::Provider::current = &*copy;
            }
            std::optional<query::Scope<Fixture>> outer, inner;
            if (candidate) outer.emplace(permit, services, *this);
            if (candidate && mode == Mode::nested) inner.emplace(permit, services, *this);

            try {
                invoke(state);
            } catch (const std::exception &e) {
                fault = e.what();
            }
        }
        require(!query::Provider::current && !motion::Provider::current, "scope leaked");
        return {state.save(), pc, calls, sn.load() - before, bank.checkpoint(), events, stores, fault};
    }
};
std::vector<Store> stream(const Json &row) {
    std::vector<Store> result;
    for (const auto &w : row.at("stores")) result.push_back({w[0], w[1], decode(w[2]), decode(w[3])});
    return result;
}
struct Compare {
    Json af = Json::array();
    unsigned physical{}, observed{}, prefixes{}, controls{}, faults{}, omitted{}, checked{}, direct{};
    void validate(const Json &row, Fixture &f, const Result &result) {
        auto expected = f.input;
        expected.gp = row.at("final_gp");
        expected.eflags = row.at("final_eflags");
        expected.xmm = row.at("final_xmm");
        floating(expected, row.at("final_fp"));
        // SHL with a count of five leaves AF undefined. Preserve the exact
        // difference seen on hardware at this checked interruption only.
        // The full packet comparison of candidate vs checked above remains exact.
        if (f.mode == Mode::stop && expected.eflags == 0x256u && result.abi.eflags == 0x246u &&
            (result.cursor == 0x1d92ce || result.cursor == 0x1d92d2 || result.cursor == 0x1d9095 ||
             result.cursor == 0x1d9096 || result.cursor == 0x1d909a)) {
            af.push_back({row.at("name"), expected.eflags, result.abi.eflags});
            expected.eflags = 0x246u;
        }
        if (!same(expected, result.abi)) {
            differences(expected, result.abi);
            throw std::runtime_error("Original CPU differs " + row.at("name").get<std::string>());
        }
        const auto stores = stream(row);
        require(row.contains("stop") != result.fault.empty() && result.cursor == row.at("exit"),
                "unexpected stop");
        require(result.writes == stores.size(), "physical count");
        if (f.mode == Mode::observed) {
            require(result.stores == stores, "physical order");
            observed += stores.size();
        }
        for (const auto &region : row.at("banks")) {
            auto bytes = decode(region.at("before"));
            const Word base = region.at("address");
            for (const auto &w : stores) {
                const auto offset = w.address - base;
                if (offset >= bytes.size()) continue;
                require(std::equal(w.before.begin(), w.before.end(), bytes.begin() + offset),
                        "bad starting word");
                std::copy(w.written.begin(), w.written.end(), bytes.begin() + offset);
            }
            if (f.gap >= base && f.gap - base < bytes.size()) continue;
            std::vector<std::byte> actual(bytes.size());
            f.bank.read(base, actual);
            require(actual == bytes, "physical bank");
        }
        if (row.contains("stop"))
            ++prefixes;
        else
            ++physical;
    }
    void pair(const Json &row, Mode mode, Word stop = 0, bool xbe = false) {
        Fixture f(row, mode, stop), g(row, mode, stop);
        auto a = f.run(false), b = g.run(true);
        const bool full = std::getenv("EXPECT_DISABLED") == nullptr;
        const bool eligible = mode == Mode::normal && row.at("direct").get<bool>() && full;
        if (!same(a.abi, b.abi) || a.memory != b.memory || a.cursor != b.cursor || a.writes != b.writes ||
            a.events != b.events || a.stores != b.stores || a.fault != b.fault ||
            a.calls != b.calls + Word(eligible)) {
            std::cerr << row.at("name") << " mode " << int(mode) << " stop " << std::hex << stop << " old/new "
                      << a.calls << "/" << b.calls << " writes " << a.writes << "/" << b.writes << " pc "
                      << a.cursor << "/" << b.cursor << " failure " << a.fault << "/" << b.fault << " events "
                      << a.events.size() << "/" << b.events.size() << "\n";
            differences(a.abi, b.abi);
            throw std::runtime_error("checked differs");
        }
        if (xbe) {
            validate(row, f, a);
            validate(row, g, b);
        }
        if (mode == Mode::normal) {
            direct += eligible;
            checked += !eligible;
        } else
            ++controls;
        if (!b.fault.empty()) ++faults;
        if (mode == Mode::before) require(!b.fault.empty() && b.writes == stop - 1, "guard prefix");
        if (mode == Mode::after) require(!b.fault.empty() && b.writes == stop, "store prefix");
        if (mode == Mode::missing || mode == Mode::missing_method || mode == Mode::stop ||
            mode == Mode::readonly || mode == Mode::platform_stop)
            require(!b.fault.empty(), "expected failure");
        if (mode == Mode::motion_guard || mode == Mode::output_readonly)
            require(!b.fault.empty() && b.writes == 20, "second MOVAPS half");
        if (mode == Mode::bad_branch) require(b.writes == 0 && b.calls == 0, "fixed caller branch");
        if (mode == Mode::replacement) require(b.abi.gp[0] == 0x12345678, "replacement");
    }
    Json run(const Json &rows) {
        for (const auto &r : rows) {
            if (r.contains("stop")) {
                pair(r, Mode::stop, r.at("stop"), true);
                continue;
            }
            pair(r, Mode::normal, 0, true);
            pair(r, Mode::observed, 0, true);
            if (r.at("k") != 0) continue;
            for (unsigned n = 1; n <= r.at("stores").size(); ++n) {
                pair(r, Mode::before, n);
                pair(r, Mode::after, n);
            }
            for (unsigned n = unsigned(Mode::readonly); n < unsigned(Mode::count); ++n) pair(r, Mode(n));
            for (Word a : {0x61000700u, 0x61000740u, 0x61000744u, 0x61000748u, 0x61000950u, 0x6100057cu,
                           0x61000584u, 0x61000a29u, 0x620008b0u, 0x620008b4u, 0x620008b8u}) {
                pair(r, Mode::missing, a);
                ++omitted;
            }
        }
#ifdef HALO2_TEST_ACCELERATION_STORES
        require(direct_stores == 21 * direct, "saves");
#endif
        Json totals{{"trace_af", af},          {"unchanged_refusals", refusals},
                    {"completions", physical}, {"recorded_stores", observed},
                    {"prefixes", prefixes},    {"controls", controls},
                    {"faults", faults},        {"missing", omitted},
                    {"checked", checked},      {"direct", direct}};
#ifdef HALO2_TEST_ACCELERATION_STORES
        totals["ordered_stores"] = direct_stores;
#endif
        return totals;
    }
};
} // namespace
int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::cout << Compare{}.run(Json::parse(std::ifstream(argv[1]))).dump() << '\n';
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
