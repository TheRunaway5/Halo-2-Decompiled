#include "native_tu15_movement_differential.hpp"
#include "gameplay/units/native_tu15_effect_runtime.hpp"
#include "gameplay/units/native_tu15_effect_combat.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x2000ac00, pool = 0x10000000, records = 0x10010003;
constexpr Word location_pool = 0x10020000, locations = 0x10030000, part_pool = 0x10040000;
constexpr Word parts = 0x10050000, element_pool = 0x10060000, elements = 0x10070000;
constexpr Word tags = 0x10080000, definition = 0x10090080, random_state = 0x100a0000;
constexpr Word clock_base = 0x100b0000, arg = 0x100c0040, data = 0x100d0200, result = 0x100e0180;
constexpr Word handle = 0x81110005, record = records + 5 * 0x190, tag = 0xaabb0003, none = 0xffffffff;
constexpr Word half = 0x3f000000, one = 0x3f800000, two = 0x40000000;
constexpr unsigned limit = 16;
constexpr Word event_record = 0x10100200, event_parts = 0x10100300;
std::set<Word> observed;
Memory source_namespace;
std::string name_of(Word id) {
    struct Name { Word original, mcc; const char* text; };
    static constexpr Name joined[]{
#include "ui/mcc_frontend_string_ids.inc"
    };
    for (const auto& row : joined) if (row.mcc == id) return row.text;
    throw std::logic_error("Missing effect string id");
}

