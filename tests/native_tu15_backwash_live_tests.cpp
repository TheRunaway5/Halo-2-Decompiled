#include "native_tu15_movement_differential.hpp"
#include "physics/runtime/native_tu15_backwash_contacts.hpp"
#include "physics/runtime/native_tu15_backwash_objects.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x20100c00, fs = 0x20120008, out = 0x10200040;
constexpr Word body = 0x10000200, other = body + 0x100, agent = body + 0x200;
constexpr Word shape = body + 0x300, second = body + 0x400, transform = body + 0x500;
constexpr Word allocator = body + 0x600, vtable = body + 0x700, service = body + 0x800;
constexpr Word collector = body + 0x900, coarse = body + 0xa00, narrow = body + 0xb00;
constexpr Word table = 0x10002000, pool = 0x10004000, rows = pool + 0x100, defs = pool + 0x300;
constexpr Word clock_row = pool + 0x400, components = pool + 0x500, comp_rows = pool + 0x600;
constexpr Word items = pool + 0xa00, replacement = pool + 0xb00, profile = pool + 0xc00;
constexpr Word object = 0x10005400, parent = 0x10006000, linked = 0x10006400;
constexpr Word definition = 0x10007000, model = definition + 0x200, physics = definition + 0x300;
constexpr Word shapes = definition + 0x400, filter = definition + 0x600, list = definition + 0x800;
constexpr Word none = 0xffffffff, one = 0x3f800000, half = 0x3f000000, two = 0x40000000;
constexpr Word salted = 0x12340001, next = 0x43210002;

