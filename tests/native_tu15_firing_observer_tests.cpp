#include "native_tu15_movement_differential.hpp"
#include "native_tu15_particle_birth_observer_fixture.hpp"
#include "gameplay/units/native_tu15_effect_runtime.hpp"
#include "gameplay/units/native_tu15_effect_runtime_firing.hpp"
#include "gameplay/units/native_tu15_effect_combat.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "rendering/effects/native_tu15_effect_observer_unlink_17a4a0.hpp"
#include "physics/runtime/native_tu15_object_ancestry.hpp"
#include "rendering/effects/native_tu15_packed_color.hpp"
#include "gameplay/units/native_tu15_role_check.hpp"
#include "gameplay/units/native_tu15_effect_activity.hpp"
#include "gameplay/units/native_tu15_effect_element.hpp"
#include "gameplay/units/native_tu15_effect_follow.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_evaluate_particle_property_input.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
#include "firing_fixtures.inc"

namespace {
Word entry;
constexpr Word output = 0x20221020;

void service(WorldState& s, Word target, Word site = 0) {
#ifdef FIRING_SERVICES
    if (entry == 0x18cdd0 || entry == 0x223b20) {
        queue_inputs::child(s, target, site);
        return;
    }
#endif
    const auto after = r(s.memory, s.gp[4], 4);
    if (after == reject_child) {
        s.gp[1] = 0xfee18336;
        s.flags.minus(1, 3, 4);
        throw std::runtime_error("Interrupted firing service");
    }
    if (entry == 0x17a4a0) {
        log_call(mix(entry_hash(s, target), after));
        s.gp[0] = s.gp[1] = s.gp[2] = policy;
        s.flags.logic(policy, 4);
        s.pop();
    } else if (entry == 0x17c5c0) {
        inputs_17c5c0::stub(s, target);
    } else if (entry == 0x17bd40) {
        inputs_17bd40::stub(s, target);
    } else if (entry == 0x17c370) {
        inputs_17c370::stub(s, target);
    } else if (entry == 0x17ba50) {
        inputs_17ba50::stub_child(s, target, site);
    } else if (target == 0x252100) {
        // Distinct return per input and visible observer writes. The child
        // may change every volatile register used by the upper loop.
        const auto digest = entry_hash(s, target);
        log_call(digest);
        w(s.memory, s.observe, 0x17b0a3, output + 0x80, 4, Word(digest));
        w(s.memory, s.observe, 0x17b0a9, output + 0x84, 4, Word(digest >> 32));
        s.gp[0] = s.gp[1] = s.gp[2] = Word(digest);
        s.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(int(digest)));
        s.pop();
    } else if (entry == 0x17beb0) {
        parts::stub(s, target, target == 0x158290 ? 0 : target == 0x17bd40 ? 1 : 5);
    } else if (entry == 0x24ffe0) {
        curve::curve_child(s, target, site);
    } else if (entry == 0x252100) {
        inputs::stub_child(s, target, site);
#ifdef FIRING_SERVICES
    } else if (entry == 0x18f1a0) {
        placement_inputs::sound_child(s, target);
    } else if (entry == 0x1902e0) {
        relation_inputs::stub(s, target);
#endif
    } else {
        events::child(s, target, site);
        return;
    }
    returns.insert(after);
    if (after == trace_after) activate_trace();
}
void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected firing tail");
    service(s, target, site);
}
#include "firing_bodies.inc"

#ifdef FIRING_SERVICES
void original_13de70(WorldState& s) { log_call(authored_entries::prefix(s)); }
bool candidate_13de70(WorldState& s) {
    const auto next = halo2::native_authored_function_detail::bridge(
        s, authored_entries::prefix, authored_entries::canonical_branch);
    if (next == halo2::native_authored_function::retained_entry) return false;
    log_call(next);
    return true;
}
void original_13e0d2(WorldState& s) { authored_entries::clamp(s); }
bool candidate_13e0d2(WorldState& s) {
    return halo2::native_authored_function_detail::bridge_clamp(s, authored_entries::clamp);
}
#endif

