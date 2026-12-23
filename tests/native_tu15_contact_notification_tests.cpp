#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_contact_notifications.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, left_body = 0x62000ffeu, right_body = 0x63000000u;
constexpr Word contact = 0x64000ff0u, shared = 0x65000000u, packet = 0x66000fffu;
constexpr Word vtable = 0x67000000u, listener = 0x68000000u, row = 0x69000000u;
std::set<Word> covered;

void child(WorldState &s, Word target, Word args, Word clean, Word site = 0) {
    auto value = mix(entry_hash(s, target), site);
    for (Word i = 0; i <= args; i += 4) value = mix(value, r(s.memory, s.gp[4] + i));
    log_call(value);
    if (policy == ~0u) throw std::runtime_error("Stopped at original contact child");
    s.pop();
    s.gp[4] += clean;
    s.gp[0] = policy;
    s.gp[1] = ~target;
    s.gp[2] = ~policy;
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail dispatch");
    switch (site) {
        case 0x27e4f7:
        case 0x27e508:
            child(s, target, 0, 0, site);
            s.gp[0] = policy % 13 == (site == 0x27e4f7 ? 3 : 4) ? 6 : 1;
            return;
        case 0x2ef693:
        case 0x2ef6a0:
            child(s, target, 0, 0, site);
            s.gp[0] = (policy >> (site == 0x2ef693 ? 0 : 5)) & 31;
            return;
        case 0x2ef6bb: child(s, target, 16, 0, site); return;
        case 0x2f4900:
            child(s, target, 0, 0, site);
            s.gp[0] = policy % 12;
            return;
        case 0x2f4912: child(s, target, 12, 12, site); return;
        case 0x2e13d6:
            child(s, target, 8, 8, site);
            s.gp[0] = policy < 128 || policy % 13 ? row : 0;
            return;
    }
    if ((site != 0x31c371 && site != 0x31e970) || target != 0x12340560)
        throw std::logic_error("Unexpected contact listener");
    child(s, target, 4, 4, site);
    // A callback can remove itself or replace the list. Re-read its data.
    const Word offset = site == 0x31c371 ? 0x60 : 0xb4;
    const Word slot = s.gp[6] + offset;
    if (policy % 7 == 1) w(s.memory, s.observe, site, r(s.memory, slot) + 4 * s.gp[7], 4, 0);
    if (policy % 7 == 2) w(s.memory, s.observe, site, slot, 4, s.gp[6] + 0x480);
}
void run_1d2c70(WorldState &s) {
    const bool first = s.gp[1] == left_body;
    child(s, 0x1d7530, 0, 0);
    s.gp[0] = policy % 13 == (first ? 5 : 6) ? ~0u : 0x56780001;
}
void run_1dc1a0(WorldState &s) { child(s, 0x1e0a60, 12, 12); }
void run_2298b0(WorldState &s) { child(s, 0x22e1b0, 0, 0); }
void run_2e0a60(WorldState &s) { child(s, 0x2e4550, 8, 8); }
void run_305560(WorldState &s) { child(s, 0x309060, 12, 12); }
void run_322220(WorldState &s) { child(s, 0x325d90, 4, 4); }
void run_312f20(WorldState &s) { child(s, 0x316aa0, 8, 8); }

#include "observed.inc"

