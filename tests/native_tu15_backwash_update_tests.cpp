#include "native_tu15_movement_differential.hpp"
#include "gameplay/units/native_tu15_backwash_update.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;

namespace {
constexpr Word bsp = 0x10100000, planes = 0x10200ffc, surfaces = 0x10300ff9;
constexpr Word edges = 0x10400ffd, vertices = 0x10500ffa, list = 0x10600fef;
constexpr Word points = 0x10700ffc, matrix = 0x10800fea, output = 0x10900fff;
constexpr Word base = 0x11000000, down = 0xbf800000, half = 0x3f000000, one = 0x3f800000;
constexpr Word boundary_sizes[]{0, 1, 3, 4, 7, 8};
std::set<Word> observed;

// Every child hashes its incoming ABI before clobbering volatile state.
// The two producers supply enough valid geometry to run full transforms.
void (*linked_child)(WorldState&, Word){};
void child(WorldState& s, Word target, Word pc = 0) {
    if (linked_child) return linked_child(s, target);
    auto& g = s.gp;
    const Word after = r(s.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(s, target), after), pc));
    if (after == reject_child) {
        g[2] = 0x163890;
        s.flags.minus(4, 8, 4);
        throw std::runtime_error("Interrupted collision feature child");
    }
    auto write = [&](Word at, Word value) {
        w(s.memory, s.observe, target, at, 4, value);
    };
    Word cleanup = 0, value = target + 0xc1000000;
    switch (target) {
    case 0x24e710:
        cleanup = 20;
        if (policy % 5 == 2) write(g[7] + 0x808, 0);
        break;
    case 0x24e850:
        cleanup = 24;
        if (policy % 5 == 3) write(g[7] + 0x404, 1);
        break;
    case 0x24eb60:
        cleanup = 24;
        if (policy % 5 == 4) write(g[7], 0xffffffff);
        break;
    case 0x24dfb0: cleanup = 20; break;
    case 0x24e0f0: cleanup = 32; break;
    case 0x1e6050: {
        cleanup = 8;
        value = boundary_sizes[policy % std::size(boundary_sizes)];
        const auto dest = r(s.memory, g[4] + 8, 4);
        for (Word i = 0; i < value * 3; ++i)
            write(dest + i * 4, r(s.memory, points + i * 4, 4));
        break;
    }
    case 0x14ce30:
        cleanup = 4;
        for (Word i = 0; i < 16; i += 4) write(g[0] + i, r(s.memory, planes + i, 4));
        break;
    case 0x24e580: cleanup = 44; break;
    case 0x123210: value = policy % 3; break;
    default: throw std::logic_error("Unknown collision feature child");
    }
    g[0] = value;
    g[1] ^= after;
    g[2] ^= target;
    s.xmm[0] = _mm_setzero_ps();
    s.flags.logic(target, 4);
    s.pop();
    g[4] += cleanup;
    if (after == trace_after) activate_trace();
}

void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected collision feature tail");
    child(s, target, site);
}
#include "feature_bodies.inc"