#ifdef HALO2_LIVE_SUPPORT_REPLAY
Word stopped_child{};
bool linked_animation{};
void invoke_animation(WorldState&, Word);
#endif
void child(WorldState& state, Word target, Word site = 0) {
#ifdef HALO2_LIVE_SUPPORT_REPLAY
    if (linked_animation) return invoke_animation(state, target);
    stopped_child = target;
    throw std::runtime_error("First child");
#endif
    auto& g = state.gp;
    const Word sp = g[4];
    auto load = [&](Word at) { return Word(r(state.memory, at, 4)); };
    auto put = [&](Word at, Word value, unsigned size = 4) {
        w(state.memory, state.observe, target, at, size, value);
    };
    const auto after = load(sp);
    returns.insert(after);
    log_call(mix(mix(entry_hash(state, target), after), site));
    if (after == reject_child) {
        g[2] = 0x19598f;
        state.flags.minus(1, 2, 4);
        throw std::runtime_error("LiveSupport child interrupted");
    }
    const Word k = policy % 24;
    Word cleanup{}, value = 0x98765432, data = 0x28002e00 + k;
    switch (after) {
    case 0x17ea9c: cleanup = 4; value = k == 1 ? none : k & 3; break;
    case 0x17eab6: cleanup = 8; break;
    case 0xbfe48: case 0xbfefe: case 0xbff10:
        cleanup = 4;
        put(load(sp + 4) + 8, one + k);
        break;
    case 0x10e1cd:
        cleanup = 8;
        if (k == 4) put(agent + 136, 0);
        break;
    case 0x315d00: cleanup = 4; break;
    case 0x316cb1: put(g[6], replacement); put(g[6] + 4, k & 3); break;
    case 0x13bd5d: cleanup = 4; put(load(sp + 4), 0x91, 2); break;
    case 0x2f6ff8: case 0x2f857a: case 0x2f8473: cleanup = 8; break;
    case 0x2f7017: case 0x2f1011: case 0x2f0e56: value = 1; break;
    case 0x2f7023: case 0x2f101a: case 0x2f0e63: value = 2; break;
    case 0x2f703f: break;
    case 0x2f8581: value = k & 1 ? 5 : 1; break;
    case 0x2f8596: case 0x2f85a8: cleanup = 12; break;
    case 0x2f85cd: case 0x2f849f:
        cleanup = 20;
        value = k % 4 == 1;
        put(sp + 24 + 44, k % 4 == 2 ? two : k % 4 == 3 ? 0x7fc00001 : half);
        if (k == 9) put(0x48c978, profile + 72);
        break;
    case 0x2f8627: case 0x2f84fd: case 0x2f8510: cleanup = 8; break;
    case 0x2f0faf: cleanup = 16; put(load(sp + 16) + 4, !(k & 1), 1); break;
    case 0x2f1038: value = narrow; break;
    case 0x2f1052: cleanup = 16; break;
    case 0x2f1060: break;
    case 0x2f0e81: value = coarse; break;
    case 0x2f78e9: cleanup = 8; value = agent; break;
    case 0x2f7911:
        cleanup = 12; value = agent;
        put(agent + 28, k & 1 ? 22 : 6);
        put(agent + 32, k & 2 ? 22 : 7);
        break;
    case 0x2f795a: case 0x2f799b: cleanup = 12; break;
    case 0x2f7893: case 0x2f789d: value = k & 1 ? 22 : k; break;
    case 0x313931: case 0x313949:
        cleanup = 12;
        put(load(sp + 12) + 48, after == 0x313931 ? one : k % 3 == 0 ? half : k % 3 == 1 ? two : one);
        break;
    case 0x313967: case 0x31397c: cleanup = 4; break;
    case 0x102645: case 0x102670: cleanup = 12; break;
    case 0x102650: case 0x10265f: case 0x1026b8: case 0x10272e: cleanup = 4; break;
    case 0x1da167: value = k != 2; break;
    case 0x1da1a7: cleanup = 8; value = list; break;
    case 0x1da29a: put(g[7], replacement); put(g[7] + 4, 1); break;
    case 0x1f350d: value = k == 3 ? none : salted; break;
    case 0x1f351c: value = 2; break;
    case 0x1f353f: cleanup = 12; break;
    case 0x130ee6: cleanup = 12; value = k == 3 ? none : salted; break;
    case 0x130f24: value = next; data = components; break;
    case 0x130f6d: cleanup = 24; break;
    case 0xd3c3f: cleanup = 4; value = k != 2; put(load(sp + 4), 0x9200); break;
    case 0xd3cba: cleanup = 24; put(load(sp + 20), two); put(load(sp + 24), half); break;
    case 0xd3cd1:
        cleanup = 20; value = k == 1;
        if (k == 4) put(g[3] + 16, 0x9283);
        break;
    case 0x111e62: cleanup = 4; value = shape; break;
    case 0x111e71: case 0x111e78:
        value = k == 3 ? none : 3;
        if (k == 5) put(g[6], none);
        if (k == 6) put(g[6] + 6, none, 2);
        break;
    case 0x116afd: case 0x116b11: cleanup = 4; value = k % 3; break;
    default:
        std::fprintf(stderr, "Unexpected LiveSupport child %x at %x returning to %x\n", target, site, after);
        throw std::runtime_error("Unexpected LiveSupport child");
    }
    g[4] += 4 + cleanup;
    g[0] = value;
    g[1] = 0x18004010 + k;
    g[2] = data;
    state.flags.minus(k, 5, 4);
    state.xmm[0] = _mm_castsi128_ps(_mm_set_epi32(0x7895, 0x1298, 0x4657, one));
    if (after == trace_after && activate_trace) activate_trace();
}

void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected LiveSupport tail dispatch");
    child(s, target, site);
}

#include "callbacks.inc"