template<Word Site> Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 41 == 0 ? ~0u : n;
    c.on_observed_instruction = [](Word pc) { covered.insert(pc); };
    auto &m = c.memory;
    auto &g = c.abi.gp;
    const auto fill = [&](Word base, Word size) {
        for (Word i = 0; i < size; i += 4) m.put(base + i, rng());
    };
    fill(stack - 192, 288);
    fill(packet, 48);
    if constexpr (Site == 0x1d2cf0) {
        g[1] = contact;
        m.put(contact + 0x30, packet);
        m.put(contact + 0x34, n % 14 - 2);
        for (Word i = 0; i < 12; ++i) {
            m.put(packet + i * 8, n % 6 == i ? 0x2002 : rng());
            m.put(packet + i * 8 + 4, rng());
        }
        return n & 1 ? packet : contact;
    } else if constexpr (Site == 0x1d40b0) {
        c.abi.eflags = (c.abi.eflags & ~1024u) | ((n & 1) << 10);
        const Word count = 1 + rng() % 5, index = n % count;
        fill(packet - 80, 80 + 72 * count);
        m.put(top + 4, contact);
        m.put(top + 8, index);
        m.put(contact + 0x70, rng());
        m.put(contact + 0x88, packet);
        m.put(contact + 0x8c, count);
        m.put(packet + index * 72 + 8, n % 3 ? rng() : ~0u);
        m.put(0x52d68c, shared);
        m.put(shared + 0x44, rng());
        return n & 1 ? packet + (count - 1) * 72 + 4 : contact + 0x88;
    } else if constexpr (Site == 0x27e4a0) {
        m.put(top + 4, packet);
        m.put(top + 8, contact);
        m.put(packet + 24, n % 19 == 1 ? 0 : 1);
        m.put(contact + 24, n % 19 == 2 ? 0 : 1);
        m.put(packet + 32, n % 19 == 3 ? 0 : left_body);
        m.put(contact + 32, n % 19 == 4 ? 0 : right_body);
        for (Word p : {left_body, right_body}) {
            m.put(p + 64, n % 13 == (p == left_body ? 1 : 2), 1);
            m.put(p + 60, listener);
        }
        m.put(listener, vtable);
        m.put(vtable + 24, rng());
        m.put(0x52be5c, shared);
        m.put(shared + 0x44, row);
        m.put(row + 160 + 8, 0x98760001);
        m.put(0x4ecbd0, row + 512);
        m.put(row + 512 + 0x44, row + 256);
        m.put(row + 256 + 15, n % 2 ? 1 : rng(), 1);
        return n & 1 ? vtable + 24 : shared + 0x44;
    } else if constexpr (Site == 0x2ef680 || Site == 0x2f48a0 || Site == 0x2e13b0) {
        c.abi.fs_base = 0x61000004;
        m.put(c.abi.fs_base, rng());
        m.put(top + 4, left_body);
        m.put(top + 8, right_body);
        m.put(top + 12, contact);
        m.put(top + 16, rng());
        m.put(left_body, shared);
        m.put(right_body, listener);
        m.put(left_body + 8, rng());
        m.put(right_body + 8, rng());
        m.put(shared, vtable);
        m.put(listener, vtable);
        m.put(contact, row);
        m.put(vtable + 20, rng());
        if constexpr (Site == 0x2ef680) {
            const Word slot = row + 0x18c + 4 * (((n & 31) << 5) + ((n >> 5) & 31));
            m.put(slot, rng());
            return n & 1 ? slot : vtable + 20;
        }
        g[1] = row;
        m.put(0x48c938, shared);
        m.put(vtable + 16, rng());
        fill(row, 256);
        return n % 3 == 0 ? c.abi.fs_base : n % 3 == 1 ? vtable + 20 : right_body + 8;
    } else if constexpr (Site == 0x2297d0) {
        m.put(0x4ecbd0, left_body);
        m.put(0x52be5c, right_body);
        m.put(left_body + 0x44, shared);
        m.put(right_body + 0x44, row);
        for (Word i : {1, 2}) {
            m.put(row + i * 160 + 8, (rng() & 0xffff0000u) | i);
            m.put(row + i * 160 + 4, rng());
            m.put(shared + 12 * i + 3, (n & i) ? rng() : (rng() & 0xe0u), 1);
        }
        g[0] = n % 5 ? ((rng() & 0xffff0000u) | 1u) : ~0u;
        m.put(top + 4, n % 7 ? ((rng() & 0xffff0000u) | (n % 3 ? 2u : 1u)) : ~0u);
        return n & 1 ? row + 328 : shared + 15;
    } else if constexpr (Site == 0x208fb0) {
        fill(packet, 72);
        fill(row, 16);
        g[0] = packet;
        g[1] = n % 3 ? row : packet + 0x26;
        m.put(top + 28, n % 5 ? row : packet + 0x1a);
        m.put(top + 36, n % 2 ? (n % 3 ? row : packet + 56) : 0);
        return n & 1 ? row + 4 : packet + 56;
    } else if constexpr (Site == 0x31c520) {
        g[1] = packet;
        fill(row, 32);
        m.put(top + 8, n % 3 ? row : packet + 8);
        return n & 1 ? packet + 12 : row + 4;
    } else {
        const auto listeners = [&](Word body, Word offset) {
            m.put(body + offset, body + 0x400);
            m.put(body + offset + 4, rng() % 10 - 1);
            for (Word at : {body + 0x400, body + 0x480})
                for (Word i = 0; i < 8; ++i) m.put(at + i * 4, rng() & 1 ? listener : 0);
        };
        listeners(shared, 0xb4);
        listeners(left_body, 0x60);
        listeners(right_body, 0x60);
        m.put(listener, vtable);
        m.put(vtable + 4, 0x12340560);
        if constexpr (Site == 0x31f400) {
            g[1] = contact;
            m.put(contact + 8, shared);
            m.put(contact + 28, left_body);
            m.put(contact + 32, n % 3 ? right_body : left_body);
            m.put(contact + 0xa4, n & 1);
            m.put(shared + 0x12c, rng(), 1);
        } else {
            m.put(top + 4, Site == 0x31c350 ? left_body : shared);
            m.put(top + 8, packet);
        }
        return n % 3 == 0 ? vtable + 4 : n % 3 == 1 ? shared + 0xb8 : left_body + 0x60;
    }
}
} // namespace

int main(int argc,char **argv) {
    if(argc!=2)return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, run_31c350, update_31c350, setup<0x31c350>, 0x31c350);
        sites += exercise_observed(count, totals, selected, run_31e940, update_31e940, setup<0x31e940>, 0x31e940);
        sites += exercise_observed(count, totals, selected, run_31f400, update_31f400, setup<0x31f400>, 0x31f400);
        sites += exercise_observed(count, totals, selected, run_31c520, update_31c520, setup<0x31c520>, 0x31c520);
        sites += exercise_observed(count, totals, selected, run_2297d0, update_2297d0, setup<0x2297d0>, 0x2297d0);
        sites += exercise_observed(count, totals, selected, run_208fb0, update_208fb0, setup<0x208fb0>, 0x208fb0);
        sites += exercise_observed(count, totals, selected, run_2ef680, update_2ef680, setup<0x2ef680>, 0x2ef680);
        sites += exercise_observed(count, totals, selected, run_2f48a0, update_2f48a0, setup<0x2f48a0>, 0x2f48a0);
        sites += exercise_observed(count, totals, selected, run_2e13b0, update_2e13b0, setup<0x2e13b0>, 0x2e13b0);
        sites += exercise_observed(count, totals, selected, run_27e4a0, update_27e4a0, setup<0x27e4a0>, 0x27e4a0);
        sites += exercise_observed(count, totals, selected, run_1d2cf0, update_1d2cf0, setup<0x1d2cf0>, 0x1d2cf0);
        sites += exercise_observed(count, totals, selected, run_1d40b0, update_1d40b0, setup<0x1d40b0>, 0x1d40b0);
    }
    if (sites < covered.size()) return 2;
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, unsigned(covered.size()), (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
