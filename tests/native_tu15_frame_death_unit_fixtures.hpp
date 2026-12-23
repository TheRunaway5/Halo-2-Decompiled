#pragma once

// Fixture addresses are distinct from the constraint fixtures. Keep the
// rows in contiguous pages to vary page-backed and ordered access.
constexpr Word unit_id = 0x12340001, item_id = 0xf1020002, player_id = 0x43210003;
constexpr Word empty = 0xffffffff, object_pool = 0x10101040, object_rows = object_pool + 0x200;
constexpr Word unit_addr = 0x10102040, item_addr = unit_addr + 0x500;
constexpr Word player_pool = 0x10103040, players = player_pool + 0x100, player = players + 0x21c * 3;
constexpr Word node_pool = 0x10104040, nodes = node_pool + 0x100, node = nodes + 0x110;
constexpr Word tag_table = 0x10105000, tag_addr = tag_table + 0x100, clock_addr = tag_table + 0x320;
constexpr Word rules = tag_table + 0x400, action_table = tag_table + 0x500;
constexpr Word first_person = 0x11002000, inventory = 0x10106000, game_data = inventory + 0x400;

void unit_child(WorldState& s, Word after, Word target, Word k) {
    auto& g = s.gp;
    const auto put = [&](Word address, Word value, Word size = 4) {
        w(s.memory, s.observe, target, address, size, value);
    };
    Word cleanup{}, value = 0x24700000 + k;
    switch (after) {
    case 0xccda6: value = k == 17 ? 0x23400 : 0x23401; break;
    case 0xccf8f:
        cleanup = 8;
        if (k == 7) put(unit_addr + 0x13c, empty);
        break;
    case 0xccfe1:
        cleanup = 8;
        if (k == 5) put(unit_addr + 0x13c, player_id);
        break;
    case 0xcd00d: case 0xcd057: case 0xcd1d4: case 0xc2528: case 0xd0e9e:
    case 0xd10d8: case 0xd10e9: case 0xd114c: case 0xd1157: case 0xeaa34:
        cleanup = 4;
        if (after == 0xd10d8) value = k == 4 ? empty : item_id;
        if (after == 0xd114c && k == 13) g[7] = 2;
        if (after == 0xd114c && k == 14) g[7] = 3;
        if (after == 0xd0e9e && k == 6) put(unit_addr + 0x216, 1, 1);
        if (after == 0xcd00d && k == 3) put(unit_addr + 0x13c, empty);
        if (after == 0xc2528 && k == 7) put(g[4] + 32, 0x988);
        break;
    case 0xcd012: case 0xcd024: case 0xcd08a: case 0xcd0c0:
    case 0xcd178: case 0xcd185: case 0xcd18c: case 0xcd1bc: case 0xcd221:
    case 0xcd2c5: case 0xcd3cd: case 0xd10f0: case 0xd1143:
    case 0xeaa07: case 0xeaa3b: case 0xeaa55:
        if (after == 0xcd08a && k == 11) put(unit_addr + 0x342, 0x370, 2);
        break;
    case 0xcd108: case 0xd1210: case 0xd10d0: case 0x16b7fa:
        cleanup = 12;
        if (after == 0xd1210 && k == 12) put(unit_addr + 0x212, 0x0203, 2);
        if (after == 0xd10d0) put(g[6], k);
        break;
    case 0xcd229: case 0xcd28e: case 0xcd2cd: case 0xcd332: case 0xcd359:
    case 0xcd38c: case 0xcd3bf: case 0xd117c: case 0xd339f: case 0xeaa0f:
    case 0x16b790: case 0x16b80b:
        cleanup = 8;
        if (after == 0xcd359 && k == 6) put(unit_addr + 0x346, 0x460, 2);
        if (after == 0xcd229 && k == 4) put(unit_addr + 0x13c, empty);
        if (after == 0xcd2cd && k == 9) put(player + 0x28, 0xffff, 2);
        break;
    case 0xc2390:
        value = k == 2 ? empty : 0x23010001;
        break;
    case 0xc4ca8:
        put(g[7], k % 3 ? k : 0);
        break;
    case 0xc4cde:
        cleanup = 4;
        value = k % 3 == 1 ? 0 : 0x1701;
        break;
    case 0xc4cf6: case 0xd0eda:
        cleanup = 16;
        if (after == 0xc4cf6) put(r(s.memory, g[4] + 12, 4), 0x81818282);
        value = k ^ 0xff;
        break;
    case 0xd0e78: value = k == 7 ? 1 : 0; break;
    case 0xd0e83: value = k == 8 ? 1 : 0; break;
    case 0x16b741: value = k == 12 ? empty : 0x53; break;
    default:
        std::fprintf(stderr, "Unexpected unit return %x\n", after);
        throw std::runtime_error("Unexpected unit callback");
    }
    g[4] += 4 + cleanup;
    g[0] = value;
    g[1] = 0x12340000 | k;
    if (after != 0xc2390) g[2] = 0x56780000 | k;
    s.flags.minus(k, 10, 4);
    s.xmm[0] = _mm_castsi128_ps(_mm_set_epi32(0x78ab, 0xabcd, 0x4567, 0xbeef));
}