Case fixture(std::mt19937& rng, unsigned n) {
    switch (entry) {
#ifdef FIRING_SERVICES
    case 0x13de70: return function_inputs::author(rng, n);
    case 0x13e0d2: {
        auto c = function_inputs::author(rng, n);
        c.abi.gp[4] -= 0x1c;
        return c;
    }
    case 0x223b20:
    case 0x18cdd0: return queue_inputs::fixture(rng, n, entry);
    case 0x1902e0: {
        auto c = relation_inputs::author(rng, n);
        c.policy = n;
        return c;
    }
    case 0x18f1a0: {
        std::mt19937_64 fp_rng(rng());
        return placement_inputs::fixture(entry, n, rng, fp_rng);
    }
#endif
    case 0x17beb0: return parts::author(rng, n);
    case 0x17bd40: return inputs_17bd40::author(rng, n);
    case 0x17c370: return inputs_17c370::author(rng, n);
    case 0x17ba50: return inputs_17ba50::author(rng, n);
    case 0x17c5c0: return inputs_17c5c0::author(rng, n);
    case 0x17e100: return inputs_17e100::author(rng, n);
    case 0xbcfe0: return inputs_bcfe0::author(rng, n);
    case 0x18bbc0: return inputs_18bbc0::author(rng, n);
    case 0x145560: {
        Case c;
        constexpr Word stack = 0x20110804, lhs = 0x20222000, rhs = lhs + 0x1000;
        random_abi(rng, c, stack);
        for (Word i = stack - 128; i <= stack + 64; i += 4) c.memory.put(i, rng());
        for (const auto at : {lhs, rhs, output})
            for (Word offset = 0; offset < 64; offset += 4) c.memory.put(at + offset, rng());
        c.abi.gp[1] = lhs;
        c.abi.gp[2] = n % 7 == 0 ? lhs : rhs;
        constexpr Word destinations[] = {output, lhs, rhs, lhs + 4, rhs + 4, stack + 4};
        c.memory.put(stack + 4, destinations[n % std::size(destinations)]);
        return c;
    }
    case 0x17a4a0: {
        Case c;
        constexpr Word stack = 0x20110804, data = 0x20230000, record = data + 0x1000;
        constexpr Word lights = data + 0x2000, linked = data + 0x3000;
        random_abi(rng, c, stack);
        for (Word i = stack - 64; i <= stack + 32; i += 4) c.memory.put(i, rng());
        c.policy = rng();
        const auto shape = n % 16;
        c.abi.gp[0] = shape == 0 ? 0xffffffffu : 0xfef90001u;
        auto& m = c.memory;
        m.put(0x4f720c, data);
        m.put(data + 0x38, shape == 1 ? 1 : 2);
        m.put(data + 0x24, 0x108);
        m.put(data + 0x44, record - 0x108);
        m.put(record, shape == 2 ? 0 : shape == 3 ? 0x3333 : 0xfef9, 2);
        m.put(record + 2, rng(), 2);
        m.put(record + 8, n & 1 ? 0x24000002 : 0xffffffffu);
        m.put(0x4f9b5c, lights);
        m.put(lights + 0x44, lights + 0x100);
        m.put(lights + 0x134, rng());
        m.put(record + 0xfc, shape < 7 ? 0xffffffffu : 2);
        m.put(record + 0x100, shape < 9 ? 0xffffffffu : 0x55000000);
        m.put(0x51df74, linked);
        m.put(linked + 0x44, linked + 0x100);
        for (unsigned i = 0; i <= n % 4; ++i) {
            const Word row = linked + 0x100 + 0x54 * i;
            m.put(row + 0x0c, rng());
            m.put(row + 0x3c, i == n % 4 ? 0xffffffffu : i + 1);
        }
        return c;
    }
    case 0x24ffe0: return curve::author(rng, n);
    case 0x252100: return inputs::author(rng, n);
    case 0x176a40: {
        Case c;
        constexpr Word stack = 0x20110804;
        random_abi(rng, c, stack);
        for (Word i = stack - 64; i <= stack + 32; i += 4) c.memory.put(i, rng());
        constexpr Word masks[]{0, 1, 3, 0x1fff, 0x81001080, 0x80000000};
        c.memory.put(stack + 4, n < std::size(masks) ? masks[n] : Word(rng()));
        c.memory.put(stack + 20, output);
        c.memory.put(output, 0);
        return c;
    }
    default: return events::fixture(rng, n, entry);
    }
}

