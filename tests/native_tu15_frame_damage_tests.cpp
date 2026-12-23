#include "native_tu15_movement_differential.hpp"
#include "gameplay/units/native_tu15_frame_damage.hpp"
#include "gameplay/units/native_tu15_damage_body_health.hpp"
#include "gameplay/units/native_tu15_damage_report_impulse.hpp"
#include "gameplay/units/native_tu15_damage_impulse_delivery.hpp"
#include "halo2/native_tu15_damage_response.hpp"
#include "halo2/source_damage_voice_request_tu15.hpp"
using namespace frame_misc_harness;
using namespace movement_differential;

namespace {
constexpr Word stack = 0x2000ac00, objects = 0x10000000, rows = objects + 0x200;
constexpr Word body = 0x10002001, sibling = 0x10002801, tags = 0x10004000;
constexpr Word definition = 0x10005000, model = 0x10006000, sections = model + 0x300;
constexpr Word globals = 0x10007000, options = globals + 0x500, seed = globals + 0x900;
constexpr Word materials = 0x10008000, info = 0x10009000, damage = info + 0x200;
constexpr Word region_data = 0x1000a000, region_rows = region_data + 0x200;
constexpr Word out = 0x1000b000, source = out + 0x300, table = out + 0x600;
constexpr Word none = 0xffffffff, handle = 0x81110005, attachment = 0x81230006;
constexpr Word half = 0x3f000000, one = 0x3f800000, two = 0x40000000;
bool selected_mode;
std::set<Word> observed;
Word active_entry;

void child(WorldState& s, Word target, Word site = 0) {
    auto& g = s.gp;
    const auto after = r(s.memory, g[4], 4);
    returns.insert(after);
    auto hash = mix(mix(entry_hash(s, target), after), site);
    hash = mix(hash, s.fp.word());
    for (unsigned i = 0; i < s.fp.count; ++i) {
        std::array<unsigned char,10> bytes;
        std::memcpy(bytes.data(), &s.fp.lanes[i], 10);
        for (auto b : bytes) hash = mix(hash, b);
    }
    log_call(hash);
    if (after == reject_child) {
        g[2] = 0x9b002442;
        s.flags.minus(7, 8, 4);
        throw std::runtime_error("Interrupted damage child");
    }
    auto put = [&](Word ptr, Word value, unsigned size = 4) { w(s.memory, s.observe, target, ptr, size, value); };
    const Word k = policy % 24;
    Word cleanup{}, value = 0xab120000, amount = one;
    switch (after) {
    case 0xa880b:
    case 0xb1c5b:
        if (target != (after == 0xb1c5b ? 0xb7e50u : 0xb6760u))
            throw std::logic_error("Unexpected object event target");
        cleanup = 8;
        value = r(s.memory, g[4] + 4, 4);
        put(out, r(s.memory, g[4] + 8, 4));
        break;
    case 0xde7c9:
        if (target != 0xd80a0) throw std::logic_error("Unexpected seat definition service");
        value = k == 1 ? 0 : model;
        amount = k == 2 ? half : one;
        if (k == 17) put(model + 0xd8, 1);
        break;
    case 0xcbe59: amount = k == 3 ? 0 : one; break;
    case 0xcbe6f: amount = k % 4 == 0 ? two : k % 4 == 1 ? one : k % 4 == 2 ? 0xbf800000 : 0; break;
    case 0xcbea8: value = g[0]; put(value, k == 4 ? 0 : none, 2); break;
    case 0xcbf6b: cleanup = 24; value = k > 3; put(r(s.memory, g[4] + 16, 4), k != 1, 1); break;
    case 0xcbf9b: cleanup = 4; break;
    case 0xcc020: value = k == 7; break;
    case 0xcc034: value = k == 8; break;
    case 0xcc045: amount = k == 9 ? 0xbf800000 : k == 10 ? 0 : one; break;
    case 0xcc05a: put(g[7], half); break;
    case 0xcc08c: cleanup = 8; s.fp.push(0.125L); break;
    case 0xcc133: value = k == 2; break;
    case 0xcc13d: cleanup = 4; break;
    case 0xcc1ba: put(out, r(s.memory, g[1], 4)); break;
    case 0xb242a: value = k == 4 ? none : 3; break;
    case 0xb2448: cleanup = 4; value = k == 5 ? 0 : sibling; break;
    case 0xb2492: amount = k == 6 ? 0 : one; break;
    case 0xb2585: cleanup = 24; break;
    case 0x11270a: cleanup = 12; value = k != 2; break;
    case 0x112717: value = k == 3; break;
    case 0x112728: value = g[0]; put(value, k == 4, 2); break;
    case 0x112747: value = k == 5; break;
    case 0x112760: put(g[0], 0xc020); break;
    case 0x112779: cleanup = 24; value = k != 6; break;
    case 0x11284b: cleanup = 28; value = k != 7; break;
    case 0x112877: cleanup = 24; value = k != 8; break;
    case 0x112898: cleanup = 12; value = k != 9; break;
    case 0x11f6ae: s.fp.st(0) = k & 1 ? 0.0L : 1.777L; break;
    case 0xde1da: g[4] -= g[0]; break;
    case 0xde223: value = k == 1 ? 0 : model; break;
    case 0xde27f: value = 2; break;
    case 0xde286: cleanup = 8; value = k == 5 ? 7 : 2; break;
    case 0xde2ce: cleanup = 4; put(g[3], 0x3456); break;
    case 0xde3c0: cleanup = 8; value = 1u << (r(s.memory, g[4] + 8, 4) & 31); break;
    case 0xde3de: cleanup = 12; put(g[6], g[3]); break;
    case 0xde40c: break;
    case 0xde44a: cleanup = 4; break;
    case 0xde479: cleanup = 4; value = k == 10 ? none : attachment; break;
    case 0xde4bf: case 0xde4eb: cleanup = 4; break;
    case 0xde4de: cleanup = 8; break;
    case 0xd8d97: case 0xd8ea8: case 0xd8f1e: case 0xd8f6f: case 0xdd6a4: break;
    case 0xd8dda: cleanup = 8; break;
    case 0xd8df2: value = k == 4 ? 0 : model; break;
    case 0xd8e2f: {
        cleanup = 20;
        const auto result = r(s.memory, g[4] + 20, 4);
        put(result + 0x2c, k & 1 ? 1 : 0x10000);
        put(result + 0x30, k == 3 ? 0 : 4, 1);
        break;
    }
    case 0xd8e97: case 0xd8f8d: cleanup = 12; break;
    case 0xd8f25: value = k != 5; put(stack - 0x38, k == 6 ? none : 3, 2);
        put(stack - 0x3c, k == 7 ? attachment : handle); break;
    case 0xd8f50: case 0xdd6df: value = 0; break;
    case 0xd8fa9: cleanup = 4; break;
    case 0xdd6ab: value = k != 1; put(stack - 4, k == 2 ? none : 3, 2); put(stack - 8, handle); break;
    case 0xdd6ca: cleanup = 4; value = k == 3 ? 0 : sibling; break;
    case 0xdd706: case 0xdd73a: cleanup = 12; value = k & 1; break;
    case 0xdb23d: cleanup = 4; amount = k == 0 ? 0 : one; break;
    case 0xdb26c: case 0xdb713: cleanup = 4; amount = k == 1 ? 0 : one; break;
    case 0xdb33f: cleanup = 20; amount = k == 5 ? 0 : one; break;
    case 0xdb3ae: case 0xdb9c3: cleanup = 8; break;
    case 0xdb400: amount = half; break;
    case 0xdb428: cleanup = 12; value = k == 3; break;
    case 0xdb460: cleanup = 16; break;
    case 0xdb4b2: case 0xdb958: value = k == 4 ? 0 : table; break;
    case 0xdb54d: case 0xdb8be: cleanup = 16; break;
    case 0xdb756: cleanup = 4; value = k == 6 ? 0 : materials; break;
    case 0xdb79c: cleanup = 8; amount = k == 7 ? 0 : one; break;
    case 0xdb863: put(body + 0x10a, 8, 1); break;
    case 0x116be4: value = k & 1; break;
    case 0x116c51: put(g[7], k == 3 ? none : 5); break;
    case 0x11701e: cleanup = 8; put(g[7], k <= 4 ? 2 : 1); break;
    case 0x11704e: case 0x117097: s.fp.push(k & 1 ? 1.L : 0.L); break;
    case 0x1170cc: value = k == 21 ? none : 4; break;
    case 0x1170eb: cleanup = 12; value = k != 22; put(r(s.memory, g[4] + 12, 4), 0x1324); break;
    case 0x117165: put(g[3] + 32, 0x11); break;
    case 0xcbbd4: value = k == 1 ? 0 : table; break;
    case 0xcbd0b: cleanup = 8; put(g[7], k % 3); break;
    case 0xcc3ee: cleanup = 8; value = k != 3; break;
    case 0xcc3ff: value = k != 5; break;
    case 0xcc44c: break;
    case 0xcc57d: cleanup = 24; value = k % 7; break;
    case 0xdd7b4: value = model; break;
    case 0xdd81a: value = k ? 1 : 0; put(g[6] + 4, attachment); break;
    case 0xdd8b9: value = k != 4; break;
    case 0xdd962: cleanup = 24; break;
    case 0xdd96b: value = 0; break;
    case 0xdd9ee: cleanup = 8; break;
    case 0xdb652: cleanup = 8; amount = k & 1 ? half : 0x7fc00055; break;
    case 0xd8fec: value = k == 0 ? 0 : model; break;
    case 0xd901b: case 0xd903a: cleanup = 16; break;
    case 0xdd518: case 0xdd5ad: cleanup = 20; break;
    case 0xdd582: cleanup = 8; break;
    case 0xdd58f: cleanup = 12; break;
    case 0xdd644: cleanup = 24; break;
    case 0xdc2ec: cleanup = 20; break;
    case 0xdc311: cleanup = 12; put(g[3], 0x9aaa999a); break;
    case 0xdc31e: cleanup = 4; break;
    case 0xdc32e: put(g[1], one); break;
    case 0xdc3a7: cleanup = 28; break;
    case 0x16099b: case 0x1609bb: case 0x160a39: cleanup = 8; value |= k & 1; break;
    case 0xcc6aa: put(g[6], one); break;
    case 0xcc6b4: cleanup = 4; break;
    case 0xcc6f5: break;
    case 0xcc728: cleanup = 8; break;
    case 0xcc74c: cleanup = 16; break;
    case 0xcc75c: case 0xcc772: case 0xcc971: cleanup = 4; value = k == 1 ? 0 : body; break;
    case 0xcc7c5: cleanup = 28; break;
    case 0xcc867: cleanup = 8; break;
    case 0xcc882: cleanup = 12; break;
    case 0xcc8bd: cleanup = 4; break;
    case 0xcc8fc: cleanup = 24; break;
    case 0xcc942: cleanup = 16; break;
    case 0xcc962: cleanup = 4; break;
    case 0xcc9d2: case 0xcc9f7: cleanup = 16; break;
    case 0xcca59: break;
    case 0xccbb3: cleanup = 20; break;
    case 0xdbc5d: cleanup = 4; value = k == 3 ? 0 : sibling; break;
    case 0xdbc89: value = k == 2 ? none : 3; break;
    case 0xdbca2: cleanup = 4; break;
    case 0xdbea1: case 0xdbef1:
        put(g[0] + 8, half);
        break;
    case 0xdbf70: case 0xdbf87: cleanup = 20; break;
    case 0xdbf96: break;
    case 0xdbfab: case 0xdbfbc: cleanup = 8; break;
    case 0xdbfcc: cleanup = 4; break;
    case 0xdbffb: value = k == 5 ? 0 : 1; break;
    case 0xdc019: break;
    case 0xdc01f: cleanup = 20; break;
    case 0xdc034: value = k == 6 ? 0 : 1; break;
    case 0xdc045: break;
    case 0xdc062: cleanup = 8; break;
    case 0xdc070: case 0xdc078: cleanup = 4; break;
    case 0xdbb6c: cleanup = 16; break;
    case 0xdbb84: cleanup = 4; break;
    case 0xda0b1: case 0x1509b7: cleanup = 4; value = k & 1 ? body : 0; break;
    case 0xb25b7: value = k == 1 ? none : 5; break;
    case 0xb2601: cleanup = 24; break;
    case 0xba93d: value = 0x5599; break;
    case 0xbabdd: put(g[7], 0x43434243); break;
    case 0xbabef: case 0x1d30da: cleanup = 8; break;
    case 0x111a76:
        cleanup = 24;
        if (k & 1) put(g[4] + 30, 0x123, 2);
        break;
    case 0xdc6c8: cleanup = 12; break;
    case 0xdc6ee: case 0xdc714: cleanup = 8; break;
    case 0xdc75f: cleanup = 4; break;
    case 0xdc771: cleanup = 16; break;
    case 0xdc7b7: break;
    case 0xdc7be: case 0xdcc8a:
        value = k == 23 ? 0 : 1;
        put(g[4] + 0x20, attachment);
        put(g[4] + 0x24, k == 20 ? none : 0, 2);
        break;
    case 0xdc804: cleanup = 4; break;
    case 0xdc80d: case 0xdcd59: value = 0; break;
    case 0xdc83d: cleanup = 8; break;
    case 0xdc879: cleanup = 12; break;
    case 0xdc928: case 0xdc983: case 0xdc9a5: break;
    case 0xdc9b5: cleanup = 12; break;
    case 0xdca58: cleanup = 12; value |= k == 3; break;
    case 0xdca7a: case 0xdcb30: cleanup = 16; break;
    case 0xdcabb: value |= k != 4; break;
    case 0xdcacd: cleanup = 20; break;
    case 0xdcada: break;
    case 0xdcbb9: case 0xdcbcf: cleanup = 4; break;
    case 0xdcbea: cleanup = 16; break;
    case 0xdccda: break;
    case 0xdcce2: cleanup = 8; put(g[4] + 0x2c, 0x33); break;
    case 0xdcd50: cleanup = 8; break;
    case 0xdcd77: cleanup = 4; break;
    case 0xdd1cd: cleanup = 12; value |= k == 6; break;
    case 0xdd1e7: cleanup = 4; value |= k != 7; break;
    case 0xdd2c8: case 0xdd365: cleanup = 20; put(out + 4, 3); break;
    case 0xdd337: cleanup = 8; break;
    case 0xdd342: cleanup = 12; break;
    case 0x1f1a02:
    case 0x1f1a54: cleanup = 4; break;
    case 0x1f1a31: cleanup = 4; value |= k != 9; break;
    case 0xd82c0:
    case 0xd8320: amount = k == 2 ? 0x7fc00777 : k == 4 ? 0x7f800001 : half; break;
    case 0xda875: value = k == 0 ? 0 : model; break;
    case 0xda92a: cleanup = 12; value |= k != 6; break;
    case 0xda980: amount = k == 7 ? 0x41200000 : k == 8 ? half : one; break;
    case 0xda9d4: s.fp.st(0) = k == 9 ? 2.L : 0.L; break;
    case 0xdaa8e: cleanup = 4; amount = k == 10 ? 0 : one; break;
    case 0xdaadd: case 0xdaaed: cleanup = 4; value = materials; break;
    case 0xdab00: cleanup = 8; amount = k == 11 ? 0 : half; break;
    case 0xdab30: cleanup = 4; amount = k == 12 ? 0 : half; break;
    case 0xdac4d: cleanup = 24; put(out, g[1]); break;
    case 0xdacc7: cleanup = 16; put(sibling + 0xc, none); break;
    case 0xdacdc: cleanup = 4; break;
    case 0xdacf7: cleanup = 4; put(g[7] - 4, 4, 1); break;
    case 0xdad0f: cleanup = 4; break;
    default:
        std::fprintf(stderr, "Unbound %x callback at %x\n", target, after);
        throw std::logic_error("Unexpected damage callback");
    }
    g[4] += 4 + cleanup;
    g[0] = value;
    g[1] = 0xc1200001 + k;
    g[2] = 0xee200030 + k;
    s.flags.minus(k, 3, 4);
    s.xmm[0] = _mm_castsi128_ps(_mm_set_epi32(0x3678, 0x9ab, 0x5678, amount));
    if (after == trace_after && activate_trace) activate_trace();
}
void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected damage tail");
    child(s, target, site);
}
#include "damage.inc"

