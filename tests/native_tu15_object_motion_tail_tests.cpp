#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_object_motion_tail.hpp"

using namespace frame_misc_harness;
namespace motion = halo2::native_object_motion_tail;

namespace {
constexpr std::uint32_t stack = 0x2000a080u, rows = 0x10100000u, table = 0x10200000u;
constexpr std::uint32_t object = 0x10300000u, forward_axis = 0x10400000u, up_axis = 0x10500000u;
constexpr std::uint32_t definition = 0x10600000u, globals = 0x10700000u, heap = 0x10800000u;
constexpr std::uint32_t callback = 0x333330u;

void child(WorldState &s, std::uint32_t target, std::uint32_t site) {
    auto &gp = s.gp;
    const auto after = r(s.memory, gp[4], 4);
    auto signature = mix(entry_hash(s, target), site);
    signature = mix(signature, after);
    // Clobber volatile state and a shared memory word. Entries and exits of
    // the children are compared even where the result is overwritten.
    const auto result = std::uint32_t(signature);
    const auto input = gp[0];
    const auto output = gp[1];
    gp[0] = result;
    gp[1] = result ^ 1u;
    gp[2] = result ^ 2u;
    s.flags.load(result & 0x8d5u);
    // 1D80A0 and 1E2800 preserve the cluster's live inverse weight.
    if (target != 0x1d80a0 && target != 0x1e2800)
        s.xmm[7] = _mm_castsi128_ps(_mm_set1_epi32(int(result)));
    unsigned words = 0;
    switch (target) {
    case 0x1d8ed0: case 0x2e4470: case 0x2e4650: case 0x1e1130: case 0x2e4350:
    case 0x1d8470: case 0x1dc610: case 0xbf050: case 0x323b20:
        words = 1;
        if (after == 0x1dc5ebu && (policy & 32u))
            w(s.memory, s.observe, target, object + 0x74, 4, 1);
        break;
    case 0x1d9510:
        if (after == 0x1d901e) w(s.memory, s.observe, target, object + 0x70, 4, globals);
        break;
    case 0x2e4690: words = 2; break;
    case 0x315c90:
        words = 1;
        gp[0] = r(s.memory, gp[4] + 4, 4);
        w(s.memory, s.observe, target, gp[0], 1, (policy >> 2) & 1);
        break;
    case 0x315cb0:
        w(s.memory, s.observe, target, output + 0x40, 1, (policy >> 1) & 1);
        break;
    case 0xe32c0:
        words = 1;
        gp[0] = policy & 2;
        w(s.memory, s.observe, target, r(s.memory, gp[4] + 4, 4), 4, 0x3fc00000);
        break;
    case 0x145560:
        words = 1;
        if (after == 0x1dc3b3) {
            const auto out = r(s.memory, gp[4] + 4, 4);
            for (unsigned i = 0; i != 13; ++i)
                w(s.memory, s.observe, target, out + 4 * i, 4, r(s.memory, forward_axis + 4 * i, 4));
        }
        break;
    case 0x2e4550u: words = 2; break;
    case 0x33f018: words = 3; break;
    case 0x33f030: {
        words = 2;
        const auto array = r(s.memory, gp[4] + 8, 4);
        const auto count = policy % 7;
        if (policy & 4) {
            w(s.memory, s.observe, target, array, 4, heap);
            w(s.memory, s.observe, target + 1, array + 8, 4, 8);
        }
        w(s.memory, s.observe, target + 2, array + 4, 4, count);
        const auto keys = r(s.memory, array, 4);
        for (unsigned i = 0; i < count; ++i)
            w(s.memory, s.observe, target + 3, keys + i * 4, 4, result + i);
        break;
    }
    case 0x33f050:
        words = 6;
        gp[0] = r(s.memory, gp[4] + 4, 4);
        w(s.memory, s.observe, target, gp[0], 1, (result ^ policy) & 1u);
        break;
    case 0x33f034: words = 2; gp[0] = rows + 0x200; break;
    case 0x33f010: case 0x2e8cf0u: gp[0] = result & 3; break;
    case 0x33f060: words = 3; break;
    case 0x2e8fc0u:
        words = 1;
        w(s.memory, s.observe, target, output, 4, table);
        w(s.memory, s.observe, target + 1, output + 4, 4, (policy & 1) ? 0x8000u : 1u);
        break;
    case 0x2e12a0u: words = 1; break;
    case 0x33f040:
        for (unsigned i = 1; i <= 4; ++i)
            signature = mix(signature, r(s.memory, gp[4] + 4 * i, 4));
        break;
    case 0x274b40u: case 0x20d5e0u: case 0x2182f0u: case 0x1e9a80u:
    case 0x29a8a0u: words = 1; break;
    case 0x1e9cb0u: words = 2; break;
    case 0x6ca40u:
        gp[0] = after == 0x1d22ba && policy % 5 != 2;
        if (gp[0]) w(s.memory, s.observe, target, gp[6], 4, heap);
        break;
    case 0x1ec970u:
        gp[0] = after == 0x1d23ae && policy % 5 != 1;
        if (gp[0]) w(s.memory, s.observe, target, gp[6] + 0x14, 4, result);
        break;
    case 0x1e70b0u: gp[0] = policy % 3 != 0; break;
    case 0x14f620u: words = 1; break;
    case 0x16e940u: gp[0] = policy % 3 == 2 ? 0u : object; break;
    case 0xb36e0u:
        if (policy & 1) w(s.memory, s.observe, target, object + 0x2a8, 4, ~0u);
        break;
    case 0xb1df0u:
        if (after == 0xd32e7 && (policy & 1)) w(s.memory, s.observe, target, object + 0x2ac, 4, ~0u);
        break;
    case 0x16e8a0u:
        // D6FA0 carries the link pool in EDX to the following row.
        if (after == 0xd7007) gp[2] = definition;
        break;
    case 0xbbd10u: gp[0] = policy & 1; break;
    case 0xbbd50u: gp[0] = (policy / 2) & 1; break;
    case 0xc0f60u: words = 5; break;
    case 0x1cc440u: case 0x333360u: case 0x333370u: case 0xbf0c0u:
    case 0x10f300u: case 0x15dc40u: case 0x10e4b0u: words = 1; break;
    case 0x16ad45u: case 0xc5290u: case 0xbd980u: case 0x17ea60u: words = 2; break;
    case 0x203240u: words = 4; break;
    case 0xe82a0u: {
        words = 3;
        const auto out = r(s.memory, gp[4] + 12, 4);
        constexpr std::uint32_t values[]{0xbf800000u, 0x3f800000u, 0x3d800000u, 0x7fc00055u};
        for (unsigned i = 0; i < 3; ++i)
            w(s.memory, s.observe, target, out + i * 4, 4, values[(policy + i) % 4]);
        break;
    }
    case 0xe8900u: gp[0] = policy % 7 != (site == 0xe2f89 ? 0 : 1); break;
    case 0x2b3e0u: s.xmm[0] = _mm_set_ss(policy % 4 ? 0.25f : 1.f); break;
    case 0xc1600u: gp[0] = policy % 4 != 3; break;
    case 0x1442b0u: words = 1; break;
    case 0x120570u: words = 2; break;
    case 0x111fd0u:
        gp[0] = policy % 4 == 0 ? 0xe000038u : policy % 4 == 1 ? 0xa000040u : result;
        break;
    case 0x111cd0u:
        gp[0] = policy % 3 == 0 ? 0x400004au : policy % 3 == 1 ? 0x80000c4u : result;
        break;
    case 0xc9550u: gp[0] = policy & 1; break;
    case 0x111e00u: gp[0] = (policy / 2) & 3; words = 1; break;
    case 0x116ab0u: gp[0] = policy % 5 != 3; break;
    case 0xf6850u: gp[0] = (policy / 5) & 1; break;
    case 0xce860u: gp[0] = (policy / 3) & 1; break;
    case 0x213410u:
        words = 2;
        w(s.memory, s.observe, target, r(s.memory, gp[4] + 4, 4) + 4, 4, result);
        break;
    case 0x18bfc0u: case 0xc7c20u: words = 1; break;
    case 0x2154f0u: words = 3; break;
    case 0x215840u:
        words = 2;
        if (policy % 7 == 1)
            w(s.memory, s.observe, target, gp[7] + 0xc, 2, 0);
        break;
    case 0xbcfb0u: gp[0] = 0x82670005; break;
    case 0xdfd20u: s.xmm[0] = _mm_set_ss(float(int(policy % 7) - 3) * .25f); break;
    case 0x1f47e0u: gp[0] = (policy % 7) != 2; break;
    case 0xd8c20u: case 0x1cd6a0u: words = 2; break;
    case 0xda0d0u: words = 6; break;
    case 0xdfe30u:
        words = 1;
        gp[0] = policy & 1;
        w(s.memory, s.observe, target, r(s.memory, gp[4] + 4, 4), 4, 0x3f000000u);
        break;
    case 0xbc200u:
        words = 1;
        for (unsigned i = 0; i < 3; ++i)
            w(s.memory, s.observe, target, output + 4 * i, 4, policy & 2 ? 0x40800000u : 0u);
        break;
    case 0xb9770u: case 0xbbbc0u: case 0x1f7e00u: case 0xe54f0u:
        words = 1; gp[0] = policy % 3 != 0; break;
    case 0x1f8040u: words = 2; gp[0] = heap + 0x100; break;
    case 0xe6bd0u: gp[0] = policy % 5 != 3; break;
    case 0x1d9ec0u: gp[0] = site == 0x1e19b2 ? policy % 19 != 5 : policy % 9 == 1; break;
    case 0x1ce4d0u: gp[0] = policy % 13 == 6; break;
    case 0xe7e30u: gp[0] = policy % 11 == 4; break;
    case 0x20650u: words = 4; break;
    case 0x333350u: gp[0] = policy % 3 == 1 ? 6u : 4u; break;
    case 0x1e2800u:
        for (unsigned k = 0; k != 3; ++k)
            w(s.memory, s.observe, target, gp[6] + 0x88 + 4*k, 4, result + k);
        gp[0] = policy % 7 != 2;
        break;
    case 0x1e2980u: words = 2; gp[0] = policy & 1; break;
    case 0x1e2c90u: words = 4; break;
    case 0x186ed0u: words = 3; break;
    case 0xdf5f0u: words = 3; break;
    case 0x1edd10u:
        w(s.memory, s.observe, target, output + 4, 4, policy & 3);
        w(s.memory, s.observe, target, output + 8, 4, policy % 11 == 0 ? ~0u : policy % 13 == 2 ? 2 : 0);
        w(s.memory, s.observe, target, output + 12, 4, result);
        break;
    case 0x1d80a0u: gp[0] = policy & 1; break;
    case 0xbc190u:
        words = 1;
        for (unsigned i = 1; i <= 3; ++i)
            w(s.memory, s.observe, target, r(s.memory, gp[4] + 4, 4) + i * 4, 4, result + i);
        break;
    case 0x1eeb50u:
        words = 10;
        w(s.memory, s.observe, target, output, 1, policy % 5);
        break;
    case 0x1d8b20u:
        for (unsigned i = 0; i < 3; ++i)
            w(s.memory, s.observe, target, gp[7] + i * 4, 4, result - i);
        break;
    case 0x186e70u: gp[0] = (policy >> 4) & 1; break;
    case 0x145070u: case 0xbac00u: case 0xd8bb0u:
    case 0x171980u: case 0xfadc0u: words = 1; break;
    case 0xfcb00u: case 0xfc540u: case 0xd91d0u: words = 2; break;
    case 0x179610u: words = 4; break;
    case 0xbe1c0u: case 0xbbe00u:
        for (unsigned i = 0; i < 3; ++i)
            w(s.memory, s.observe, target, (target == 0xbe1c0u ? output : gp[6]) + i * 4, 4, result + i);
        break;
    case 0xfc9e0u:
        if (policy % 3) w(s.memory, s.observe, target, gp[5] + 0xc1, 1, 0);
        break;
    case 0x1da750u:
        words = 2;
        if (policy % 3 == 1) w(s.memory, s.observe, target, gp[6] + 0xc1, 1, 0);
        break;
    case 0x1d39c0u: words = 5; break;
    case 0x1e3150u: words = 1; gp[0] = definition; break;
    case 0x10eab0u:
        words = 3;
        gp[0] = ((policy / 4) & 1) ? 0xabcd1000u : 0x4421u;
        for (unsigned i = 0; i < 3; ++i)
            w(s.memory, s.observe, target, r(s.memory, gp[4] + 8, 4) + i * 4, 4, 0x3e800000u + i);
        break;
    case 0xfdeb0u:
        words = 2;
        w(s.memory, s.observe, target, gp[6] + 4, 4, 0x3f800000u);
        break;
    case 0x32a660u:
        gp[4] -= input;
        break;
    case 0xc11f0u:
        gp[0] = (policy % 9) != 0;
        w(s.memory, s.observe, target, gp[6], 1, policy & 1);
        break;
    case 0x333330u:
        words = 6;
        // Once per visit, request the same table entry again.
        if (policy % 5 == 1 && call_log->size() < 5)
            w(s.memory, s.observe, target, r(s.memory, gp[4] + 16, 4), 1, 1);
        break;
    case 0x333340u: words = 3; break;
    case 0x1f5fe0u: words = 5; break;
    case 0x30bd0u:
        s.xmm[0] = _mm_set_ss(policy % 3 == 0 || (after == 0xbb2a7u && policy % 3 == 1) ? 0.f : 1.f);
        break;
    case 0xbcdf0u:
        words = 1;
        gp[0] = after == 0xfab58u && (policy & 8) ? 0u : object;
        break;
    case 0xd3750u:
        s.xmm[0] = _mm_set_ss((policy & 8) ? 0.f : 1.f);
        break;
    case 0xba3e0u: case 0xba490u: words = 2; break;
    case 0xba570u: case 0xba7e0u: case 0xbe330u: words = 1; break;
    default:
        if (site == 0xba407u) words = 1;
        break;
    }
    if (target != 0x32a660u)
        for (unsigned i = 1; i <= words; ++i)
            signature = mix(signature, r(s.memory, gp[4] + 4 * i, 4));
    log_call(signature);
    w(s.memory, s.observe, target, globals + 0x100, 4, result);
    gp[4] += 4 * (words + 1);
}

void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch");
    child(s, target, site);
}
#include "bodies.inc"

