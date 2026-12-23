#include "native_tu15_movement_differential.hpp"
#include "physics/runtime/native_tu15_frame_update_listeners.hpp"
#include "physics/runtime/native_tu15_frame_update_mass.hpp"
#include "physics/runtime/native_tu15_frame_update_pairs.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x20100c00, fs = 0x20120008, out = 0x10200030, source = out + 0x100;
constexpr Word body = 0x10000000, fixture = body + 0x200, agent = body + 0x400, shape = body + 0x600;
constexpr Word allocator = body + 0x800, vtable = body + 0xa00, service = body + 0xb00;
constexpr Word world = 0x10001000, island = 0x10002000, other = 0x10003000;
constexpr Word arrays = 0x10004000, active = arrays + 0x100, pending = arrays + 0x200;
constexpr Word extra = arrays + 0x300, items = arrays + 0x400, children = arrays + 0x500;
constexpr Word slots = arrays + 0x600, left = arrays + 0x800, right = arrays + 0x900;
constexpr Word first = 0x10005000, second = first + 0x200, link = first + 0x400;
constexpr Word records = 0x10006000, saved = records + 0x500, replacement = records + 0x800;
constexpr Word none = 0xffffffff, one = 0x3f800000, half = 0x3f000000;

void child(WorldState& state, Word target, Word site = 0) {
    auto& g = state.gp;
    const auto after = r(state.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(state, target), after), site));
    if (after == reject_child) {
        state.flags.minus(1, 2, 4);
        g[2] = 0x987654;
        throw std::runtime_error("Body callback interrupted");
    }
    const auto put = [&](Word ptr, Word value, unsigned size = 4) {
        w(state.memory, state.observe, target, ptr, size, value);
    };
    const auto load = [&](Word ptr) { return Word(r(state.memory, ptr, 4)); };
    const Word k = policy % 24;
    Word cleanup{}, value{}, amount{one};
    switch (after) {
    case 0x2f7a3b: if (k == 2) put(body + 16, 1); break;
    case 0x2f7a4b: cleanup = 4; break;
    case 0x2f7d89: value = k == 0 ? 0 : k == 1 ? 5 : k == 2 ? 9 : 2; break;
    case 0x2f7da8: put(g[3], replacement); break;
    case 0x2f7de7:
        cleanup = 24;
        value = out;
        put(out, k != 3 && (g[7] & 1) == 0, 1);
        break;
    case 0x2f7dfc: value = 1; break;
    case 0x2f7e09: value = 2; break;
    case 0x2f7e30: value = agent + 4 * g[7]; break;
    case 0x2f7e49: value = service; break;
    case 0x2f7ed6: case 0x2f80b2: case 0x3155c3: case 0x315642: case 0x317d66:
    case 0x3213fc: case 0x321428: case 0x32144e: case 0x321474: case 0x32149a:
    case 0x3214c0: case 0x3214e6: case 0x322122:
        cleanup = 12;
        put(out, load(g[4] + 8));
        if (after == 0x3213fc && k == 7) put(body + 0x88, 0x80000004);
        break;
    case 0x2f8055: value = body; cleanup = 8; break;
    case 0x2f8081: cleanup = 16; value = body; break;
    case 0x2f8098: case 0x315628: case 0x322108:
        if (k == 4) put(g[4] + 12, 0);
        break;
    case 0x3155d3: break;
    case 0x31820e: case 0x3186ad:
        cleanup = 4; put(g[1], pending); put(g[1] + 4, 0); break;
    case 0x31823a: case 0x3186d8:
        cleanup = 8;
        put(load(g[4] + 8) + 4, k == 1 ? 0 : 2);
        break;
    case 0x3182aa:
        cleanup = 20;
        put(load(g[1] + 36) + 12, k == 3 ? 0 : 2);
        put(load(g[1] + 36) + 8, active);
        break;
    case 0x3182e5: case 0x318332: cleanup = 16; break;
    case 0x318320: case 0x318343: case 0x31879d: case 0x3186eb: case 0x318720: break;
    case 0x31837b: case 0x3183d7: case 0x31842f: case 0x318752: cleanup = 4; break;
    case 0x3183fe: if (k == 5) put(world + 0x118, 1); break;
    case 0x318418: case 0x31873b: value = k == 4 ? 1 : 0; break;
    case 0x318719: cleanup = 20; break;
    case 0x318e08:
        cleanup = 4;
        put(g[1], saved); put(g[1] + 4, 0); put(g[1] + 8, k == 1 ? 0 : 6);
        break;
    case 0x318e33: case 0x318e9f: case 0x31900f:
    case 0x31913e: case 0x3191a3: case 0x31920c: case 0x3192a7:
        put(load(g[4] + 4) + 8, k == 4 && after == 0x318e9f ? 0 : load(g[4] + 8));
        break;
    case 0x318f79: case 0x318f80: case 0x3190b8: case 0x319113: break;
    case 0x3190f7: case 0x319106: case 0x319333: cleanup = 4; break;
    case 0x31c833: cleanup = 12; break;
    case 0x31fe00: case 0x31fe27: case 0x31fe57:
        cleanup = 4;
        if (k == 5) put(body + 0x8c, 1);
        if (k == 6) put(body + 0x98, 1);
        break;
    case 0x320191: value = 5; break;
    case 0x320199: cleanup = 4; put(out, load(g[4] + 4)); break;
    case 0x32034e: case 0x320355: case 0x3204bc: case 0x3204c4: break;
    case 0x322231: case 0x322311: cleanup = 4; if (k == 3) put(active, 0); break;
    case 0x3238e9: cleanup = 8; put(body + 0x7c, 0xabcdef); break;
    case 0x324bd3: cleanup = 4; put(out, load(g[4] + 4)); break;
    default:
        std::fprintf(stderr, "Unexpected body service %x at %x returning to %x\n", target, site, after);
        throw std::runtime_error("Unexpected body callback");
    }
    g[4] += 4 + cleanup;
    g[0] = value;
    g[1] = 0x18004010 + k;
    g[2] = 0x24008018 + k;
    state.flags.minus(k, 5, 4);
    state.xmm[0] = _mm_castsi128_ps(_mm_set_epi32(0x7895, 0x1298, 0x4657, amount));
    if (after == trace_after && activate_trace) activate_trace();
}