Case make_case(Word entry, unsigned n) {
    Case c;
    std::mt19937 rng(entry ^ n);
    std::mt19937_64 numbers(entry ^ (n + 17));
    random_abi(rng, c, stack);
    c.policy = n;
    auto& m = c.memory;
    auto& g = c.abi.gp;
    const Word k = n % 24;
    auto varying = [&](Word value) { return n >= 24 && (rng() & 3u) ? special_float(numbers) : value; };
    m.put(stack, 0xbabe458a);
    m.put(out, 0);
    m.put(0x4ecbd0, objects);
    m.put(objects + 0x44, rows);
    m.put(rows + 5 * 12 + 8, body);
    m.put(rows + 6 * 12 + 8, sibling);
    m.put(body, 0xcabb0001);
    m.put(0x4f0414, tags);
    m.put(tags + 16 + 8, definition);
    m.put(tags + 32 + 8, damage);
    m.put(tags + 48 + 8, region_data);
    m.put(0x4f3218, options);
    m.put(0x4ecc1c, globals);
    m.put(0x46a0c8, 0x4f800000);
    m.put(0x46a0d0, varying(one));
    m.put(0x46a0ec, 0x38d1b717);
    m.put(0x46a0e8, 0x38d1b717);
    m.put(0x46a160, varying(0x37800000));
    m.put(info, 0xcabb0002);
    switch (entry) {
    case 0xb1c30: {
        m.put(0x4e78d0, objects);
        g[0] = k == 2 ? none : k == 3 ? 0 : (rng() & 0xffff0000u) | (handle & 0xffffu);
        const Word row = k == 4 ? 0x10010ffe - 0xd4 : k == 5 ? stack - 4 - 0xd4 : body;
        m.put(rows + (g[0] & 0xffffu) * 12 + 8, row);
        m.put(row + 0xd4, k == 0 ? none : k == 1 ? 0 : rng());
        m.put(stack + 4, rng());
        break;
    }
    case 0x13b360:
        m.put(0x4edf18, options);
        m.put(options + 0xc, n == 0 ? 4 : n == 1 ? 0xff : n - 2, 1);
        break;
    case 0xcbd80:
        g[1] = k == 1 ? 0 : source;
        m.put(stack + 4, handle);
        m.put(stack + 8, k == 1 || k == 21 ? 1 : k == 22 ? 6 : 7);
        m.put(stack + 12, k == 12 ? none : k == 13 ? 2 : 1);
        m.put(source, varying(k == 5 ? 0 : half));
        m.put(source + 4, varying(k == 5 ? 0 : one));
        m.put(body + 0x14, k == 6 ? attachment : none);
        m.put(body + 0x70, one);
        m.put(body + 0x74, half);
        m.put(body + 0xaa, k == 11, 1);
        m.put(body + 0x33e, 0x600, 2);
        m.put(body + 0x12a, 0x400, 2);
        m.put(body + 0x212, k == 16 ? none : 0, 1);
        m.put(body + 0x213, k == 17 ? none : 1, 1);
        m.put(body + 0x218, attachment);
        m.put(body + 0x21c, handle);
        m.put(definition + 0xbc, k == 18 ? 0x200 : k == 3 ? 0 : 2);
        m.put(options + 8, 2);
        m.put(0x4f3cd8, seed);
        m.put(0x51df54, globals);
        m.put(globals + 2, 30, 2);
        m.put(0x46a550, half);
        m.put(0x46ab2c, 0x3fc00000);
        m.put(0x46a13c, half);
        m.put(0x46a130, two);
        m.put(0xcc1c8, 0xcc15a);
        m.put(0xcc1cc, 0xcc16c);
        m.put(0xcc1d0, 0xcc17d);
        m.put(0xcc1d4, 0xcc197);
        break;
    case 0xb2320:
        g[6] = info;
        m.put(stack + 4, handle);
        m.put(options + 12, k == 1 ? 4 : k == 2 ? 3 : k == 3 ? 7 : 5, 1);
        m.put(rows + 5 * 12 + 3, k == 8 ? 11 : k == 9 ? 5 : 1, 1);
        m.put(body + 0x10a, k == 11 ? 4 : 0, 2);
        m.put(body + 0x13c, k == 11 ? none : 7);
        m.put(info + 8, 0xcafe0002);
        m.put(info + 12, k == 12 ? none : k == 13 ? 7 : 4);
        m.put(info + 16, k == 10 ? none : attachment);
        m.put(info + 0x34, varying(k == 16 ? 0xbf000000 : k == 17 ? two : half));
        m.put(info + 0x38, varying(k == 17 ? 0xbf000000 : k == 18 ? two : half));
        m.put(info + 0x44, varying(k < 14 ? 0xbf000000 : k == 15 ? two : half));
        m.put(info + 0x48, varying(k == 14 || k == 7 ? two : k < 14 ? 0xbf000000 : half));
        m.put(definition + 0x14, varying(one));
        m.put(damage + 0x40, varying(k >= 7 && k < 16 ? 0 : one));
        m.put(0x46a11c, one);
        m.put(0x44a498, one);
        m.put(0x46a0e4, one);
        m.put(0x4db5fc, 0xabcd1234);
        break;
    case 0x112620: {
        const Word animation = body + 0x400, overlay = body + 0x600;
        g[1] = k == 10 ? 3 : 1;
        m.put(stack + 4, handle);
        m.put(stack + 8, 2);
        m.put(stack + 12, 3);
        m.put(stack + 16, out);
        m.put(stack + 20, half);
        m.put(stack + 24, two);
        m.put(0x46a17c, varying(one));
        m.put(0x44a9e0 + g[1] * 4, k == 11 ? none : 2);
        m.put(0x44aa00 + g[1] * 4, k == 8 || (k >= 12 && k <= 16) ? none : 7);
        m.put(0x44aa20 + g[1] * 4, k == 17 ? none : 9);
        m.put(0x47c1f8, k == 3 ? 0x600008e : k == 4 ? 42 : 0x600008c);
        m.put(rows + 5 * 12 + 3, k == 18, 1);
        m.put(body + 0x14, k == 19 ? none : attachment);
        m.put(body + 0x1fc, k == 20 ? none : 3, 2);
        m.put(body + 0x33e, 0x600, 2);
        m.put(body + 0x12a, 0x400, 2);
        m.put(animation + 0x7c, k <= 1 || k > 18 ? 0x600008c : 0);
        m.put(animation, k == 21 ? none : 2);
        m.put(animation + 6, k == 22 ? none : 4, 2);
        m.put(animation + 0x1c, varying(k ? two : half));
        m.put(overlay, k >= 12 ? 128 : 0, 1);
        m.put(overlay + 0xdc, k == 12 ? none : 3);
        m.put(overlay + 0xe2, k == 13 ? none : 1, 2);
        m.put(overlay + 0xf8, varying(k == 14 ? two : half));
        m.put(definition + 0x108, varying(one));
        m.put(definition + 0x110, varying(one));
        break;
    }
    case 0x11f650:
        g[6] = source;
        g[7] = out;
        m.put(0x46a0dc, 0xbf800000);
        m.put(source, varying(k == 0 ? two : k == 1 ? 0xc0000000 : half));
        m.put(source + 4, varying(k & 1 ? half : 0xbf000000));
        m.put(out, varying(one));
        m.put(out + 4, varying(k == 3 ? 0x7f800052 : k & 1 ? half : one));
        break;
    case 0xde1d0:
        m.put(stack - 0x1440, 0);
        m.put(stack + 4, handle);
        m.put(stack + 8, k == 3 ? 0 : 5);
        m.put(stack + 12, 2);
        m.put(0x52be5c, globals);
        m.put(globals + 0x44, source);
        m.put(model + 0xe0, k == 2 ? 0 : 3);
        m.put(definition + 0x38, k == 6 ? none : 3);
        m.put(definition + 0x40, k == 7 ? none : 4);
        m.put(body + 0xb4, k == 8 ? none : 1);
        m.put(sibling + 0xb4, k == 9 ? none : 2);
        m.put(body + 0x118, k == 4 ? none - 10 : 30, 2);
        m.put(body + 0x11a, 0x400, 2);
        m.put(body + 0x400, k == 11 ? 0xff : 1);
        for (unsigned i = 0; i < 6; ++i) m.put(body + 0x70 + i * 4, varying(i));
        break;
    case 0xd8d50:
        c.abi.eflags &= ~0x400u;
        m.put(stack + 4, handle);
        m.put(stack + 8, info);
        m.put(stack + 12, k != 9);
        m.put(stack + 16, k & 1);
        m.put(options + 12, k == 2 ? 4 : 1, 1);
        m.put(body + 0x10a, k == 1 ? 4 : 2, 2);
        m.put(body + 0xd4, k == 8 ? none : 0x123);
        m.put(body + 0xaa, k == 10 ? 0 : 1, 1);
        m.put(body + 0x10, k == 11 ? none : attachment);
        m.put(body + 0x14, k == 12 ? none : attachment);
        m.put(model + 0xbc, k == 13 ? 0 : 2);
        m.put(model + 0xc0, sections);
        m.put(sections + 4, k == 14 ? 0 : 2, 1);
        m.put(sections + 0x3c, 0, 1);
        m.put(sibling + 12, none);
        m.put(sibling + 0xaa, k == 0 ? 0 : 1, 1);
        m.put(sibling + 0x10a, k == 15 ? 0 : 0x1000, 2);
        m.put(sibling + 0x1fc, k == 16 ? none : 0, 2);
        break;
    case 0xdd660:
        m.put(stack + 4, handle);
        m.put(stack + 8, k != 0);
        m.put(stack + 12, k != 2);
        m.put(body + 12, k == 7 ? none : attachment);
        m.put(body + 16, k == 8 ? none : attachment);
        m.put(rows + 5 * 12 + 3, k == 5 ? 0 : 1, 1);
        m.put(sibling + 0x13c, k == 4 ? none : 0);
        break;
    case 0xdb200: case 0xdb660:
        g[7] = out;
        m.put(stack + 4, handle);
        m.put(stack + 8, damage);
        m.put(stack + 12, info);
        m.put(stack + 16, out);
        m.put(out, k == 4 ? 0 : source);
        m.put(out + 4, model);
        m.put(out + 0x1c, varying(k == 0 ? 0xbf800000 : one));
        m.put(out + 0x30, k == 6 ? 0x41 : 0);
        m.put(source + 6, k == 9 ? none : k == 10 ? 3 : 0, 2);
        m.put(model, k == 6 ? 0x80 : 0, 1);
        m.put(model + 0xbc, 1);
        m.put(model + 0xc0, sections);
        m.put(model + 0x2c, varying(k == 1 ? two : half));
        m.put(model + 0x30, varying(half));
        m.put(model + 0x94, varying(k >= 8 ? two : half));
        m.put(model + 0x98, varying(half));
        m.put(model + 0xa0, varying(one));
        m.put(model + 0xa8, 0x3322);
        m.put(sections + 4, k <= 5 ? 0x80 : 0, 1);
        m.put(damage, k == 8 || k == 9 ? 3 : 1, 2);
        m.put(damage + 2, 1, 2);
        m.put(damage + 4, k == 3 || k == 4 ? 0 : 2);
        m.put(info + 4, k == 0 ? 0 : 1);
        m.put(info + 0x68, k & 1, 1);
        m.put(body + 0xaa, k == 5 ? 3 : 0, 1);
        m.put(body + 0xd4, k == 3 ? none : 0x67);
        m.put(body + 0xe4, varying(one));
        m.put(body + 0xec, varying(k == 4 ? two : half));
        m.put(body + 0xf0, varying(k == 3 ? 0 : k >= 8 ? two : half));
        m.put(body + 0x104, k == 4 ? 0x7fff : 0, 2);
        m.put(body + 0x10a, k == 8 ? 0x4000 : k == 6 ? 4 : k == 11 ? 16 : k == 12 ? 128 :
                          k == 13 ? 2 : k == 14 ? 8 : 0, 2);
        m.put(body + 0x12c, k == 15 ? none : 0);
        m.put(body + 0x13c, k == 2 ? none : 0);
        m.put(definition + 0x260, k == 16 ? none : 0x12);
        m.put(options + 8, k <= 2 ? 1 : 2);
        m.put(0x5020c8, globals);
        m.put(globals + 0x44, materials);
        m.put(materials + 0x54, 0x5678);
        m.put(0x51df54, options + 0x80);
        m.put(options + 0x82, 30, 2);
        m.put(0x46a110, half);
        m.put(table + 0x40, varying(half));
        m.put(table + 0x48, varying(one));
        break;
    case 0x116b80: case 0x116c00: case 0x116ec0: {
        constexpr Word voice = body + 0x400;
        g[0] = handle;
        g[2] = k == 1 ? none : k == 2 ? 6 : 1;
        g[7] = out;
        m.put(body + 0x342, 0x400, 2);
        m.put(voice, k == 0 ? none : 1);
        m.put(definition + 12, 4);
        m.put(definition + 16, table);
        m.put(table + 28, k == 3 ? none : 0x3344);
        m.put(out, k == 4 ? 0 : none);
        if (entry == 0x116c00) {
            m.put(stack + 4, k == 5 ? 15 : k == 6 || k == 7 ? 12 : k == 8 ? 13 : 14);
            m.put(stack + 8, k == 0 ? 0 : source);
            m.put(stack + 12, k == 1 ? 0 : out);
            m.put(out, k <= 3 ? none : 0x5678);
            m.put(voice + 12, k <= 2 ? 0 : k == 8 ? 13 : 11, 2);
            m.put(voice + 0x44, 0x234);
            m.put(voice + 0x49, k == 6, 1);
            m.put(body + 0x10a, k == 4 || k == 5 ? 4 : 0, 1);
        } else if (entry == 0x116ec0) {
            g[0] = k >= 12;
            g[1] = k == 12 ? none : 2;
            m.put(stack + 4, handle);
            m.put(stack + 8, k & 1);
            m.put(stack + 12, varying(half));
            m.put(stack + 16, varying(two));
            m.put(voice + 0x42, k == 0, 2);
            m.put(voice + 0x40, k == 5, 2);
            m.put(voice + 0x3e, k == 6 ? 3 : k == 9 ? 2 : 0, 2);
            m.put(voice + 12, k == 7 || k == 8, 2);
            m.put(body + 0x100, varying(k == 3 ? 0 : one));
            m.put(body + 0x12c, k == 15 || k == 16 ? 0 : none);
            m.put(damage + 0x14, k == 13 ? 128 : 0);
            m.put(damage + 0x12, k == 4 ? 1 : k < 12 ? 0 : k - 12, 2);
            m.put(0x5020c8, globals);
            m.put(globals + 0x44, materials);
            m.put(materials + 0x86, k == 15 ? 6 : 0, 2);
            m.put(0x4f3cd8, seed);
            m.put(0x51df54, options + 0x80);
            m.put(options + 0x82, 30, 2);
            for (Word at : {0x46a16c,0x44aa48,0x46a240,0x46a130,0x46a11c,0x46a0cc,0x449fd4})
                m.put(at, varying(half));
        }
        break;
    }
    case 0xcbb90:
        g[0] = handle;
        g[7] = out;
        m.put(body + 0x12c, k % 3 ? 0 : none);
        m.put(0x5020c8, globals);
        m.put(globals + 0x44, materials);
        m.put(materials + 0x54, 0x134);
        m.put(table + 0x24, varying(one));
        m.put(table + 0x28, varying(one));
        m.put(table + 0x18, varying(half));
        m.put(table + 0x1c, varying(half));
        m.put(definition + 0x104, varying(half));
        m.put(definition + 0x10c, varying(one));
        m.put(stack + 4, varying(k & 1 ? two : k & 2 ? one : 0));
        m.put(stack + 8, varying(k & 4 ? two : k & 8 ? one : 0));
        break;
    case 0xcbc50:
        g[0] = handle;
        g[3] = k < 6;
        m.put(stack + 4, k == 0);
        m.put(stack + 8, k == 1);
        m.put(stack + 12, k == 8);
        m.put(stack + 16, k == 9 || k == 10);
        m.put(stack + 20, varying(half));
        m.put(stack + 24, varying(k == 3 ? two : 0));
        m.put(definition + 0x114, varying(k == 2 ? 0 : one));
        m.put(body + 0x10a, k == 7 ? 4 : 0, 1);
        m.put(body + 0x134, k == 9 ? 32 : 0);
        m.put(body + 0x13c, k & 1 ? none : 0);
        m.put(options + 8, k == 11 || k == 12 ? 1 : 2);
        m.put(0x5020bb, k & 1, 1);
        break;
    case 0xcc350:
        m.put(stack + 4, handle);
        m.put(stack + 8, k == 0 ? 2 : k == 1 ? 0x100 : 0);
        m.put(stack + 12, info);
        m.put(stack + 16, out);
        m.put(rows + 5 * 12 + 3, k == 1 ? 1 : 0, 1);
        m.put(out + 8, 2);
        m.put(out + 4, k == 0 ? 0 : 1);
        m.put(out + 0x44, varying(one));
        m.put(out + 0x48, varying(two));
        m.put(info + 4, k == 2 ? 16 : 0);
        m.put(damage + 16, k <= 6 ? 3 : 0, 2);
        m.put(damage + 20, k == 3 ? 16 : k == 4 ? 0x4000 : 0);
        m.put(definition + 0x1f0, 0x400);
        m.put(definition + 0xbc, 128);
        m.put(0x46a110, one);
        m.put(damage + 0x40, varying(k > 5 ? two : half));
        m.put(body + 0x134, k == 7 ? 0x80000 : 32);
        m.put(body + 0x3dc, k == 8 ? 2 : 0, 1);
        m.put(body + 0x1f4, k & 1, 1);
        m.put(body + 0x13c, k == 8 ? none : 1);
        break;
    case 0xdd760:
        c.abi.eflags &= ~0x400u;
        m.put(stack + 4, info);
        m.put(stack + 8, handle);
        m.put(body + 0x10, k == 0 ? none : attachment);
        m.put(sibling, 1);
        m.put(sibling + 0xc, none);
        m.put(sibling + 0xaa, k == 8 ? 2 : 1, 1);
        m.put(sibling + 0x1fc, k == 1 ? none : 0, 2);
        m.put(sibling + 0x34, varying(one));
        m.put(info + 0x18, k == 2 ? attachment : none);
        m.put(info + 0xc, k == 3 ? attachment : none);
        m.put(info + 0x5c, varying(half));
        m.put(damage + 0x14, k == 3 ? 1 : k <= 5 ? 8 : 0);
        m.put(damage + 0x48, varying(one));
        m.put(damage + 0x4c, varying(half));
        m.put(definition + 0x1cc, table);
        m.put(definition + 0x38, k == 2 ? none : 3);
        m.put(region_data + 0x60, k == 3 ? 0 : 1);
        m.put(region_data + 0x64, k == 4 ? 0 : region_rows);
        m.put(table + 4, k == 7 ? 6 : 4);
        m.put(model + 0xd8, k == 6 ? 0 : 2);
        m.put(model + 0xdc, materials);
        m.put(materials + 20, 4);
        m.put(materials + 28, varying(k == 8 ? half : two));
        m.put(materials + 32, varying(one));
        m.put(materials + 36, varying(half));
        if (k == 22) {
            c.abi.eflags |= 0x400;
            m.put(info - 0x24, damage);
            m.put(info - 0x20, model);
            m.put(info - 0x1c, body);
        }
        break;
    case 0xde780: {
        g[0] = handle; g[1] = attachment; g[2] = info;
        m.put(body + 0xaa, k == 2 ? 3 : k == 3 ? 0x21 : 1, 1);
        m.put(sibling + 0xaa, k == 4 ? 4 : k == 5 ? 0x20 : 0, 1);
        m.put(damage + 0x14, k == 6 ? 0x2000 : 0);
        m.put(damage + 0x44, varying(half));
        m.put(sibling, 0xcabb0001);
        m.put(body + 0x1fc, k == 7 ? none : k == 8 ? 0xfffe : 1, 2);
        m.put(definition + 0x1cc, sections);
        m.put(sections + 0xb0 + 4, k == 9 ? 28 : k == 10 ? 4 : 6);
        m.put(sections - 0x160 + 4, 5);
        m.put(model + 0xd8, k == 11 ? none : k == 12 ? 0 : 4);
        m.put(model + 0xdc, region_rows);
        for (Word i = 0; i != 4; ++i) {
            m.put(region_rows + i*0x14, i == 3 ? 6 : 4 + i);
            m.put(region_rows + i*0x14 + 4, varying(i == 3 ? two : one));
        }
        break;
    }
    case 0xdb570:
        g[0] = handle;
        g[1] = source;
        g[3] = damage;
        m.put(stack + 4, info);
        m.put(source + 0x1c, varying(half));
        m.put(source + 4, table);
        m.put(table, k == 1 || k == 2 ? 0x20 : 0, 1);
        m.put(damage + 4, k == 2 ? 0x20 : 0);
        m.put(body + 0x10a, k == 3 ? 0x80 : 0, 1);
        m.put(info + 0x7c, k == 4 ? none : k == 5 ? 0xfffe : k == 6 ? 2 : 0, 2);
        m.put(globals + 0x150, 1);
        m.put(globals + 0x154, k == 7 ? 0 : materials);
        m.put(materials + 0x14, 2);
        break;
    case 0xd8fc0:
        g[7] = handle;
        m.put(body + 0x10a, k == 1 ? 8 : 0, 1);
        m.put(body + 0xe8, varying(k == 2 ? 0 : one));
        m.put(model + 0xb0, 0x765);
        m.put(0x473980, table);
        break;
    case 0xdd3b0: {
        constexpr Word data = body + 0x400, responses = sections + 0x100;
        m.put(stack + 4, model);
        m.put(stack + 8, handle);
        m.put(stack + 12, source);
        m.put(stack + 16, 0);
        m.put(stack + 20, out);
        m.put(body + 0x122, 0x400, 2);
        m.put(model + 0xc0, sections);
        m.put(sections + 12, k == 0 ? 0 : k == 1 ? 2 : 1);
        m.put(sections + 16, responses);
        m.put(data, k == 1 ? 1 : 0, 2);
        m.put(data + 4, k == 4 ? 9 : k == 5 ? 8 : 0, 2);
        m.put(0x51df54, globals);
        m.put(globals + 2, 30, 2);
        m.put(0x4f3cd8, seed);
        m.put(seed, rng());
        m.put(out + 0x30, k == 10 || k == 11 ? 0x400 : 0);
        for (Word i = 0; i < 2; ++i) {
            const auto ptr = responses + i * 0x50;
            m.put(ptr + 4, k == 10 ? 0x1000000 : k == 12 ? 0x800000 : k == 7 || k == 9 ? 0x200000 : 0);
            m.put(ptr + 8, varying(k == 2 ? one : 0));
            m.put(ptr + 0x2c, varying(k >= 3 && k <= 5 ? half : 0));
            m.put(ptr + 0x34, k == 5 ? none : 4);
            m.put(ptr + 0x44, varying(k == 13 ? one : k == 14 ? 0xbf000000 : 0));
            m.put(ptr + 0x4c, varying(k == 8 || k == 9 ? two : 0));
        }
        break;
    }
    case 0xdd5e0:
        g[1] = model;
        g[2] = k == 0 ? 0 : source;
        m.put(source + 6, k == 1 ? none : k == 2 ? 1 : 0, 2);
        m.put(model + 0xbc, 1);
        m.put(model + 0xc0, sections);
        m.put(sections + 8, varying(k == 3 ? 0 : one));
        m.put(sections + 4, k & 1);
        m.put(stack + 12, varying(one));
        m.put(stack + 16, varying(half));
        break;
    case 0xdc2b0:
        g[0] = k == 0 ? 0 : 1;
        g[1] = k == 1 ? 0 : 0x1234;
        g[2] = handle;
        m.put(stack + 4, 0x42);
        m.put(stack + 8, 0x77);
        break;
    case 0xd2b60: case 0xd2bd0: {
        constexpr Word next = 0x81440007, child_body = body + 0x500;
        g[0] = handle;
        g[3] = g[2] = out;
        m.put(out, handle);
        m.put(out + 4, k < 4 ? attachment : handle);
        m.put(out + 8, k == 1 || k == 5 || k == 7 || k == 8 || k == 9 ? none : attachment);
        m.put(body + 0x10, k == 7 ? none : attachment);
        m.put(body + 0x14, k == 0 ? none : attachment);
        m.put(body + 4, k == 1 ? 0 : 1 << 26);
        m.put(sibling + 0xc, k == 1 || k == 6 || k == 4 ? next : none);
        m.put(sibling + 0x10, k == 5 || k == 8 ? next : none);
        m.put(sibling + 0x14, none);
        m.put(sibling + 0xaa, k == 2 || k == 4 || k == 6 || k == 9 ? 2 : 0, 1);
        m.put(sibling + 0x1fc, 1234, 2);
        m.put(sibling + 4, k == 8 ? 0 : 1 << 26);
        m.put(rows + 7 * 12 + 8, child_body);
        m.put(child_body + 4, 1 << 26);
        m.put(child_body + 0xc, none);
        m.put(child_body + 0x10, none);
        m.put(child_body + 0x14, attachment);
        m.put(child_body + 0xaa, k == 6 ? 4 : 0, 1);
        break;
    }
    case 0x160900: {
        g[0] = k == 3 ? none : 1;
        g[1] = k == 1 ? 1 : k == 2 ? none : 0;
        m.put(0x4f63b8, globals);
        m.put(globals + 0xc14, 0);
        m.put(0x56dfa0, k != 0);
        m.put(0x4f54f4, materials);
        m.put(materials + 0x44, materials + 0x100);
        m.put(materials + 0x1c1, k % 5, 1);
        m.put(materials + 0x100 + 0x21c + 0x194, k & 1);
        m.put(options + 0x184, k == 5 ? 128 : 0);
        constexpr Word choices[]{0x160968,0x160972,0x16097c,0x16098a};
        for (Word i=0; i<4; ++i) m.put(0x160a4c + 4*i, choices[i]);
        for (Word at : {0x46a13c,0x46a0cc,0x46a130,0x449fd4,0x46a178}) m.put(at, varying(half));
        break;
    }
    case 0xcc590:
        m.put(stack + 4, handle);
        m.put(stack + 8, info);
        m.put(info, k == 5 ? 0xdd : k == 6 ? 0x1e : 3, 1);
        m.put(info + 4, k == 1 ? 0 : k == 2 ? 0x20 : k == 3 ? 0x80 : k < 5 ? 0x85 : 5);
        m.put(info + 8, 2);
        m.put(info + 0xc, k == 2 ? none : 1);
        m.put(info + 0x10, k == 2 || k == 3 ? none : attachment);
        m.put(info + 0x34, varying(k == 10 ? 0xbf800000 : one));
        m.put(info + 0x44, varying(k == 3 || k == 4 ? 0 : one));
        m.put(info + 0x48, varying(k == 4 ? 0 : half));
        m.put(info + 0x4c, varying(k == 8 ? two : half));
        m.put(info + 0x50, k == 4 ? 1 : 0);
        m.put(options + 8, k < 5 ? 1 : 2);
        m.put(options + 12, k == 7 ? 4 : 1, 1);
        m.put(0x5020b5, k == 0 ? 0 : 1, 1);
        m.put(0x51df54, options + 0x80);
        m.put(options + 0x82, 30, 2);
        m.put(0x449fd4, varying(half));
        m.put(0x4f54f4, materials);
        m.put(materials + 0x44, materials + 0x100);
        m.put(materials + 0x128, k == 3 ? none : 1, 2);
        m.put(globals + 0x100, 1);
        m.put(globals + 0x104, table);
        m.put(table + 0x4c, 1);
        m.put(definition + 0x110, k == 4 ? none : 3);
        m.put(definition + 0x128, 2);
        m.put(globals + 0x134, definition);
        m.put(definition + 0x84, varying(half));
        m.put(definition + 0x88, varying(one));
        m.put(damage + 0x12, 4, 2);
        m.put(damage + 0x34, varying(one));
        m.put(damage + 0x38, varying(k == 12 ? 0xbf800000 : half));
        m.put(damage + 0x3c, varying(two));
        m.put(damage + 0x58, varying(one));
        m.put(damage + 0x60, varying(two));
        m.put(body + 0x100, varying(k == 3 ? 0 : one));
        m.put(body + 0x10a, k == 2 ? 4 : 0, 1);
        m.put(body + 0x12c, k == 8 ? none : 1);
        m.put(body + 0x13c, k == 4 ? none : 0);
        m.put(body + 0x2cc, varying(k ? half : two));
        m.put(body + 0x2e8, k == 14 ? 100 : 0, 2);
        m.put(0xccbc0, 0xcc9b2);
        m.put(0xccbc4, 0xcc9bd);
        m.put(0xccbc9, 1, 1);
        break;
    case 0xdbb90: {
        g[7] = info;
        m.put(stack + 4, handle);
        m.put(info, k == 0 ? 0x14 : 3, 1);
        m.put(info + 4, k == 1 ? 0 : k == 2 ? 0x800 : k == 3 ? 0x300 : k == 4 ? 0x107 : 0x503);
        m.put(info + 8, 2);
        m.put(info + 12, k == 7 ? none : 3);
        m.put(info + 16, k == 6 ? none : attachment);
        m.put(info + 20, 4, 2);
        m.put(info + 0x18, varying(one));
        m.put(info + 0x1c, varying(two));
        m.put(info + 0x20, varying(half));
        m.put(info + 0x34, varying(two));
        m.put(info + 0x44, varying(k == 1 ? 0 : half));
        m.put(info + 0x48, varying(k == 1 ? 0 : two));
        const Word type = k >= 10 ? (k - 10) % 13 : k == 8 ? 1 : 0;
        m.put(body + 0xaa, type, 1);
        m.put(body + 0x100, varying(half));
        m.put(body + 0xf8, varying(half));
        m.put(body + 0xfc, varying(half));
        m.put(body + 0xf4, varying(half));
        m.put(body + 0x10a, k == 3 ? 0x800 : 0, 2);
        m.put(body + 0x134, k == 5 ? 0x80000 : 0);
        m.put(sibling + 0x212, 1, 1);
        m.put(sibling + 0x13c, k == 8 ? none : 2);
        m.put(sibling + 0xf0, varying(two));
        m.put(definition + 0x14, varying(k == 7 ? 0 : two));
        m.put(damage + 0x40, varying(two));
        m.put(damage + 0x14, k & 1 ? 0x20 : 0, 1);
        m.put(options + 8, k == 4 ? 0 : 1);
        m.put(options + 12, k == 9 ? 4 : 0, 1);
        m.put(0x46a180, 0x38000000);
        m.put(0x46a0cc, half);
        m.put(0x46a0e4, two);
        m.put(0x5020bc, 1, 1);
        m.put(0x5020be, k & 1, 1);
        m.put(0x44a8a0, half);
        m.put(0x456918, half);
        m.put(0x4f54f4, materials);
        constexpr Word routes[]{0xdbf53,0xdbf89,0xdbf98,0xdbfad,0xdbfbe,0xdbfcc};
        m.put(0xdc09c + type, type % 6, 1);
        m.put(0xdc084 + (type % 6) * 4, routes[type % 6]);
        break;
    }
    case 0xdb9e0:
        g[0] = k == 4 ? info : k == 5 ? info + 0x10 : k == 6 ? source : out;
        g[6] = info;
        g[7] = source;
        m.put(stack + 4, handle);
        for (Word i = 4; i <= 0x84; i += 4) m.put(info + i, rng());
        for (Word i = 0; i <= 0x30; i += 4) m.put(source + i, rng());
        m.put(source + 0x30, k == 0 ? 0 : k == 1 ? none : rng());
        m.put(source + 0x18, varying(k ? one : 0));
        m.put(info + 4, k == 0 ? 0 : k == 1 ? none : rng());
        m.put(info + 0x54, varying(one));
        m.put(info + 0x5c, varying(two));
        m.put(body + 0xaa, k == 2 ? 12 : k == 3 ? 3 : 1, 1);
        break;
    case 0xda030: case 0x1509b0:
        g[0] = k == 0 ? none : handle;
        m.put(objects + 0x38, k == 1 ? 4 : 8);
        m.put(objects + 0x24, 12);
        m.put(rows + 5 * 12, k == 2 ? 0 : k == 3 ? 1 : 0x8111, 2);
        m.put(rows + 5 * 12 + 3, k == 4 ? 4 : 1, 1);
        m.put(rows + 6 * 12, 0x8123, 2);
        m.put(body + 0x14, k == 4 ? attachment : none);
        m.put(body + 0x13c, 0x1324);
        m.put(sibling, 0);
        break;
    case 0xb2590:
        g[6] = handle;
        m.put(stack + 4, 3);
        m.put(stack + 8, 2);
        m.put(stack + 12, 1);
        m.put(options + 12, k <= 1 ? 5 : k == 2 ? 0xff : k, 1);
        m.put(0x4db610, 0x121);
        break;
    case 0xba910: case 0xbaba0:
        g[2] = g[6] = handle;
        g[7] = k == 3 ? body + 0x40 : out;
        m.put(rows + 5 * 12 + 2, k == 1 ? 0 : 0x40, 1);
        m.put(body + 4, k == 0 ? 0 : 0x200);
        m.put(body + 0xaa, k == 2 ? 0xfa : 1, 1);
        for (Word i = 0; i < 4; ++i) m.put(body + 0x40 + i * 4, rng());
        m.put(body + 0x60, 0x99);
        break;
    case 0x1d30a0:
        g[0] = k == 0 ? none : 1;
        g[7] = table;
        m.put(stack + 4, handle);
        m.put(stack + 8, 20);
        m.put(table + 8, objects);
        m.put(objects + 0x24, 12);
        m.put(rows + 12 + 4, 1, 2);
        m.put(rows + 12 + 8, k == 2 ? 2 : none);
        m.put(rows + 24 + 4, 0xfffa, 2);
        m.put(rows + 24 + 8, none);
        break;
    case 0x111a20:
        g[0] = handle;
        m.put(body + 0x12a, 0x200, 2);
        m.put(stack + 4, 0x44);
        m.put(stack + 8, 0x22);
        break;
    case 0xdc660: {
        constexpr Word responses = sections + 0x100;
        g[0] = 0;
        m.put(stack + 4, model);
        m.put(stack + 8, handle);
        m.put(stack + 12, source);
        m.put(stack + 16, 0);
        m.put(stack + 20, out);
        m.put(model + 0xc0, sections);
        m.put(sections + 0x10, responses);
        m.put(model + 0xe0, k >= 8 && k <= 13 ? 0 : 2);
        m.put(model + 0xe4, region_data);
        m.put(region_data + 4, 0x44);
        m.put(region_data + 24, 0x66);
        m.put(options + 8, k & 1);
        m.put(options + 12, k == 4 || k == 5 ? 4 : 1, 1);
        m.put(body + 0x10, attachment);
        m.put(body + 0x122, 0x400, 2);
        m.put(body + 0xd4, k == 0 ? none : 0x0123ab45);
        m.put(body + 4, k == 2);
        m.put(body + 0xaa, k == 6 ? 5 : 1, 1);
        m.put(body + 0x212, k == 18 ? 0xff : 1, 1);
        m.put(body + 0x21c, k == 19 ? none : attachment);
        m.put(sibling + 4, 1 << 26);
        m.put(sibling + 0xc, none);
        m.put(sibling + 0x13c, k == 2 ? none : 1);
        m.put(rows + 5 * 12 + 3, k == 1 ? 2 : k == 2 ? 5 : k == 3 ? 3 : 1, 1);
        m.put(definition + 0x1c8, k == 0 ? 0 : 1);
        m.put(definition + 0x1cc, table);
        m.put(table, 1 << 19);
        m.put(table + 4, k == 1 ? 0x45 : 0x44);
        m.put(table + 0xac, k == 4 ? 3 : 2);
        m.put(responses + 2, k % 5, 2);
        m.put(responses + 4, k == 0 ? 0 : k == 15 ? 0x10000 : k == 16 ? 0x40 : 0x4affff);
        m.put(responses + 0x10, k == 0 ? none : 2);
        m.put(responses + 0x18, k == 0 ? none : 3);
        m.put(responses + 0x20, k == 1 ? none : k == 3 ? 2 : 3, 2);
        m.put(responses + 0x22, k == 0 ? none : 2, 2);
        m.put(responses + 0x3c, k == 0 ? 0 : k == 1 ? none : k == 5 ? 0x44 : 0x66);
        m.put(responses + 0x40, k == 4 ? none : 0x44);
        m.put(responses + 0x48, k == 4 ? 0 : 0x321);
        m.put(0x473da0, globals + 0x100);
        m.put(globals + 0x100, 0x889900);
        m.put(0x4f54f4, materials);
        m.put(materials + 0x44, materials + 0x100);
        m.put(materials + 0x100 + 0x21c + 0x28, k == 7 ? none : 0, 2);
        m.put(0x52be64, materials);
        break;
    }
    case 0xdcff0: {
        constexpr Word data = body + 0x400, responses = sections + 0x100;
        m.put(stack + 4, model);
        m.put(stack + 8, handle);
        m.put(stack + 12, source);
        m.put(stack + 16, k == 0 ? none : k == 1 ? 1 : 0);
        m.put(stack + 20, varying(k == 2 ? 0 : k == 3 ? 0x3e800000 : two));
        m.put(stack + 24, out);
        m.put(body + 0x120, 8, 2);
        m.put(body + 0x122, 0x400, 2);
        m.put(model + 0xc0, sections);
        m.put(sections + 4, k == 6 ? 4 : 0);
        m.put(sections + 12, k == 4 ? 0 : k == 5 || k == 8 || k == 9 ? 2 : 1);
        m.put(sections + 16, responses);
        m.put(sections + 0x24, varying(half));
        m.put(data, k == 5 ? 3 : k == 9 ? 1 : 0, 2);
        m.put(data + 2, k == 16 ? 255 : 1, 1);
        m.put(data + 4, k == 12 ? 9 : k == 13 ? 8 : 0, 2);
        m.put(out + 0x30, k == 15 ? 0x400 : 0);
        m.put(0x51df54, globals);
        m.put(globals + 2, 30, 2);
        m.put(0x46a0c4, 0x3727c5ac);
        m.put(0x46a148, 0x437f0000);
        m.put(0x4f3cd8, seed);
        m.put(seed, rng());
        for (Word i = 0; i < 2; ++i) {
            const auto ptr = responses + i * 0x50;
            m.put(ptr + 4, k == 14 ? 0x800000 : k == 15 ? 0x1000000 : k == 17 ? 0x200000 : 0);
            m.put(ptr + 8, varying((k == 8 && i == 1) || k == 9 ? half : 0));
            m.put(ptr + 0x2c, varying(k >= 10 && k <= 13 ? half : 0));
            m.put(ptr + 0x34, k == 11 || k == 12 ? 3 : none);
            m.put(ptr + 0x38, 12);
            m.put(ptr + 0x44, varying(k == 18 ? one : k == 19 ? 0xbe000000 : 0));
            m.put(ptr + 0x4c, varying(k == 20 ? two : 0));
        }
        break;
    }
    case 0x25980:
        g[1] = k == 3 ? stack - 4 : seed;
        m.put(seed, rng());
        break;
    case 0x1f19d0:
        g[0] = 1 + k;
        g[1] = k == 3 ? none : k == 4 ? 16 : k == 5 ? 0x8001 : 5;
        m.put(options + 8, k < 3 ? k : 1);
        m.put(options + 0x132, 3, 2);
        m.put(0x5020c4, globals);
        m.put(0x450210 + 2 * g[0], k == 8 ? none : 7, 2);
        break;
    case 0xd8270: case 0xd82d0:
        g[0] = handle;
        m.put(stack + 4, k == 1);
        m.put(body + 0xe4, varying(k == 2 ? 0xffc00111 : two));
        m.put(body + 0xe8, varying(k == 2 ? 0xffc00222 : half));
        m.put(body + 0xaa, k == 3 ? 2 : k & 1, 1);
        m.put(body + 0x138, k == 4 ? none : 2, 2);
        break;
    case 0x213cd0:
        m.put(0x4ecc1c, k == 0 ? 0 : globals);
        m.put(globals + 0xc8, k == 1 ? 0 : 1);
        m.put(globals + 0xcc, table);
        m.put(table + 0x64, k == 2 ? none : 1);
        if (k == 3) m.put(tags + 24, 0);
        g[2] = k == 4 ? none : k == 5 ? 4 : 1;
        m.put(definition + 0x24, 3);
        m.put(definition + 0x28, table + 0x100);
        m.put(table + 0x104, 3, 2);
        break;
    case 0xda830:
        c.abi.eflags &= ~0x400u;
        m.put(stack + 4, info);
        m.put(stack + 8, source);
        m.put(stack + 12, handle);
        m.put(stack + 16, out);
        m.put(body + 0x10, k >= 16 ? attachment : none);
        m.put(sibling + 4, k == 16 ? 0 : (1u << 26));
        m.put(sibling + 0x10a, k == 17 ? 0x80 : 0, 1);
        m.put(sibling + 0xc, none);
        m.put(options + 0xc, k == 18 ? 4 : 2, 1);
        m.put(definition + 0x38, k == 1 ? none : 3);
        m.put(region_data + 0x68, k == 2 ? 0 : k == 13 ? 5 : 1);
        m.put(region_data + 0x6c, region_rows);
        m.put(model + 0xbc, 2);
        m.put(model + 0xc0, sections);
        m.put(sections + 8, varying(k == 5 ? 0 : one));
        for (Word i = 0; i < 5; ++i) {
            m.put(region_rows + i * 0x1c, i + 9);
            m.put(region_rows + i * 0x1c + 4, varying(half));
            m.put(region_rows + i * 0x1c + 8, varying(one));
            m.put(region_rows + i * 0x1c + 12, k == 3 ? none : k == 4 ? 4 : 0, 2);
        }
        m.put(damage, varying(k == 14 ? two : 0));
        m.put(damage + 4, varying(two));
        m.put(info + 0x7c, k == 15 ? none : k == 19 ? 0xfffe : k == 20 ? 2 : 0, 2);
        m.put(globals + 0x150, 1);
        m.put(globals + 0x154, materials);
        m.put(materials + 0x14, 2);
        m.put(materials + 0x10, 1);
        for (Word i = 0; i < 3; ++i) m.put(info + 0x30 + i * 4, varying(one));
        break;
    default: throw std::logic_error("Missing damage fixture");
    }
    return c;
}

