#include "native_tu15_update_query_harness.hpp"
#include "physics/runtime/native_tu15_update_support.hpp"
#include "physics/runtime/native_tu15_world_float_controls.hpp"
#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"

using namespace update_query_harness;
namespace {
using halo2::physics_vehicle_motion_math_detail::MathState;
constexpr Word stack = 0x22000c00, params = 0x20000120, first = 0x20010840, second = 0x20020b80,
    timer = 0x20030d80, rate = 0x20040628, marker = 0x20050200, pool = 0x20060300, records = 0x20070130,
    provider = 0x20080d20, table = 0x20090100, rows = 0x200a0fe8, query = 0x40ee00;

// Tag the entry of each real floating-point child by its return address
// so that a newly enabled trace can be tested at each parent continuation.
void child_entry(MathState &s, Word target) {
    const auto ret = r(s.memory, s.gp[4]);
    log_call(mix(entry_hash(s, target), ret));
    w(s.memory, s.observe, ret, marker, 4, target);
}

void dispatch(MathState &s, Word target, Word site, bool tail) {
    if (target != query || tail || site != 0x183d34) throw std::runtime_error("Unexpected query");
    const auto ret = r(s.memory, s.gp[4]), record = r(s.memory, s.gp[4] + 4);
    auto hash = mix(mix(entry_hash(s, target), ret), record);
    for (Word n = 0; n < 24; n += 4) hash = mix(hash, r(s.memory, record + n));
    log_call(hash);
    w(s.memory, s.observe, ret, marker, 4, target);
    _mm_setcsr(_mm_getcsr() | 0x21);
    s.gp[0] = 0xc0ffee;
    s.gp[1] = 0x50;
    s.gp[2] = s.flags.logic(0, 4);
    if (policy % 16 == 10) throw std::runtime_error("Query rejected");
    s.gp[4] += 8;
}

#include "support.inc"

// Use the Phantom composition's real vehicle table, including child
// instructions. Only the two small CRT helpers have their own cursor
// provider and may deliver a callback before the caller starts tracing.
template<auto Body>
auto composed(MathState &state) {
    auto source = state.services;
    if (const auto *live = state.live_instruction_cursor()) {
        source.instruction = [&, live](Word pc) {
            if (pc >= 0x32b26c && pc <= 0x32b407 &&
                !(live->first_trace && *live->first_trace) && !(live->second_trace && *live->second_trace)) {
                *live->position = pc;
                return;
            }
            state.services.instruction(pc);
        };
        source.instruction_cursor.callback_type = &source.instruction.target_type();
    }
    auto bound = source;
    const PhysicsInstructionRemapTu15 remap{&source, vehicle_sites};
    bound.instruction = remap;
    SourcePhysicsContactRecordObserver observe;
    if (state.observe) observe = [&](const auto &store) {
        auto actual = store;
        // Synthetic child markers already use the relocated return PC.
        if (actual.address != marker) {
            const auto *row = remap.find(actual.instruction);
            if (!row) throw std::runtime_error("Unbound fixture store");
            actual.instruction = row->value;
        }
        state.observe(actual);
    };
    MathState wrapped{state.memory, observe, bound, state.image};
    wrapped.load(state.save());
    try {
        if constexpr (std::is_void_v<decltype(Body(wrapped))>) {
            Body(wrapped);
            state.load(wrapped.save());
        } else {
            const bool result = Body(wrapped);
            state.load(wrapped.save());
            return result;
        }
    } catch (...) {
        state.load(wrapped.save());
        throw;
    }
}

Case fixture(Word, unsigned, std::mt19937 &, std::mt19937_64 &);
template<class Native>
void refuse_wrong_map(Word pc, Word count, Native native) {
    std::mt19937 rng(pc);
    std::mt19937_64 random_fp(pc);
    auto c = fixture(pc, 1, rng, random_fp);
    const auto *first = PhysicsInstructionRemapTu15{nullptr, vehicle_sites}.find(pc);
    std::vector<PhysicsInstructionRemapTu15::Binding> map(first, first + count);
    for (Word i = 0; i < count; ++i) {
        Bank memory(c, false, 0);
        map[i].value ^= 1;
        auto attempt = [&](MathState &state) {
            auto bound = state.services;
            bound.instruction = PhysicsInstructionRemapTu15{&state.services, map};
            MathState probe{state.memory, state.observe, bound, state.image};
            probe.load(state.save());
            return native(probe);
        };
        const auto result = execute<MathState>(memory, c, true, attempt, [](auto &) {});
        if (result.admitted || !memory.events.empty() || !result.fault.empty())
            throw std::runtime_error("Invalid vehicle cursor mapping accepted");
        map[i].value ^= 1;
    }
}

// With no downstream instruction service, a valid remap performs no
// notifications. Keep the same floating stack, return read and faults.
void silent_remainder(unsigned cases) {
    constexpr Word entry = 0x32e3f8;
    std::mt19937 rng(entry);
    std::mt19937_64 fp_rng(entry);
    for (unsigned i = 0; i < cases; ++i) {
        auto c = fixture(entry, i, rng, fp_rng);
        const bool ordinary = (i & 1) != 0;
        Bank a(c, ordinary, 0), b(c, ordinary, 0);
        auto invoke = [](MathState &state, bool candidate) {
            SourcePhysicsWorldRuntimeServices empty, bound;
            bound.instruction = PhysicsInstructionRemapTu15{&empty, vehicle_sites};
            SourcePhysicsContactRecordObserver observe;
            MathState wrapped{state.memory, observe, bound, state.image};
            wrapped.load(state.save());
            try {
                if (candidate) {
                    if (!vehicle::candidate::run_32e3f8(wrapped)) return false;
                } else vehicle::original::run_32e3f8(wrapped);
            } catch (...) {
                state.load(wrapped.save());
                throw;
            }
            state.load(wrapped.save());
            return true;
        };
        const auto run = [&](Bank &memory, bool candidate) {
            return execute<MathState>(memory, c, true, [&](auto &s) { return invoke(s, candidate); }, [](auto &) {});
        };
        const auto reference = run(a, false);
        const auto native = run(b, true);
        if ((!native.admitted && native.fault.empty()) || reference.fault != native.fault ||
            !same_abi(reference.abi, native.abi) || reference.mxcsr != native.mxcsr ||
            !a.same(b) || (!ordinary && a.events != b.events) || !native.instructions.empty())
            throw std::runtime_error("Empty vehicle service changed the remainder return");
    }
}

Word trace_target(Word pc, Word n) {
    constexpr Word sites[]{0x185130, 0x185157, 0x185171, 0x185180};
    return pc == 0x183c50 && n < std::size(sites) ? sites[n] : 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    const Word k = n % 16;
    auto &m = c.memory;
    m.put(stack, rng());
    if (pc == 0xda150) {
        const Word decay = k == 13 ? params + 0xea8 : params;
        auto &gp = c.abi.gp;
        gp[6] = timer;
        gp[7] = first;
        gp[3] = k == 14 ? first : second;
        gp[2] = k == 2 || k == 15 ? 0 : decay;
        m.put(0x46a11c, u(0.8f));
        m.put(0x46a0ec, u(0.00001f));
        m.put(0x46a0d0, u(1.f));
        m.put(0x51df54, rate);
        m.put(rate + 2, k == 8 ? 0 : k == 9 ? 0xffff : 30, 2);
        m.put(timer, k == 0 ? 255 : k == 1 ? 127 : k == 2 ? 128 : k == 3 ? 0 : 100, 1);
        m.put(first, k == 6 ? u(0.f) : k >= 10 ? special_float(fp_rng) : u(0.2f));
        m.put(second, k == 7 ? u(-0.1f) : k >= 10 ? special_float(fp_rng) : u(0.7f));
        m.put(decay + 0x30, k == 4 ? u(6.f) : k == 12 ? special_float(fp_rng) : u(0.15f));
        m.put(decay + 0x34, k == 5 ? u(-1.f) : k == 11 ? special_float(fp_rng) : u(0.1f));
        m.put(decay + 0x38, k == 1 ? u(10.f) : k == 15 ? special_float(fp_rng) : u(0.025f));
        m.put(decay + 0x3c, k == 6 ? u(0.f) : k == 10 ? special_float(fp_rng) : u(0.6f));
        m.put(stack + 4, k == 5 || k == 8 || k == 13 ? 1 : 0);
        if (n >= 32 && n % 43 == 0) m.drop(decay + 0x3c);
    } else if (pc == 0x159ef0) {
        const Word player = k == 8 ? 33 : 1;
        c.abi.gp[1] = 0xaced0000 | player;
        m.put(stack + 4, k == 0 ? 1 : 2);
        m.put(0x4f54f4, pool);
        m.put(pool + 0x44, records);
        m.put(records + player * 0x21c + 0xc1, k == 4 ? 0xff : k == 5 ? 4 : k % 4, 1);
        m.put(0x4f3218, provider);
        m.put(provider + 0x180, k % 5 ? 7 : 3);
        m.put(0x51df9c, table);
        m.put(table, k < 8 ? 0 : 2, 2);
        m.put(provider + 0x22c, k == 8 ? 2 : 0, 1);
        m.put(provider + 0x1c4, k % 4);
        constexpr Word cases[]{0x15b377, 0x15b383, 0x15b38f, 0x15b397};
        m.put(0x15b39c + k % 4 * 4, k == 13 ? 0x555 : k == 14 ? 0x16097c : cases[k % 4]);
        m.put(0x46a0d0, k == 1 ? special_float(fp_rng) : u(1.f));
        m.put(0x46a0e4, special_float(fp_rng));
        m.put(0x46a13c, special_float(fp_rng));
        m.put(0x46a0cc, special_float(fp_rng));
        m.put(0x46a130, special_float(fp_rng));
        if (n >= 32 && n % 43 == 0) m.drop(records);
    } else if (pc == 0x183c50) {
        c.census_child_range = {0x3276fc, 0x327897};
        m.put(marker, 0);
        m.put(stack + 4, 0xaaaa0001);
        m.put(stack + 8, special_float(fp_rng));
        m.put(stack + 12, rows);
        m.put(stack + 16, k == 0 ? 0 : k == 1 ? 0xffffffffu : k == 2 ? 1 : 3);
        m.put(0x52be5c, pool);
        m.put(pool + 0x44, records);
        m.put(records + 160 + 4, k == 5 ? 0 : 0x20);
        m.put(records + 160 + 0x98, k == 4 ? 0 : provider);
        m.put(provider, table);
        m.put(table + 0x2c, query);
        m.put(0x55d728, rng(), 2);
        m.put(0x45695c, u(1.f));
        for (Word i = 0; i < 3 * 60; i += 4) m.put(rows + i, rng());
        if (n >= 32 && n % 47 == 0) m.drop(table);
    }
    if (n >= 32 && n % 41 == 0) m.drop(stack);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    const bool reference = mode == "reference";
    if (reference) setenv("HALO2_REFERENCE_UPDATE_SUPPORT", "1", 1);
    set_mode(mode, "HALO2_VERIFY_UPDATE_SUPPORT");
    check(0xda150, damage::original::run_da150, damage::candidate::run_da150, cases, reference, fixture, trace_target, 16);
    check(0x159ef0, damage::original::run_159ef0, damage::candidate::run_159ef0, cases, reference, fixture, trace_target, 16);
    check(0x183c50, vehicle::original::run_183c50, vehicle::candidate::run_183c50, cases, reference, fixture, trace_target, 8);
    check(0x32e3f8, vehicle::original::run_32e3f8, vehicle::candidate::run_32e3f8, cases, reference, fixture, trace_target);
    if (!census_mode) {
        check(0x183c50, composed<vehicle::original::run_183c50>, composed<vehicle::candidate::run_183c50>,
              cases, reference, fixture, trace_target, 8);
        check(0x32e3f8, composed<vehicle::original::run_32e3f8>, composed<vehicle::candidate::run_32e3f8>,
              cases, reference, fixture, trace_target);
        if (!reference) {
            refuse_wrong_map(0x183c50, 76, vehicle::candidate::run_183c50);
            refuse_wrong_map(0x32e3f8, 4, vehicle::candidate::run_32e3f8);
            silent_remainder(cases);
        }
    }
    return report(8, reference) ? 0 : 1;
}