Case make_case(Word entry, unsigned n) {
    Case c;
    std::mt19937 rng(entry ^ n);
    std::mt19937_64 numbers(entry + n);
    random_abi(rng, c, stack);
    c.policy = n;
    c.abi.fs_base = fs;
    const Word k = n % 24;
    auto& g = c.abi.gp;
    auto& m = c.memory;
    auto varying = [&](Word value) { return n >= 24 && (rng() & 3) ? special_float(numbers) : value; };
    auto args = [&](std::initializer_list<Word> data) {
        Word p = stack;
        for (Word word : data) m.put(p += 4, word);
    };
    m.put(stack, 0x63000000);
    m.put(fs, 0x1234de00);
    m.put(out, 0x4931);
    m.put(0x46a0d0, one);
    m.put(0x46a0e8, 0);
    m.put(0x4ecbd0, pool);
    m.put(pool + 68, rows);
    m.put(0x4f0414, defs);
    m.put(defs + 24, definition);
    m.put(defs + 40, model);
    m.put(defs + 56, physics);
    m.put(rows + 20, object);
    m.put(rows + 32, parent);
    m.put(rows + 44, linked);
    m.put(object, salted);
    m.put(parent, salted);
    m.put(linked, next);
    m.put(0x51df54, clock_row);
    m.put(0x52be5c, components);
    m.put(components + 68, comp_rows);
    m.put(comp_rows + 8, next);
    m.put(comp_rows + 168, salted);
    m.put(comp_rows + 328, next);
    m.put(0x48c938, allocator);
    for (Word p : {shape, second, allocator, collector, coarse, narrow}) m.put(p, vtable);
    for (Word offset : {4, 16, 20, 40}) m.put(vtable + offset, 0x331000 + offset);
    switch (entry) {
    case 0x17eed0: case 0x17ea60: {
        constexpr Word trail = rows + 72;
        m.put(0x4f7214, pool);
        m.put(trail + 4, salted);
        m.put(trail + 2, k == 4 ? 0xe2 : 0xe3, 1);
        m.put(trail + 20, half);
        m.put(trail + 36, k == 3 ? 0 : half);
        m.put(trail + 44, varying(half));
        m.put(definition + 2, k & 1, 1);
        m.put(definition + 4, two);
        if (entry == 0x17eed0) {
            constexpr Word deltas[]{0, one, half, two, 0x40400000, 0xbf800000, 0x7fc00002, 0x7f800001};
            g[0] = salted;
            args({deltas[k % 8]});
        } else {
            g[6] = salted;
            args({k > 5 ? 1u : 0u, varying(half)});
        }
        break;
    }
    case 0x17f990: {
        const Word seq = items - (k == 7 ? 60 : 0);
        const Word sprite = shape - (k == 8 ? 32 : 0);
        const Word bitmap = second - (k == 9 ? 116 : 0);
        g[0] = k == 10 ? sprite + 12 : out;
        g[7] = definition;
        m.put(definition + 140, k == 2 ? none : next);
        m.put(definition + 1, k & 1, 1);
        m.put(definition + 164, varying(two));
        m.put(model + 60, k == 3 ? 0 : 1);
        m.put(model + 64, items);
        m.put(model + 68, k == 5 ? 0 : 1);
        m.put(model + 72, second);
        m.put(seq + 52, k == 4 ? 0 : 1);
        m.put(seq + 56, shape);
        m.put(sprite, k == 9 ? none : 0, 2);
        for (Word i = 0; i != 6; ++i) m.put(sprite + 8 + 4 * i, varying(i % 2 ? one : half));
        m.put(bitmap + 4, k == 11 ? 0 : 8, 2);
        m.put(bitmap + 6, k == 12 ? 0xfffe : 6, 2);
        args({k == 7 ? none : 0, k == 8 ? none : 0, varying(half), k == 13 ? sprite + 16 : out + 24});
        break;
    }
    case 0xbfc70:
        g[0] = shape;
        g[1] = second;
        g[3] = k & 1;
        for (Word i = 0; i != 3; ++i) {
            m.put(shape + i * 4, varying(i == 2 ? one : 0));
            m.put(second + i * 4, varying(i ? half : one));
            m.put(body + i * 4, varying(two));
        }
        for (Word i = 0; i != 13; ++i) m.put(transform + i * 4, varying(i ? half : k % 3 ? two : one));
        args({body, varying(k & 2 ? one : half), k & 4, k < 3 ? 0 : transform, out});
        break;
    case 0x1cdb60:
        g[0] = k == 0 ? none : salted;
        m.put(comp_rows + 272, items);
        m.put(comp_rows + 276, k == 1 ? 0 : k == 2 ? none : 3);
        m.put(clock_row + 8, k);
        for (Word i = 0; i != 3; ++i) {
            m.put(items + 64 + i * 96, body + i * 256);
            m.put(body + i * 256 + 68, i == 1 ? 0 : shape + i * 256);
            m.put(shape + i * 256 + 168, i ? k : k + 2);
            m.put(shape + i * 256 + 172, 0x8766);
        }
        break;
    case 0x10e180:
        g[3] = salted;
        args({0x00560128});
        m.put(object + 170, k == 3 ? none : 1, 1);
        m.put(k == 3 ? 0x474b8c : 0x474b94, agent);
        m.put(agent + 132, k == 1 ? 0 : body);
        m.put(agent + 136, other);
        m.put(agent + 140, shape);
        m.put(body + 112, 0x124505);
        m.put(other + 112, 0);
        m.put(shape + 112, 0x124601);
        break;
    case 0x13bd3f:
        g[1] = out;
        m.put(0x51df94, k == 1 ? 0 : parent);
        m.put(parent + 1020, k == 2 ? none : 0x5555);
        break;
    case 0xc15d0:
        g[0] = salted;
        m.put(object + 298, k & 1 ? 0x1020 : none, 2);
        break;
    case 0x315ce0:
        g[1] = body;
        m.put(body + 8, k == 1 ? 0 : agent);
        m.put(body + 68, other);
        m.put(other + 41, k == 2 ? 0 : 1, 1);
        m.put(other + 36, k == 3 ? none : 0x30000);
        break;
    case 0x316c90:
        g[1] = agent;
        args({body});
        m.put(body + 6, k == 1 ? none : k, 2);
        m.put(agent + 264, k == 5 ? agent + 264 : items);
        m.put(agent + 268, 1);
        m.put(agent + 272, k & 1 ? 0x80000004 : 0x80000001);
        break;
    case 0x8eb50: case 0xad1d0: case 0x308540: break;
    case 0x30ba80: g[1] = collector; break;
    case 0x2f0f10: case 0x2f0df0: case 0x2f6fc0:
    case 0x2f78c0: case 0x2f7820: case 0x2f8410: case 0x2f8520: {
        g[1] = agent;
        args({body, other, service, collector});
        m.put(body, shape);
        m.put(body + 8, transform);
        m.put(other, second);
        m.put(other + 8, transform + 64);
        if (entry == 0x2f78c0 || entry == 0x2f7820) {
            if (k & 4) {
                m.put(body + 12, transform + 128);
                m.put(transform + 140, transform + 160);
            }
            if (k & 8) m.put(other + 12, transform + 192);
        } else if (entry != 0x2f8410 && entry != 0x2f8520) {
            m.put(shape + 12, coarse);
            m.put(shape + 16, narrow);
        } else {
            m.put(shape + 12, varying(half));
            m.put(second + 12, varying(half));
        }
        m.put(service, table);
        m.put(table + 4492 + 34 * 4, 0x198360);
        m.put(table + 396 + 34 * 4, 0x1983a0);
        m.put(agent + 8, list);
        m.put(agent + 12, coarse);
        m.put(agent + 16, k & 2 ? narrow : 0);
        for (Word i = 0; i != 8; ++i) m.put(transform + 4 * i, rng());
        m.put(0x48c974, profile);
        m.put(0x48c978, profile + (k % 4) * 12);
        c.timestamp_counter = [] {
            log_call(0x3741d8a6u);
            return 0x7ffc198400003208ull;
        };
        break;
    }
    case 0x313790:
        g[1] = agent;
        m.put(agent + 80, transform);
        for (Word i = 0; i != 4; ++i) {
            m.put(transform + i * 4, varying(i == k % 3 ? half : two));
            m.put(transform + 16 + i * 4, varying(k % 5 == 4 ? half : 0));
        }
        c.reciprocal_sqrt = [](Word value) {
            log_call(mix(0x313790, value));
            return u(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(f(value)))));
        };
        break;
    case 0x130eb0:
        g[0] = k & 1;
        args({body, k & 2, 0x43210987});
        m.put(body, out);
        m.put(body + 4, k == 7 ? 0xfffffff8 : k & 1 ? 512 : 517);
        m.put(body + 24, next);
        m.put(0x4f2d6c, agent);
        m.put(0x4f2d64, out);
        m.put(0x4f2d5c, components);
        m.put(agent + 100, pool);
        m.put(agent + 52, k == 2 ? 34 : 8);
        m.put(rows + 32, 1234);
        break;
    case 0x111cd0: case 0x111e00: case 0x116ab0: {
        g[0] = entry == 0x116ab0 && k == 9 ? none : salted;
        args({k & 1});
        const Word manager = k == 7 ? object - 300 : object + 420;
        m.put(object + 298, manager - object, 2);
        m.put(manager + 104, k == 8 ? none : 177);
        m.put(manager, k == 10 ? none : salted);
        m.put(manager + 6, k == 11 ? none : 2, 2);
        m.put(manager + 17, k == 12 ? 10 : 0, 1);
        m.put(manager + 28, varying(k < 6 ? half : two));
        m.put(manager + 124, k == 13 ? 0x7000050 : k & 1 ? 0x700005d : 0x700005c);
        m.put(0x46a17c, varying(two));
        m.put(0x46a20c, varying(one));
        break;
    }
    case 0x1f34d0:
        g[1] = agent;
        args({body, other, 0x3476});
        m.put(agent + 8, service);
        m.put(body + 24, k == 1 ? 0 : 1);
        m.put(other + 24, k == 2 ? 0 : 1);
        m.put(body + 32, shape);
        m.put(other + 32, second);
        break;
    case 0x1da0f0: case 0x1d9fb0: {
        m.put(definition + 56, next);
        m.put(model + 36, 3);
        m.put(physics + 68, shapes);
        m.put(physics + 44, filter);
        m.put(shapes + 32, k == 16 ? 0xffff : 0, 2);
        const auto settings = k == 16 ? filter - 104 : filter;
        g[1] = salted;
        if (entry == 0x1da0f0) {
            g[0] = body;
            args({comp_rows + 160, 4, 2});
            m.put(body + 48, shape);
            m.put(body + 52, k == 7 ? 0 : k == 8 ? none : 3);
            m.put(shape, 0x2000);
            m.put(shape + 8, 0x2001);
            m.put(shape + 12, k == 1 ? none : k == 3 ? salted : next);
            m.put(shape + 16, 0x2002);
            m.put(shape + 20, 5);
            m.put(comp_rows + 160 + 148, k == 4 ? 0 : list);
            m.put(list, items);
            m.put(list + 4, k == 6 ? 0 : 2);
            m.put(list + 8, k & 1 ? 0x80000002 : 4);
            m.put(items + 4, salted);
            m.put(items + 12, next);
            m.put(items + 8, 0x04ff0502 ^ (k == 10 ? 1 : k == 11 ? 256 : k == 12 ? 0x01000000 : 0));
            m.put(settings, k % 3 ? 0x1000000 : 0);
            m.put(rows + 27, k == 15 ? 2 : 0, 1);
            m.put(parent + 996, k == 14 ? salted : none);
        } else {
            g[0] = 2;
            g[2] = k == 0 ? none : next;
            m.put(comp_rows + 320 + 28, k == 3 ? 0xf2 : k == 4 ? 0x7f : k > 4 ? 3 : 0, 1);
            m.put(rows + 27, k == 13 ? 33 : k % 4, 1);
            m.put(parent + 316, k & 4 ? none : salted);
            m.put(parent + 266, k & 4, 1);
            constexpr Word exclusions[]{0, 8, 16, 32, 0x08000000, 64, 256, 0};
            m.put(settings, exclusions[k % 8]);
            m.put(settings + 4, 0xfd, 1);
            m.put(settings + 5, 10, 1);
        }
        break;
    }
    case 0x102560:
        g[0] = salted;
        args({k == 1 ? none : next, 2, 3, 4});
        m.put(definition + 188, k == 3 ? 0 : k == 4 ? 4 : 12);
        m.put(definition + 216, varying(k == 5 ? 0 : half));
        m.put(definition + 230, k % 3, 2);
        m.put(definition + 336, varying(two));
        m.put(object + 300, k & 1 ? 0x400 : 0);
        m.put(parent + 16, k == 7 ? none : 3);
        m.put(parent + 300, k == 5 ? none : 17);
        m.put(linked, k == 2 ? next : salted);
        m.put(linked + 12, none);
        m.put(linked + 300, k == 8 ? 64 : 0);
        m.put(rows + 27, k == 9 ? 3 : 1, 1);
        m.put(0x474d04, 0x1045);
        m.put(0x5020a8, service);
        m.put(service + 1, k != 10, 1);
        m.put(clock_row + 2, k == 6 ? 0xfffd : 30, 2);
        break;
    case 0xd3c10:
        g[6] = body;
        args({out, k == 3 ? out + 4 : out + 24});
        m.put(body, 1);
        m.put(body + 4, k & 1 ? none : 2);
        m.put(body + 8, k == 5 ? 7 : none);
        m.put(0x4ecc14, pool);
        m.put(pool + 132, definition);
        m.put(definition + 44, items);
        m.put(definition + 76, replacement);
        m.put(items + 4, 0xfefebb32);
        m.put(replacement + 8, 0x5721c019);
        m.put(0x474c74, shape);
        for (Word i = 0; i != 3; ++i) {
            constexpr Word levels[]{half, two, 0xbf800000, one, 0x7fc00001, 0};
            m.put(shape + 4 * i, varying(levels[(k + i) % 6]));
        }
        break;
    default: throw std::runtime_error("Missing LiveSupport fixture");
    }
    return c;
}