Case fixture(std::mt19937& rng, unsigned n, Word entry) {
    Case c;
    auto& m = c.memory;
    auto& g = c.abi.gp;
    auto& x = c.abi.xmm;
    const Word stack = 0x2000a000 + (n % 5 == 2 ? 0xffd : 0x800);
    const Word queue = base + (n % 5 == 3 ? 0xffd : 0);
    random_abi(rng, c, stack);
    c.policy = n;
    c.on_observed_instruction = [](Word pc) { observed.insert(pc); };
    for (Word i = stack - 256; i <= stack + 64; i += 4) m.put(i, rng());
    auto arg = [&](Word offset, Word value) { m.put(stack + offset, value); };
    auto real = [&]() -> Word {
        if (n >= 48 && (rng() % 4 == 0)) return rng();
        return std::bit_cast<Word>((int(rng() % 2001) - 1000) / 256.0f);
    };
    auto vec = [&](Word at, Word a, Word b, Word d) {
        m.put(at, a);
        m.put(at + 4, b);
        m.put(at + 8, d);
    };
    constexpr Word atypical[]{0x7f800001, 0xffc0beef, 0x7f800000, 0xff800000, 0x80000000,
                             1, 0x807fffff, 0x00800000, 0x7f7fffff, 0x3f800001};
    const Word special = atypical[(n / 2) % std::size(atypical)];
    const Word height = n % 8 == 2 ? down : n % 8 == 5 ? 0 :
                        n >= 24 && n % 3 == 0 ? special : one;
    const Word radius = n >= 24 && n % 7 == 2 ? special : half;
    const Word transform = n % 4 ? matrix : 0;
    for (Word i = 0; i < 52; i += 4) m.put(matrix + i, real());
    m.put(matrix, n % 3 == 1 ? one : n >= 24 && n % 5 == 1 ? special : half);

    m.put(0x46a0d0, one);
    m.put(0x46a0e8, 0);
    m.put(0x46a0ec, 0x38d1b717);
    m.put(0x46a30c, 0xb8d1b717);
    for (Word i = 0; i < 6; ++i) {
        const Word axis = i / 2, first = (axis + 2 - (i & 1)) % 3;
        m.put(0x44ac8c + i * 6, first, 2);
        m.put(0x44ac8e + i * 6, 3 - axis - first, 2);
        m.put(0x44ac90 + i * 6, axis, 2);
    }
    constexpr Word capacities[]{0, 254, 255, 256, 257, 0xffff, 1, 3, 17, 253, 255, 0};
    for (Word at = base - 4096; at <= base + 0xd000; at += 4096) m.page(at, true);
    for (Word i = 0; i < 3; ++i) m.put(queue + i * 2, capacities[(n + i) % std::size(capacities)], 2);

    m.put(bsp + 12, planes);
    m.put(bsp + 44, surfaces);
    m.put(bsp + 52, edges);
    m.put(bsp + 60, vertices);
    m.put(surfaces, 0, 2);
    m.put(surfaces + 2, 0, 2);
    m.put(surfaces + 4, rng());
    m.put(surfaces + 8, 1, 2);
    m.put(surfaces + 12, rng());
    vec(planes, one, 0, 0);
    m.put(planes + 12, real());
    vec(planes + 16, 0, one, 0);
    m.put(planes + 28, real());
    const Word count = 1 + (n % 8);
    for (Word i = 0; i < 8; ++i) {
        const Word edge = edges + i * 12;
        const Word side = (n + i) % 2;
        m.put(edge, i, 2);
        m.put(edge + 2, (i + 1) % 8, 2);
        m.put(edge + 4, (i + 1) % count, 2);
        m.put(edge + 6, (i + 1) % count, 2);
        m.put(edge + 8, side, 2);
        m.put(edge + 10, 1 - side, 2);
        for (Word j = 0; j < 3; ++j) {
            const Word v = real();
            m.put(vertices + 16 * i + j * 4, v);
            m.put(points + 12 * i + j * 4, v);
        }
        m.put(vertices + 16 * i + 12, i, 2);
    }
    switch (entry) {
    case 0x1e6050:
        g[7] = bsp;
        arg(4, n % 2);
        arg(8, n % 4 == 3 ? vertices + 4 : output);
        m.page(output, true);
        m.page(output + 96, true);
        break;
    case 0x24dfb0:
        g[1] = queue;
        g[6] = n % 3 == 2 ? queue + 20 : points;
        x[3][0] = height;
        x[4][0] = radius;
        break;
    case 0x24e710:
        g[0] = n % 8;
        g[1] = transform;
        g[2] = bsp;
        arg(4, height);
        arg(8, radius);
        arg(20, queue);
        break;
    case 0x24edb0:
        g[0] = transform;
        g[3] = queue;
        g[7] = list;
        for (Word i = 0; i < 3; ++i) {
            const Word at = list + i * 0x404;
            m.put(at, (n + i) % 6 - 1);
            for (Word k = 1; k <= 4; ++k) m.put(at + k * 4, k - 1);
        }
        arg(4, bsp);
        arg(8, height);
        arg(12, radius);
        break;
    case 0x24e580:
        x[0][0] = radius;
        arg(4, n % 11 == 0 ? 0xffff : boundary_sizes[n % std::size(boundary_sizes)]);
        arg(8, n % 7 == 2 ? queue + 0x4c30 : points);
        arg(12, planes);
        arg(16, height);
        arg(44, queue);
        vec(planes, n % 2 ? one : down, n % 4 ? half : down, n % 5 ? down : one);
        break;
    case 0x24eb60:
        g[0] = bsp;
        g[6] = transform;
        arg(4, n % 2);
        arg(8, height);
        arg(12, radius);
        arg(24, queue);
        break;
    case 0x24e850:
        g[0] = 0;
        g[1] = bsp;
        arg(4, transform);
        arg(8, height);
        arg(12, radius);
        arg(24, queue);
        m.put(surfaces, n & 2 ? 0x8000 : 0, 2);
        m.put(surfaces + 8, (n % 3 == 0 ? 0 : 1) | ((n & 4) ? 0x8000 : 0), 2);
        m.put(vertices + 8, 0);
        m.put(vertices + 24, n % 5 == 1 ? 0 : n & 8 ? down : one);
        break;
    case 0x24e0f0:
        g[0] = points;
        g[1] = n % 4 == 2 ? queue + 0x2010 : points + 12;
        x[4][0] = height;
        arg(4, radius);
        arg(32, queue);
        if (n % 8 == 0) vec(points, 0, 0, one);
        if (n % 8 == 1) vec(points, 0x38d1b717, 0, one);
        if (n % 8 == 3) vec(points, 1, 0, down);
        if (n >= 24 && n % 3 == 1) m.put(points, special);
        break;
    default: throw std::logic_error("Unknown collision feature fixture");
    }
    if (n >= 48) {
        if (n % 29 == 0) c.abi.x87_depth = 8;
        if (n % 31 == 0) m.denied_write = stack - 4;
        if (n % 37 == 0) m.drop(points);
        if (n % 43 == 0) m.drop(0x46a0d0);
    }
    return c;
}