void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail callback");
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
    auto& g = c.abi.gp;
    auto& m = c.memory;
    const Word k = n % 24;
    auto varying = [&](Word value) { return n >= 24 && (rng() & 3) ? special_float(numbers) : value; };
    m.put(stack, 0xca18de00);
    m.put(fs, 0x1234de00);
    m.put(out, 0x4931);
    m.put(replacement, 0);
    m.put(pending, 0);
    m.put(0x48c938, allocator);
    for (Word ptr : {body, fixture, agent, shape, allocator, service, world, island, other, first, second, link})
        m.put(ptr, vtable);
    for (Word i = 0; i < 16; ++i) m.put(vtable + i * 4, 0x723400 + i * 16);
    m.put(body + 4, 0x1234, 2);
    m.put(body + 6, k == 2 ? 2 : 1, 2);
    m.put(shape + 6, 1, 2);
    m.put(agent + 8, service);
    m.put(active, body);
    m.put(active + 4, shape);
    m.put(source, 0xabcd);
    m.put(world + 0x234, 1);
    m.put(world + 0xc4, service);
    m.put(world + 0x138, agent);
    m.put(world + 0xd0, k == 6 ? 0 : service);
    g[1] = body;
    m.put(stack + 4, body);
    switch (entry) {
    case 0x2f7a20:
        m.put(body + 12, active);
        m.put(body + 16, k == 0 ? 0 : k == 1 ? none : 2);
        break;
    case 0x2f7d20:
        m.put(stack + 4, first);
        m.put(stack + 8, second);
        m.put(stack + 12, world);
        m.put(stack + 16, out);
        m.put(first, shape);
        m.put(first + 8, 0x124);
        m.put(second, fixture);
        m.put(shape + 12, children);
        for (Word i = 0; i < 9; ++i) m.put(children + i * 8, fixture);
        m.put(world, link);
        m.put(world + 4, service);
        m.put(link + 0x18c + 34 * 4, 0x453600);
        break;
    case 0x2f8030:
        m.put(stack + 8, second);
        m.put(stack + 12, world);
        m.put(stack + 16, out);
        break;
    case 0x2f7e90: case 0x317d20: case 0x315570: case 0x3213a0:
        for (Word offset : {8, 12, 0x3c, 0x4c, 0x58, 0x68, 0x74, 0x80, 0x8c}) {
            m.put(body + offset, items);
            m.put(body + offset + 8, k == 1 || (k == 2 && (offset & 4)) ? 0x80000002 : 4);
        }
        break;
    case 0x2f8090: case 0x315620: case 0x322100:
        m.put(stack + 4, k % 3);
        break;
    case 0x31c810:
        m.put(body + 8, world);
        m.put(body + 12, fixture);
        m.put(world + 0xcc, agent);
        break;
    case 0x31fde0:
        for (Word offset : {0x7c, 0x88, 0x94}) {
            m.put(body + offset, active);
            m.put(body + offset + 4, k == 0 ? 0 : k == 1 ? none : 3);
        }
        m.put(active + 8, 0);
        m.put(body + 8, vtable);
        m.put(shape + 8, vtable);
        break;
    case 0x322210: case 0x3222f0:
        m.put(stack + 8, shape);
        for (Word offset : {0x48, 0x54}) {
            m.put(body + offset, active);
            m.put(body + offset + 4, k == 0 ? 0 : k == 1 ? none : 4);
        }
        m.put(active + 4, 0);
        m.put(active + 8, k == 4 ? 0 : agent);
        m.put(active + 12, fixture);
        break;
    case 0x3238b0: case 0x324bc0: case 0x324d90: case 0x324f00:
        m.put(stack + 4, entry == 0x3238b0 || entry == 0x324f00 ? source : varying(k == 1 ? 0 : one));
        m.put(0x41bf00, half);
        m.put(0x46a0d0, one);
        m.put(body + 0x6c, varying(half));
        m.put(body + 0x2c, varying(one));
        m.put(body + 0x7c, rng());
        m.put(body + 0xec, rng());
        for (Word i = 0; i < 12; ++i) m.put(source + i * 4, varying(k == i ? 0 : one));
        break;
    case 0x3181e0:
        g[1] = world;
        m.put(body + 12, k == 0 ? 0 : shape);
        m.put(body + 64, k == 2 ? 0 : 1, 1);
        m.put(body + 68, island);
        for (Word p : {body, shape}) {
            m.put(p + 0x8c, source);
            m.put(p + 0x90, 1);
            m.put(p + 0x94, k == 7 ? 0x80000006 : 6);
        }
        break;
    case 0x318360:
        g[1] = world;
        m.put(body + 0x44, island);
        m.put(island + 0x24, k == 1 ? none : 0);
        m.put(island + 0x40, k == 2 ? 1 : 0);
        m.put(island + 0x29, k & 1, 1);
        m.put(world + 8, items);
        m.put(world + 12, 2);
        m.put(world + 20, items);
        m.put(world + 24, 2);
        m.put(items, island);
        m.put(items + 4, other);
        m.put(world + 0x114, active);
        m.put(world + 0x118, k == 3 ? 0 : 2);
        break;
    case 0x318680:
        g[1] = world;
        m.put(world + 0x120, active);
        m.put(world + 0x124, k == 7 ? 0 : 2);
        m.put(active - 4, fixture);
        if (k == 3) m.put(active, agent);
        break;
    case 0x320150:
        g[1] = island;
        m.put(island + 0x3c, active);
        m.put(island + 0x40, k == 1 ? 1 : 2);
        m.put(body + 0x58, 0);
        m.put(body + 0x3c, service);
        break;
    case 0x3190d0:
        g[1] = world;
        m.put(stack + 4, island);
        m.put(stack + 8, k == 0 ? island : other);
        m.put(world + 8, items);
        m.put(world + 12, 2);
        m.put(items, island);
        m.put(items + 4, other);
        m.put(other + 0x24, 1);
        m.put(other + 0x28, k == 4, 1);
        m.put(island + 0x28, k == 5, 1);
        m.put(other + 0x29, k == 5, 1);
        m.put(island + 0x29, k == 4, 1);
        m.put(other + 0xae, k == 2, 1);
        for (unsigned i = 0; i < 5; ++i) {
            m.put(island + 8 + i * 4, rng());
            m.put(other + 8 + i * 4, rng());
        }
        for (unsigned offset : {0x3c, 0x4c, 0x58, 0x74}) {
            Word target = records + offset * 4;
            Word origin = replacement + offset * 4;
            m.put(island + offset, target);
            m.put(island + offset + 4, 1);
            m.put(island + offset + 8, k == 1 ? 1 : 4);
            m.put(other + offset, origin);
            m.put(other + offset + 4, k == 3 ? 0 : 2);
            m.put(origin, body);
            m.put(origin + 4, shape);
            m.put(origin + 8, agent);
            m.put(origin + 12, fixture);
        }
        break;
    case 0x318de0: {
        g[6] = island;
        m.put(stack + 4, other);
        m.put(island, records);
        m.put(island + 4, k == 0 ? 0 : 2);
        m.put(island + 8, k == 1 || k == 4 ? 2 : 5);
        m.put(other, replacement);
        m.put(other + 4, k == 2 ? 0 : 2);
        const auto pair = [&](Word dest, Word a, Word b) {
            m.put(dest, a);
            m.put(dest + 4, b);
            m.put(dest + 8, agent);
            m.put(dest + 12, rng());
        };
        m.put(first + 4, 1);
        m.put(second + 4, 2);
        m.put(link + 4, 3);
        m.put(service + 4, 4);
        pair(records, first, second);
        pair(records + 16, link, service);
        pair(replacement, k == 3 ? second : first, k == 5 ? link : second);
        pair(replacement + 16, k == 6 ? service : link, k == 7 ? second : service);
        break;
    }
    case 0x320260: {
        g[1] = body + 28;
        m.put(stack + 4, source);
        m.put(source, left);
        m.put(source + 4, right);
        m.put(left + 4, 3);
        m.put(right + 4, 4);
        m.put(left + 16, first);
        m.put(right + 16, second);
        m.put(first + 0x44, k == 9 ? body : island);
        m.put(second + 0x44, other);
        m.put(link + 4, k == 11 ? 6 : 1);
        m.put(shape + 4, 7);
        const auto pair = [&](Word p, Word a, Word b, Word object = agent) {
            m.put(p, a);
            m.put(p + 4, b);
            m.put(p + 8, object);
            m.put(p + 12, rng());
        };
        const auto world_pairs = [&](Word p, Word list, Word count) {
            m.put(p + 0x74, list);
            m.put(p + 0x78, count);
            m.put(list, link);
            m.put(list + 4, shape);
            m.put(list + 8, left);
            m.put(list + 12, right);
            m.put(list + 16, right);
            m.put(list + 20, shape);
        };
        m.put(g[1] + 0x80, pending);
        m.put(g[1] + 0x84, pending + (k == 0 ? 0 : k == 1 || k == 2 ? 32 : 16));
        m.put(g[1] + 0x88, extra);
        pair(pending, k == 5 ? left : link, k == 7 ? right : link);
        pair(pending + 16, left, right, k == 2 ? 0 : agent);
        world_pairs(island, items, k == 3 ? 3 : k == 12 ? 1 : 0);
        world_pairs(other, children, k == 4 ? 3 : k == 12 ? 1 : 0);
        for (Word owner : {island, other, body}) {
            m.put(owner + 0x68, records);
            m.put(owner + 0x6c, k == 6 ? 0 : k == 7 ? 1 : k == 8 ? 2 : 3);
        }
        pair(records, right, left);
        pair(records + 16, left, right, k == 10 ? 0 : agent);
        pair(records + 32, shape, link);
        break;
    }
    default: throw std::logic_error("Missing body callback fixture");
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
            std::fprintf(stderr, "Body callback %x fixture %u failed with %s\n", entry, n, e.what());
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