// The actual borrowed observer must retain its identity. Record committed
// writes through the backing so a tee cannot accidentally authorize itself.
struct Recording : Bank {
    using Bank::Bank;
    Result* result{};
    void write(Word at, std::span<const std::byte> input) override {
        SourcePhysicsContactRecordStore store;
        store.instruction = result->cursor;
        store.address = at;
        store.before.resize(input.size());
        Memory::read(at, store.before);
        Bank::write(at, input);
        store.written.assign(input.begin(), input.end());
        result->stores.push_back(std::move(store));
    }
};

using Original = void (*)(WorldState&);
using Native = bool (*)(WorldState&);
Result run(Recording& memory, const Case& c, unsigned n, Original original, Native native,
           Word resume, unsigned change) {
    Result result;
    memory.result = &result;
    std::fenv_t saved;
    std::fegetenv(&saved);
    bool tracing = false;
    SourcePhysicsContactRecordObserver outer;
    SourceWeaponEffectPresentation parent, birth;
    NativeWeaponEffectBirthColorCollector a(parent, outer);
    auto first = a.borrow();
    NativeWeaponEffectBirthColorCollector b(birth, a.observer());
    auto second = b.borrow();
    const auto& observer = n & 1 ? b.observer() : a.observer();
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = events::required;
#ifdef FIRING_SERVICES
    if (entry == 0x18cdd0) services.required_owner = queue_inputs::required;
    services.reciprocal_sqrt = c.reciprocal_sqrt;
#endif
    services.instruction = [&](Word pc) {
        result.cursor = pc;
        if (tracing) result.instructions.push_back(pc);
        // A changed outer observer resumes in the original body. Its
        // REP MOVSD calls the instruction service after each completed cell.
        else if (native && !(outer && (pc == 0x17b4b3 || pc == 0x18ce9c)
                              && !result.stores.empty() && result.stores.back().instruction == pc))
            throw std::runtime_error("Unexpected firing callback");
    };
    auto& cursor = services.instruction_cursor;
    cursor.position = &result.cursor;
    cursor.executor = std::this_thread::get_id();
    cursor.callback_type = &services.instruction.target_type();
    cursor.service_sites = halo2::native_census_detail::service_sites;
    cursor.literal_service_sites = true;
    if (change == 0) cursor.first_trace = &tracing;
    if (change == 1) cursor.second_trace = &tracing;
    trace_after = resume;
    activate_trace = [&] {
        if (change <= 1) tracing = true;
        if (change == 2) services.instruction = [&](Word pc) {
            result.cursor = pc;
            result.instructions.push_back(pc);
        };
        if (change == 3) {
            outer = [&](const auto& e) { result.calls.push_back(mix(e.instruction, e.address)); };
        }
    };
    std::optional<SourceEffectCompiledSymbolsTu15> lease;
    if (entry == 0x17b1f0 && (n & 1)) lease.emplace(memory, events::source_namespace);
    WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(c.abi);
    _mm_setcsr(c.mxcsr);
    policy = c.policy;
    call_log = &result.calls;
    try {
        if (native) result.admitted = native(state);
        else original(state);
    } catch (const std::exception& e) { result.fault = e.what(); }
    call_log = nullptr;
    if (entry == 0x176a40 && parent.colors_observed) {
        if (n & 1 && (!birth.colors_observed || parent.colors.a != birth.colors.a || parent.colors.b != birth.colors.b))
            throw std::runtime_error("Lost nested colors");
        result.calls.push_back(mix(parent.colors.a, parent.colors.b));
    }
    result.mxcsr = _mm_getcsr();
    result.abi = state.save();
    std::fesetenv(&saved);
    trace_after = 0;
    activate_trace = {};
    return result;
}

