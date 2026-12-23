#include "native_tu15_movement_differential.hpp"
#include "gameplay/units/native_tu15_frame_death_attachment.hpp"
#include "gameplay/units/native_tu15_frame_death_constraints.hpp"
#include "gameplay/units/native_tu15_frame_death_contributions.hpp"
#include "gameplay/units/native_tu15_frame_death_inventory.hpp"
#include "gameplay/units/native_tu15_frame_death_unit.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;

// Stand in for the external first-person recipient. Its callback precedes
// the first push and can reject or change the live instruction callable.
void halo2::SourceFirstPersonActionObserverTu15::entry(
        const SourcePhysicsContactMemory& memory, const SourcePhysicsWorldRuntimeAbi& abi,
        const SourcePhysicsWorldRuntimeServices&) {
    constexpr Word entry = 0x16b736;
    returns.insert(entry);
    auto hash = mix(entry, abi.eflags);
    for (Word value : abi.gp) hash = mix(hash, value);
    log_call(mix(hash, r(memory, abi.gp[4], 4)));
    if (reject_child == entry) throw std::runtime_error("Interrupted first-person observer");
    if (trace_after == entry && activate_trace) activate_trace();
}

namespace {
constexpr Word stack = 0x20100c00, fs = 0x20120008, output = 0x10200030;
constexpr Word owner = 0x10000020, parameters = 0x10001400, first = 0x10002030, second = 0x10002100;
constexpr Word allocator = 0x10003000, table = 0x10004120, one = 0x3f800000, neg = 0xbf800000;
#include "native_tu15_frame_death_unit_fixtures.hpp"

void child(WorldState& s, Word target, Word pc = 0, bool tail = false) {
    auto& g = s.gp;
    const Word return_address = r(s.memory, g[4], 4);
    const Word boundary = tail ? target : return_address;
    returns.insert(boundary);
    log_call(mix(mix(entry_hash(s, target), return_address), pc | Word(tail) << 31));
    if (boundary == reject_child) {
        s.flags.minus(1, 2, 4);
        g[2] = 0x987654;
        throw std::runtime_error("Constraint callback interrupted");
    }
    if (tail) {
        if (target != 0x325af0 && target != 0x735190)
            throw std::runtime_error("Unexpected constraint tail service");
        if (target == trace_after && activate_trace) activate_trace();
        s.instruction_literal(target);
        g[0] = r(s.memory, g[4] + 4, 4);
        g[4] += target == 0x325af0 ? 4 : 8;
        return;
    }
    const auto put = [&](Word ptr, Word value) {
        w(s.memory, s.observe, target, ptr, 4, value);
    };
    const Word k = policy % 24;
    Word cleanup{};
    switch (return_address) {
    case 0x31d688:
        cleanup = 4;
        put(g[1] + 24, k);
        break;
    case 0x31d6e7: case 0x31d5a7: case 0x325d3c: case 0x325d47:
        cleanup = 4;
        if (k == 3) put(parameters + 4, first);
        if (k == 7) put(parameters + 8, 0x3245abcd);
        put(output, r(s.memory, g[4] + 4, 4));
        break;
    case 0x315c68: case 0x31cea8:
        if (k == 4) put(g[4] + 12, 1);
        if (k == 7) put(g[4] + 12, 0);
        break;
    case 0x315c82: case 0x31cec2:
        cleanup = 12;
        put(output, r(s.memory, g[4] + 8, 4));
        break;
    case 0x31d428: case 0x325a68:
        put(g[1], 0);
        break;
    default:
        unit_child(s, return_address, target, k);
        if (return_address == trace_after && activate_trace) activate_trace();
        return;
    }
    g[4] += 4 + cleanup;
    g[0] = 0xabc;
    g[1] = 0x18004010 + k;
    g[2] = 0x24008018 + k;
    s.flags.minus(k, 5, 4);
    s.xmm[0] = _mm_castsi128_ps(_mm_set_epi32(0x7895, 0x1298, 0x4657, 0xdead));
    if (return_address == trace_after && activate_trace) activate_trace();
}

void dispatch(WorldState& s, Word target, Word pc, bool tail) {
    child(s, target, pc, tail);
}

// GCC can commute MULPS under strict FP flags. This is visible when the
// two operands contain different NaNs (case 283 at 31D721). For just those
// stress inputs, fix the original destination to the Xbox operand order.
// The ordinary reference and the full Clang run use untouched intrinsics.
#if defined(__GNUC__) && !defined(__clang__)
inline __m128 reference_product(__m128 a, __m128 b) {
    const auto left = std::bit_cast<std::array<Word, 4>>(a);
    const auto right = std::bit_cast<std::array<Word, 4>>(b);
    for (unsigned i = 0; i < 4; ++i) {
        if ((left[i] & 0x7fffffff) <= 0x7f800000 ||
            (right[i] & 0x7fffffff) <= 0x7f800000 || left[i] == right[i]) continue;
        asm volatile("mulps %1,%0" : "+x"(a) : "x"(b));
        return a;
    }
    return _mm_mul_ps(a, b);
}
#define _mm_mul_ps reference_product
#endif
#include "callbacks.inc"
#if defined(__GNUC__) && !defined(__clang__)
#undef _mm_mul_ps
#endif

void axes(Memory& bank, unsigned n) {
    constexpr Word row_offsets[]{0x30, 0x40, 0x50, 0x70, 0x80};
    constexpr Word basis[]{1, 0, 1, 2, 0};
    std::mt19937_64 rng(n);
    for (Word row = 0; row != 5; ++row) {
        for (Word lane = 0; lane != 4; ++lane) {
            Word value = lane == basis[row] ? one : lane == 3 ? 0x40000000 : 0;
            if (n >= 24 && rng() % 5 == 0) value = special_float(rng);
            bank.put(owner + row_offsets[row] + lane * 4, value);
        }
    }
    bank.put(0x41c3bc, 0x3a800000);
    bank.put(0x46a0d0, one);
    bank.put(0x46a0e8, 0);
    bank.put(0x41c4c8, 0x40c90fdb);
    bank.put(owner + 0xc8, neg);
    bank.put(owner + 0xcc, one);
    switch (n % 24) {
    case 1: bank.put(owner + 0x50, one); break;
    case 2: bank.put(owner + 0x88, one); break;
    case 3: bank.put(owner + 0x40, 0); break;
    case 4: bank.put(owner + 0x54, 0); break;
    case 5: bank.put(owner + 0x78, 0); break;
    case 6: bank.put(owner + 0x34, 0); break;
    case 7: bank.put(owner + 0xc8, one); break;
    case 8: bank.put(owner + 0xcc, neg); break;
    case 9: bank.put(owner + 0xcc, 0x41900000); break;
    case 10: bank.put(owner + 0xc8, 0x7fc00432); break;
    case 11: bank.put(owner + 0x40, 0x7f800001); break;
    case 12: bank.put(owner + 0x54, 0x7f800000); break;
    case 13: bank.put(owner + 0x8c, 0xffc00020); break;
    case 14: bank.put(owner + 0xcc, 0x80000000); break;
    case 15: bank.put(owner + 0x50, 0x3a800000); break;
    case 16: bank.put(owner + 0x50, 0x3a7fffff); break;
    case 17: bank.put(owner + 0xcc, 0x7fc00221); break;
    case 18: bank.put(owner + 0x30, 0x807fffff); break;
    case 19: bank.put(0x41c3bc, 0x7f800000); break;
    case 20: bank.put(owner + 0xc8, 0); bank.put(owner + 0xcc, 0x40c90fdb); break;
    case 21: bank.put(owner + 0xc8, 0x80000000); bank.put(owner + 0xcc, 0); break;
    case 22: bank.put(owner + 0xc8, 0xc0490fdb); bank.put(owner + 0xcc, 0x40490fdb); break;
    default: break;
    }
}

Case make_case(Word entry, unsigned n) {
    Case c;
    std::mt19937 rng(entry ^ n);
    const Word k = n % 24;
    const Word frame = stack + (k & 3) * 4;
    random_abi(rng, c, frame);
    c.policy = n;
    c.abi.fs_base = fs;
    c.abi.gp[1] = owner;
    auto& m = c.memory;
    m.put(frame, 0xca18de00);
    m.put(frame + 4, parameters);
    m.put(fs, 0x1234de00);
    m.put(output, 0xaabbaabb);
    m.put(0x48c938, allocator);
    m.put(allocator, table);
    m.put(owner, table);
    m.put(owner + 4, k == 2 ? 0xffff : 0x1234, 2);
    m.put(first, table);
    m.put(second, table);
    m.put(table + 4, 0x735190);
    m.put(table + 20, 0x735110);
    m.put(table + 28, 0x735120);
    m.put(parameters, first);
    m.put(parameters + 4, second);
    m.put(parameters + 8, 0x18040056);
    for (Word i = 0; i != 36; ++i) m.put(parameters + 12 + 4 * i, Word(rng()));
    switch (entry) {
    case 0x31d710:
        axes(m, n);
        m.put(frame + 4, k == 23 ? owner + 0x44 : output);
        break;
    case 0x325aa0: m.put(owner + 12, k & 1 ? 0 : second); break;
    case 0x31cea0: case 0x315c60: m.put(frame + 4, k); break;
    case 0x31d530:
        if (k == 1 || k == 2) {
            const Word source = k == 1 ? owner : owner + 16;
            m.put(frame + 4, source);
            for (Word i = 0; i < 34; ++i) m.put(source + 16 + i * 4, Word(rng()));
        }
        if (k == 3) {
            const Word source = 0x10100fe8;
            m.put(frame + 4, source);
            for (Word i = 0; i < 36; ++i) m.put(source + i * 4, Word(rng()));
        }
        break;
    case 0x325ce0: case 0x31d660: case 0x31d420: case 0x31d630:
    case 0x3233a0: case 0x325a60: case 0x31ec50: break;
    default: unit_case(c, entry, frame, n);
    }
    return c;
}

template<class Original, class Native>
bool qualify(Word entry, unsigned count, Original original, Native native) {
    TotalsByKind totals;
    for (unsigned n = 0; n < count; ++n) {
        auto fixture = make_case(entry, n);
        try {
            if (!check(entry, n, fixture, totals, original, native, 24)) return false;
        } catch (const std::exception& e) {
            std::fprintf(stderr, "Constraint callback %x fixture %u failed with %s\n", entry, n, e.what());
            return false;
        }
    }
    std::printf("{\"entry\":\"%x\",\"compared\":%llu,\"faults\":%llu,\"read_faults\":%u,\"write_faults\":%u,"
                "\"observers\":%u,\"children\":%u,\"traces\":%u,\"direct_pages\":%u,\"views\":%u,\"resumed\":[",entry,
                (unsigned long long)totals.total.compared,(unsigned long long)totals.total.faults,
                totals.read_faults,totals.write_faults,totals.observer_faults,totals.child_faults,
                totals.instruction_fallbacks,totals.fast_pages,totals.views);
    bool comma = false;
    for (Word pc : totals.resumed) {
        std::printf("%s\"%x\"",comma ? "," : "",pc);
        comma = true;
    }
    std::puts("]}");
    return true;
}
bool test_entry(Word entry, unsigned count) {
    switch (entry) {
#include "callback_cases.inc"
    }
    return false;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    for (Word entry : {
#include "callback_entries.inc"
    }) if (!test_entry(entry, unsigned(std::stoul(argv[1])))) return 1;
}
