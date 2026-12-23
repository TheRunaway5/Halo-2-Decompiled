#include "native_tu15_movement_differential.hpp"
#include "physics/runtime/native_tu15_frame_phantom.hpp"
#include "rendering/renderer/native_tu15_frame_scene_callbacks.hpp"
#include "gameplay/multiplayer/native_tu15_frame_engine_callbacks.hpp"
#include "gameplay/objects/native_tu15_frame_sandbox_callbacks.hpp"
using namespace frame_misc_harness;
using namespace movement_differential;
using MathState = halo2::physics_vehicle_motion_math_detail::MathState;

namespace {
constexpr Word stack = 0x20100c00, out = 0x10200030, source = out + 0x100;
constexpr Word objects = 0x10000000, rows = objects + 0x500, body = objects + 0x700;
constexpr Word tags = 0x10001000, definition = tags + 0x100, model = tags + 0x300;
constexpr Word physics = 0x10002000, blocks = physics + 0x300, groups = physics + 0x500;
constexpr Word components = 0x10003000, component_rows = components + 0x400;
constexpr Word component = component_rows + 0xa0, constraints = components + 0x600;
constexpr Word island = 0x10004000, pairs = island + 0x100, world = island + 0x200;
constexpr Word left = island + 0x400, right = island + 0x500;
constexpr Word shape = island + 0x600, motion = island + 0x700, vtable = island + 0x800;
constexpr Word agent = island + 0x900, properties = island + 0xa00, dispatcher = island + 0xb00;
constexpr Word zero = 0, half = 0x3f000000, one = 0x3f800000, two = 0x40000000;
constexpr Word none = 0xffffffff, handle = 0xa0800001;

void child(WorldState& state, Word target, Word site = 0) {
    auto& g = state.gp;
    const auto after = r(state.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(state, target), after), site));
    if (after == reject_child) {
        state.flags.minus(1, 2, 4);
        g[2] = 0x987654;
        throw std::runtime_error("Callback interrupted");
    }
    auto put = [&](Word ptr, Word value, unsigned width = 4) {
        w(state.memory, state.observe, target, ptr, width, value);
    };
    Word cleanup{}, value{}, amount{one};
    const Word k = policy % 24;
    switch (after) {
    case 0xcf10d:
        if (target != 0x1f1320) throw std::logic_error("Unexpected slot stamp");
        if (k == 9) put(definition + 0x12e, 2, 2);
        if (k == 10) put(model + 12, 4, 1);
        if (k == 11) g[5] = body;
        break;
    case 0xcf142:
        if (target != 0xb1c30 || r(state.memory, g[4] + 4, 4) != 0x400000)
            throw std::logic_error("Unexpected inventory flag");
        if (k == 12) put(g[7], handle + 1);
        cleanup = 4;
        break;
    case 0xcf14b:
        if (target != 0xb2b80) throw std::logic_error("Unexpected pickup queue");
        put(out, g[2]);
        break;
    case 0xcf154:
        if (target != 0xbcdf0 || r(state.memory, g[4] + 4, 4) != 3)
            throw std::logic_error("Unexpected unit lookup");
        value = k == 7 ? 0 : agent;
        cleanup = 4;
        break;
    case 0xcf168:
        if (target != 0x1509b0) throw std::logic_error("Unexpected player lookup");
        value = handle;
        break;
    case 0xcf18f:
        if (target != 0xfa670) throw std::logic_error("Unexpected equipment notification");
        if (k == 13) put(stack + 4, handle + 1);
        break;
    case 0xcf199:
        if (target != 0xba570) throw std::logic_error("Unexpected equipment release");
        put(out + 4, r(state.memory, g[4] + 4, 4));
        value = 0x25a30770;
        cleanup = 4;
        break;
    case 0xb2be5:
        if (target != 0xb8180 || g[1] != stack - 12 || g[2] != stack - 16)
            throw std::logic_error("Unexpected pickup event layout");
        cleanup = 24;
        for (Word i = 4; i <= cleanup; i += 4) log_call(r(state.memory, g[4] + i, 4));
        for (Word i = 0; i < 16; i += 4) put(out + i, r(state.memory, g[2] + i, 4));
        break;
    case 0x197e6e: case 0x197e7f:
        if (target != 0x13bd3f) throw std::logic_error("Unexpected pickup text lookup");
        put(g[1], g[7]);
        if (k == 7) put(g[6] + 0xe8, 0x22334455);
        if (k == 8) g[6] = model;
        if (k == 9) put(stack + 4, handle + 1);
        break;
    case 0x197e97:
        if (target != 0x25a9af) throw std::logic_error("Unexpected equipment message");
        for (Word i = 4; i <= 8; i += 4)
            put(out + i, r(state.memory, r(state.memory, g[4] + i, 4), 4));
        cleanup = 12;
        break;
    case 0x16138b:
        if (site != 0x161388 || target != 0x657483 || g[1] != agent)
            throw std::logic_error("Unexpected pickup method");
        cleanup = 8;
        put(out, r(state.memory, g[4] + 4, 4));
        put(out + 4, r(state.memory, g[4] + 8, 4));
        break;
    case 0x153878:
        if (site != 0x153873 || target != 0xd0390) throw std::logic_error("Wrong pickup inventory");
        cleanup = 16;
        for (Word i = 4; i <= cleanup; i += 4) log_call(r(state.memory, g[4] + i, 4));
        if (k == 7) put(g[6] + 0x2c, 0x9aad0721);
        value = k % 5 == 0 ? 0xe840ffff : 0xbead5001;
        break;
    case 0x153898:
        if (site != 0x153893 || target != 0xce340) throw std::logic_error("Wrong pickup selection");
        value = k % 5 == 2 ? handle : none;
        break;
    case 0x1538a4:
        if (site != 0x15389f || target != 0xcfb40) throw std::logic_error("Wrong pickup decision");
        value = 0xb9641000u | (k & 1);
        break;
    case 0x18c544: cleanup = 4; put(out, r(state.memory, g[0] + 4, 4)); break;
    case 0x208a8b: cleanup = 4; value = 15; break;
    case 0x208b28: cleanup = 4; break;
    case 0xb1c8a: cleanup = 4; break;
    case 0x1cc35f: case 0x1cc382: put(out, g[1]); break;
    case 0x1cc365: cleanup = 4; put(body + 0xb4, 0x42320002); break;
    case 0x1cc377: put(out + 4, g[0]); break;
    case 0x30b9e5: cleanup = 4; put(agent + 4, k == 1 ? half : one); break;
    case 0x10caaf: cleanup = 12; break;
    case 0x10cad1: cleanup = 16; put(g[3] + 8, 0x7777, 2); break;
    case 0x2e4689: cleanup = 8; put(out, r(state.memory, g[2], 4)); break;
    case 0x316d5f: put(world + 8, properties); break;
    case 0x316daa: put(island + 0x35, 0x5a, 1); break;
    case 0x322682: cleanup = 4; if (k == 2) put(properties, 0); break;
    case 0x3226f5: cleanup = 4; if (k == 3) put(source, 0); break;
    case 0x1903d0: value = k == 4 ? 0xa0351828 : none; break;
    case 0x190407: value = k == 5 ? none : 0x97345210; break;
    case 0x2816fa: put(out, g[0]); break;
    case 0x281700: cleanup = 4; break;
    case 0x22d49c: value = k != 2; break;
    case 0x22d553: value = physics + 0xb0; put(g[1], 0x78); break;
    case 0x22d5d5: cleanup = 4; put(g[3], k == 10 ? none : 0x5577);
        put(r(state.memory, g[4] + 4, 4), handle); break;
    case 0x22d5e6: put(g[6], g[0]); break;
    case 0x22d635: cleanup = 36; put(g[0], 0x2856); break;
    case 0x22d642: cleanup = 4; value = k == 3 ? handle : none; break;
    case 0x22d654: cleanup = 4; amount = k == 4 ? 0x7fc52567 : half; break;
    case 0x22d664: cleanup = 4; value = k != 4; break;
    case 0x22d674: cleanup = 8; value = k == 5 ? none : handle; break;
    case 0x22d67e: cleanup = 4; break;
    case 0x2828f1: cleanup = 12; value = out; put(value, k != 2, 1); break;
    case 0x282930: cleanup = 12; value = agent; break;
    case 0x28294f: value = 1; break;
    case 0x282958: value = 2; break;
    case 0x28297f: value = k == 3 ? 0 : agent; break;
    case 0x2829d8: value = k == 4 ? 6 : 1; break;
    case 0x2829f4: value = k == 5 ? 6 : 1; break;
    case 0x282a0c: value = agent; break;
    case 0x282a1a: cleanup = 12; value = out; put(value, k != 6, 1); break;
    case 0x282a51: break;
    case 0x282a8e: value = k != 7; break;
    case 0x282aa0: cleanup = 4; break;
    default:
        std::fprintf(stderr, "Unhandled service %x from %x\n", target, after);
        throw std::runtime_error("Unexpected callback");
    }
    g[4] += 4 + cleanup;
    g[0] = value;
    g[1] = 0x18004010 + k;
    g[2] = after == 0x208a8b ? 0 : 0x24008018 + k;
    state.flags.minus(k, 5, 4);
    state.xmm[0] = _mm_castsi128_ps(_mm_set_epi32(0x7895, 0x1298, 0x4657, amount));
    if (after == trace_after && activate_trace) activate_trace();
}

