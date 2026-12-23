#include "native_tu15_update_query_harness.hpp"
#include "physics/runtime/native_tu15_update_variants.hpp"
#include "gameplay/weapons/native_tu15_weapon_overlay_query.hpp"

using namespace update_query_harness;
namespace {
constexpr Word stack = 0x22000b00, graph = 0x20000120, parent = 0x20010120, owner = 0x20020120,
    source = 0x20030120, target = 0x20040120, variant = 0x20050120, indices = 0x20060120,
    resources = 0x20070120, output = 0x20080120, marker = 0x20090120, tags = 0x200a0120,
    modes = 0x200b0120, categories = 0x200c0120;
constexpr Word absent = 0xffffffff;

Word fixture_symbol(const SourcePhysicsContactMemory &, Word key) { return key; }
Word start_child(WorldState &s, Word address, Word bytes) {
    const Word ret = r(s.memory, s.gp[4]);
    auto hash = mix(entry_hash(s, address), ret);
    for (Word n = 4; n <= bytes; n += 4) hash = mix(hash, r(s.memory, s.gp[4] + n));
    log_call(hash);
    w(s.memory, s.observe, address, marker, 4, ret);
    return ret;
}
void finish_child(WorldState &s, Word bytes) {
    s.gp[1] = s.flags.plus(s.gp[1], s.gp[0], 4);
    s.gp[2] ^= s.gp[0];
    s.pop();
    s.gp[4] += bytes;
}
void run_2a0100(WorldState &s) {
    const auto ret = start_child(s, 0x2a0100, 8);
    const Word visits = r(s.memory, marker + 4);
    w(s.memory, s.observe, 0x2a0100, marker + 4, 4, visits + 1);
    s.gp[0] = visits || policy % 16 == 4 ? 0 : modes;
    if (ret == 0x1e3faa) {
        w(s.memory, s.observe, 0x2a0100, r(s.memory, s.gp[4] + 4), 4, 0x100);
        w(s.memory, s.observe, 0x2a0100, r(s.memory, s.gp[4] + 8), 4, 0x200);
    }
    finish_child(s, 8);
}
void run_1e5810(WorldState &s) {
    const Word ret = start_child(s, 0x1e5810, 12);
    const Word table = r(s.memory, s.gp[4] + 4), key = r(s.memory, s.gp[4] + 8);
    const auto k = policy % 16;
    Word selected = 0;
    if (ret == 0x1e3fc7) selected = k == 3 ? 0 : modes;
    else if (table == graph + 0x34 || table == parent + 0x34 || table == 0x34)
        selected = k == 5 || table == 0x34 ? 0 : modes;
    else if (table == modes + 4) selected = k == 6 ? 0 : categories;
    else if (table == categories + 4) selected = k == 7 ? 0 : variant;
    else throw std::logic_error("Unexpected variant table");
    if (k == 10 && key != 0x30000d9 && ret != 0x1e3fc7) selected = 0;
    w(s.memory, s.observe, 0x1e581e, s.gp[4] + 4, 4, selected);
    s.gp[0] = selected;
    finish_child(s, 12);
}
void run_126200(WorldState &s) {
    start_child(s, 0x126200, 0);
    if (policy % 16 == 8) w(s.memory, s.observe, 0x126200, variant + 0x24, 4, 1);
    if (policy % 16 == 9) w(s.memory, s.observe, 0x126200, graph + 0x4c, 4, 1);
    s.gp[0] ^= 0x10203;
    finish_child(s, 0);
}
void run_1e5c80(WorldState &s) {
    start_child(s, 0x1e5c80, 4);
    s.gp[0] = 0x11223344;
    finish_child(s, 4);
}

#include "update_variants.inc"

Word trace_target(Word pc, Word n) {
    if (pc == 0x1e4b70 && n < 4) {
        constexpr Word child[]{0x2a0100, 0x1e5c80, 0x1e5810, 0x126200};
        return child[n];
    }
    if (pc == 0x1e401c && n < 3) {
        constexpr Word child[]{0x1e5c80, 0x1e5810, 0x126200};
        return child[n];
    }
    return 0;
}

void prepare_transition(Case &c, Word pc, Word sp, Word key) {
    auto &m = c.memory;
    constexpr Word keys[]{0x101, 0x102, 0x103, 0x104, 0x105, 0x106, 0x107, 0x108};
    const Word args = pc == 0x1e3320 ? sp + 8 : sp + 20;
    for (Word i = 0; i < 8; ++i) m.put(args + i * 4, keys[i]);
    m.put(modes + 0x1c, key == 12 ? 0 : 2);
    m.put(modes + 0x20, source);
    m.put(source + 4, 0);
    m.put(source + 24, key == 13 ? 0 : keys[0]);
    m.put(source + 30, key == 14 ? 0 : keys[1], 1);
    m.put(source + 31, key == 15 ? 0 : keys[2], 1);
    m.put(source + 32, key == 11 ? 0 : 2);
    m.put(source + 36, target);
    m.put(target + 4, 0);
    m.put(target + 24, keys[3]);
    m.put(target + 28, key == 10 ? 0 : keys[4]);
    m.put(target + 34, key == 8 ? 0 : keys[5], 1);
    m.put(target + 35, key == 7 ? 0 : keys[6], 1);
    m.put(target + 32, key == 6 ? 0 : keys[7], 1);
    m.put(target + 36, 0x77770002);
    if (pc == 0x1e3320) {
        c.abi.gp[1] = modes;
        m.put(sp + 4, output);
    } else {
        c.abi.gp[0] = key == 5 ? absent : 0xabcdef;
        m.put(sp + 4, graph);
        m.put(sp + 8, output);
        m.put(sp + 12, 0x400);
        m.put(sp + 16, 0x501);
    }
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    Case c;
    const Word k = n % 16, sp = stack + n % 4 * 4;
    random_abi(rng, c, sp);
    c.policy = n;
    auto &m = c.memory;
    m.put(marker, 0);
    m.put(output, rng());
    m.put(sp, rng());
    if (pc == 0x1e3320 || pc == 0x1e4b70) {
        prepare_transition(c, pc, sp, k);
    } else {
        const auto frame = pc == 0x1e401c ? sp : sp - 0x3c;
        if (pc == 0x1e3f30) {
            // The existing overlay owner emits literal callbacks on its
            // own three early exits. All other cases reach the new search.
            const bool early = k == 3 || k == 4 || k == 6;
            c.census_child_range = {0x1e3f30, early ? 0x1e4a36u : 0x1e4016u};
        }
        for (Word i = 0; i < 16; ++i) m.put(frame + 4 * i, rng());
        m.put(frame + 0x40, graph);
        m.put(frame + 0x44, output);
        m.put(frame + 0x48, 0x400);
        m.put(frame + 0x4c, k == 6 && pc == 0x1e3f30 ? absent : 0x500);
        m.put(frame + 0x50, 0x600);
        m.put(frame + 0x54, 0);
        m.put(frame + 0x58, 0);
        m.put(frame + 0x5c, 0);
        m.put(modes + 4, 0x77770002);
        c.abi.gp[1] = 0x77770002;
    }
    const Word count = k == 1 || k == 10 ? 2 : k % 3 == 0 ? 0 : 1;
    m.put(graph + 0x4c, count);
    m.put(graph + 0x50, owner);
    m.put(graph + 0xb0, resources);
    m.put(owner + 4, k == 2 ? absent : 1);
    m.put(owner + 36, 2);
    m.put(0x4f0414, tags);
    m.put(tags + 24, parent);
    m.put(tags + 40, parent);
    m.put(parent + 0xb0, resources);
    m.put(variant + 0x24, k == 11 ? 0 : 2);
    m.put(variant + 0x28, indices);
    m.put(indices, 3);
    m.put(indices + 4, 1);
    m.put(resources + 76, k == 12 ? 0 : 1, 1);
    m.put(resources + 36, k == 1 ? 1 : 0, 1);
    if (n > 15 && n % 29 == 0) m.drop(graph);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    const bool reference = mode == "reference";
    if (reference) setenv("HALO2_REFERENCE_UPDATE_VARIANTS", "1", 1);
    set_mode(mode, "HALO2_VERIFY_UPDATE_VARIANTS");
    check(0x1e3320, original::run_1e3320, candidate::run_1e3320, cases, reference, fixture, trace_target, 16);
    check(0x1e401c, original::run_1e401c, candidate::run_1e401c, cases, reference, fixture, trace_target, 3);
    check(0x1e4b70, original::run_1e4b70, candidate::run_1e4b70, cases, reference, fixture, trace_target, 5);
    if (!reference)
        check(0x1e3f30, original::run_1e3f30, candidate::run_1e3f30, cases, false, fixture, trace_target, 2, true);
    return report(7, reference) ? 0 : 1;
}