void required_child(SourcePhysicsContactMemory& memory, const SourcePhysicsContactRuntimeCall& call,
                    SourcePhysicsContactRuntimeAbi& abi, const SourcePhysicsContactRecordObserver& observe) {
    if (call.tail || !((call.instruction == 0x16940b && call.target == 0x16ad45) ||
                       (call.instruction == 0x1dc29f && call.target == 0xbf050)))
        throw std::runtime_error("Unexpected required child in motion comparison");
    SourcePhysicsWorldRuntimeServices services;
    WorldState state(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    state.load(abi);
    child(state, call.target, call.instruction);
    abi = state.save();
}

template<class Original, class Native>
bool check(unsigned n, const Case &c, Totals &totals, Original original, Native native) {
    if (!n && !census_mode) check_refusals(c, native);
    const auto faults = totals.faults;
    if (!compare(n, c, native, original, totals, false, required_child)) return false;
    if (faults != totals.faults && !c.memory.denied_write &&
        c.memory.pages.contains(rows >> 12) && c.memory.pages.contains(object >> 12)) {
        auto bank = c.memory.clone();
        const auto failure = execute(bank, c, false, native, original, required_child);
        std::fprintf(stderr, "Unexpected owner fault at %x, %s\n", failure.cursor, failure.fault.c_str());
        return false;
    }
    return true;
}
bool compare_entry(std::uint32_t entry, unsigned n, const Case &c, Totals &totals) {
    switch (entry) {
#include "cases.inc"
    default: return false;
    }
}

Case fixture(std::mt19937 &rng, unsigned n, std::uint32_t entry) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    auto &m = c.memory;
    for (unsigned i = 0; i < 4; ++i) m.put(stack - 0x1000 * i, rng());
    m.put(stack + 4, 0x82670005u);
    m.put(stack + 8, n & 1u);
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + 5 * 12 + 8, object);
    m.put(globals, 0);
    auto &gp = c.abi.gp;
    gp[0] = 0x82670005u;
    gp[6] = forward_axis;
    gp[7] = n % 13 ? up_axis : forward_axis;
    const auto number = [&]() -> std::uint32_t {
        constexpr std::uint32_t extra[]{0x7fc00001u, 0xff800000u, 0x7f800001u, 0x80000000u,
                                        0x7f800000u, 0x807fffffu, 0x00000001u, 0xffc54321u};
        return rng() % 5 ? std::bit_cast<std::uint32_t>((int(rng() % 21) - 10) * .25f) : extra[rng() % 8];
    };
    switch (entry) {
    case 0x2e5810u: {
        gp[1] = n % 7 == 0 ? forward_axis : n % 7 == 1 ? up_axis : globals;
        m.put(stack + 4, forward_axis);
        m.put(stack + 8, up_axis);
        m.put(0x46a0d0, 0x3f800000u);
        for (unsigned j = 0; j < 4; ++j) {
            m.put(forward_axis + j * 4, number());
            m.put(up_axis + j * 4, number());
        }
        if (n % 43 == 3) m.denied_write = gp[1];
        break;
    }
    case 0x306bc0u: {
        gp[1] = object;
        const auto hit = n % 19 ? up_axis : forward_axis;
        m.put(stack + 4, globals);
        m.put(stack + 8, forward_axis);
        m.put(stack + 12, hit);
        m.put(0x46a0e8, 0);
        m.put(0x46a120, 0x40800000u);
        m.put(0x46a0cc, 0x3f000000u);
        m.put(0x46a0d0, 0x3f800000u);
        for (unsigned j = 0; j < 4; ++j) m.put(0x41c500 + j * 4, 0x3f800000u);
        const auto kind = n % 12;
        const unsigned count = 1 + n % 5;
        m.put(object + 12, kind == 0 ? (n & 16 ? ~0u : 0u) : count);
        for (unsigned j = 0; j < count; ++j) {
            const auto pos = object + 0x10 + j * 16;
            m.put(pos, kind >= 8 ? number() : std::bit_cast<unsigned>(-float(j) * .25f));
            m.put(pos + 4, kind >= 8 ? number() : kind == 2 ? 0x40000000u : 0u);
            m.put(pos + 8, kind >= 8 ? number() : 0u);
            m.put(pos + 12, kind >= 8 ? number() : 0x3f800000u);
        }
        m.put(globals, rng());
        m.put(hit + 0x14, kind == 6 ? 0u : 0x3f800000u);
        for (unsigned j = 0; j < 8; ++j) m.put(forward_axis + 4 * j, kind >= 8 ? number() : 0u);
        if (kind < 8) {
            m.put(forward_axis, kind == 3 ? 0xbf000000u : 0xc0000000u);
            m.put(forward_axis + 16, kind == 1 ? 0xc0400000u : kind == 4 ? 0xbfc00000u : 0x40000000u);
            if (kind == 7) m.put(forward_axis + 4, 0x3f800000u);
        }
        if (n % 53 == 5) m.denied_write = hit + 0x10;
        if (n % 97 == 7) m.denied_write = globals;
        break;
    }
    case 0xe24f0u: {
        m.put(object, 0xa5820003u);
        m.put(object + 0x14, n % 17 == 0 ? 0u : ~0u);
        m.put(object + 0x3dc, n % 11 == 0 ? 3 : n % 3);
        m.put(0x4f0414, heap);
        m.put(heap + 3 * 16 + 8, definition);
        m.put(definition + 0x264, n % 13 == 0 ? 8u : rng() & ~8u);
        m.put(0x46a0e8, 0u);
        m.put(0x474d08, n % 23 ? globals + 16 : forward_axis - 4);
        m.put(0x474d10, n % 19 ? globals + 32 : up_axis - 4);
        for (unsigned j = 0; j < 3; ++j) {
            m.put(globals + 16 + 4 * j, number());
            m.put(globals + 32 + 4 * j, j == 2 ? 0x3f800000u : number());
            m.put(forward_axis - 4 + 4 * j, number());
            m.put(up_axis - 4 + 4 * j, number());
        }
        m.put(forward_axis + 8, n % 4 ? number() : 0x80000000u);
        m.put(up_axis + 8, n % 3 ? number() : 0x3f800000u);
        m.put(stack + 12, n % 5 ? forward_axis : 0u);
        m.put(stack + 16, n % 7 ? (n % 29 ? up_axis : forward_axis) : 0u);
        break;
    }
    case 0x1d8ed0u: case 0x1d8fa0u: case 0x323b20u: {
        gp[0] = forward_axis;
        gp[1] = entry == 0x323b20u ? object : n % 5;
        gp[3] = object;
        m.put(stack + 4, entry == 0x323b20u ? forward_axis : object);
        for (unsigned i = 0; i < 16; ++i) m.put(forward_axis + i * 4, number());
        m.put(object + 0x6c, number());
        m.put(0x41bf00, number());
        m.put(object + 4, (n & 1 ? 0x40u : 0) | (n & 8 ? 0x20u : 0));
        m.put(object + 0x70, heap);
        const auto at = 0x40 + 0x60 * (n % 5);
        m.put(heap + at, up_axis);
        m.put(globals + at, definition);
        m.put(up_axis + 0x40, (n >> 1) & 1, 1);
        m.put(up_axis + 0x44, n & 16);
        m.put(up_axis + 8, n & 32);
        m.put(up_axis + 0x3c, definition);
        m.put(definition, table);
        m.put(table + 0x4c, 0x323b20);
        if (n % 43 == 15) m.denied_write = entry == 0x323b20u ? object + 0x80 : stack - 4;
        break;
    }
    case 0x1dc270u: {
        gp[0] = object;
        constexpr std::uint32_t modes[]{0x400,0x420,0x200,0x200,0,0x10000,0x10000,0x10000,0x10000};
        m.put(object + 4, modes[n % 9]);
        m.put(object + 8, 0x82670005u);
        m.put(object + 0x74, (n / 9) % 5);
        m.put(rows + 5 * 12 + 3, n & 1, 1);
        m.put(0x46a0ec, 0x38d1b717u);
        m.put(0x46a0d0, 0x3f800000u);
        for (unsigned i = 0; i < 13; ++i) {
            const auto row = n % 9;
            // Orthogonal, collinear and zero axes exercise the four epsilon tests.
            const auto unit = i == 1 || (row == 6 && i == 9) || (row == 7 && i == 7);
            m.put(forward_axis + 4 * i, row == 5 ? 0 : row == 8 ? number() : unit ? 0x3f800000u : 0u);
        }
        if (n % 43 == 9) m.denied_write = stack - 0x140;
        break;
    }
    case 0x2f4990u: case 0x2f20f0u: {
        // Both collection paths take two bodies, a dispatcher and an
        // output. Cycle alignment to exercise their exception-frame links.
        const auto sp = stack + 4 * (n % 4);
        gp[4] = sp;
        m.put(sp, 0x10000120u);
        m.put(sp + 4, object);
        m.put(sp + 8, object + 0x40);
        m.put(sp + 12, definition);
        m.put(sp + 16, rng());
        c.abi.fs_base = globals + 0x180;
        m.put(c.abi.fs_base, rng());
        m.put(object, rows);
        m.put(object + 8, forward_axis);
        m.put(object + 0x40, rows + 0x100);
        m.put(object + 0x48, up_axis);
        for (auto base : {forward_axis, up_axis})
            for (unsigned j = 0; j < 24; ++j) m.put(base + 4 * j, number());
        m.put(rows, table);
        m.put(rows + 0x100, table + 0x100);
        m.put(rows + 0x10c, rows + 0x180);
        m.put(rows + 0x180, table + 0x180);
        m.put(rows + 0x200, table + 0x200);
        m.put(rows + 0x280, table + 0x280);
        m.put(rows + 0x300, table + 0x300);
        m.put(table + 0x14, 0x33f010);
        m.put(table + 0x18, 0x33f018);
        m.put(table + 0x114, 0x33f010);
        m.put(table + 0x130, 0x33f030);
        m.put(table + 0x1b4, 0x33f034);
        m.put(table + 0x214, 0x33f010);
        m.put(table + 0x280, 0x33f050);
        m.put(table + 0x314, 0x33f060);
        m.put(definition, definition);
        m.put(definition + 4, rows + 0x280);
        m.put(definition + 8, rng());
        for (unsigned i = 0; i < 128; ++i) m.put(definition + 0x218c + 4 * i, 0x33f040);
        if (entry == 0x2f20f0) {
            m.put(rows + 12, n % 6 - 1);
            for (unsigned i = 0; i < 4; ++i) {
                for (unsigned j = 0; j < 3; ++j) m.put(rows + 0x10 + 16 * i + j * 4, number());
                m.put(rows + 0x1c + 16 * i, rows + 0x200);
            }
        } else {
            m.put(0x48c938, rows + 0x300);
            m.put(0x48c974, globals + 0x240);
            m.put(0x48c978, globals + 0x240 + 12 * (n % 4));
            m.put(heap, rng());
            c.timestamp_counter = [value = std::uint64_t(rng()) << 32 | rng()]() mutable {
                return value += 0x100000091ull;
            };
        }
        if (n % 37 == 29) {
            m.denied_write = c.abi.fs_base;
            m.writes_before_denial = n % 2;
        }
        break;
    }
    case 0x1d21e0u: {
        m.put(0x5020a8, definition);
        m.put(definition + 1, n % 13, 1);
        m.put(object + 0xaa, n % 15, 1);
        m.put(object + 0xb2, rng(), 1);
        for (auto offset : {0x130u, 0x12cu, 0x3a0u})
            m.put(object + offset, rng() & 1 ? rng() : ~0u);
        m.put(definition + 0x342, unsigned(rng() % 7) - 1u, 2);
        for (unsigned i = 0; i < 5; ++i)
            m.put(definition + 0x344 + 4 * i, rng() & 1 ? gp[0] : rng());
        m.put(0x50eeec, heap);
        m.put(0x5020c8, heap);
        m.put(heap + 0x40, rng() & 1 ? gp[0] : rng());
        if (n % 67 == 4) m.denied_write = stack - 0x20;
        break;
    }
    case 0x2118a0u: {
        m.put(object + 4, n % 7 ? 1u << 28 : 0);
        m.put(0x505e58, definition);
        m.put(definition + 0x24, 8);
        m.put(definition + 0x44, heap);
        m.put(definition + 0x38, n % 17 == 1 ? 0 : 0x420);
        m.put(definition + 0x48, forward_axis);
        for (unsigned i = 0; i < 33; ++i) m.put(forward_axis + 4 * i, 0);
        m.put(forward_axis, 1u);
        m.put(forward_axis + 128, 3u << 29);
        m.put(0x47fb88, up_axis);
        m.put(0x4ecc20, globals);
        m.put(globals + 0x1c4, up_axis + 0x200);
        for (unsigned i : {0u, 0x41du, 0x41eu}) {
            constexpr unsigned types[]{31, 31, 49, 50, 51, 52, 53, 54, 55, 56, 0xffff};
            const auto type = types[rng() % std::size(types)];
            m.put(i ? up_axis + 0x220 + (i - 0x41d) * 40 : up_axis, type, 2);
            m.put(heap + 8 * i, rng(), 2);
            m.put(heap + 8 * i + 4, rng() % 3 == 1 ? ~0u : rng() & 1 ? gp[0] : 0x40050005u);
        }
        m.put(0x5020ac, globals);
        m.put(0x5020b0, globals + 0x400);
        m.put(globals + 0x444, up_axis + 0x500);
        m.put(up_axis + 0x500 + 12 * 5 + 6, n % 2, 2);
        m.put(up_axis + 0x500 + 12 * 5 + 8, rng());
        if (n % 67 == 3) m.denied_write = heap + 4;
        break;
    }
    case 0xd3260u: {
        m.put(0x4f3218, globals);
        m.put(globals + 12, n % 7 ? 4 : 0, 1);
        m.put(0x4f54f4, definition);
        for (auto offset : {0x13cu, 0x130u}) {
            const auto owner = rng() & 1 ? rng() : ~0u;
            m.put(object + offset, owner);
            m.put(object + (offset == 0x13c ? 0x2a8 : 0x2ac), rng() % 4 == 1 ? owner : rng());
        }
        if (n % 67 == 3) m.denied_write = stack - 8;
        break;
    }
    case 0x155820u: {
        m.put(object + 0xaa, n % 7 == 3 ? 6 : n % 2, 1);
        m.put(0x4f54f4, definition);
        m.put(definition + 0x38, n % 11);
        m.put(definition + 0x24, 0x21c);
        m.put(definition + 0x44, heap);
        m.put(definition + 0x48, definition + 0x200);
        m.put(definition + 0x200, rng());
        for (unsigned i = 0; i < n % 11; ++i) {
            m.put(heap + 0x21c * i, rng(), 2);
            for (auto offset : {0x2cu, 0x30u, 0x174u})
                m.put(heap + 0x21c * i + offset, rng() & 1 ? rng() : gp[0]);
        }
        if (n % 59 == 2) m.denied_write = stack - 8;
        break;
    }
    case 0xb9330u:
        gp[2] = gp[0];
        m.put(rows + 62, n % 3 == 0 ? 0x9fu : rng(), 1);
        m.put(rows + 63, n % 13, 1);
        m.put(object + 4, rng());
        m.put(0x4eabc4, heap);
        m.put(heap + 4, rng(), 2);
        if (n % 55 == 15) m.denied_write = rows + 62;
        break;
    case 0x1611e0u:
        m.put(object + 0xaa, n % 2 ? 2 : rng(), 1);
        m.put(object + 0x16c, rng(), 1);
        if (n % 67 == 1) m.denied_write = stack - 4;
        break;
    case 0x1693edu:
        m.put(0x4f6498, heap);
        for (unsigned view = 0; view < 4; ++view)
            for (unsigned slot = 0; slot < 2; ++slot)
                m.put(heap + 0x20cc * view + 0x1010 * slot + 0x10, n % 5 && (rng() & 1) ? gp[0] : rng());
        if (n % 57 == 10) m.denied_write = stack - 24;
        break;
    case 0x1cc390u:
        m.put(object + 0xb4, n % 3 == 2 ? ~0u : rng());
        m.put(object + 0xc0, rng());
        m.put(0x52be44, heap);
        m.put(heap, rng());
        if (n % 62 == 5) m.denied_write = object + 0xb4;
        break;
    case 0x10dca0u: {
        gp[3] = gp[0];
        const auto type = n % 17 == 1 ? ~0u : n % 13;
        m.put(object + 0xaa, type, 1);
        m.put(0x474b90u + type * 4, definition);
        for (unsigned i = 0; i < n % 6; ++i) {
            m.put(definition + 0x84 + 4 * i, heap + i * 64);
            m.put(heap + i * 64 + 0x3c, (rng() & 1) ? 0u : 0x333360u);
        }
        m.put(definition + 0x84 + 4 * (n % 6), 0);
        if (n % 59 == 10) m.denied_write = stack - 12;
        break;
    }
    case 0xd6fa0u: {
        m.put(object + 0xdc, n % 3 ? 0x87110001u : ~0u);
        m.put(0x4ecbf0, definition);
        m.put(definition + 0x44, heap);
        for (unsigned i = 1; i <= n % 4 + 1; ++i) {
            const auto kind = n % 7 ? i : ~0u;
            m.put(heap + 12 * i + 2, kind, 2);
            m.put(heap + 12 * i + 4, n % 4 == 1 || i % 2 == 0 ? ~0u : rng());
            m.put(heap + 12 * i + 8, i > n % 4 ? ~0u : 0x87110001u + i);
            m.put(0x473a14u + kind * 0x38, 0x333370u);
        }
        if (n % 53 == 1) m.denied_write = object + 0xdc;
        break;
    }
    case 0xba570u:
        m.put(rows + 62, rng(), 1);
        m.put(rows + 63, n % 4 == 1 ? 6 : rng(), 1);
        m.put(object + 0xaf, n % 5 ? rng() : 255, 1);
        if (n % 63 == 4) m.denied_write = object + 0xa8;
        break;
    case 0xbe330u:
        if (n % 5 == 0) m.put(rows + 68, 0);
        m.put(object - 16, rng());
        m.put(object - 8, n & 1 ? heap + 64 : 0);
        m.put(object - 4, n & 2 ? heap + 128 : 0);
        m.put(0x4eabbc, heap);
        m.put(heap + 0x30, rng());
        if (n % 63 == 4) m.denied_write = rows + 68;
        break;
    case 0xc0e90u: {
        gp[3] = gp[0];
        m.put(object + 4, rng());
        constexpr std::uint32_t handlers[]{0xc0eee, 0xc0ef8, 0xc0f05, 0xc0f0c};
        for (unsigned i = 0; i < 4; ++i) m.put(0xc0f4c + i * 4, handlers[(i + n) % 4]);
        m.put(0x4f9b5c, globals);
        m.put(object + 0x11c, (n % 10) * 8, 2);
        m.put(object + 0x11e, 0x300, 2);
        for (unsigned i = 0; i < n % 10; ++i) {
            m.put(object + 0x300 + 8 * i, i == 6 ? 255 : i, 1);
            m.put(object + 0x304 + 8 * i, (n + i) % 7 ? rng() : ~0u);
        }
        if (n % 59 == 5) m.denied_write = object + 0x304;
        break;
    }
    case 0xc36a0u: {
        m.put(0x4ecbdc, definition);
        m.put(object + 4, rng());
        m.put(definition + 0x38, n % 5 == 3 ? ~0u : n % 67);
        m.put(definition + 0x24, 0x60);
        m.put(definition + 0x44, heap);
        m.put(definition + 0x48, definition + 0x200);
        for (unsigned i = 0; i < 3; ++i) m.put(definition + 0x200 + i * 4, rng() & rng());
        for (unsigned i = 0; i < n % 67; ++i) {
            m.put(heap + 0x60 * i, rng(), 2);
            m.put(heap + 0x60 * i + 0x58, rng() & 1 ? rng() : gp[0]);
        }
        if (n % 53 == 23) m.denied_write = object + 4;
        break;
    }
    case 0xe2720u: {
        m.put(stack + 8, heap);
        m.put(heap + 4, rng());
        m.put(0x4f0414, table);
        m.put(object, 0x8b2b0001u);
        m.put(table + 24, definition);
        m.put(0x51df54, globals + 0x18);
        m.put(globals + 0x1c, 0x3f000000u);
        m.put(0x46a8f8, 0x3f800000u);
        m.put(0x46a8fc, 0x40000000u);
        m.put(0x46a63c, 0x3f000000u);
        m.put(0x46a0e8, 0x3e800000u);
        m.put(0x46a0ec, 0x3f000000u);
        m.put(0x46a0d0, 0x3f800000u);
        m.put(0x46a1ac, n % 5 ? 0x40000000u : 0xc0000000u);
        m.put(0x474d10, up_axis);
        m.put(object + 0x12a, 0x500, 2);
        const unsigned choice = n % 13;
        const unsigned variant = n / 13;
        constexpr unsigned modes[]{2, 3, 5, 6, 6, 0, 1, 1, 1, 4, 0, 1, 1};
        m.put(object + 0x3dc, modes[choice], 1);
        m.put(object + 0x3ec, variant % 3 == 1 ? 2 : 0);
        m.put(object + 0x390, n % 11 ? rng() : 0xffffffffu);
        m.put(object + 0x3f8, (n / 3) & 1, 1);
        m.put(object + 0x212, n % 2 ? 1u : 0xffu, 1);
        m.put(object + 0x21c, rng());
        m.put(object + 0x348, rng(), 1);
        m.put(object + 0x570, choice == 5 ? 0x6000084u : choice == 6 ? 0x7000039u : rng());
        m.put(object + 0x57c, variant % 3 == 0 ? 0xa00000fu : variant % 3 == 1 ? 0x900000eu : rng());
        const bool direct = choice >= 10;
        m.put(object + 0x34a, direct ? (variant & 1) : choice == 7 ? 2u : 0u, 1);
        m.put(object + 0x134, n % 7 == 2 ? 0x800u : 0);
        m.put(object + 0x148, rng() & 8u, 1);
        m.put(object + 0x13c, n % 7 == 4 ? 0xffffffffu : rng());
        m.put(object + 0x10c, n % 3 == 1 ? 0 : 64, 2);
        m.put(object + 0x10e, 0x600u, 2);
        m.put(object + 0x112, 0x700u, 2);
        m.put(definition + 0x1f0, direct ? 1 : 0);
        m.put(definition + 0x264, (variant / 2) % 2 ? 8u : 0);
        m.put(definition + 0x24c, number());
        m.put(definition + 0x1ec, n % 4 ? 0x3f000000u : number());
        m.put(definition + 0xbc, n % 5 == 4 ? 0x100000u : 0u);
        for (unsigned i = 0; i < 3; ++i) {
            const auto axis = [&](unsigned index) { return i == index ? 0x3f800000u : 0u; };
            m.put(up_axis + 4 * i, axis(2));
            m.put(object + 0x70 + 4 * i, variant % 4 == 2 ? number() : axis(0));
            m.put(object + 0x7c + 4 * i, variant % 5 == 3 ? number() : axis(2));
            m.put(object + 0x150 + 4 * i, n % 4 == 1 ? number() : axis(1));
            m.put(object + 0x168 + 4 * i, number());
            m.put(object + 0x444 + 4 * i, number());
        }
        if (choice == 12 && n % 9 == 2) m.denied_write = object + 0x74;
        if (choice == 3 && n % 10 == 0) m.denied_write = object + 0x16c;
        break;
    }
    case 0xe6620u: {
        m.put(stack + 8, heap);
        m.put(0x4f0414, table);
        m.put(object, 0x8b2b0001u);
        m.put(table + 24, definition);
        m.put(definition + 0x1f0, (n % 5 == 2 ? 0u : 8u) | (rng() & ~8u));
        m.put(object + 0x12a, n % 2 ? 0x300u : 0xffe0u, 2);
        m.put(object + (n % 2 ? 0x37cu : 0x5cu), n % 3 == 0 ? 0xa00003eu : n % 3 == 1 ? 0xd00003fu : rng());
        m.put(0x4f3218, globals);
        m.put(globals + 0xc, n % 2 ? 4u : 0u, 1);
        m.put(0x4f3cd8, globals + 0x10);
        m.put(globals + 0x10, rng());
        m.put(0x474d10, forward_axis);
        m.put(0x51df54, globals + 0x18);
        m.put(globals + 0x1c, number());
        m.put(0x46a160, 0x37800000u);
        m.put(0x46ab80, number());
        m.put(0x41c4cc, number());
        m.put(0x456910, 0);
        m.put(0x46a0e8, 0x3e800000u);
        m.put(0x44923c, 0x40c90fdbu);
        for (unsigned i = 0; i < 3; ++i) {
            m.put(forward_axis + i * 4, number());
            m.put(object + 0x7c + i * 4, number());
            m.put(object + 0x94 + i * 4, number());
        }
        m.put(heap + 4, rng());
        if (n % 53 == 10) m.denied_write = heap + 4;
        if (n % 61 == 0) m.denied_write = globals + 0x10;
        break;
    }
    case 0xc6e90u: {
        m.put(object, 0x971a0001);
        m.put(0x4f0414, heap);
        m.put(heap + 0x18, definition);
        m.put(0x474d04, forward_axis);
        m.put(0x474d08, up_axis);
        m.put(0x4f54f0, globals + 0x40);
        m.put(globals + 0x46, rng() & 1, 1);
        m.put(0x51df54, globals);
        m.put(globals + 2, 30, 2);
        m.put(globals + 4, 0x3d088889);
        m.put(globals + 8, rng());
        m.put(0x46a130, 0x3e800000);
        m.put(0x46a0d0, 0x3f800000);
        m.put(0x46a0ec, number());
        for (unsigned i = 0; i < 3; ++i) {
            m.put(forward_axis + i * 4, number());
            m.put(up_axis + i * 4, number());
            m.put(object + 0x70 + i * 4, number());
        }
        const auto parent = heap + 0x500;
        m.put(rows + 6 * 12 + 8, parent);
        m.put(parent + 0x116, 0x200, 2);
        m.put(object + 0x14, n % 2 ? ~0u : 0x84440006);
        const auto node = int(rng() % 4) - 1;
        m.put(object + 0x18, node, 1);
        for (unsigned i = 0; i != 12; ++i) m.put(parent + 0x200 + node * 0x34 + 4*i, number());
        m.put(object + 0xaa, rng() & 1, 1);
        m.put(object + 0x134, (rng() & 0x200002u) | (n % 9 == 2 ? 0x400000u : 0u));
        m.put(object + 0x148, rng());
        m.put(object + 0x10a, n % 11 == 2 ? 4 : 0, 1);
        m.put(object + 0x1ec, n % 3 ? n % 20 : rng());
        m.put(object + 0x1f0, rng());
        m.put(object + 0x248, n % 4 == 0 ? ~0u : 0x84440006);
        m.put(object + 0x24c, n % 4 == 1 ? ~0u : 0x84440006);
        m.put(parent + 0x13c, rng() % 3 ? ~0u : rng());
        m.put(parent + 0x148, rng());
        for (unsigned at = 0x150; at <= 0x1c0; at += 4) m.put(parent + at, number());
        m.put(object + 0x334, n % 6 ? 0x3e800000 : number());
        m.put(object + 0x338, n % 4 ? 0u : number());
        m.put(definition + 0xbc, (n % 7 ? 0x10000000u : 0u) | (n % 11 == 3 ? 0x800u : 0u));
        for (unsigned at = 0x1d4; at <= 0x1e0; at += 4)
            m.put(definition + at, rng() % 2 ? number() : 0x3f000000);
        if (n % 37 == 36) m.denied_write = stack - 0x18;
        break;
    }
    case 0x117340u: {
        // Exercise signed offsets in both directions and the separate
        // creation, notification, cancellation and close callbacks.
        const auto state = object + (n % 5 ? 0x580 : -0x180);
        m.put(object + 0x342, state - object, 2);
        m.put(object + 0x208, number());
        m.put(0x4502c4, 0xbe800000);
        m.put(0x46a178, 0x3e800000);
        m.put(0x51df54, globals);
        m.put(globals + 2, n % 5 ? 30 : rng(), 2);
        m.put(0x449fd4, n % 7 ? 0x3e800000 : number());
        m.put(0x46a0d0, 0x3f800000);
        m.put(state + 8, rng());
        m.put(state + 0xc, n % 4 ? 1 : rng(), 2);
        m.put(state + 0xe, rng(), 2);
        m.put(state + 0x10, n % 5 ? rng() : ~0u);
        m.put(state + 0x1c, n % 7 ? rng() : ~0u);
        for (auto offset : {0x3c, 0x3e, 0x40, 0x42, 0x4e, 0x4c, 0x50})
            m.put(state + offset, rng() % 9 ? rng() % 3 : rng(), 2);
        for (auto offset : {0x48, 0x49, 0x4a})
            m.put(state + offset, rng() % 3 ? 0 : rng(), 1);
        if (n % 37 == 30) m.denied_write = object + 0x208;
        break;
    }
    case 0xc7580u: {
        m.put(object + 0x13c, n % 11 ? 0x80010002u : ~0u);
        m.put(0x4f3218, globals);
        m.put(globals + 8, n % 13 ? 1 : 2);
        m.put(0x4f54f4, definition);
        m.put(definition + 0x44, heap);
        m.put(heap + 2 * 0x21c + 0x88, n % 3 == 1, 1);
        m.put(0x5020b4, n % 11 == 3, 1);
        m.put(object + 0x148, rng(), 1);
        m.put(object + 0x134, rng());
        m.put(object + 0x2bc, rng() % 4, 1);
        m.put(object + 0x2be, n % 2 ? 1 : rng(), 2);
        m.put(object + 0x14, n % 6 ? ~0u : rng());
        m.put(object + 0x10a, rng(), 1);
        m.put(object + 0x268, number());
        m.put(object + 0x264, number());
        m.put(0x51df54, globals);
        m.put(globals + 2, n % 7 ? 30 : rng(), 2);
        m.put(globals + 4, number());
        m.put(0x51dae8, globals + 16);
        m.put(globals + 16, n & 1, 1);
        m.put(0x46a0d0, 0x3f800000);
        m.put(0x46a120, number());
        m.put(0x46a16c, n % 7 ? 0x3e800000 : number());
        m.put(0x456910, n % 11 ? 0x3f000000 : number());
        if (n % 39 == 21) m.denied_write = stack - 12;
        break;
    }
    case 0x1d80a0u:
        gp[2] = object;
        m.put(object + 0x10, n % 3 ? 84u : rng());
        m.put(0x51df54, globals);
        m.put(globals + 2, n % 5 ? 30 : rng(), 2);
        m.put(globals + 8, n % 3 ? 90 : rng());
        m.put(0x46a238, n % 4 ? 0x3e800000 : number());
        if (n % 41 == 17) m.denied_write = stack - 4;
        break;
    case 0x1e1980u: {
        // Two clusters with independently addressable owner, body and
        // contact arrays. Exercise unrolled, scalar, clipped and empty lists.
        c.abi.x87_depth %= 4;
        constexpr unsigned clusters = 0x11000000, bodies = 0x11100000, contacts = 0x11200000;
        constexpr unsigned shapes = 0x11300000, infos = 0x11400000, vtable = 0x11500000;
        const auto owner = clusters + 5*0xa0, peer = clusters + 6*0xa0;
        const unsigned count = n % 23, size = 1 + ((n/2) % 9);
        m.put(0x52be5c, table + 0x400);
        m.put(table + 0x444, clusters);
        m.put(0x4f0414, rows + 0x400);
        m.put(0x51df54, globals + 0x200);
        m.put(globals + 0x202, n % 9 ? 30 : rng(), 2);
        m.put(globals + 0x208, 90);
        m.put(0x474d04, globals + 0x240);
        m.put(0x46a0d0, 0x3f800000);
        m.put(0x46a180, 0x3e000000);
        m.put(0x46a238, 0x3e800000);
        m.put(0x44aac8, 0xff7fffff);
        m.put(vtable + 0x18, 0x333350u);
        for (unsigned k : {5u, 6u}) {
            const unsigned row = k == 5 ? owner : peer;
            const unsigned actor = k == 5 ? object : object + 0x400;
            m.put(row + 8, 0x82670000 + k);
            m.put(row + 0x10, n % 3 ? 89 : 40);
            m.put(row + 0x14, n % 7 ? 0x3f000000 : number());
            m.put(row + 0x70, bodies + (k-5)*0x800);
            m.put(row + 0x74, size);
            m.put(row + 0x88, contacts);
            m.put(row + 0x8c, count);
            m.put(rows + k*12 + 3, n % 2, 1);
            m.put(rows + k*12 + 8, actor);
            m.put(actor, 0x80120000u + k);
            m.put(actor + 0xb4, n % 11 ? 0x82140006u : ~0u);
            m.put(actor + 0x10a, n % 17 == 2 ? 4u : 0u, 1);
            m.put(rows + 0x400 + k*16 + 8, definition + (k-5)*0x400);
            m.put(definition + (k-5)*0x400 + 2, n % 17 == k ? 0x20 : 0, 1);
        }
        m.put(definition + 0x38, n % 17 == 10 ? ~0u : 0xabc00006);
        m.put(definition + 0x460, n % 13 ? 1 : ~0u);
        for (unsigned k = 0; k < 3; ++k) {
            m.put(bodies + 0xc + k*4, n % 5 ? 0 : number());
            m.put(bodies + 0x80c + k*4, n % 5 ? 0x40c00000 : number());
            m.put(globals + 0x240 + k*4, rng());
        }
        for (unsigned k = 0; k < size; ++k) {
            const auto shape = shapes+k*0x80, info = infos+k*0x80;
            m.put(bodies + 0x40 + k*0x60, shape);
            m.put(bodies + 0x840 + k*0x60, shape);
            m.put(shape + 0x3c, info);
            m.put(shape + 0x40, (k+n)%7 == 1, 1);
            m.put(info, vtable);
            m.put(info + 0x2c, n % 4 ? (k%2 ? 0x3f000000 : 0x40000000) : number());
        }
        for (unsigned k = 0; k < count; ++k) {
            const auto at = contacts + 0x48*k;
            m.put(at + 0x14, (n % 8 && (k+n)%3) ? 0x82140006u : ~0u);
            m.put(at + 0x18, n % 13 == 7 ? ~0u : 0x82670006u);
            for (unsigned j = 0; j < 3; ++j) m.put(at + 0x1c + 4*j, rng());
            m.put(at + 0x38, n % 4 ? 0x41200000 + k*0x10000 : number());
            m.put(at + 0x44, n % 5 ? 8 : 0, 1);
            m.put(at + 0x45, k % size, 1);
            m.put(at + 0x46, (k + 2) % size, 1);
        }
        if (n % 71 == 39) m.denied_write = stack - 0xc6c + 0x18;
        if (n % 61 == 40) m.drop(rows);
        break;
    }
    case 0xdfee0u: {
        m.put(object + 0xb4, n % 19 ? 0x80010003u : ~0u);
        m.put(object + 0x348, rng(), 2);
        m.put(object + 0xc1, n % 17 == 3, 1);
        m.put(object + 0xc0, n % 23 ? 0x40u : 0u, 1);
        m.put(object + 0x2c4, number());
        m.put(object + 0x14, n % 7 ? ~0u : 11);
        m.put(object + 0x3dc, n % 3 ? 1 : 3, 1);
        m.put(object + 0x404, n % 11 ? 1 : ~0u);
        m.put(object + 0x45c, number());
        m.put(0x46a0ec, 0x3f800000u);
        m.put(0x46a0d0, 0x3f800000u);
        m.put(0x474d10, rng());
        m.put(0x4f3218, globals);
        m.put(globals + 12, n % 11 == 0 ? 4 : 1, 1);
        m.put(0x4ecc1c, globals);
        m.put(globals + 0x144, heap);
        m.put(heap + 0x28, rng());
        m.put(0x52be5c, table);
        const auto cluster = rows + 160 * 3;
        m.put(cluster + 0x14, number());
        m.put(cluster + 0x70, rng());
        m.put(cluster + 0x88, forward_axis);
        m.put(cluster + 0x8c, 1);
        const auto type = n % 8;
        m.put(forward_axis + 4, type == 7 ? ~0u : (type << 29) | (35u << 16) | 2u);
        m.put(forward_axis + 12, 2);
        m.put(forward_axis + 0x18, n % 5 == 2 ? ~0u : 0x80000009u);
        for (unsigned i = 0; i < 6; ++i) m.put(forward_axis + 0x1c + 4 * i, number());
        m.put(0x4ecc18, globals);
        m.put(globals + 0x13c, definition);
        m.put(heap + 0x34 + 0x58 * 2, 1, 2);
        m.put(definition + 0xc8 + 0xb4, heap + 0x500);
        m.put(heap + 0x50c, heap + 0x100);
        m.put(heap + 0x12c, up_axis);
        m.put(up_axis + 4 + 35 * 8, n % 3 == 0, 1);
        m.put(0x52be70, globals + 0x200);
        m.put(globals + 0x208, n % 5 ? 0x80000009u : ~0u);
        m.put(rows + 9 * 12 + 8, object + 0x800);
        m.put(object + 0x804, n % 7 ? 1u << 22 : 0);
        m.put(object + 0x800, 0x80000003u);
        m.put(0x4f0414, rows);
        m.put(rows + 3 * 16 + 8, definition);
        m.put(definition + 0x38, 0x80000004u);
        m.put(rows + 4 * 16 + 8, definition + 0x300);
        m.put(definition + 0x374, heap + 0x600);
        m.put(heap + 0x63c, heap + 0x700);
        m.put(heap + 0x634, rng(), 1);
        m.put(heap + 0x70d, rng(), 1);
        m.put(up_axis + 4 + 2 * 8, n % 9 == 5, 1);
        if (n % 59 == 49) m.denied_write = object + 0x348;
        break;
    }
    case 0xdf5f0u: {
        m.put(stack + 8, up_axis);
        m.put(stack + 12, rng());
        m.put(up_axis, 0);
        m.put(0x4f0414, rows);
        m.put(rows + 5 * 16 + 8, definition);
        m.put(object, 0x80050005u);
        m.put(object + 0x33e, 0x450, 2);
        m.put(object + 0x450, rng(), 2);
        m.put(definition + 0xbc, rng());
        for (unsigned i = 0; i < 3; ++i) m.put(object + 0x168 + 4 * i, number());
        m.put(0x46a284, number());
        m.put(0x51df54, globals);
        m.put(globals + 4, number());
        m.put(object + 0x39c, rng(), 1);
        m.put(object + 0xc0, rng(), 2);
        m.put(object + 0xb8, rng());
        m.put(object + 0xb4, 0x8d780005u);
        m.put(object + 0x408, number());
        m.put(object + 0x34b, n & 1, 1);
        constexpr unsigned targets[]{0xdf799u, 0xdf766u, 0xdf77du, 0xdf78bu, 0xdf799u};
        for (unsigned i = 0; i < 5; ++i) m.put(0xdf800 + 4 * i, targets[i]);
        m.put(0x52be5c, table);
        m.put(rows + 160 * 5 + 0x18, n % 3 == 2 ? 0xff : n % 3, 1);
        m.put(rows + 160 * 5 + 0x74, 1u);
        if (n % 43 == 1) m.denied_write = up_axis + 0x14;
        break;
    }
    case 0xfaa30u:
        m.put(0x4f0414, rows);
        m.put(rows + 5 * 16 + 8, definition);
        m.put(object, 0x80120005u);
        m.put(object + 4, n % 7 ? 0x100 : 0);
        m.put(object + 0xc1, n % 9 != 3, 1);
        m.put(object + 0x12c, (n & 7) << 4, 2);
        m.put(object + 0x12e, n % 5 == 1 ? 0xffff : n % 4, 2);
        m.put(object + 0x130, n % 3, 2);
        m.put(object + 0x132, rng(), 2);
        m.put(object + 0x136, n % 11 ? 8 : 0, 1);
        m.put(object + 0x137, rng(), 1);
        m.put(object + 0x13b, rng(), 1);
        m.put(object + 0x13c, rng());
        m.put(object + 0xc8, n % 3 ? rng() : ~0u);
        m.put(object + 0x14, n % 4 ? rng() : ~0u);
        m.put(definition + 0xbc, n % 13 ? 0 : 4);
        m.put(definition + 0x104, n % 3 ? 1 : 0);
        m.put(definition + 0x110, n % 6 == 1 ? ~0u : rng());
        m.put(definition + 0x128, rng());
        m.put(0x474c24, 2, 2);
        m.put(0x4f3218, globals);
        m.put(globals + 12, n % 13 ? 1 : 4, 1);
        m.put(0x51df54, globals);
        m.put(globals + 4, number());
        m.put(0x52be68, heap);
        m.put(heap, number());
        m.put(0x474d1c, forward_axis);
        m.put(0x46a194, number());
        m.put(0x46a0d0, number());
        for (unsigned i = 0; i < 3; ++i) {
            m.put(forward_axis + i * 4, number());
            m.put(object + 0x94 + i * 4, number());
        }
        if (n % 59 == 47) m.denied_write = object + 0x12e;
        break;
    case 0x11e410u:
        m.put(object + 0xc0, ((n & 1) << 12) | ((n & 2) << 7), 2);
        m.put(object + 0xb4, (n & 4) ? 0xffffffffu : 0x71500006u);
        m.put(0x52be5c, definition);
        m.put(definition + 0x44, heap);
        m.put(0x51df54, globals);
        m.put(globals + 8, rng());
        if (n % 39 == 32) m.denied_write = object + 0xbc;
        break;
    case 0x10f3a0u: {
        const int offset = n & 1 ? 0x218 : -0x100;
        const auto at = object + offset;
        m.put(object + 0x12a, n % 9 ? unsigned(offset) : 0xffffu, 2);
        m.put(at + 0x68, n % 9 == 1 ? 0xffffffffu : 0u);
        m.put(at, n % 9 == 2 ? 0xffffffffu : 0x80070005u);
        m.put(at + 4, n % 9 == 3 ? 0xffff0001u : 0x00120001u);
        m.put(0x4f0414, rows);
        m.put(rows + 5 * 16 + 8, definition);
        m.put(definition + 0x14, n % 9 == 4 ? 0x8000u : n % 9 == 5 ? 1 : 2, 2);
        if (n % 47 == 40) m.drop(rows);
        break;
    }
    case 0xfdde0u:
        m.put(object + 0xc1, n & 1, 1);
        m.put(object + 0x12c, (n & 2) << 13 | (n & 8) << 12);
        for (unsigned i = 0; i < 3; ++i) m.put(object + 0x88 + i * 4, number());
        if (n % 49 == 46) m.denied_write = stack - 16;
        break;
    case 0xbb200u:
        m.put(0x46a0e8, std::bit_cast<std::uint32_t>(.0001f));
        for (unsigned i = 0; i < 3; ++i) {
            m.put(forward_axis + i * 4, number());
            m.put(up_axis + i * 4, number());
            m.put(object + 0x70 + i * 4, rng());
            m.put(object + 0x7c + i * 4, rng());
        }
        if (n % 59 == 50) m.denied_write = gp[7] + 4;
        break;
    case 0x1f67c0u:
        gp[0] = object;
        gp[1] = (n & 1) ? rows : 0u;
        m.put(object + 0xc, rng());
        m.put(object + 0x30, rng());
        if (n % 41 == 40) m.drop(object);
        break;
    case 0xc13b0u:
        m.put(0x4eabc4, globals);
        m.put(0x4eabbc, heap);
        m.put(globals + 1, n % 4 == 0, 1);
        m.put(globals + 2, (n / 4) & 1, 1);
        m.put(globals + 4, n % 7 == 4 ? 0xffff : 49 + n % 2, 2);
        m.put(heap + 0x38, n % 3 == 0 ? heap + 0x100 : 0u);
        m.put(heap + 0x28, heap + 0x100);
        m.put(heap + 0x100, 10);
        m.put(heap + 0x2c, 0xcccc + n % 5);
        m.put(table + 0x3c, 0x800 - (0x65 + (n / 2) % 6));
        for (unsigned i = 0; i < 3; ++i) {
            const auto at = 0x44a660u + 16 * i;
            m.put(at - 8, n % 6 == 1 ? 0 : 15);
            m.put(at - 4, n % 3 == 0, 1);
            m.put(at, n % 7 == 2 ? 0 : callback + 16);
            m.put(at + 4, i == 2 ? 0 : callback);
        }
        if (n % 47 == 42) m.denied_write = globals + 2;
        break;
    case 0xba3e0u: case 0xba490u:
        for (unsigned i = 0; i < 8; ++i) m.put(0x474bc4 + i * 4, 0x7a0000 + i * 8);
        m.put(0x4f3218, globals);
        m.put(globals + 0xc, n % 3 ? 4 : 2, 1);
        m.put(object + 0x10, n % 5 ? 0xdd150009 : 0xffffffffu);
        m.put(object + 0x14, n % 3 ? 0xffffffffu : 7);
        m.put(object + 4, n % 4 < 2 ? 0x100u : 0);
        m.put(object + 0xc0, n % 3 ? 0x40u : 0, 1);
        for (unsigned i = 9; i < 12; ++i) {
            const auto at = object + i * 512;
            m.put(rows + i * 12 + 8, at);
            m.put(at + 0xc, i == 11 ? 0xffffffffu : i + 1);
            m.put(at + 0x14, (n + i) % 7 ? 5 : 0xffffffffu);
            m.put(at + 0xd4, n % 6 ? 11 : 0xffffffffu);
            m.put(at + 0xaa, (i + n) % 34, 1);
        }
        if (n % 49 == 41) m.drop(rows);
        break;
    case 0xfa430u:
        m.put(0x4f0414, rows);
        m.put(rows + 5 * 16 + 8, definition);
        m.put(object, 0x80120005u);
        m.put(object + 0x25c, n % 5 == 2 ? number() : n % 5 ? 0x3f800000u : 0u);
        m.put(object + 0x1b0, number());
        m.put(object + 0x38e, n % 3 == 0 ? 0u : (n % 7 == 1 ? 0xffffu : rng()), 2);
        m.put(definition + 0x2e0, number());
        constexpr std::uint32_t types[]{0xffffu, 0u, 1u, 2u, 5u, 8u};
        m.put(definition + 0x1f0, types[n % 6], 2);
        m.put(definition + 0x2f0, n % 55 == 3 ? 0xffffffffu : (n * 11) % 65);
        m.put(0x46a0d0, 0x3f800000u);
        m.put(0x46a330, 0x3f000000u);
        for (unsigned i = 0; i < 3; ++i) {
            m.put(forward_axis + i * 4, number());
            m.put(object + 0x7c + i * 4, number());
        }
        if (n % 39 == 27) m.denied_write = forward_axis;
        break;
    }
    return c;
}
} // namespace