using Authority = void (*)(ObservedDamageState&);
using Candidate = bool (*)(ObservedDamageState&);
enum class Mode { active, disc, trace };
Result run(Bank& bank, Case& c, Authority original, Candidate native, bool candidate, unsigned change,
           Mode mode = Mode::active, Authority paired = nullptr) {
    Result result;
    bool tracing = mode != Mode::active;
    SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
        if (result.stores.size() > 5000) throw std::runtime_error("Store budget exceeded");
        result.stores.push_back(store);
        if (c.reject_after_store_pc && c.reject_after_store_pc == store.instruction)
            throw std::runtime_error("Interrupted store observer");
    };
    SourcePhysicsWorldRuntimeServices services;
    auto instruction = [&](Word pc) {
        result.cursor = pc;
        if (!candidate && mode == Mode::active) observed.insert(pc);
        if (tracing) result.instructions.push_back(pc);
        if (candidate && !tracing) throw std::logic_error("Translated instruction delivered by candidate");
    };
    services.instruction = instruction;
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    auto& cursor = services.instruction_cursor;
    cursor.position = &result.cursor;
    cursor.service_sites = sites;
    cursor.callback_type = &services.instruction.target_type();
    cursor.executor = std::this_thread::get_id();
    cursor.literal_service_sites = true;
    cursor.observation_only_stores = bank.kind != Storage::pages;
    if (!cursor.observation_only_stores)
        observe = SourceReadOnlyPhysicsStoreObserverTu15{std::move(observe)};
    // For the disc control the image alone must force fallback.
    if (change == 0 && mode != Mode::disc) cursor.first_trace = &tracing;
    if (change == 1) cursor.second_trace = &tracing;
    activate_trace = [&] {
        tracing = true;
        if (change == 2) services.instruction = [&](Word pc) { instruction(pc); };
    };
    services.required_owner = [&](auto& memory, const auto& call, auto& abi, const auto& observer) {
        ObservedDamageState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        try { child(state, call.target, call.instruction); }
        catch (...) { abi = state.save(); throw; }
        abi = state.save();
    };
    if ((active_entry == 0xd8fc0 || active_entry == 0xdb660) && c.policy % 2)
        services.required_owner = {};
    SourceDamageVoiceRequestScopeTu15 voice{&bank, [](const auto& request) {
        auto hash = mix(mix(request.caller, request.target), request.definition);
        hash = mix(hash, request.report_flags);
        hash = mix(hash, std::bit_cast<Word>(request.recent_body));
        hash = mix(hash, std::bit_cast<Word>(request.recent_shield));
        log_call(mix(hash, std::bit_cast<Word>(request.visible_body)));
    }};
    std::fenv_t saved;
    std::fegetenv(&saved);
    const auto image = mode == Mode::disc ? SourcePhysicsContactImage::MapPack11
                                          : SourcePhysicsContactImage::TitleUpdate15;
    ObservedDamageState state{bank, observe, services, image};
    state.selected_observation_pcs = selected_mode;
    state.load(c.abi);
    _mm_setcsr(c.mxcsr);
    policy = c.policy;
    call_log = &result.calls;
    try {
        if (candidate && mode != Mode::active) {
            paired(state);
            result.admitted = true;
        } else if (candidate) result.admitted = native(state);
        else original(state);
    } catch (const std::exception& e) { result.fault = e.what(); }
    result.mxcsr = _mm_getcsr();
    result.abi = state.save();
    call_log = nullptr;
    activate_trace = {};
    std::fesetenv(&saved);
    return result;
}