void child(WorldState& s, Word target, Word pc = 0) {
    auto& g = s.gp;
    const auto after = r(s.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(s, target), after), pc));
    if (after == reject_child) {
        g[2] = 0xfccd1c0;
        s.flags.minus(4, 8, 4);
        throw std::runtime_error("Interrupted effect child");
    }
    const auto k = policy % limit;
    auto write = [&](Word at, Word value, unsigned width = 4) {
        w(s.memory, s.observe, target, at, width, value);
    };
    Word cleanup{}, value = 0xfade0000;
    const auto input = g[2];
    switch (target) {
    case 0x1806a0:
    case 0x1806f0: break;
    case 0x16945e: cleanup = 4; value = k % 3 - 1; break;
    case 0x14dc50: cleanup = 4; value |= k & 1; break;
    case 0xd4350: cleanup = 16; break;
    case 0xb7e50: cleanup = 8; break;
    case 0x10f160: value = k == 11 ? 2 : 1; break;
    case 0xc19d0:
        cleanup = 8;
        value |= k & 1;
        write(g[7], handle);
        if (k == 14) g[3] |= 1;
        break;
    case 0xe1b40:
        cleanup = 8;
        write(g[1], two);
        write(g[1] + 4, one);
        write(g[1] + 8, half);
        write(r(s.memory, g[4] + 4, 4), one);
        break;
    case 0xfcec0:
    case 0xbbe00: {
        Word out = target == 0xbbe00 ? g[6] : g[0];
        write(out, one);
        write(out + 4, k == 8 ? 0x7fc00001 : half);
        write(out + 8, two);
        break;
    }
    case 0x14ce30:
        cleanup = 4;
        for (Word i = 0; i < 4; ++i)
            write(g[0] + i * 4, i == 2 ? one : i == 3 ? half : 0);
        break;
    case 0x16c620:
        cleanup = 24;
        value |= after == 0xc6a81 ? k != 13 : k != 12;
        break;
    case 0x30bd0:
        s.xmm[0] = _mm_set_ss(k == 7 ? 0.f : 1.f);
        break;
    case 0x16cea0: {
        cleanup = 12;
        const Word out = r(s.memory, g[4] + 12, 4);
        write(out + 8, half);
        write(out + 12, one);
        write(out + 16, two);
        if (after == 0xc6ccb || after == 0xc6d0d)
            value |= (k >> (after == 0xc6ccb ? 0 : 1)) & 1;
        else
            value |= (k % 5) != (after - 0xc6d4f) / 33;
        break;
    }
    case 0x14d790: cleanup = 8; value |= k != 8; break;
    case 0x14d410: cleanup = 12; value |= k != 9; break;
    case 0xc9550:
        value |= policy % 144 == 0;
        if (k == 7) write(stack + 4, 0, 1);
        break;
    case 0x315c90:
        cleanup = 4;
        value = r(s.memory, g[4] + 4, 4);
        write(value, k == 0, 1);
        break;
    case 0x315cb0:
        write(data + 0x3c, event_record);
        break;
    case 0xa88180:
    case 0xa88188:
        cleanup = 4;
        write(result, target);
        break;
    case 0x10a980: cleanup = 12; break;
    case 0x1d3180:
        value = g[0];
        if (k == 8) write(data + 0x250, none);
        break;
    case 0x1d3380:
        cleanup = 4;
        value |= k != 2;
        break;
    case 0x1ce5d0:
        write(stack - 0x28, k == 3 ? none : handle);
        break;
    case 0x1ce720:
        cleanup = 20;
        value |= k != 4;
        break;
    case 0x1ce810: cleanup = 4; break;
    case 0x1d3860:
        cleanup = 8;
        write(stack - 0x9f, k & 1 ? 8 : 0, 1);
        write(stack - 0x94, k == 6 ? 0x7fc01000 : one);
        break;
    case 0x10acb0:
    case 0x1d3350: break;
    case 0xe8e10:
        cleanup = 4;
        if (k == 3) write(data + 0x24c, none);
        break;
    case 0x177fa0:
        cleanup = 4;
        write(record + 0x100, none);
        break;
    case 0x177020:
        cleanup = 4;
        if (k == 7) write(stack + 4, result);
        break;
    case 0x17a420:
        if (k == 10) write(record + 8, none);
        break;
    case 0x17a030:
    case 0x17a2f0: cleanup = 4; break;
    case 0xc6120:
        cleanup = 8;
        if (k == 5) write(event_record + 24, 1);
        if (k == 6) write(definition + 20, 1);
        if (k == 7) s.xmm[4] = _mm_set_ss(0.875f);
        break;
    case 0x13a6b0: value = k != 4; break;
    case 0x17b980: value |= k != 5; break;
    case 0x17b9c0: cleanup = 8; write(record + 0x110, g[7]); break;
    case 0x16e6a0: value = k == 6 || k == 7 ? none : handle; break;
    case 0x16e8a0:
        write(locations + (g[0] & 0xffff) * 0x3c + 4, none);
        if (k == 11) write(definition + 12, 1);
        break;
    case 0xbcdf0: cleanup = 4; value = k == 8 ? 0 : data; break;
    case 0xbcfb0: value = tag; break;
    case 0x3ddc0: cleanup = 4; value = k == 1 ? none : handle; break;
    case 0xd50f0:
        cleanup = 4;
        value = k == 5 ? 1 : 0;
        write(r(s.memory, g[4] + 4, 4) + 12, 0x80402010);
        break;
    case 0x17ba50:
        cleanup = 4;
        value = g[7];
        write(value + 40, half);
        break;
    case 0xd4f90:
        cleanup = 20;
        value = k == 4 ? 1 : 0;
        write(g[1] + 16, 0x407fbbcf);
        if (k == 9) write(arg, 8);
        break;
    case 0x11e850: cleanup = 4; value |= (k >> 2) & 1; break;
    case 0x17a230: write(record + 0x7c, none); break;
    case 0x17b580:
        value = 1;
        write(g[6], g[2], 2);
        break;
    case 0x17b450:
        cleanup = 12;
        value = k == 11 ? none : handle;
        write(record + 0x7c, value);
        break;
    case 0xbad60:
        cleanup = 12;
        if (after == 0xfcf0e) {
            value |= k > 1;
            write(g[3] + 96, one);
            write(g[3] + 100, two);
            write(g[3] + 104, k == 4 ? 0x7fc00001 : half);
            break;
        }
        if (after == 0x17effd) {
            value = k == 1 ? 0 : k == 2 ? 0xffff : k == 3 ? 2 : 1;
            for (Word j = 0; j < (value & 3); ++j) {
                const Word point = g[3] + j * 112 + 96;
                write(point, one);
                write(point + 4, one);
                write(point + 8, half);
            }
            break;
        }
        value |= k == 8 || k == 9 ? 1 : 0;
        write(g[3], 5, 2);
        break;
    case 0x17ed80:
        cleanup = 8;
        s.fp.push(k == 5 ? 0.375L : 0.25L);
        if (k == 15) g[3] = 0;
        break;
    case 0x148e20:
        cleanup = 8;
        write(g[0], half);
        write(g[0] + 4, two);
        write(g[0] + 8, one);
        break;
    case 0xbc200:
        cleanup = 4;
        write(g[1], two);
        write(g[1] + 4, one);
        write(g[1] + 8, half);
        break;
    case 0x11e600: write(g[2], one); break;
    case 0x16918f:
        cleanup = 16;
        value |= k == 12 ? 0 : 2;
        write(r(s.memory, g[4] + 12, 4), 7, 2);
        break;
    case 0x3eb10: value |= k % 3 != 0; break;
    case 0x3ebc0: cleanup = 16; break;
    case 0x11f9c0:
        write(g[0], k ? one : 0);
        write(g[0] + 4, k ? half : 0);
        write(g[0] + 8, k ? two : 0);
        if (k == 14) s.xmm[4] = _mm_set_ss(1.0f);
        break;
    case 0x17dce0:
        cleanup = 12;
        if (after == 0x17e555) {
            value = k == 1 ? 0 : locations;
            write(r(s.memory, g[4] + 8, 4), none);
            break;
        }
        if (after == 0x17b8e3) {
            value = k == 2 ? 0 : locations;
            write(g[2], none);
            if (k == 11) write(0x474c24, 0xffff, 2);
            break;
        }
        value = after == 0x17d2d5 && k != 8 ? locations : 0;
        if (k == 11) {
            if (after == 0x17d6e9 && r(s.memory, g[1], 4) == handle) value = locations;
            write(g[1], after == 0x17d6e9 ? none : handle);
        }
        break;
    case 0x14cdb0:
        value = k == 4 ? none : 2;
        if (k == 12 && after != 0x17f1b1) g[3] = 4;
        break;
    case 0x17dd50:
        for (Word i = 0; i < 52; i += 4) write(g[1] + i, i ? half + i : k == 7 ? one : two);
        break;
    case 0xbcf70: value = handle; break;
    case 0x16d740: cleanup = 28; break;
    case 0x17d730:
        cleanup = 20;
        write(record + 0x6c, two);
        break;
    case 0x1494f0: cleanup = 24; break;
    case 0x1d2540: cleanup = 4; break;
    case 0x259b0: cleanup = 8; s.fp.push(0.375L); break;
    case 0xd8bb0: cleanup = 4; break;
    case 0xd91d0: cleanup = 8; break;
    case 0x1755b0: value |= policy % 32 == 10; break;
    case 0x25980: s.fp.push(policy % 32 == 11 ? 0.75L : 0.125L); break;
    case 0x17aba0: cleanup = 36; break;
    case 0x181500: cleanup = 24; break;
    case 0xb9960: cleanup = 12; break;
    case 0xb1840: value |= policy % 32 != 13; break;
    case 0x17adf0: cleanup = 16; break;
    case 0xb9b70: cleanup = 4; value = policy % 32 == 14 ? none : handle; break;
    case 0xbd980: cleanup = 8; break;
    case 0xb1a70: cleanup = 4; break;
    case 0x18be50: cleanup = 12; break;
    case 0x18bbc0: value = two; break;
    case 0x18c3e0: cleanup = 4; break;
    case 0xc2380: cleanup = 16; break;
    case 0x17a380: write(record + 2, 0, 1); break;
    case 0x17c370: cleanup = 4; value |= k % 4 == 0; break;
    case 0x17c5c0: value |= k % 4 == 1; break;
    case 0x17c6a0: value |= k % 4 == 2; break;
    case 0x17c140: cleanup = 8; break;
    case 0x250310:
    case 0x2502b0: cleanup = 4; break;
    case 0x250380: cleanup = 8; break;
    case 0x24ffe0:
        if (k == 4) s.xmm[0] = _mm_set_ss(-0.25f);
        break;
    default: throw std::logic_error("Unexpected effect child");
    }
    g[0] = value;
    g[1] = target ^ policy;
    g[2] = target == 0x16e6a0 || target == 0x16e8a0 ? input : after ^ value;
    s.flags.logic(target, 4);
    s.pop();
    g[4] += cleanup;
    if (after == trace_after) activate_trace();
}
void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail && site == 0x17a408 && target == 0x16e8a0) {
        log_call(mix(entry_hash(s, target), site));
        s.gp[2] = 0x71161;
        if (policy >= limit && policy % 7 == 0) throw std::runtime_error("Interrupted datum tail");
        s.pop();
        return;
    }
    if (tail) throw std::logic_error("Unexpected effect tail call");
    child(s, target, site);
}
void required(SourcePhysicsContactMemory& memory, const SourcePhysicsContactRuntimeCall& call,
              SourcePhysicsContactRuntimeAbi& abi, const SourcePhysicsContactRecordObserver& observe) {
    if ((call.instruction != 0x17db3b && call.instruction != 0x17db6d) || call.target != 0xc2380 || call.tail)
        throw std::logic_error("Incorrect light service");
    SourcePhysicsWorldRuntimeServices services;
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    try { child(state, call.target, call.instruction); }
    catch (...) { abi = state.save(); throw; }
    abi = state.save();
}