int main(int argc, char **argv) {
    const unsigned count = argc > 1 ? std::stoul(argv[1]) : 1200;
    const std::string mode = argc > 2 ? argv[2] : "normal";
    set_mode(mode, "HALO2_VERIFY_OBJECT_MOTION_TAIL");
    std::mt19937 rng(0x383f012u);
    Totals totals;
    for (auto entry : {0xe24f0u, 0x1d8ed0u, 0x1d8fa0u, 0x1dc270u, 0x323b20u, 0x1d21e0u, 0x2118a0u,
                       0xd3260u, 0x155820u, 0xb9330u, 0xba570u, 0xbe330u, 0xc0e90u, 0xc36a0u, 0xd6fa0u,
                       0x10dca0u, 0x1611e0u, 0x1693edu, 0x1cc390u,
                       0xe2720u, 0xe6620u, 0xc6e90u, 0x117340u, 0xc7580u,
                        0xdfee0u, 0xdf5f0u, 0xfaa30u, 0x11e410u, 0x10f3a0u, 0xfdde0u, 0xbb200u, 0x1f67c0u,
                        0xc13b0u, 0xba3e0u, 0xba490u, 0xfa430u, 0x1e1980u, 0x1d80a0u,
                        0x2f4990u, 0x2f20f0u, 0x306bc0u, 0x2e5810u}) {
        const auto before = totals.faults;
        for (unsigned n = 0; n < count; ++n) {
            auto c = fixture(rng, n, entry);
            if (!compare_entry(entry, n, c, totals)) {
                std::fprintf(stderr, "owner %x case %u failed\n", entry, n);
                return 1;
            }
        }
        if (totals.faults - before > count / 20) {
            std::fprintf(stderr, "owner %x unexpected faults\n", entry);
            return 2;
        }
    }
    report(count, totals, motion::coverage, motion::path_count, mode);
    std::printf("{\"contact_coverage\":%llu,\"contact_branches\":%u,"
                "\"state_coverage\":%llu,\"state_branches\":%u,"
                "\"release_coverage\":%llu,\"release_branches\":%u,"
                "\"pairs_coverage\":%llu,\"pairs_branches\":%u,"
                "\"agents_coverage\":%llu,\"agents_branches\":%u,"
                "\"transform_coverage\":%llu,\"transform_branches\":%u,"
                "\"sphere_cast_coverage\":%llu,\"sphere_cast_branches\":%u,"
                "\"unit_coverage\":%llu,\"unit_branches\":%u}\n",
        (unsigned long long)motion::contact::coverage.load(), motion::contact::path_count,
        (unsigned long long)motion::object_state::coverage.load(), motion::object_state::path_count,
        (unsigned long long)motion::release::coverage.load(), motion::release::path_count,
        (unsigned long long)motion::pairs::coverage.load(), motion::pairs::path_count,
        (unsigned long long)halo2::native_child_agents_detail::coverage().load(),
        halo2::native_child_agents_detail::branch_count,
        (unsigned long long)motion::transform::coverage.load(), motion::transform::path_count,
        (unsigned long long)motion::sphere_cast::coverage.load(), motion::sphere_cast::path_count,
        (unsigned long long)motion::unit::coverage.load(), motion::unit::path_count);
}