void check_entry(Word pc, unsigned requested, Original original, Native native, const char* owner = "",
                 Original raw = nullptr) {
    entry = pc;
    std::mt19937 rng(pc);
    std::set<Word> resumed;
    unsigned count{}, faults{}, children{}, stores{}, direct{}, views{};
    unsigned full_stack_refusals{};
    for (unsigned n = 0; n < requested; ++n) {
        auto c = fixture(rng, n);
        if (!n) check_birth_observer_refusals(c, native);
        if (pc == 0x18bbc0 && c.abi.x87_depth == 8) {
            Recording idle(c.memory), attempted(c.memory);
            const auto before = run(idle, c, n, [](WorldState&) {}, nullptr, 0, 0);
            const auto after = run(attempted, c, n, original, native, 0, 0);
            if (after.admitted || !after.fault.empty() || after.cursor || !attempted.log.empty() ||
                !after.stores.empty() || !after.calls.empty() || before.mxcsr != after.mxcsr ||
                !same_abi(before.abi, after.abi) || !idle.same(attempted))
                throw std::runtime_error("Full x87 stack was consumed by the color collector");
            ++full_stack_refusals;
            continue;
        }
        auto compare = [&](Storage storage, std::size_t reject = 0, Word resume = 0, unsigned change = 0) {
            Recording left(c.memory), right(c.memory, storage);
            left.reject = right.reject = reject;
            returns.clear();
            const auto expected = run(left, c, n, original, nullptr, resume, change);
            const auto actual = run(right, c, n, original, native, resume, change);
            if (raw && !reject) {
                Recording baseline(c.memory);
                const auto unmodified = run(baseline, c, n, raw, nullptr, resume, change);
                if (!match(entry, n, unmodified, baseline, actual, right))
                    throw std::runtime_error("Raw firing differential failed");
            }
            if (!match(entry, n, expected, left, actual, right))
                throw std::runtime_error("Firing differential failed");
            if (resume && change < 3 && (actual.instructions.empty() || actual.instructions.front() != resume)) {
                std::fprintf(stderr, "%x case %u trace %u got %x expected %x (%s)\n", entry, n,
                    change, actual.instructions.empty() ? 0 : actual.instructions.front(), resume, actual.fault.c_str());
                throw std::runtime_error("Wrong firing continuation");
            }
            if ((reject || reject_child) && expected.fault.empty())
                throw std::runtime_error("Missed firing fault");
            ++count;
            faults += !expected.fault.empty();
            children += expected.calls.size();
            stores += expected.stores.size();
            direct += storage == Storage::pages && right.log.size() < left.log.size();
            views += right.views;
            return left.log.size();
        };
        const auto steps = compare(Storage::ordered);
        const auto sites = returns;
        compare(Storage::pages);
        compare(Storage::view);
        if (n < 32) {
            for (std::size_t i = 1; i <= steps; ++i) compare(Storage::ordered, i);
        }
        for (const auto after : sites) {
            if (!resumed.insert(after).second) continue;
            reject_child = after;
            compare(Storage::ordered);
            reject_child = 0;
            for (unsigned change = 0; change < 4; ++change)
                compare(Storage::ordered, 0, after, change);
        }
    }
    std::printf(R"({"entry":"%x%s","compared":%u,"faults":%u,"children":%u,"stores":%u,)"
                R"("resumed":%zu,"direct":%u,"views":%u,"full_stack_refusals":%u})" "\n",
                entry, owner, count, faults, children, stores, resumed.size(), direct, views, full_stack_refusals);
    std::fflush(stdout);
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    const auto requested = unsigned(std::stoul(argv[1]));
    SourceEffectCompiledSymbolsTu15 symbols(events::source_namespace, true, events::name_of);
#include "firing_owners.inc"
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