#ifdef HALO2_LIVE_SUPPORT_REPLAY
} // namespace
#include "native_tu15_backwash_live_replay.hpp"
#else
// Include the optional service callbacks in the child-policy comparisons.
// Switch either trace flag or replace the instruction function at a chosen
// child return, RDTSC or RSQRTSS. Mode three interrupts the provider itself.
struct ServiceChecks {
    std::set<Word> resumed;
    unsigned faults{};
};
template<class Original, class Native>
Result switch_service(Bank& bank, const Case& c, Original original, Native native, bool candidate,
                      Word after, unsigned mode, std::set<Word>& providers) {
    Result result;
    bool tracing = false;
    SourcePhysicsContactRecordObserver observe = [&](const auto& event) { result.stores.push_back(event); };
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) {
        result.cursor = pc;
        if (tracing) result.instructions.push_back(pc);
    };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    auto& cursor = services.instruction_cursor;
    cursor.position = &result.cursor;
    cursor.service_sites = sites;
    cursor.callback_type = &services.instruction.target_type();
    cursor.executor = std::this_thread::get_id();
    cursor.literal_service_sites = cursor.observation_only_stores = true;
    if (mode == 0) cursor.first_trace = &tracing;
    if (mode == 1) cursor.second_trace = &tracing;
    trace_after = after;
    activate_trace = [&] {
        if (mode == 3) throw std::runtime_error("Interrupted provider");
        if (mode < 2) tracing = true;
        else services.instruction = [&](Word pc) {
            result.cursor = pc;
            result.instructions.push_back(pc);
        };
    };
    auto provider = [&](Word pc) {
        providers.insert(pc);
        if (after == pc) activate_trace();
    };
    services.reciprocal_sqrt = [&](Word v) {
        provider(result.cursor + 4);
        return c.reciprocal_sqrt(v);
    };
    services.timestamp_counter = [&] {
        provider(result.cursor + 2);
        return c.timestamp_counter();
    };
    std::fenv_t saved;
    std::fegetenv(&saved);
    WorldState state{bank, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(c.abi);
    _mm_setcsr(c.mxcsr);
    policy = c.policy;
    call_log = &result.calls;
    try {
        if (candidate) result.admitted = native(state);
        else original(state);
    } catch (const std::exception& e) {
        result.fault = e.what();
    }
    result.mxcsr = _mm_getcsr();
    result.abi = state.save();
    std::fesetenv(&saved);
    call_log = nullptr;
    trace_after = 0;
    activate_trace = {};
    return result;
}