bool qualify(Word entry, unsigned count, Word disc, Authority original, Candidate candidate,
             Authority paired = nullptr) {
    active_entry = entry;
    TotalsByKind totals;
    observed.clear();
    std::set<Word> tested;
    unsigned map_controls{}, trace_controls{}, control_faults{};
    for (unsigned n = 0; n < count; ++n) {
        auto c = make_case(entry, n);
        if (n == 0) {
            check_refusals<ObservedDamageState>(c, candidate);
            SourcePhysicsContactRecordObserver observe;
            SourcePhysicsWorldRuntimeServices services;
            const auto reject = [&](bool mmx) {
                ObservedDamageState state{c.memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
                state.load(c.abi);
                if (mmx) state.active_mmx.emplace();
                if (candidate(state)) throw std::runtime_error("Unsupported damage execution policy admitted");
            };
            reject(true);
            Word position{};
            std::array sites{0x38846eu,0x21f590u,0x33b595u};
            services.instruction = [](Word) {};
            auto& cursor = services.instruction_cursor;
            cursor.position = &position;
            cursor.service_sites = sites;
            cursor.callback_type = &services.instruction.target_type();
            cursor.literal_service_sites = cursor.observation_only_stores = true;
            reject(false); // no executor is bound
            cursor.executor = std::this_thread::get_id();
            sites[0] = entry;
            reject(false); // service inside the selected instruction range
        }
        std::vector<Bank::Access> accesses;
        std::set<Word> stores;
        auto compare = [&](Storage kind, std::size_t fault = 0, unsigned change = 0,
                           Mode mode = Mode::active) {
            Bank left(c.memory), right(c.memory, kind);
            left.reject = right.reject = fault;
            const auto a = run(left, c, original, candidate, false, change, mode);
            const auto b = run(right, c, original, candidate, true, change, mode, paired);
            const bool injected = fault || c.reject_after_store_pc || reject_child;
            if (!match(entry, n, a, left, b, right)) return false;
            if (!a.fault.empty() != injected) {
                std::fprintf(stderr,"Unexpected damage fault at %x case %u pc %x '%s'\n", entry,n,a.cursor,a.fault.c_str());
                return false;
            }
            if (trace_after && (a.instructions.empty() ||
                    a.instructions.front() != trace_after - (selected_mode ? 0 : entry - disc))) {
                std::fprintf(stderr,"Wrong post-service resume %x at %x case %u\n", trace_after,entry,n);
                return false;
            }
            if (!injected && !trace_after && kind == Storage::ordered) {
                accesses = left.log;
                for (const auto& e : a.stores) stores.insert(e.instruction);
            }
            if (mode != Mode::active) {
                if (a.instructions.empty()) return false;
                if (mode == Mode::disc) ++map_controls;
                else ++trace_controls;
                control_faults += injected;
                return true;
            }
            ++totals.total.compared;
            totals.total.faults += injected;
            totals.total.children += a.calls.size();
            totals.total.stores += a.stores.size();
            totals.fast_pages += kind == Storage::pages && right.log.size() < left.log.size();
            totals.views += right.views;
            return true;
        };
        if (paired && n < 24) {
            for (auto mode : {Mode::disc, Mode::trace}) {
                returns.clear();
                stores.clear();
                if (!compare(Storage::ordered, 0, 0, mode)) return false;
                const auto child_returns = returns;
                for (std::size_t i = 1; i <= accesses.size(); ++i)
                    if (!compare(Storage::ordered, i, 0, mode)) return false;
                for (Word site : stores) {
                    c.reject_after_store_pc = site;
                    if (!compare(Storage::view, 0, 0, mode)) return false;
                }
                c.reject_after_store_pc = 0;
                for (Word after : child_returns) {
                    reject_child = after;
                    if (!compare(Storage::pages, 0, 0, mode)) return false;
                    reject_child = 0;
                }
            }
            stores.clear();
        }
        returns.clear();
        const auto previous = observed.size();
        if (!compare(Storage::ordered) || !compare(Storage::pages) || !compare(Storage::view)) return false;
        const auto child_returns = returns;
        if (n > 1 && (n >= 48 || observed.size() == previous)) continue;
        for (std::size_t i = 0; i < accesses.size(); ++i)
            if (!compare(Storage::ordered, i + 1)) return false;
        for (Word site : stores) {
            c.reject_after_store_pc = site;
            if (!compare(Storage::view)) return false;
        }
        c.reject_after_store_pc = 0;
        for (Word after : child_returns) {
            reject_child = after;
            if (!compare(Storage::pages)) return false;
            reject_child = 0;
            if (!tested.insert(after).second) continue;
            trace_after = after;
            for (unsigned change = 0; change < 3; ++change)
                if (!compare(Storage::ordered, 0, change)) return false;
            trace_after = 0;
        }
    }
    std::printf("{\"entry\":\"%x\",\"compared\":%llu,\"faults\":%llu,\"sites\":%zu,"
                "\"map_controls\":%u,\"trace_controls\":%u,\"control_faults\":%u,"
                "\"pages\":%u,\"views\":%u,\"children\":%llu,\"stores\":%llu,\"resumed\":[",entry,
                (unsigned long long)totals.total.compared,(unsigned long long)totals.total.faults,observed.size(),
                map_controls, trace_controls, control_faults,
                totals.fast_pages,totals.views,(unsigned long long)totals.total.children,
                (unsigned long long)totals.total.stores);
    bool comma = false;
    for (Word pc : tested) {
        std::printf("%s\"%x\"",comma ? "," : "",pc);
        comma = true;
    }
    std::puts("]}");
    return true;
}
bool test_entry(Word entry, unsigned count) {
    switch (entry) {
#include "damage_cases.inc"
    }
    return false;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    selected_mode = std::string(argv[2]) == "selected";
    for (Word entry : {
#include "damage_entries.inc"
    }) if (!test_entry(entry, unsigned(std::stoul(argv[1])))) return 1;
}