void dispatch(WorldState& state, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail callback");
    child(state, target, site);
}

#include "callbacks.inc"

Case make_case(Word entry, unsigned n) {
    Case c;
    std::mt19937 rng(entry ^ n);
    std::mt19937_64 numbers(entry + n);
    random_abi(rng, c, stack);
    c.policy = n;
    auto& g = c.abi.gp;
    auto& m = c.memory;
    const Word k = n % 24;
    auto varying = [&](Word value) { return n >= 24 && (rng() & 3) ? special_float(numbers) : value; };
    m.put(stack, 0xca18de00);
    m.put(0x52be5c, components);
    m.put(components + 0x44, component_rows);
    m.put(component + 4, 0x808);
    m.put(component + 8, handle);
    m.put(0x4ecbd0, objects);
    m.put(objects + 0x44, rows);
    m.put(rows + 20, body);
    m.put(body, 1);
    m.put(0x4f0414, tags);
    m.put(tags + 24, definition);
    m.put(tags + 40, model);
    m.put(tags + 56, physics);
    m.put(out, 0x4931);
    switch (entry) {
    case 0xcf080: {
        const Word slot = k == 15 ? none : k == 2 ? 0 : 1;
        g[6] = handle + 1;
        m.put(stack + 4, handle);
        m.put(rows + 32, agent);
        m.put(0x4ecc1c, physics);
        m.put(physics + 0x100, k != 1);
        m.put(physics + 0x104, k == 2 ? 0 : blocks);
        m.put(definition + 0x12e, slot, 2);
        m.put(agent + 0x23e + slot, k == 14 ? 0xff : k == 16 ? 0x80 : 2, 1);
        m.put(agent + 0x240, 0x7f, 1);
        m.put(blocks + slot * 44, k == 3 ? 2 : k == 4 ? 0xffff : 5, 2);
        m.put(agent + 0x13c, k == 5 ? none : handle);
        m.put(0x4f3218, model);
        m.put(model + 12, k == 6 ? 4 : 0, 1);
        m.put(0x4f54f4, physics);
        m.put(physics + 0x44, blocks);
        m.put(blocks + 0x21c + 0x28, k == 8 ? none : 1, 2);
        break;
    }
    case 0xb2b80:
        g[1] = k == 1 ? none : handle;
        g[2] = k == 2 ? none : rng();
        m.put(body + 0x13c, k == 3 ? none : handle);
        m.put(0x4db6b0, rng());
        for (Word i = 4; i <= 16; i += 4) m.put(stack - i, rng());
        break;
    case 0x197e11:
        g[0] = handle;
        m.put(stack + 4, k == 1 ? none : rng());
        m.put(0x4f3218, model);
        m.put(model + 8, (k & 1) ? 1 : 2);
        m.put(0x4f54f0, physics);
        m.put(physics + 8, k == 2 ? 2 : k == 4 ? 0x8000 : 1, 2);
        m.put(definition + 0xe4, rng());
        m.put(definition + 0xe8, rng());
        m.put(model + 0xe8, rng());
        m.put(stack - 0x404, rng());
        m.put(stack - 0x204, rng());
        break;
    case 0x1f1320:
        g[0] = handle;
        m.put(0x4f54f4, physics);
        m.put(physics + 0x44, blocks);
        m.put(blocks + 0x21c + 0x28, k == 1 ? none : k == 2 ? 0xfffe : k % 3, 2);
        m.put(0x51df54, model);
        m.put(model + 2, rng(), 1);
        m.put(0x52be64, agent);
        m.put(agent + 0x19b, rng());
        break;
    case 0x153850:
        g[0] = handle;
        m.put(0x4f54f4, physics);
        m.put(physics + 0x44, blocks);
        m.put(blocks + 0x21c + 0x2c, 0xface3001);
        m.put(0x4f3218, model);
        m.put(model + 8, k % 5 == 1 ? 2 : 1);
        break;
    case 0x161320:
        g[7] = handle;
        m.put(stack + 4, rng());
        m.put(0x4f63b8, physics);
        m.put(physics + 0xc14, k % 4);
        m.put(0x56dfa0 + (k % 4) * 4, k == 1 ? 0 : agent);
        m.put(body + 0xaa, k == 2 ? 34 : k == 3 ? 0 : k == 4 ? 255 : 2, 1);
        m.put(definition + 0x290, k % 3 ? 2 : 0, 2);
        m.put(0x51df54, model);
        m.put(model + 8, rng());
        m.put(agent, vtable);
        m.put(vtable + 0x44, 0x657483);
        break;
    case 0x15d670:
        g[0] = k % 5;
        m.put(0x4ecc20, physics);
        m.put(physics + 0x124, blocks);
        m.put(0x46a20c, varying(0x3fc00000));
        m.put(blocks + g[0] * 144 + 14, k == 1 ? none : k == 2 ? 5 : 0, 2);
        m.put(blocks + g[0] * 144 + 0x58, k == 3 ? 0x76656863 : k == 4 ? 0 : 0x69746d63);
        m.put(blocks + g[0] * 144 + 0x5c, k == 5 ? none : 1);
        m.put(definition + 8, k == 6 ? 0 : 8, 2);
        break;
    case 0x18c500:
        m.put(stack + 4, handle);
        for (unsigned i = 0; i < 22; ++i) m.put(stack - 4 * (i + 1), 0xa3214500 + i);
        break;
    case 0x208a73:
        g[0] = k == 1 ? none : k == 2 ? 9 : 2;
        m.put(stack + 4, k == 3 ? 6 : 3);
        m.put(stack + 8, k == 4 ? none : 1);
        m.put(0x46a0cc, half);
        m.put(0x51df4c, physics);
        m.put(0x51df54, model);
        m.put(0x46a130, half);
        m.put(model + 4, varying(k == 5 ? half : 0x3c888889));
        m.put(physics + 0x2c, k == 6 ? 0 : 2);
        m.put(physics + 0x34, k == 3 || k == 7 ? 0x40001 : k == 8 ? 0x100 : 0);
        m.put(0x51df94, definition);
        m.put(definition + 0x400, 9);
        m.put(definition + 0x404, groups);
        m.put(groups + 56 + 24, k == 9 ? none : handle);
        m.put(0x46a0d0, one);
        break;
    case 0xb1c60:
        g[0] = handle;
        m.put(body + 0xd4, k == 1 ? none : 0x87350006);
        m.put(stack + 4, 0x1234);
        break;
    case 0x1cc310:
        m.put(stack + 4, handle);
        m.put(stack + 8, rng());
        m.put(body + 0xb4, k == 1 ? none : handle);
        m.put(component + 4, k == 2 ? 8 : 40);
        break;
    case 0x30b980:
        g[1] = body;
        m.put(body + 8, agent);
        m.put(agent, vtable);
        m.put(vtable + 4, 0x453670);
        m.put(stack + 4, source);
        for (unsigned i = 0; i < 10; ++i) m.put(source + i * 4, varying(i == 3 ? half : one));
        for (unsigned i = 0; i < 4; ++i) m.put(0x461960 + i * 4, 0x80000000);
        break;
    case 0x283450: {
        constexpr Word identities[]{0x80050000,0x80061000,0x80061234,0x80062000,0x80062001,
                                   0x8fffffff,0x90000000,0x900008ff,0x90001000,0x90001001,0x7fffff,0xffffffff};
        m.put(stack + 4, identities[k % 12]);
        m.put(0x556588, k < 12, 1);
        m.put(0x55658c, 0);
        m.put(0x5565ac, 0x1000);
        break;
    }
    case 0x10ca30:
        g[0] = k == 0 ? none : handle;
        g[2] = handle;
        m.put(tags + 16, k == 1 ? 0x736e6421 : k == 2 ? 0x61626364 : 0x65666665);
        m.put(body + 0xc2, 0xabcd, 2);
        m.put(body + 0xc4, 0x4596);
        m.put(body + 0xc8, 0x4986);
        m.put(body + 0x134, 0xff11);
        m.put(body + 0x140, varying(one));
        m.put(0x474d08, 0x1234);
        m.put(0x474ce8, 0xabcd);
        break;
    case 0x2e4650:
        g[1] = k & 1 ? source + 3 : source;
        for (unsigned i = 0; i < 16; ++i) m.put(g[1] + i * 4, varying(0x12340000 + i));
        m.put(stack + 4, out);
        break;
    case 0x316d40:
        g[1] = world;
        m.put(stack + 4, island);
        m.put(world + 8, source);
        m.put(world + 12, 2);
        m.put(world + 16, k & 1 ? 0x80000002 : 0x80000004);
        m.put(world + 0x14, pairs);
        m.put(world + 0x18, 2);
        m.put(pairs, island);
        m.put(pairs + 4, k == 2 ? island : body);
        m.put(island + 0x24, k == 2 ? 1 : 0);
        break;
    case 0x322660:
        m.put(stack + 4, world);
        m.put(stack + 8, island);
        m.put(world + 0x78, properties);
        m.put(world + 0x7c, k == 1 ? 0 : 3);
        m.put(properties, agent);
        m.put(properties + 4, 0);
        m.put(properties + 8, agent);
        m.put(agent, vtable);
        m.put(vtable + 4, 0x4510);
        m.put(vtable + 8, 0x4560);
        m.put(island + 0x3c, pairs);
        m.put(island + 0x40, k == 4 ? 0 : 2);
        m.put(pairs, left);
        m.put(pairs + 4, right);
        m.put(left + 0x70, source);
        m.put(left + 0x74, 3);
        m.put(right + 0x74, 0);
        m.put(source, agent);
        m.put(source + 4, 0);
        m.put(source + 8, agent);
        break;
    case 0x121890:
        g[6] = source;
        g[7] = out;
        g[2] = k & 1;
        c.abi.xmm[5][0] = varying(k == 11 ? 0 : k == 12 ? half : two);
        m.put(source, varying(k == 4 ? 0xbf800000 : k == 5 ? one : 0));
        m.put(out, varying(k == 3 || k == 4 ? one : k == 5 ? half : 0));
        m.put(stack + 4, varying(k == 0 ? 0 : k == 1 ? two : k == 6 ? 0xbf000000 : one));
        m.put(stack + 8, varying(k == 7 ? 0 : 0x3dcccccd));
        m.put(stack + 12, varying(k == 8 ? 0 : k == 9 ? 0x42a00000 : one));
        m.put(stack + 16, varying(0));
        m.put(stack + 20, varying(two));
        m.put(0x46a0cc, half);
        m.put(0x46a11c, two);
        break;
    case 0x1903a0:
        g[0] = k == 0 ? 0 : k == 1 ? none : k == 2 ? 0x300012a : 0x124497;
        m.put(0x4ecc20, model);
        m.put(0x4ecc1c, definition);
        m.put(model + 0x324, 0x4896);
        m.put(definition + 0xc0, k != 6);
        m.put(definition + 0xc4, k == 7 ? 0 : physics);
        m.put(physics + 12, 0x8931);
        break;
    case 0x1f3460: {
        const Word choice = k == 23 ? none : k % 6;
        g[0] = n >= 24 ? Word(rng()) : physics;
        g[1] = out;
        g[2] = source;
        m.put(source, choice, 2);
        m.put(0x1f34b4 + choice * 4, 0x1f346a + 12 * ((k % 6 + k / 6) % 6));
        break;
    }
    case 0x2816a0:
        m.put(stack + 4, body);
        m.put(body + 0x30, properties);
        m.put(body + 0x34, k == 1 ? 0 : k == 2 ? none : 2);
        m.put(properties, k == 3 ? 0x2001 : 0x1000);
        m.put(properties + 4, none);
        m.put(properties + 8, k == 4 ? 0x555 : 0x2001);
        m.put(properties + 12, handle);
        break;
    case 0x22d460:
        m.put(stack + 4, handle);
        m.put(component + 4, k == 1 ? 0 : 0x808);
        m.put(component + 0x7c, constraints);
        m.put(component + 0x80, k == 6 ? 0 : 2);
        m.put(definition + 0x38, 2);
        m.put(model + 0x24, 3);
        m.put(constraints, 0);
        m.put(constraints + 4, k == 7 ? 8 : none);
        m.put(constraints + 16, 2);
        m.put(physics + 0xb0, 1);
        m.put(physics + 0xb4, blocks);
        m.put(physics + 0x34, groups);
        m.put(blocks + 0x70, k == 8 ? none : 0, 2);
        m.put(groups, 0x10003);
        m.put(groups + 8, k == 9 ? 0 : 2);
        m.put(groups + 12, source);
        m.put(source, 0x10002);
        m.put(source + 12, k == 11 ? 0x20000 : 0);
        m.put(source + 16, k == 12 ? 2 : 0);
        m.put(0x46a190, varying(two));
        m.put(0x52d68c, physics);
        m.put(physics + 0x44, groups + 0x100);
        m.put(groups + 0x1a8, k == 13 ? none : 5, 2);
        break;
    case 0x282870:
        m.put(stack + 4, island);
        m.put(island + 0x68, pairs);
        m.put(island + 0x6c, k == 1 ? 0 : 2);
        m.put(island + 0x20, world);
        m.put(island + 0x3c, properties);
        m.put(island + 0x40, k == 8 ? 0 : 1);
        m.put(properties, left);
        m.put(pairs, left + 16);
        m.put(pairs + 4, right + 16);
        m.put(pairs + 8, 0);
        m.put(pairs + 24, 7);
        m.put(world + 0xd0, k == 9 ? 0 : agent + 0x40);
        m.put(agent + 0x48, vtable);
        m.put(world + 0xcc, dispatcher);
        m.put(dispatcher, model);
        m.put(model + 12 + (1 * 8 + 1) * 4, agent);
        m.put(model + 0x18c + 34 * 4, 0x987652);
        for (Word p : {left,right}) {
            m.put(p, shape);
            m.put(p + 0x18, 1);
            m.put(p + 0x20, motion);
            m.put(p + 0x54, shape);
        }
        m.put(shape, vtable);
        m.put(motion + 0x48, 1, 1);
        m.put(motion + 0x3c, shape);
        m.put(motion + 0x40, k == 5 || k == 10, 1);
        m.put(agent, vtable);
        m.put(agent + 8, k == 11 ? 0 : vtable);
        for (Word i = 0; i < 8; ++i) m.put(vtable + i * 4, 0x879100 + i * 16);
        break;
    default: throw std::logic_error("Missing callback fixture");
    }
    return c;
}