bool check_entry(Word entry, unsigned n, Case& c, TotalsByKind& t) {
    switch (entry) {
#include "feature_cases.inc"
    default: throw std::logic_error("Unknown feature entry");
    }
}
std::set<Word> coverage(Word entry) {
    switch (entry) {
#include "feature_coverage.inc"
    default: throw std::logic_error("Unknown feature coverage");
    }
}
} // namespace

#ifndef HALO2_COLLISION_REPLAY
int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const auto requested = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    set_mode(mode, "HALO2_VERIFY_COLLISION_FEATURES");
    std::mt19937 rng(0x24e850);
    constexpr Word entries[]{
#include "feature_entries.inc"
    };
    for (const auto entry : entries) {
        const auto cases = std::max(requested, 24u);
        observed.clear();
        TotalsByKind t;
        for (unsigned n = 0; n < cases; ++n) {
            auto c = fixture(rng, n, entry);
            if (!check_entry(entry, n, c, t)) return 1;
        }
        if (!t.read_faults || !t.fast_pages || !t.write_faults || !t.observer_faults || (!census_mode && !t.instruction_fallbacks)) {
            std::fprintf(stderr, "Missing memory path at %x\n", entry);
            return 1;
        }
        std::printf(R"({"entry":"%x","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                    R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                    R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,"views":%u,)"
                    R"("instruction_fallbacks":%u,"resume_sites":%zu,"sites":%zu})" "\n",
                    entry, cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                    t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                    t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages, t.views,
                    t.instruction_fallbacks, t.resumed.size(), observed.size());
        if (!census_mode) {
            auto expected = coverage(entry);
            if (expected != observed) {
                for (Word pc : expected)
                    if (!observed.contains(pc)) std::fprintf(stderr, "Missing path %x in %x\n", pc, entry);
                return 1;
            }
        }
    }
}
#else
#include "native_tu15_backwash_update_replay.hpp"
#endif