template<class Original, class Native>
bool provider_checks(Word entry, unsigned n, const Case& c, Original original, Native native,
                     TotalsByKind& totals, ServiceChecks& checks) {
    if (!c.timestamp_counter && !c.reciprocal_sqrt) return true;
    returns.clear();
    std::set<Word> providers;
    Bank probe(c.memory);
    switch_service(probe, c, original, native, false, 0, 0, providers);
    const auto children = returns;
    auto compare = [&](Word after, bool service) {
        if (!(service ? checks.resumed : totals.resumed).insert(after).second) return true;
        for (unsigned mode = 0; mode < (service ? 4u : 3u); ++mode) {
            Bank left(c.memory), right(c.memory);
            std::set<Word> first, second;
            auto a = switch_service(left, c, original, native, false, after, mode, first);
            auto b = switch_service(right, c, original, native, true, after, mode, second);
            if (!match(entry, n, a, left, b, right) || first != second) return false;
            if (mode == 3) {
                if (a.fault != "Interrupted provider") return false;
                ++checks.faults;
                ++totals.total.faults;
            } else if (a.instructions.empty() || a.instructions.front() != after || !a.fault.empty()) return false;
            ++totals.total.compared;
        }
        return true;
    };
    for (const auto pc : providers) if (!compare(pc, true)) return false;
    for (const auto pc : children) if (!compare(pc, false)) return false;
    return true;
}