template<class State, class Function>
bool invoke(WorldState& world_state, Function function,
            std::span<const PhysicsInstructionRemapTu15::Binding> remap = {}) {
    if constexpr (std::is_same_v<State, WorldState>) return function(world_state);
    else {
        // Phantom uses MathState, whose additional methods introduce no
        // register fields. Keep the shared harness's deliberate invalid MMX
        // admission case intact through the subtype boundary.
        auto services = world_state.services;
        if (!remap.empty())
            services.instruction = PhysicsInstructionRemapTu15{&world_state.services, remap};
        State state{world_state.memory, world_state.observe,
                    remap.empty() ? world_state.services : services, world_state.image};
        auto abi = world_state.save();
        abi.active_mmx.reset();
        state.load(abi);
        state.active_mmx = world_state.active_mmx;
        try {
            const bool result = function(state);
            if (result) world_state.load(state.save());
            return result;
        } catch (...) { world_state.load(state.save()); throw; }
    }
}

#if defined(CHECK_VEHICLE_REMAP)
unsigned invalid_vehicle_maps(Case& fixture, bool (*native)(MathState&)) {
    SourcePhysicsContactRecordObserver observe;
    SourcePhysicsWorldRuntimeServices upstream;
    upstream.instruction = [](Word) { throw std::runtime_error("Unexpected mapped instruction"); };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    Word cursor{};
    upstream.instruction_cursor = {&cursor, nullptr, nullptr, sites, std::this_thread::get_id(),
                                   &upstream.instruction.target_type(), true, false};
    unsigned rejected{};
    for (unsigned i = 0; i < std::size(vehicle_sites); ++i) {
        for (bool remove : {false, true}) {
            std::vector rows(std::begin(vehicle_sites), std::end(vehicle_sites));
            if (remove) rows.erase(rows.begin() + i);
            else ++rows[i].value;
            Bank bank(fixture.memory);
            WorldState initial{bank, observe, upstream, SourcePhysicsContactImage::TitleUpdate15};
            initial.load(fixture.abi);
            if (invoke<MathState>(initial, native, rows) || !bank.log.empty() || cursor != 0)
                throw std::runtime_error("Invalid vehicle remap admitted or touched source storage");
            ++rejected;
        }
    }
    return rejected;
}
#endif

