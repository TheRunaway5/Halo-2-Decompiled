#include "native_tu15_movement_differential.hpp"
#include "gameplay/units/native_tu15_waterworks_damage.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;

namespace {
constexpr Word object_pool = 0x10100100, headers = 0x10200ff3, object = 0x10300180;
constexpr Word tags = 0x10400ff9, definition = 0x10500100, data = 0x10600100;
constexpr Word point = 0x10700ffb, axis = 0x10800000, direction = 0x10900010, flag = 0x10a0009f;
constexpr Word game = 0x10b00000, attached = 0x10c00000, vacant = attached + 0x500;
constexpr Word physics = 0x10d00000, response = 0x10e00100, blocks = 0x10f00fc0;
constexpr Word state = 0x11000000, position = 0x11100f88;
constexpr Word player_pool = 0x11200000, players = 0x11300fff, mask = 0x11400000;
constexpr Word unit = 0xabcd0000, second = unit + 1, tag = 0x98760000;
constexpr Word none = 0xffffffff, one = 0x3f800000, half = 0x3f000000, two = 0x40000000;
constexpr Word minus_one = 0xbf800000, minus_two = 0xc0000000;
constexpr Word query_count[]{0, 1, 2, 3, 0xffff, 2, 2, 2};
std::set<Word> observed;
void (*linked_child)(WorldState&, Word){};

void child(WorldState& s, Word target, Word pc = 0) {
    if (linked_child) return linked_child(s, target);
    auto& g = s.gp;
    const Word after = r(s.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(s, target), after), pc));
    if (after == reject_child) {
        g[2] = 0xf0ccdd;
        s.flags.minus(4, 8, 4);
        throw std::runtime_error("Interrupted damage child");
    }
    auto write = [&](Word at, Word value, unsigned size = 4) {
        w(s.memory, s.observe, target, at, size, value);
    };
    auto vector = [&](Word at, Word a, Word b, Word d) {
        write(at, a);
        write(at + 4, b);
        write(at + 8, d);
    };
    const Word n = policy, k = n % 16;
    Word cleanup = 0, result = 0xe1000000 | target;
    Word scalar = 0;
    switch (target) {
    case 0x186780:
        cleanup = 8;
        result = n % 2;
        break;
    case 0xbcdf0:
        cleanup = 4;
        result = n % 7 == 1 ? 0 : n % 7 == 2 ? vacant : attached;
        if (after == 0xd935c && n % 2 == 0) result = vacant;
        break;
    case 0x1e7810:
        result = n % 2;
        break;
    case 0x1f19b0:
        cleanup = 4;
        scalar = n % 6 == 2 ? 0 : n % 6 == 3 ? minus_one : one;
        break;
    case 0x25980:
        s.fp.push(n % 2 ? 0.25L : 0.75L);
        break;
    case 0x11f9c0:
        vector(g[0], 0, one, 0);
        break;
    case 0x30bd0:
        if (after == 0xd9b04) {
            scalar = k == 4 ? two : k == 5 ? minus_one : half;
            vector(g[0], k == 6 ? minus_two : k == 7 ? two : half, 0, 0);
        }
        break;
    case 0x16c620:
        cleanup = 24;
        result = n % 6 != 0;
        if (after == 0xd9703) {
            const Word hit = r(s.memory, g[4] + 24, 4);
            vector(hit + 8, half, minus_one, one);
            if (n % 3 == 0) write(object + 20, none);
        }
        break;
    case 0xbcfb0:
        result = unit;
        break;
    case 0xbd080: {
        cleanup = 28;
        result = query_count[n % std::size(query_count)];
        const Word out = r(s.memory, g[4] + 24, 4);
        if (result <= 64)
            for (Word i = 0; i < result; ++i) write(out + i * 4, unit + i);
        break;
    }
    case 0x1870c0:
        cleanup = 4;
        break;
    case 0xd9a30:
        cleanup = 12;
        break;
    case 0xd9830:
        cleanup = 4;
        result = k != 14;
        break;
    case 0xd9910:
        cleanup = 8;
        if (k == 15) write(g[6], 0, 1);
        result = n & 1;
        break;
    case 0xd80a0:
        result = k == 11 ? 0 : state;
        break;
    case 0xbd020:
        cleanup = 4;
        vector(g[3], n % 4 == 2 ? 0 : one, 0, 0);
        vector(g[7], 0, one, 0);
        break;
    case 0xd9a00:
        result = n % 3 == 0;
        break;
    case 0x32ccd8:
        // Change operands across the child to reach the clamp guards
        // which are redundant for an untouched, ordered falloff interval.
        s.fp.st(0) = n == 24 || n == 25 ? 0.75L : k == 8 ? 0.125L : k == 9 ? 1.5L : 0.75L;
        if (n == 24) write(0x46a0d0, 0x3e800000);
        if (n == 25) {
            write(0x46a0ec, minus_one);
            write(definition + 40, 0x3f600000);
        }
        break;
    case 0xd94e0:
        cleanup = 4;
        result = n % 10 == 3;
        break;
    case 0x1509b0:
        result = n % 6 == 2 ? none : 0;
        break;
    case 0x156840:
        cleanup = 28;
        break;
    case 0xda0d0:
        cleanup = 24;
        break;
    default: throw std::logic_error("Unexpected damage child");
    }
    g[0] = result;
    g[1] ^= 0x808531;
    g[2] ^= after;
    s.flags.logic(target, 4);
    if (target != 0xbcdf0) s.xmm[0] = _mm_set_ss(std::bit_cast<float>(scalar));
    s.pop();
    g[4] += cleanup;
    if (after == trace_after) activate_trace();
}
void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected damage tail");
    child(s, target, site);
}
#include "damage_bodies.inc"