#include "effect_bodies.inc"

unsigned exhaustive(Word entry) {
    if (entry == 0x112a80) return 144;
    return entry == 0x17d730 || entry == 0x17d210 || entry == 0xcc1e0 ? 32 : limit;
}

Case fixture(std::mt19937& rng, unsigned n, Word entry) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    c.on_observed_instruction = [](Word pc) { observed.insert(pc); };
    auto& m = c.memory;
    auto& g = c.abi.gp;
    const auto k = n % limit;
    auto varying = [&](Word v) -> Word { return n >= exhaustive(entry) && n % 3 ? rng() : v; };
    for (Word i = 0; i <= 0x34; i += 4) m.put(stack + i, rng());
    auto directory = [&](Word global, Word address, Word start) {
        m.put(global, address);
        m.put(address + 0x44, start);
        m.put(start, rng());
    };
    directory(0x4f720c, pool, records);
    directory(0x4f7208, location_pool, locations);
    directory(0x51df74, element_pool, elements);
    directory(0x52d71c, part_pool, parts);
    m.put(pool + 0x38, k == 1 ? 4 : 8);
    m.put(pool + 0x24, 0x190);
    m.put(record, k == 2 ? 0 : k == 3 ? 0x8110 : 0x8111, 2);
    m.put(record + 2, k & 1 ? 0x40 : 0, 1);
    m.put(record + 4, tag);
    m.put(record + 0x48, handle);
    m.put(record + 0xfc, k == 1 ? handle : none);
    m.put(0x4f0414, tags);
    m.put(tags + 3 * 16, k == 8 ? 0x736e6421 : 0x65666665);
    m.put(tags + 3 * 16 + 8, definition);
    m.put(definition + 4, k == 2 ? none : tag);
    m.put(definition + 0x16, k == 1 ? 8 : k & 7, 1);
    m.put(definition + 0x30, k == 3 ? 0 : 2);
    m.put(definition + 12, k == 4 ? 0 : 2);
    m.put(0x51df54, clock_base);
    m.put(clock_base + 2, 30, 2);
    m.put(clock_base + 8, k == 6 ? 4000 : 120);
    m.put(0x48c7a8, 15);
    m.put(0x4f3cd8, random_state);
    m.put(random_state + 4, rng());
    m.put(0x46a0c8, 0x4f800000);
    m.put(0x46a160, 0x37800000);
    m.put(0x46a20c, half);
    m.put(0x46a0d0, one);
    m.put(0x46a0cc, 0);
    m.put(0x474ce8, data);
    m.put(0x4c6854, rng());
    m.put(data, varying(one));
    m.put(data + 4, varying(half));
    m.put(data + 8, varying(two));
    m.put(arg, rng());
    m.put(result, rng());
    if (entry == 0x17b450 || entry == 0x17b1f0 || entry == 0x10af40 || entry == 0x10a8d0 ||
        entry == 0xcc1e0 || entry == 0xc0680 || entry == 0x112a80) {
        m.put(0x4ecbd0, pool + 0x100);
        m.put(pool + 0x144, records + 0x1000);
        m.put(records + 0x1000 + 12 * 5 + 8, data);
        m.put(data + 0x116, 0x180, 2);
        m.put(data + 0x64, half);
        m.put(data + 0x68, two);
        m.put(data + 0x6c, one);
        m.put(record + 0x48, k == 5 ? none : handle);
        m.put(0x48c7ac, rng() & 255);
    }
    switch (entry) {
    case 0x112a80: {
        // Hit every range edge and both final overrides including all
        // selector-table types, default fallbacks and shared return paths.
        constexpr Word primary[]{
            0, 0x400004a, 0x400076c, 0x400076d, 0x500000a, 0x5000024, 0x50000c3,
            0x5000768, 0x500076b, 0x600005f, 0x600008c, 0x600008d, 0x600008e,
            0x60000cc, 0x60000cd, 0x60006ac, 0x700002c, 0x700005c, 0x700005d,
            0x7000543, 0x700076e, 0x800001c, 0x80000c4, 0x800061e, 0x800076f,
            0x900000e, 0x9000011, 0x9000012, 0x90006b2, 0xa00000f, 0xa000010,
            0xa000011, 0xa00001d, 0xa00003e, 0xa000040, 0xa000041, 0xa00022d,
            0xa0005b9, 0xa000767, 0xb00002e, 0xb00022e, 0xb0005b2, 0xb0005b8,
            0xc000043, 0xc000073, 0xc000075, 0xc000077, 0xc0005b7, 0xc0006b3,
            0xc0006cd, 0xd000021, 0xd00002b, 0xd000042, 0xd00022c, 0xe00002a,
            0xe000038, 0xe00003b, 0xe0000c2, 0xe0000c3, 0xe00067d, 0xf00003a,
            0x1000006c, 0x11000074, 0x11000076, 0x140005b3, 0x1, 0x500000b,
            0x50000c4, 0x60000ce, 0x8000770, 0x9000013, 0x9000014, 0xa000768, 0xb0005b3
        };
        constexpr Word secondary[]{
            0, 0x500000a, 0xa000040, 0xa00022d, 0xa0005b9, 0xa0005ba, 0xb00022e,
            0xb0005b2, 0xb0005b3, 0xc000073, 0xc000075, 0xc000077, 0xc000078,
            0xc0006b3, 0xc0006cd, 0xc0006ce, 0xd000021, 0xd00022c, 0xe000038,
            0xe000039, 0xe00067d, 0xe00067e, 0x1000006c, 0x11000074, 0x11000076,
            0x140005b3, 0x140005b4
        };
        constexpr Word requests[]{
            0, 0x400000c, 0x600008c, 0x600008d, 0x600008e, 0x900000e, 0x900000f, 0x9000015,
            0x9000016, 0x9000017, 0x900001f, 0x9000020, 0x9000021, 0x90006b2, 0xa00000f,
            0xa000014, 0xa000017, 0xa000018, 0xc000043, 0xd000042
        };
        constexpr Word branches[]{0x112e2e, 0x112e85, 0x112f1a, 0x112f43, 0x112c1a};
        const Word path = n % 144;
        const Word first = path >= 80 && path < 100 ? 0x600008c : path == 100 ? 0x700005d :
                           path == 101 ? 0x700076e : primary[path % std::size(primary)];
        const Word second = path >= 124 ? 0x500000a : path >= 104 ? 0xa00022d :
                            secondary[path % std::size(secondary)];
        const Word want = path == 100 ? 0x400000c : path == 101 ? 0x600008c :
                          requests[(path >= 104 ? path - 104 : path) % std::size(requests)];
        m.put(stack + 4, handle);
        m.put(stack + 8, varying(want));
        m.put(stack + 12, rng());
        m.put(data + 0x33e, 0x500, 2);
        m.put(data + 0x12a, 0x300, 2);
        m.put(data + 0x13c, k == 0 ? none : tag);
        m.put(data + 0x212, k == 1 ? 0xff : 0, 1);
        m.put(data + 0x213, k == 2 ? 0xff : 1, 1);
        m.put(data + 0x218, k == 3 ? none : tag);
        m.put(data + 0x21c, k == 4 ? none : handle + 1);
        m.put(records + 0x1000 + 12 * 3 + 8, result);
        m.put(records + 0x1000 + 12 * 6 + 8, arg);
        m.put(result + 0x17c, k & 1 ? 0xffff : 2, 2);
        m.put(arg + 0x17c, k & 2 ? 0 : 1, 2);
        m.put(data + 0x314, rng(), 1);
        m.put(data + 0x5b0, rng(), 1);
        m.put(data + 0x37c, varying(first));
        m.put(data + 0x5a4, varying(second));
        for (Word i = 0; i < 49; ++i)
            m.put(0x113150 + i, i == 0 || i == 3 || i == 29 ? 0 :
                  i == 13 ? 1 : i == 46 ? 2 : i == 48 ? 3 : 4, 1);
        for (Word i = 0; i < 5; ++i) m.put(0x11313c + 4 * i, n >= 144 && k == 1 ? 0 : branches[i]);
        break;
    }
    case 0x1e10f0:
        g[1] = data;
        m.put(data + 0x44, k == 1 ? 0 : 1);
        m.put(data + 0x3c, arg);
        m.put(arg, locations);
        m.put(event_record, event_parts);
        m.put(locations + 0x50, 0xa88180);
        m.put(event_parts + 0x50, 0xa88188);
        break;
    case 0x10a8d0:
        g[1] = handle;
        m.put(data + 0x178, varying(k == 0 ? none : k));
        break;
    case 0x10af40:
        m.put(stack + 4, handle);
        m.put(data + 0x250, k == 0 ? none : tag);
        m.put(data + 0x254, k == 1 ? none : handle);
        m.put(data + 0x258, varying(k == 7 ? 0x7f882234 : half));
        m.put(0x46a17c, two);
        break;
    case 0xc0680:
        g[2] = arg;
        g[7] = k == 1 ? handle : k == 2 ? tag : handle + 1;
        m.put(arg, k == 0 ? none : handle);
        m.put(records + 0x1000 + 12 * 6 + 8, result);
        m.put(data + 12, k == 4 ? none : handle + 1);
        m.put(result + 12, none);
        break;
    case 0xcc1e0: {
        constexpr Word table[]{
            0xcc27f, 0xcc286, 0xcc271, 0xcc278, 0xcc303, 0xcc303, 0xcc28d, 0xcc294,
            0xcc2be, 0xcc2c5, 0xcc2b0, 0xcc2b7, 0xcc303, 0xcc303, 0xcc2cc, 0xcc2d3
        };
        const Word path = n % 32;
        const Word action = path == 16 ? 0 : path == 17 ? 9 : 1 + path % 8;
        m.put(stack + 4, handle);
        m.put(stack + 8, path < 8 || path == 17 ? tag : path == 18 ? none :
                         path == 19 ? handle : tag + 1);
        m.put(stack + 12, action);
        m.put(data + 0x212, path == 18 ? 0xff : 0, 1);
        m.put(data + 0x213, path == 19 ? 0xff : 1, 1);
        m.put(data + 0x218, tag);
        m.put(data + 0x21c, tag + 1);
        m.put(data + 0x24c, k == 1 ? none : handle + 1);
        for (Word i = 0; i < std::size(table); ++i)
            m.put(0xcc30c + 4 * i, n >= 32 && k == 7 ? 0xcc2b0 : table[i]);
        break;
    }
    case 0x11e7b0: {
        g[0] = data;
        const auto cluster = static_cast<std::int16_t>(k == 0 ? -1 : k == 1 ? 32 : rng());
        m.put(data + 4, Word(cluster), 2);
        m.put(0x4f3218, arg);
        m.put(arg + 0x1138 + Word(cluster >> 5) * 4, k == 0 ? none : k == 1 ? 0 : rng());
        break;
    }
    case 0x17a2f0:
        m.put(stack + 4, record);
        m.put(record + 0x100, k ? handle : none);
        m.put(elements + 5 * 0x54 + 0x3c, k == 1 ? none : handle + 1);
        m.put(elements + 6 * 0x54 + 0x3c, none);
        break;
    case 0x17a380:
        g[0] = k == 0 ? none : handle;
        m.put(record + 8, k == 4 ? none : handle);
        directory(0x4f9b5c, pool + 0x100, result);
        m.put(result + 24 * 5 + 4, rng(), 1);
        break;
    case 0x17a030:
        m.put(stack + 4, record);
        m.put(definition, k == 0 ? 0 : 0x20);
        m.put(definition + 20, k == 1 ? 0 : 2);
        m.put(definition + 24, event_record);
        for (Word i = 0; i < 2; ++i) {
            m.put(event_record + 56 * i + 24, k == 2 && i == 0 ? 0 : 2);
            m.put(event_record + 56 * i + 28, event_parts);
            m.put(event_parts + 56 * i + 12, k == 3 && i == 0 ? 0 : 0x7464746c);
            m.put(event_parts + 56 * i + 16, k == 4 && i == 1 ? none : tag);
        }
        break;
    case 0x17b880:
        g[6] = record;
        m.put(definition + 12, k == 0 ? 0 : 3);
        m.put(record + 0x7c, k & 1 ? none : handle);
        m.put(record + 0x80, k == 1 ? none : handle);
        m.put(record + 0x84, none);
        m.put(0x474c24, k == 3 ? 0xffff : 3, 2);
        m.put(0x4ecc0c, result);
        m.put(0x4ecc18, data);
        m.put(data + 48, arg);
        m.put(arg + 16, k == 6 ? 0xffff : 0x8132, 2);
        break;
    case 0x1af2e0: {
        m.put(stack + 4, arg);
        m.put(stack + 8, result);
        m.put(0x52be40, k == 15 ? 0 : data);
        m.put(data + 20, k < 14 ? 0x30 : 0);
        m.put(0x46a0cc, half);
        constexpr Word fields[]{76, 80, 84, 68, 72};
        for (Word row : {arg, result}) {
            for (Word i = 0; i < 5; ++i)
                m.put(row + fields[i], varying(k / 2 == i && (row == arg) == bool(k & 1) ? two : one));
            m.put(row + 88, k == 13 ? (row == arg ? 1 : 2) : k == 12 ? 0 : 3, 1);
            m.put(row + 40, k == 12 || (k == 10 && row == arg) || (k == 11 && row == result), 1);
            m.put(row, row == arg ? handle : tag);
        }
        break;
    }
    case 0xfcec0: {
        directory(0x4ecbd0, arg, data);
        g[1] = handle;
        g[0] = result;
        m.put(result, rng());
        m.put(data + 5 * 12 + 8, record);
        m.put(record + 0x12c, k == 0 ? 0 : 32, 1);
        m.put(record + 0x132, k & 1 ? 0xffff : 1, 2);
        m.put(record + 0x134, 2, 2);
        m.put(0x4ecc10, event_record);
        m.put(0x4ecc18, definition);
        m.put(definition + 0x144, locations);
        m.put(definition + 0x13c, elements);
        for (Word i = 0; i < 13; ++i)
            m.put(locations + 88 + 4 * i, varying(i % 4 ? half : one));
        m.put(locations + 88 + 52, 1, 2);
        m.put(elements + 200 + 112 + 44, parts);
        m.put(event_record + 44, parts);
        m.put(parts + 16, 0x8123, 2);
        m.put(0x46a12c, varying(half));
        break;
    }
    case 0xc6920:
        directory(0x4ecbd0, arg, data);
        g[7] = handle;
        g[6] = tag;
        m.put(data + 5 * 12 + 3, k == 0 ? 1 : k == 14 ? 32 : 0, 1);
        m.put(data + 3 * 12 + 3, k == 1 ? 5 : 2 + k % 3, 1);
        m.put(0x474d10, locations);
        m.put(0x474d18, elements);
        for (Word i = 0; i < 3; ++i) {
            m.put(locations + 4 * i, varying(i == 2 ? one : 0));
            m.put(elements + 4 * i, varying(i == 0 ? one : 0));
        }
        m.put(0x46a0e8, 0);
        m.put(0x44a98c, varying(0xbf000000));
        m.put(0x46a44c, varying(half));
        m.put(0x46a12c, varying(0x3e800000));
        break;
    case 0x43810:
        m.put(stack + 4, handle);
        m.put(0x4d4fb8 + 5 * 4, k == 0 ? none : tag);
        break;
    case 0x1806a0:
        directory(0x4f7220, arg, data);
        g[0] = handle;
        m.put(data + 5 * 64 + 60, k == 0 ? none : tag);
        m.put(data + 3 * 64 + 60, k == 1 ? none : 7);
        m.put(data + 7 * 64 + 60, none);
        break;
    case 0x17ed80: {
        const Word bit = k == 3 ? 31u : k == 4 ? 255u : k;
        g[2] = ((k & 1) << (bit % 32)) | (((k >> 1) & 1) << ((bit + 1) % 32));
        m.put(stack + 4, varying(k & 1 ? two : half));
        m.put(stack + 8, bit);
        c.abi.xmm[1][0] = varying(k & 1 ? half : one);
        c.abi.xmm[2][0] = varying(k & 2 ? two : half);
        if (n < limit) c.abi.x87_depth = k % 8;
        break;
    }
    case 0x17ef70: {
        constexpr Word emitter = data + 5 * 72;
        constexpr Word old = elements + 3 * 56;
        directory(0x4f7214, arg, data);
        directory(0x4f7210, arg + 0x100, elements);
        directory(0x4ecbd0, arg + 0x200, records + 0x1000);
        m.put(records + 0x1000 + 5 * 12 + 8, result);
        m.put(result, tag);
        m.put(definition + 0x98, result + 0x100);
        m.put(result + 0x108, 0x301);
        m.put(definition + 2, 2 * k, 2);
        for (Word j = 8; j <= 20; j += 4) m.put(definition + j, varying(one));
        m.put(emitter + 4, tag);
        m.put(emitter + 8, handle);
        m.put(emitter + 12, 0, 2);
        m.put(emitter + 20, varying(half));
        m.put(emitter + 56, k == 5 ? none : tag);
        m.put(emitter + 60, none);
        for (Word j = 12; j <= 48; j += 4) m.put(old + j, varying(one));
        m.put(old + 28, k == 8 || k == 9 ? one : two);
        m.put(old + 32, one);
        m.put(old + 36, half);
        m.put(0x474c24, k == 10 ? 0xffff : 3, 2);
        m.put(0x4ecc0c, result);
        m.put(0x4ecc18, result + 0x200);
        m.put(result + 0x230, result + 0x300);
        m.put(result + 0x310, 0xff81, 2);
        m.put(stack + 4, k == 0 ? 0 : k == 12 ? 0xffff : 2);
        m.put(stack + 8, k == 9 ? 1 : 0);
        if (k == 8 || k == 9) c.abi.eflags &= ~1024u;
        g[0] = handle;
        break;
    }
    case 0x17eed0: {
        directory(0x4f7214, arg, data);
        g[0] = handle;
        const Word current = data + 5 * 72;
        m.put(current + 4, tag);
        m.put(current + 20, k == 3 ? 0 : half);
        m.put(current + 36, k == 4 ? 0 : k == 5 ? 0x7fc00123 : half);
        m.put(definition + 2, k & 1, 1);
        m.put(definition + 4, k == 10 ? 0 : k == 12 ? 0x7fc00041 : two);
        constexpr Word delta[]{0, half, one, two, 0x3e800000, 0xbf800000, 0x7fc00001, 0x7f800001};
        m.put(stack + 4, delta[k % std::size(delta)]);
        break;
    }
    case 0x169151:
    case 0x169376:
    case 0x16945e: {
        const Word user = k == 0 ? none : k % 4;
        g[0] = g[1] = user;
        m.put(0x4f6498, data);
        m.put(stack + 4, handle);
        m.put(stack + 8, varying(k & 1 ? 0x8001 : 13));
        m.put(data + 0x20cc * user + 16, k % 3 == 1 ? handle : tag);
        m.put(data + 0x20cc * user + 0x1020, k % 3 == 2 ? handle : none);
        break;
    }
    case 0x165370: {
        constexpr Word current[]{0,0,0,1,1,1,1,3,2,1,2,2,3,4,4,0xff};
        constexpr Word requested[]{0,1,2,1,2,2,2,2,0,1,2,1,3,4,2,3};
        constexpr Word queued[]{0,0,0,0,0,2,3,1,1,3,2,4,3,3,1,1};
        const Word row = data + 0x558 + (handle & 0xffff) * 24;
        g[0] = handle;
        g[1] = (g[1] & ~255u) | requested[k];
        m.put(0x4f3218, arg);
        m.put(arg + 12, k == 2 ? 4 : 1, 1);
        m.put(0x4f63b8, data);
        m.put(row + 20, current[k], 1);
        m.put(row + 22, queued[k], 1);
        m.put(0x46a0cc, varying(0x3ecccccd));
        m.put(data + 0xc14, 2);
        m.put(0x56dfa8, k == 8 ? 0 : handle);
        m.put(data + 0x2c + (handle & 0xffff) * 4, k == 11 ? none : tag);
        break;
    }
    case 0xd50f0:
        g[0] = arg;
        m.put(stack + 4, handle);
        break;
    case 0x14dc50:
        g[6] = result;
        m.put(stack + 4, arg);
        m.put(0x4ecc14, k == 0 ? 0 : event_record);
        m.put(event_record + 0x80, k == 1 ? 0 : 4);
        m.put(0x4ecc18, k == 2 ? 0 : data);
        m.put(event_record + 0x84, event_parts);
        m.put(event_parts + 28, k == 3 ? none : 3);
        m.put(event_parts + 4, tag);
        m.put(data + 8, k == 4 ? none : tag);
        m.put(arg, k % 4);
        m.put(arg + 0x40, k < 9 ? none : handle);
        directory(0x4ecbd0, pool, locations);
        m.put(locations + (handle & 0xffff) * 12 + 8, definition);
        m.put(definition + 0xaa, k == 10 || k == 11 ? 6 : 2, 1);
        break;
    case 0x22ac90:
        g[1] = data;
        m.put(data + 8, result);
        m.put(result + 0x84, rng());
        break;
    case 0x17e460:
        g[0] = handle;
        g[1] = record;
        m.put(stack + 4, k == 3 || k == 10 ? 0 : arg);
        m.put(stack + 8, varying(k == 7 ? 0 : 1));
        m.put(arg, varying(k == 0 || k == 12 ? 8 : 4));
        m.put(arg + 0x54, rng());
        m.put(arg + 0x58, rng());
        m.put(arg + 0x5c, k == 5 || k == 6 ? result : 0);
        m.put(record + 0x7c, handle);
        directory(0x515f14, event_record, data);
        m.put(data + 0x502, k == 2 || k == 10 || k == 11, 1);
        m.put(data + 0x528, rng());
        m.put(data + 0x52c, rng());
        m.put(0x46a0dc, varying(0xbf800000));
        break;
    case 0x17d210: {
        const auto path = n % 32;
        m.put(stack + 4, record);
        m.put(record + 0x5c, 0, 2);
        m.put(record + 2, (k & 1 ? 0x20 : 0) | (k & 2 ? 0x400 : 0), 2);
        m.put(record + 0x48, k == 10 ? none : handle);
        m.put(record + 0x6c, half);
        m.put(record + 0x70, two);
        m.put(record + 0x7c, handle);
        m.put(definition + 12, 1);
        m.put(definition + 24, event_record);
        m.put(event_record + 24, path == 0 ? 0 : 2);
        m.put(event_record + 28, event_parts);
        for (Word i = 0; i < 2; ++i) {
            const auto part = event_parts + i * 56;
            m.put(part, (k + i) % 4, 2);
            m.put(part + 2, path == 4 ? 2 : path == 5 ? 1 : 0, 2);
            m.put(part + 4, path == 1 ? 0xffff : path == 2 ? 3 : 0, 2);
            m.put(part + 6, k & 7, 1);
            m.put(part + 8, k == 6 || k == 10 ? 0x6f626a65 : 0x736e6421);
            m.put(part + 16, path == 3 ? none : handle);
            m.put(part + 40, varying(half));
            m.put(part + 44, varying(two));
            m.put(part + 48, i ? 0x20 : 0);
            m.put(part + 52, i ? 0 : 0x20);
        }
        m.put(locations + 2, k & 1 ? 2 : 0xffff, 2);
        for (Word i = 0; i < 44; i += 4) m.put(locations + 12 + i, varying(one + i));
        m.put(0x474d1c, data);
        m.put(0x474d08, data + 4);
        constexpr Word targets[]{0x17d637, 0x17d654, 0x17d674, 0x17d6dc};
        for (Word i = 0; i < 4; ++i)
            m.put(0x17d718 + 4 * i, n > 32 && k == 7 ? 0x12345 : targets[i]);
        break;
    }
    case 0x17d730: {
        constexpr Word groups[]{
            0x6c656e73, 0x636f6c6e, 0x4d475332, 0x63686172, 0x63686172, 0x63686172,
            0x63686172, 0x6a707421, 0x64656361, 0x64656361, 0x64656361, 0x64656361,
            0x64656361, 0x6f626a65, 0x6f626a65, 0x6f626a65, 0x6c696768, 0x6c696768,
            0x6c696768, 0x6c696768, 0x736e6421, 0x736e6421, 0x736e6421, 0x736e6421,
            0x7464746c, 0xa0000001, 0x51746167, 0x68686868, 0x6e6e6e6e, 0x63686172,
            0x64656361, 0x6f626a65
        };
        const auto path = n % std::size(groups);
        g[0] = data + 36;
        g[1] = locations;
        g[2] = path == 19 || path == 23 ? 1 : 0;
        m.put(stack + 4, record);
        m.put(stack + 8, event_parts);
        m.put(stack + 12, data);
        m.put(stack + 16, data + 12);
        m.put(stack + 20, half);
        m.put(event_parts + 8, groups[path]);
        m.put(event_parts + 6, path == 9 ? 16 : 0, 1);
        m.put(event_parts + 16, path == 3 ? none : tag);
        m.put(record + 0x48, path == 18 || path == 22 ? none : handle);
        m.put(locations + 2, path == 4 || path == 16 || path == 20 ? 0xffff :
                             path == 5 ? 0x8004 : 0x1234, 2);
        m.put(0x46a118, 0);
        m.put(0x46a130, half);
        m.put(0x51df78, data);
        m.put(0x474d04, data);
        m.put(0x56e226, k & 1, 1);
        break;
    }
    case 0x17b1f0: {
        const bool mcc = k & 1;
        const Word replace = mcc ? 0x700055a : 0x700054e;
        const Word root = mcc ? 0x400055b : 0x400054f;
        g[0] = handle;
        g[1] = k == 7 ? none : 2;
        m.put(stack + 4, k < 4 ? none : handle);
        m.put(stack + 8, k == 10 || k == 12 || k == 13 ? handle : none);
        m.put(stack + 12, arg);
        m.put(stack + 16, k == 1 || k == 4 ? 0 : 2);
        m.put(definition + 12, k == 0 ? 0 : 2);
        m.put(definition + 16, definition + 0x40);
        m.put(definition + 0x40, replace);
        m.put(definition + 0x44, k == 2 ? 0 : k == 5 || k == 6 ? root : 0x2000001);
        m.put(record + 12, k < 5 ? 0x30000d9 : root);
        m.put(arg + 24, k == 3 || k == 11 ? 0x30000d9 : 0x3000040);
        m.put(arg + 52, k == 6 || k == 7 ? root : 0x30000d9);
        break;
    }
    case 0x17b450:
        g[0] = data;
        m.put(data, k == 1 ? none : 0x1234, 2);
        m.put(stack + 4, record);
        m.put(stack + 8, k % 3);
        m.put(stack + 12, k & 1);
        break;
    case 0x17b580:
        g[0] = arg;
        g[2] = k == 9 ? 0xffff : 0;
        g[6] = k == 7 ? data : result;
        m.put(arg + 4, k == 0 || k == 7 ? 0 : data);
        m.put(arg + 12, definition + 0x60);
        for (Word i = 0; i < 0x38; i += 4) {
            m.put(data + i, varying(one + i));
            m.put(definition + 0x60 + i, varying(half + i));
        }
        m.put(data, k == 1 ? 0 : k == 2 ? one : k == 3 ? 0x7fc12b34 : two);
        m.put(0x46a0ec, 0x38d1b717);
        break;
    case 0x176e70:
        g[7] = definition;
        m.put(stack + 4, k == 9 ? none : handle);
        m.put(stack + 8, tag);
        m.put(stack + 12, 3);
        m.put(stack + 16, 0xaabbccdd);
        break;
    case 0x17b980:
    case 0x17b9c0:
        g[0] = handle;
        for (Word i = 0; i < 16; ++i) {
            m.put(record + 0x110 + 8 * i, i == k && k != 7 ? 0 : definition);
            m.put(record + 0x114 + 8 * i, i == k || i == 3 ? none : handle);
        }
        break;
    case 0x177f10:
    case 0x2520a0: {
        const bool element = entry == 0x177f10;
        const auto stride = element ? 0x54u : 0x34u;
        const auto start = element ? elements : parts;
        g[6] = start + 3 * stride + (k % 3 ? 0 : 1);
        m.put(g[6], 0x8111, 2);
        m.put(start + 5 * stride, 0x8811, 2);
        m.put(arg, k & 1 ? none : handle);
        m.put(arg + 4, k & 2 ? none : handle);
        m.put(stack + 4, arg);
        if (element) g[3] = k == 11 ? arg : arg + 4;
        else g[7] = k == 11 ? arg : arg + 4;
        break;
    }
    case 0x179230:
        if (n < limit && c.abi.x87_depth > 3) c.abi.x87_depth = 3;
        g[0] = k == 3 ? data : k == 5 ? result + 0xe78 : result;
        g[1] = data;
        g[2] = k == 6 ? result + 0x28 : arg;
        m.put(g[0] + 0xa4, rng());
        m.put(stack + 4, k == 7 ? arg : data);
        for (Word i = 0; i != 3; ++i) m.put(g[2] + i * 4, varying(k == 1 ? 0 : one));
        m.put(0x46a0dc, 0xbf800000);
        m.put(0x46a11c, two);
        m.put(0x46a0ec, 0x38d1b717);
        m.put(0x474d1c, data);
        m.put(0x474d10, arg);
        break;
    case 0x1798e0:
        g[2] = k == 2 ? stack + 8 : data;
        m.put(stack + 16, k & 1);
        break;
    case 0x17a230:
        g[0] = k == 0 ? none : handle;
        m.put(record + 0x7c, k == 5 ? none : handle);
        m.put(record + 0x80, none);
        m.put(locations + 5 * 0x3c + 4, handle + 1);
        m.put(locations + 6 * 0x3c + 4, none);
        break;
    case 0x17a420:
        g[6] = k == 0 ? none : handle;
        m.put(data + 0x11c, k == 5 ? 0 : 24, 2);
        m.put(data + 0x11e, 0x200, 2);
        m.put(data + 0x204, none);
        m.put(data + 0x208, 3, 1);
        m.put(data + 0x20c, handle);
        m.put(data + 0x210, 2, 1);
        m.put(data + 0x214, k == 6 ? none : handle);
        break;
    case 0x17aeb0: {
        constexpr Word targets[]{0x17aebd, 0x17aec1, 0x17aed0, 0x17aed9};
        g[0] = 0xcafe0000 | (k % 4);
        m.put(0x17aee0 + 4 * (k % 4), n >= limit && k == 7 ? 0x12345 : targets[k % 4]);
        break;
    }
    case 0x250170: {
        constexpr Word groups[]{0x65666665, 0x666f6f74, 0x736e6421, 0xabcdef};
        g[0] = k == 0 ? none : handle;
        g[2] = groups[k % 4];
        break;
    }
    case 0x17c6a0:
    case 0x17c6e0: g[0] = handle; break;
    case 0x176a20:
    case 0x176a30:
    case 0x250430:
    case 0x250440:
    case 0x250410:
        g[0] = data;
        m.put(data + 12, rng());
        m.put(data + 0x16, rng(), 1);
        break;
    }
    if (n >= exhaustive(entry)) {
        if (n % 19 == 0) m.drop(definition);
        if (n % 23 == 0) m.drop(record);
        if (n % 29 == 0) m.drop(tags);
        if (n % 31 == 0) m.drop(data);
        if (n % 37 == 0) m.denied_write = arg;
        if (n % 41 == 0) c.abi.x87_depth = 8;
        if (n % 43 == 0) m.denied_write = stack - 4;
        if (n % 47 == 0) m.drop(0x46a0d0);
    }
    return c;
}