template<class State>
bool qualify(Word entry, unsigned count, void (*original)(State&), bool (*native)(State&)) {
    const auto authority = [&](WorldState& state) {
        return invoke<State>(state, [&](State& s){ original(s); return true; });
    };
    const auto candidate = [&](WorldState& state) { return invoke<State>(state, native); };
    TotalsByKind totals, mapped;
    unsigned invalid_maps{};
    for (unsigned n = 0; n < count; ++n) {
        auto fixture = make_case(entry, n);
        if (entry == 0x1f3460 && n == 0) {
            auto invalid = make_case(entry, n);
            invalid.memory.put(0x1f34b4, 0xdeadc0de);
            for (auto storage : {Storage::ordered, Storage::pages, Storage::view}) {
                Bank left(invalid.memory), right(invalid.memory, storage);
                auto a = execute(left, invalid, false, candidate, authority);
                auto b = execute(right, invalid, true, candidate, authority);
                if (a.fault != "Required TU1.5 phantom world dispatch target unavailable" ||
                    a.cursor != 0x1f3463 || !match(entry, n, a, left, b, right)) return false;
            }
        }
#if defined(CHECK_RELOCATED_CACHE)
        if (entry == 0x283450) {
            fixture.memory.put(0x55658c, 0x90000000);
            Bank left(fixture.memory, Storage::view), right(fixture.memory, Storage::view);
            auto a = execute(left, fixture, false, candidate, relocated_reference);
            auto b = execute(right, fixture, true, candidate, relocated_reference);
            fixture.memory.put(0x55658c, 0);
            if (!a.fault.empty() || !match(entry, n, a, left, b, right)) return false;
        }
#endif
        try {
            if (!check(entry, n, fixture, totals, authority, candidate, 24)) return false;
#if defined(CHECK_VEHICLE_REMAP)
            if constexpr (std::is_same_v<State, MathState>) {
                if (entry == 0x1903a0) {
                    if (!n) invalid_maps = invalid_vehicle_maps(fixture, native);
                    const auto reference = [&](WorldState& state) {
                        return invoke<State>(state, [&](State& s){ original(s); return true; }, vehicle_sites);
                    };
                    const auto subject = [&](WorldState& state) {
                        return invoke<State>(state, native, vehicle_sites);
                    };
                    if (!check(entry, n, fixture, mapped, reference, subject, 24) ||
                        mapped.resumed != totals.resumed || mapped.total.compared != totals.total.compared ||
                        mapped.total.faults != totals.total.faults) return false;
                }
            }
#endif
        } catch (const std::exception& error) {
            std::fprintf(stderr, "Callback %x fixture %u failed with %s\n", entry, n, error.what());
            return false;
        }
    }
    std::printf("{\"mapped_comparisons\":%llu,\"mapped_faults\":%llu,\"invalid_maps\":%u,",
                (unsigned long long)mapped.total.compared, (unsigned long long)mapped.total.faults, invalid_maps);
    std::printf("\"entry\":\"%x\",\"compared\":%llu,\"faults\":%llu,\"read_faults\":%u,\"write_faults\":%u,"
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
    required_child = [&](auto& memory, const auto& call, auto& abi, const auto& observer) {
        SourcePhysicsWorldRuntimeServices services;
        WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        try { child(state, call.target, call.instruction); }
        catch (...) { abi = state.save(); throw; }
        abi = state.save();
    };
    for (Word entry : {
#include "callback_entries.inc"
    }) if (!test_entry(entry, unsigned(std::stoul(argv[1])))) return 1;
}
