#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_physics_nodes.hpp"
using namespace update_service_harness;

namespace {
constexpr Word render = 0x24000340, records = 0x24001330, parents = 0x24002320;
constexpr Word instances = 0x24003310, indices = 0x24004300, rigid = 0x240052f0;
constexpr Word motion = 0x240062e0, shape = 0x240072d0, binding = 0x240082c0;
constexpr Word motion_table = 0x240092b0, shape_table = 0x2400a2a0;
constexpr Word motion_op = 0x303030, shape_op = 0x303130;

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected node tail call");
    log_call(site);
    Child child(s, target, site == 0x1dbe23 ? 8 : 0);
    const Word destination = s.gp[2];
    switch (site) {
    case 0x1dbd36:
        if (target != motion_op && target != 0x145560) throw std::runtime_error("Unbound motion type");
        s.gp[0] = child.k == 7 ? 6 : 3;
        if (child.k == 14) child.put(indices + 1, 0, 1);
        if (child.k == 15) child.put(other + 0x74, 0);
        break;
    case 0x1dbddf:
        if (target != 0x1d8b90) throw std::runtime_error("Unexpected motion transform");
        child.put(s.gp[6] + 0x30, r(s.memory, pool));
        if (child.k == 16) child.put(instances + 0x4c, 1);
        break;
    case 0x1dbe23:
        if (target != shape_op && target != 0x1dbfd0) throw std::runtime_error("Unbound shape");
        s.gp[0] = child.arg(2) - (child.k == 17 ? 0x50 : 0);
        for (Word i = 0; i < 64; i += 4) child.put(s.gp[0] + 16 + i, 0x41000000 + i);
        break;
    case 0x1dc0d2:
        if (target != 0x144090) throw std::runtime_error("Unexpected inverse");
        child.put(s.gp[0], r(s.memory, s.gp[1]));
        break;
    case 0x1dc15e:
        if (target != 0x144910) throw std::runtime_error("Unexpected rotation");
        child.put(s.gp[0], r(s.memory, s.gp[1]));
        if (child.k == 5) w(s.memory, s.observe, 0x1dc25a, scratch, 4, s.gp[0]);
        break;
    default: throw std::runtime_error("Unexpected node service");
    }
    child.finish();
    if (site == 0x1dc15e) s.gp[2] = destination;
}
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x1dbfd0 ? 20 : target == 0x145560 ? 4 : 0);
    if (target == 0x145560) {
        child.put(child.arg(1), r(s.memory, s.gp[1]) ^ r(s.memory, s.gp[2]));
    } else if (target == 0x144e60) {
        child.put(s.gp[0], r(s.memory, s.gp[6]));
    } else if (target == 0x1dbfd0) {
        // The parent boundary receives both the live hierarchy mask and
        // the renderer's node mask. Hash their contents before returning.
        for (Word offset = 0; offset < 32; offset += 4) {
            log_call(r(s.memory, child.arg(2) + offset));
            log_call(r(s.memory, child.arg(3) + offset));
        }
    } else throw std::runtime_error("Unexpected direct node child");
    child.finish();
}
#include "physics_nodes.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word calls[]{0x1dbd39, 0x1dbde4, 0x1dbe26, 0x1dbed2, 0x1dbfc6};
    constexpr Word visits[]{0x1dc0d7, 0x1dc0ed, 0x1dc104, 0x1dc163, 0x1dc1a7, 0x1dc25a};
    if (pc == 0x1dbbd0) return n < std::size(calls) ? calls[n] : 0;
    return n < std::size(visits) ? visits[n] : 0;
}
Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word k = n % 32, top = g[4];
    const bool visit = pc == 0x1dbfd0;
    const Word node = k == 13 ? 33 : 1, root = k == 5 || k == 9 || k == 17;
    const Word matrix = k == 21 ? 0x310 : 0x500;
    m.put(tag + 0x38, other_id);
    m.put(other_tag + 0x24, owner_id);
    m.put(other_tag + 4, 0x12340004);
    m.put(tag_table + 72, render);
    m.put(render + 0x48, k == 18 ? 0 : 3);
    m.put(render + 0x4c, binding);
    m.put(row + 0x3c, records);
    m.put(row + 0xcc, parents);
    m.put(unit + 0x110, k == 25 ? 0xfff0 : 0x120, 2);
    m.put(unit + 0x112, k == 12 ? none : 0x310, 2);
    m.put(unit + 0x116, matrix, 2);
    m.put(other + 8, unit_id);
    m.put(other + 4, k == 10 ? 0x200 : 0);
    m.put(other + 0x70, instances);
    m.put(other + 0x74, k == 11 ? none : k == 19 ? 0 : k == 15 || k == 16 ? 2 : 1);
    for (Word i : {0u, 0x60u}) {
        m.put(instances + i + 0x40, rigid);
        m.put(instances + i + 0x48, indices);
        m.put(instances + i + 0x4c, k == 20 ? 0 : k == 29 ? none : 2);
    }
    m.put(rigid + 0x3c, motion); m.put(motion, motion_table);
    m.put(rigid + 0xc, shape); m.put(shape, shape_table);
    m.put(motion_table + 0x18, k == 2 ? 0x145560 : k == 23 ? none : motion_op);
    m.put(shape_table + 0x34, k == 3 ? 0x1dbfd0 : k == 24 ? none : shape_op);
    m.put(indices, k == 25 ? 0xff : 0, 1); m.put(indices + 1, 1, 1);
    m.put(records, k == 22 ? none : node, 2);
    m.put(records - 0x90, 1, 2);
    m.put(records + 0x90, 2, 2);
    m.put(0x46a0d0, n < 32 ? u(1.f) : special_float(fp_rng));
    m.put(pool, n < 32 ? u(1.25f) : special_float(fp_rng));
    for (Word i : {0u, 1u, 2u, 33u}) {
        m.put(parents + 12*i + 6, !i ? none : i == 2 && k == 9 ? 1 : 0, 2);
        m.put(parents + 12*i + 8, i == 1 ? 2 : none, 2);
        m.put(parents + 12*i + 10, i == 0 ? 1 : none, 2);
        for (Word offset = 0; offset < 52; offset += 4) {
            m.put(unit + matrix + i*52 + offset, rng());
            m.put(binding + i*0x60 + offset, rng());
            if (offset < 32) m.put(output + i*32 + offset, rng());
        }
    }
    for (Word offset = 0; offset < 32; offset += 4) { m.put(input + offset, 0); m.put(globals + offset, 0); }
    g[1] = other;
    if (visit) {
        m.put(top + 4, root ? 0 : node);
        m.put(top + 8, input);
        m.put(top + 12, globals);
        m.put(top + 16, k == 6 ? 0 : k == 21 ? binding + 0x18 : output);
        m.put(top + 20, 8);
        if (k <= 2 || k == 9 || k == 13 || k == 14) m.put(input + (node >> 5)*4, 2);
        if (k != 8) m.put(globals, 6);
        if (k == 27) m.denied_write = unit + matrix + node*52 + 0x2c;
        if (k == 28) m.denied_write = output + 32*node + 4;
    } else {
        m.put(top + 4, other);
        m.put(top + 8, input);
        m.put(top + 12, n < 32 ? u(0.125f) : special_float(fp_rng));
        if (k == 8) m.put(input, 6);
        if (k == 27) m.denied_write = input;
        if (k == 28) c.reject_after_store_pc = 0x1dbe66;
    }
    if (k == 26) m.drop(row);
    if (k == 30) m.drop(parents);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1dbbd0, owner_1dbbd0::original::run_1dbbd0, owner_1dbbd0::candidate::run_1dbbd0, fixture, trace_target);
    run.compare(0x1dbfd0, owner_1dbfd0::original::run_1dbfd0, owner_1dbfd0::candidate::run_1dbfd0, fixture, trace_target);
    return report(11, run.reference) ? 0 : 1;
}