void unit_case(Case& c, Word entry, Word frame, unsigned n) {
    auto& m = c.memory;
    auto& g = c.abi.gp;
    Word k = n % 24;
    std::mt19937_64 rng(n + entry);
    const auto scalar = [&](Word normal) {
        return n < 24 || rng() % 5 ? normal : special_float(rng);
    };
    g[0] = unit_id;
    g[3] = unit_id;
    m.put(frame + 4, unit_id);
    m.put(frame + 8, 0xaabb0001);
    m.put(frame + 12, 0x12340001);
    m.put(frame + 16, 0xaabbffaa);
    m.put(frame + 20, 0x09ab00ff);
    m.put(frame + 24, 0xaa5985ae);
    m.put(0x4ecbd0, object_pool);
    m.put(object_pool + 0x24, 12);
    m.put(object_pool + 0x38, 8);
    m.put(object_pool + 0x44, object_rows);
    m.put(object_rows + 12, 0x1234);
    m.put(object_rows + 20, unit_addr);
    m.put(object_rows + 24, k == 15 ? 0 : 0xf102);
    m.put(object_rows + 27, k == 14 ? 2 : 0, 1);
    m.put(object_rows + 32, item_addr);
    m.put(0x4f0414, tag_table);
    m.put(tag_table + 24, tag_addr);
    m.put(tag_addr + 0x38, k == 7 ? empty : 0);
    m.put(tag_addr + 0xb0, scalar(k == 3 ? 0x7f800001 : k & 2 ? neg : one));
    m.put(0x51df54, clock_addr);
    m.put(clock_addr + 2, k & 2 ? 0x8001 : 30, 2);
    m.put(clock_addr + 4, scalar(0x3d088889));
    m.put(clock_addr + 8, k == 19 ? 0xf2000001 : 100);
    m.put(0x46a0d0, one);
    m.put(0x46a0e8, 0);
    m.put(0x46a12c, 0x3f000000);
    m.put(0x46a130, 0x3e800000);
    m.put(0x46a120, 0x40000000);
    m.put(0x4f3218, rules);
    m.put(rules + 8, k == 5 ? 3 : 2);
    m.put(rules + 12, k == 3 ? 4 : 0, 1);
    m.put(0x4f54f4, player_pool);
    m.put(player_pool + 0x24, 0x21c);
    m.put(player_pool + 0x38, 8);
    m.put(player_pool + 0x44, players);
    m.put(player, k == 8 ? 0 : 0x4321);
    m.put(player + 0x28, k == 9 ? 0xffff : 1, 2);
    m.put(player + 0x2c, k == 10 ? empty : item_id);
    m.put(unit_addr + 0x10, k + 1);
    m.put(unit_addr + 0xd4, k == 3 ? empty : item_id);
    m.put(unit_addr + 0x134, Word(rng()));
    m.put(unit_addr + 0x136, k & 1, 1);
    m.put(unit_addr + 0x212, k == 1 ? 0xffff : k == 2 ? 0xff00 : 0x0100, 2);
    m.put(unit_addr + 0x216, k & 1 ? 0x0101 : 0xff01, 2);
    for (Word i = 0; i < 4; ++i)
        m.put(unit_addr + 0x218 + 4 * i, k == 21 ? empty : item_id);
    m.put(item_addr, 1);
    m.put(item_addr + 0x184, scalar(k == 4 ? one : k == 3 ? 0x7fc001ba : 0));
    c.abi.xmm[0][0] = n < 24 ? (k == 6 ? 0x7f800001 : 0x3e800000) : scalar(0x3f000000);
    switch (entry) {
    case 0xd2ad0:
        g[1] = k == 1 ? unit_addr + 12 : k == 2 ? 0x10102ffd : output;
        if (k == 2) m.put(g[1], k);
        g[2] = unit_id;
        break;
    case 0xd3340: break;
    case 0xdcfa0:
        g[0] = unit_addr;
        g[6] = k == 2 ? inventory + 8 : output;
        g[7] = k == 5 ? empty : 4;
        m.put(frame + 4, parameters);
        m.put(parameters + 0x3c, 0x85);
        m.put(unit_addr + 0xe0, k == 3 ? empty : k == 4 ? 0 : k == 1 ? 35 : 6);
        m.put(unit_addr + 0xe4, inventory);
        for (Word i = 0; i < 35; ++i) m.put(inventory + 8 + i * 20, i & 1 ? 0x85 : 6);
        break;
    case 0xd0e10:
        m.put(frame + 4, 0x23550001);
        m.put(frame + 8, k & 1);
        m.put(frame + 12, k == 0 ? 0 : 1);
        break;
    case 0xd1020:
        m.put(0x4ecc1c, game_data);
        m.put(game_data + 0x100, k == 1 ? 0 : 2);
        m.put(game_data + 0x104, k == 2 ? 0 : inventory);
        m.put(inventory + 32, 0x383831);
        m.put(inventory + 0x2c + 32, 0x54432);
        m.put(unit_addr + 0x23e, k == 2 ? 0 : k == 8 ? 0x80 : k == 7 ? 0 : 2, 1);
        m.put(unit_addr + 0x23f, k == 2 ? 0 : 1, 1);
        break;
    case 0xd11d0: break;
    case 0xea9b0:
        g[0] = 0xdead1100 | (k & 1 ? 0 : k);
        break;
    case 0x16b736: {
        constexpr Word actions[]{1, 10, 11, 12, 13, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, empty};
        g[3] = actions[k % std::size(actions)];
        m.put(0x4f6498, first_person);
        const Word view = k == 2 || k == 3 ? empty : k % 4, hand = k % 2;
        m.put(frame + 4, view);
        m.put(frame + 8, k == 2 ? empty : item_id);
        m.put(frame + 12, hand);
        Word state = first_person + 12 + view * 0x20cc + hand * 0x1010;
        m.put(state + 0xe8, scalar(0x3f000000));
        m.put(state + 0x1008, k == 9 ? empty : item_id);
        m.put(state + 0x100c, k & 1 ? 0x53 : 0x54, 2);
        break;
    }
    case 0xc2380: case 0xc4c80:
        m.put(0x4ecbdc, node_pool);
        m.put(0x4ecbd8, k ? k : 0);
        m.put(node_pool + 0x44, nodes);
        m.put(0x474ce8, first);
        g[7] = second;
        if (entry == 0xc2380) {
            g[3] = k == 5 ? node + 0x80 : first;
            m.put(frame + 4, 0x54320001);
            m.put(frame + 8, k & 1 ? empty : unit_id);
            m.put(frame + 12, 0x560073);
            m.put(frame + 16, parameters);
        }
        for (Word i = 0; i < 3; ++i) {
            m.put(first + 4 * i, scalar(one));
            m.put(second + 4 * i, i ? 0x3f800001 : neg);
            m.put(node + 0x18 + 4 * i, Word(rng()));
            m.put(parameters + 4 * i, scalar(0x40000000));
        }
        break;
    case 0xccbe0:
        m.put(frame + 4, k & 1 ? 9 : 5);
        m.put(frame + 8, k == 18 ? 0 : 1);
        m.put(frame + 12, k == 9 || k == 14 || k == 15 ? empty : k == 13 ? 0x23490003 : player_id);
        m.put(frame + 16, k == 16 ? empty : 1);
        m.put(frame + 20, k == 20 ? empty : item_id);
        m.put(frame + 24, k);
        for (Word i = 0; i != 4; ++i) {
            const Word record = unit_addr + 0x2f0 + i * 16;
            m.put(record, k == i ? empty : i == 1 ? 0xffeef00d : 20 - i);
            m.put(record + 4, scalar(k % 4 == i ? 0x40000000 : k == 6 ? 0x7f800000 : one));
            m.put(record + 8, k == 23 || (k == 21 && i == 2) ? item_id : empty);
            m.put(record + 12, k == 22 && i == 1 ? player_id : empty);
        }
        for (Word unit : {unit_addr, item_addr}) {
            m.put(unit + 0x248, k == 7 ? unit_id : empty);
            m.put(unit + 0x24c, k == 6 ? unit_id : empty);
            m.put(unit + 0x10a, k == 5 ? 4 : 0, 1);
            m.put(unit + 0x2ec, k == 0 ? empty : k == 2 ? 1 : 99);
            m.put(unit + 0x2ea, k == 11 ? 0xffff : k, 2);
            m.put(unit + 0x13c, k & 1 ? player_id : empty);
        }
        m.put(0x5020a8, rules);
        m.put(rules + 1, k == 4 ? 0 : 1, 1);
        break;
    case 0xccf40:
        m.put(0x52be64, inventory);
        m.put(0x5020c8, node_pool);
        m.put(node_pool + 0x44, nodes);
        m.put(nodes + 0x888 + 0x30, 0x81f0, 2);
        m.put(unit_addr + 0xaa, k == 1 ? 2 : 0, 1);
        m.put(unit_addr + 0x13c, k == 2 || k == 5 ? empty : player_id);
        m.put(unit_addr + 0x130, k == 6 ? empty : 0x372);
        m.put(unit_addr + 0x12c, k == 3 ? empty : 0x12340001);
        m.put(unit_addr + 0x342, 0x350, 2);
        m.put(unit_addr + 0x346, 0x430, 2);
        m.put(unit_addr + 0x350 + 12, k == 2 ? 0xffff : k, 2);
        m.put(unit_addr + 0x370 + 12, 12, 2);
        m.put(unit_addr + 0x434, empty);
        m.put(unit_addr + 0x464, empty);
        m.put(unit_addr + 0x14, k == 5 ? empty : item_id);
        m.put(unit_addr + 0x1fc, k == 2 ? 0xffff : 1, 2);
        m.put(unit_addr + 0x238, k == 6 ? empty : item_id);
        m.put(unit_addr + 0x1f5, k & 1, 1);
        m.put(frame + 20, k == 3 || k == 7 ? 0 : 0x45670001);
        m.put(0x473d74, action_table);
        m.put(0x473d4c, action_table + 4);
        m.put(action_table, 0x707101);
        m.put(action_table + 4, 0x707202);
        for (Word i = 0; i != 3; ++i) {
            constexpr Word globals[]{0x473d90, 0x473d94, 0x473d80};
            m.put(globals[i], action_table + 16 + 16 * i);
            m.put(action_table + 28 + 16 * i, k == i ? 0 : 0x707300 + i);
        }
        break;
    default: throw std::logic_error("Missing unit callback fixture");
    }
}