template<class Original, class Candidate>
bool compare_effect(Word entry, unsigned n, Case& c, TotalsByKind& t, Original original, Candidate candidate) {
    auto run = [&](WorldState& s, auto body) {
        std::optional<SourceEffectCompiledSymbolsTu15> lease;
        if (entry == 0x17b1f0 && (n & 1)) lease.emplace(s.memory, source_namespace);
        return body(s);
    };
    return check(entry, n, c, t, [&](WorldState& s) { run(s, original); },
                 [&](WorldState& s) { return run(s, candidate); }, exhaustive(entry));
}
bool check_entry(Word entry, unsigned n, Case& c, TotalsByKind& t) {
    switch (entry) {
#include "effect_cases.inc"
    default: throw std::logic_error("Unknown effect entry");
    }
}
std::set<Word> coverage(Word entry) {
    switch (entry) {
#include "effect_coverage.inc"
    default: throw std::logic_error("Unknown effect coverage");
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const auto requested = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    set_mode(mode, "HALO2_VERIFY_EFFECT_RUNTIME");
    required_child = required;
    SourceEffectCompiledSymbolsTu15 symbols_for_mcc(source_namespace, true, name_of);
    std::mt19937 rng(0x176e70);
    constexpr Word entries[]{
#include "effect_entries.inc"
    };
    for (const auto entry : entries) {
        const auto cases = std::max(requested, exhaustive(entry));
        observed.clear();
        TotalsByKind t;
        for (unsigned n = 0; n < cases; ++n) {
            auto c = fixture(rng, n, entry);
            if (!check_entry(entry, n, c, t)) return 1;
        }
        if (!t.read_faults || !t.fast_pages || (!census_mode && !t.instruction_fallbacks)) {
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
            // These unsigned correction branches immediately follow
            // a logical 32-bit shift right by 16. Its high word cannot set
            // the sign bit. Each original conversion is still retained.
            for (Word pc : {0x176f50u, 0x176f80u, 0x17d5e2u, 0x17edf7u}) {
                if (!expected.contains(pc)) continue;
                for (Word high = 0; high < 65536; ++high) {
                    physics_contact_runtime_detail::Flags f{};
                    const Word shifted = f.right((high << 16) | 0xffff, 16, 4, false);
                    f.logic(shifted, 4);
                    if (shifted != high || f.sf != f.of)
                        throw std::logic_error("Reachable sign correction after logical shift");
                }
                expected.erase(pc);
            }
            if (expected != observed) {
                for (Word pc : expected)
                    if (!observed.contains(pc)) std::fprintf(stderr, "Missing path %x in %x\n", pc, entry);
                return 1;
            }
        }
    }
}