void sites(const std::set<Word>& values) {
    bool comma = false;
    for (Word pc : values) {
        std::printf("%s\"%x\"", comma ? "," : "", pc);
        comma = true;
    }
}

template<class Original, class Native>
bool qualify(Word entry, unsigned count, Word last, Original original, Native native) {
    TotalsByKind totals;
    ServiceChecks providers;
    for (unsigned n = 0; n < count; ++n) {
        auto c = make_case(entry, n);
        try {
            if (n < 24 && !provider_checks(entry, n, c, original, native, totals, providers)) {
                std::fprintf(stderr, "Service checks failed at %x case %u\n", entry, n);
                return false;
            }
            // The shared refusal injects an instruction policy at key + 6.
            // For shorter bodies put the service exactly on the entry.
            const Word key = n == 0 && last < entry + 6 ? entry - 6 : entry;
            if (!check(key, n, c, totals, original, native, 24)) return false;
        } catch (const std::exception& e) {
            std::fprintf(stderr, "%x case %u failed with %s\n", entry, n, e.what());
            return false;
        }
    }
    std::printf("{\"entry\":\"%x\",\"compared\":%llu,\"faults\":%llu,\"reads\":%u,\"writes\":%u,"
                "\"observers\":%u,\"children\":%u,\"providers\":%u,\"traces\":%u,\"direct_pages\":%u,"
                "\"views\":%u,\"resumed\":[", entry, (unsigned long long)totals.total.compared,
                (unsigned long long)totals.total.faults, totals.read_faults, totals.write_faults,
                totals.observer_faults, totals.child_faults, providers.faults, totals.instruction_fallbacks,
                totals.fast_pages, totals.views);
    sites(totals.resumed);
    std::printf("],\"provider_resumed\":[");
    sites(providers.resumed);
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
#endif