Case fixture(std::mt19937& rng, unsigned n, Word entry) {
    Case c;
    auto& m = c.memory;
    auto& g = c.abi.gp;
    const Word stack = 0x2000a000 + (n % 5 == 2 ? 0xffd : 0x800), k = n % 16;
    random_abi(rng, c, stack);
    c.policy = n;
    c.on_observed_instruction = [](Word pc) { observed.insert(pc); };
    if (n < 48 && c.abi.x87_depth > 3) c.abi.x87_depth = 3;
    for (Word i = stack - 640; i <= stack + 64; i += 4) m.put(i, rng());
    auto arg = [&](Word offset, Word value) { m.put(stack + offset, value); };
    auto vec = [&](Word base, Word x, Word y, Word z) {
        m.put(base, x);
        m.put(base + 4, y);
        m.put(base + 8, z);
    };

    m.put(0x46a0cc, half);
    m.put(0x46a0d0, one);
    m.put(0x46a0dc, minus_one);
    m.put(0x46a0e8, 0);
    m.put(0x46a0ec, 0x38d1b717);
    m.put(0x46a6e0, 0x3b23d70b);
    m.put(0x474d10, direction);
    vec(direction, 0, 0, one);
    vec(axis, 0, one, 0);
    vec(point, one, 0, 0);
    m.put(0x4ecbd0, object_pool);
    m.put(object_pool + 68, headers);
    for (Word i = 0; i < 3; ++i) {
        const Word obj = object + i * 0x400;
        m.put(headers + 12 * i + 2, 0, 1);
        m.put(headers + 12 * i + 8, obj);
        m.put(obj, tag + 1);
        m.put(obj + 12, none);
        m.put(obj + 16, none);
        m.put(obj + 20, i == 0 && n % 2 ? second : none);
        vec(obj + 48, one, 0, 0);
        m.put(obj + 60, half);
        m.put(obj + 170, n % 2, 1);
        m.put(obj + 180, none);
        m.put(obj + 0x138, 1, 2);
        m.put(obj + 0x13c, n % 3 ? none : 1);
        vec(obj + 0x168, half, one, minus_one);
    }
    m.put(0x4f0414, tags);
    m.put(tags + 8, definition);
    m.put(tags + 24, definition + 0x400);
    m.put(definition + 0x400 + 188, 2);
    m.put(definition, 0);
    m.put(definition + 4, one);
    m.put(definition + 12, n % 2);
    m.put(definition + 20, 0);
    m.put(definition + 24, half);
    m.put(definition + 40, half);
    m.put(definition + 44, one);
    m.put(definition + 88, one);
    m.put(definition + 100, 0);
    m.put(definition + 104, 0);
    m.put(0x4f3218, game);
    m.put(game + 8, n % 4 ? 1 : 0);
    m.put(game + 12, 1, 1);
    m.put(0x4f3cd8, 0x11400040);
    m.put(attached + 0x13c, 1);
    m.put(vacant + 0x13c, none);
    m.put(0x52be5c, physics);
    m.put(physics + 68, response);
    m.put(response + 116, 1);
    m.put(response + 112, blocks);
    for (Word i = 0; i < 4; ++i) {
        m.put(blocks + i * 96 + 64, state + i * 128);
        m.put(state + i * 128 + 60, position);
        m.put(state + i * 128 + 64, 0, 1);
    }
    vec(position + 112, 0, one, 0);
    m.put(0x4f54f4, player_pool);
    m.put(player_pool + 36, 0x21c);
    m.put(player_pool + 56, 3);
    m.put(player_pool + 68, players);
    m.put(player_pool + 72, mask);
    m.put(mask, 5);
    m.put(players + 40, 2, 2);
    m.put(players + 44, unit);
    m.put(players + 2 * 0x21c + 44, none);
    m.put(data, tag);
    m.put(data + 4, 0);
    m.put(data + 12, second);
    m.put(data + 16, 2, 2);
    m.put(data + 24, second);
    vec(data + 36, 0, 0, 0);
    vec(data + 48, 0, 0, 0);
    vec(data + 108, one, 0, 0);
    m.put(flag, 1, 1);
    switch (entry) {
    case 0xbd020:
        g[0] = unit;
        g[3] = n % 3 == 1 ? object + 52 : point;
        g[7] = n % 3 == 2 ? direction + 4 : axis;
        m.put(object + 180, n % 3 ? 0 : none);
        arg(4, data);
        break;
    case 0xd9a00:
        g[1] = response;
        m.put(response + 116, n % 6 - 1);
        if (n % 2) m.put(state + (n % 3) * 128 + 64, 1, 1);
        break;
    case 0xd9830:
        g[0] = unit;
        arg(4, data);
        if (k == 0) m.put(headers + 2, 16, 1);
        if (k == 1) m.put(object + 4, 1);
        if (k >= 2 && k <= 5) m.put(definition + 12, 2);
        if (k == 6) m.put(data + 12, unit);
        if (k == 7) m.put(object + 170, 8, 1);
        m.put(definition + 20, (k == 6 ? 1 : 0) | (k >= 8 ? 8 : 0) | (k >= 12 ? 0x8000 : 0));
        break;
    case 0xd9910:
        g[6] = flag;
        arg(4, unit);
        arg(8, data);
        if (k == 0) m.put(flag, 0, 1);
        if (k != 1) m.put(definition + 20, n % 2 ? 0x1400 : 0x1000);
        if (k != 2) m.put(object + 170, 12, 1);
        if (k == 3) m.put(definition + 0x400 + 188, 0);
        if (k == 4) m.put(data + 12, unit);
        if (k % 5 == 0) m.put(data + 4, 64);
        break;
    case 0xd94e0:
        g[3] = unit;
        g[6] = point;
        arg(4, data);
        m.put(0xd981c, 0xd9619);
        m.put(0xd9820, 0xd964a);
        m.put(0xd9824, 0xd967e);
        m.put(0xd9828, 0xd9689);
        if (k == 0) m.put(object + 170, 3, 1);
        if (k == 1) m.put(definition + 24, 0);
        if (k == 3) m.put(0xd981c, 0xd9689);
        break;
    case 0xd91d0:
        c.abi.eflags &= ~0x400;
        arg(4, data);
        arg(8, k == 0 ? unit : none);
        m.put(definition + 12, n % 2 ? 2 : 0);
        m.put(definition + 4, n % 3 == 1 ? two : one);
        m.put(definition + 104, n % 5 ? 0 : one);
        m.put(definition + 100, n % 5 == 2 ? 0 : 0x40800000);
        m.put(object + 48, n % 3 ? 0x40400000 : 0x41000000);
        m.put(object + 0x400 + 48, n % 3 ? 0x40400000 : 0);
        if (k == 0) m.put(mask, 0);
        if (k == 8) m.put(player_pool + 68, 0);
        if (k == 9) m.put(player_pool + 56, 0);
        if (k == 10) m.put(game + 12, 4, 1);
        break;
    case 0xd9a30:
        arg(4, data);
        arg(8, unit);
        arg(12, n % 3 == 1 ? 1 : 0);
        if (n % 3 == 1) m.put(object + 12, second);
        if (k != 1) m.put(object + 180, 0);
        if (k == 2) m.put(response + 116, 0);
        if (k == 3) m.put(physics + 68, 0);
        if (k == 5) m.put(data + 108, 0);
        if (k == 10) m.put(definition + 44, 0);
        if (k == 11) m.put(definition + 4, 0);
        if (k == 4 || k == 5 || k == 7 || k == 8 || k == 12 || k == 13)
            m.put(definition + 100, one);
        if (k == 8) m.put(definition + 104, one);
        if (n % 4 == 0 || n == 5 || n == 17 || n == 22) m.put(game + 12, 4, 1);
        if (n == 12) m.put(players + 40, none, 2);
        if (n == 18) m.put(object + 170, 8, 1);
        if (n == 19) {
            m.put(data, none);
            m.put(tags + 0xffff * 16 + 8, definition);
        }
        if (k % 4 == 3) {
            m.put(state, 8, 1);
            m.put(object + 16, second);
        }
        break;
    default: throw std::logic_error("Unknown damage fixture");
    }
    if (n >= 48) {
        constexpr Word special[]{0x7f800001, 0xffc00034, 0x7f800000, 0xff800000,
                                 0x80000000, 1, 0x807fffff, 0x00800000, 0x7f7fffff};
        const Word atypical = special[n % std::size(special)];
        if (n % 3 == 0) m.put(definition + 24, atypical);
        if (n % 5 == 0) m.put(definition + 44, atypical);
        if (n % 7 == 0) m.put(data + 108, atypical);
        if (n % 11 == 0) m.put(definition + 100, atypical);
        if (n % 13 == 0) m.put(data + 48, atypical);
        if (n % 17 == 0) m.put(0xd981c, 0x1234);
        if (n % 19 == 0) c.abi.x87_depth = 8;
        if (n % 23 == 0) m.denied_write = stack - 4;
        if (n % 29 == 0) m.drop(tags);
        if (n % 31 == 0) m.drop(object);
        if (entry == 0xd91d0 && n % 37 == 0) {
            c.abi.eflags |= 0x400;
            m.denied_write = ((stack - 4) & ~7u) - 408;
        }
    }
    return c;
}

bool check_entry(Word entry, unsigned n, Case& c, TotalsByKind& t) {
    switch (entry) {
#include "damage_cases.inc"
    default: throw std::logic_error("Unknown damage entry");
    }
}
std::set<Word> coverage(Word entry) {
    switch (entry) {
#include "damage_coverage.inc"
    default: throw std::logic_error("Unknown damage coverage");
    }
}
} // namespace

#ifndef HALO2_DAMAGE_REPLAY
int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const auto requested = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    set_mode(mode, "HALO2_VERIFY_UPDATE_COMMON");
    std::mt19937 rng(0xd9a30);
    constexpr Word entries[]{
#include "damage_entries.inc"
    };
    for (const auto entry : entries) {
        const auto cases = std::max(requested, 32u);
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
#include "native_tu15_waterworks_damage_replay.hpp"
#endif
