#include "native_tu15_observed_frame_cases.hpp"
#include "physics/vehicles/native_tu15_vehicle_component_updates.hpp"

namespace {
using namespace frame_misc_harness;
using halo2::physics_vehicle_runtime_detail::VehicleState;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100, tables = 0x62000000, headers = 0x63000000;
constexpr Word body = 0x64000200, slots = 0x65000000, data = 0x66000000;
constexpr Word vectors = 0x67000ff8, state = 0x68000ff0, datum = 0x19750001;
std::set<Word> covered;

// Leave the real three-level native chains intact. Log the complete
// external ABI and stacked arguments at each of the remaining owners.
void child(VehicleState& s, Word target, Word bytes, Word site = 0) {
    auto hash = mix(entry_hash(s, target), site);
    for (Word i = 0; i <= bytes; i += 4) hash = mix(hash, r(s.memory, s.gp[4] + i));
    log_call(hash);
    if (policy == ~0u) throw std::runtime_error("Component child fault");
    s.gp[0] = target == 0xbcfb0 ? datum + 1 : policy;
    s.gp[1] ^= policy;
    s.gp[2] = ~policy;
    s.gp[4] += bytes + 4;
}
void run_b8630(VehicleState& s) { child(s, 0xb9770, 4); }
void run_1c8430(VehicleState& s) { child(s, 0x1cd6a0, 8); }
void run_b8250(VehicleState& s) { child(s, 0xb9390, 0); }
void run_bbe70(VehicleState& s) { child(s, 0xbcfb0, 0); }
void run_bd6a0(VehicleState& s) { child(s, 0xbe7e0, 4); }
void dispatch(VehicleState& s, Word target, Word site, bool tail) {
    if (tail || (target != 0x1d9f10 && target != 0xb7e50))
        throw std::logic_error("Unexpected vehicle child");
    child(s, target, target == 0x1d9f10 ? 0 : 8, site);
}

#include "observed.inc"

template<Word Site> Word setup(Case& c, std::mt19937& rng, Word n) {
    const Word sp = stack + (n & 15u);
    random_abi(rng, c, sp);
    c.full_observation = true;
    c.policy = n >= 128 && n % 17 == 3 ? ~0u : n;
    c.on_observed_instruction = [](Word pc) { covered.insert(pc); };
    auto& g = c.abi.gp;
    auto& m = c.memory;
    const auto fill = [&](Word base, Word size) {
        for (Word i = 0; i < size; i += 4) m.put(base + i, rng());
    };
    fill(stack - 128, 192);
    Word missing = sp;
    constexpr Word scalars[]{0, 0x80000000, 1, 0x7f800001, 0x7fc00040, 0x7f800000,
                             0xff800000, 0x3e800000, 0x3f800000, 0x80800000, 0x7f7fffff};
    const auto scalar = [&]() -> Word {return n % 5 ? scalars[rng() % std::size(scalars)] : Word(rng());};
    if constexpr (Site == 0xf1d00) {
        g[0] = n % 2 ? state - 0xbc0 : sp - 0xbc0;
        for (Word i = 0; i < 16; ++i) m.put(g[0] + 0xbc0 + 0xd8 * i, rng());
        missing = g[0] + 0xbc0 + 0xd8 * (n % 16);
    } else if constexpr (Site == 0x208ed0) {
        g[2] = body;
        g[1] = vectors + 4 * (n % 7);
        m.put(body + 0x4c, n % 8 ? 1 : 0);
        m.put(body + 0x50, vectors - 0x48);
        m.put(vectors - 12, n % 3 ? 1 : 0);
        fill(vectors, 64);
        missing = n & 1 ? body : vectors + 8;
    } else {
        g[0] = datum;
        m.put(0x4ecbd0, tables);
        m.put(tables + 0x44, headers);
        m.put(headers + 12 + 8, body);
        if constexpr (Site == 0xf2960 || Site == 0xf11a0) {
            m.put(body, 0xf0330003);
            m.put(0x4f0414, slots);
            m.put(slots + 3 * 16 + 8, data);
            m.put(body + 0x10a, n % 4 ? 4 : 0, 1);
            m.put(data + 0x1f0, n % 3 + 3, 2);
            m.put(data + 0x218, n % 2, 2);
            m.put(data + 0x1ec, n < 64 ? n : rng());
            m.put(body + 0x38b, n % 3 ? 0xff : rng(), 1);
            for (const auto offset : {0x354, 0x35c, 0x25c, 0x260, 0x358})
                m.put(body + offset, n % 3 ? scalar() : 0);
            missing = n % 2 ? data : slots;
        } else if constexpr (Site == 0x115600 || Site == 0x1105e0 || Site == 0xe7e30) {
            const Word row = n & 1 ? body - 0x100 : body + 0x210;
            m.put(body + 0x12a, row - body, 2);
            if (n % 43 == 19) {
                m.put(headers + 20, 0x80);
                m.put(0x80 + 0x12a, 0xff80, 2);
            }
            if constexpr (Site == 0xe7e30) g[0] = row;
            if constexpr (Site == 0x1105e0) g[1] = row;
            m.put(row + 0x6c, n % 9 == 2, 1);
            m.put(row + 0x68, n % 11 == 0 ? ~0u : datum);
            for (Word offset : {0u, 0x40u}) {
                m.put(row + offset, n % (offset ? 3 : 7) == 1 ? ~0u : datum);
                m.put(row + offset + 6, n % (offset ? 5 : 13) == 2 ? 0xffff : 2, 2);
                m.put(row + offset + 0x12, n % 2, 1);
                m.put(row + offset + 0x11, n % 4 == 1 ? 0 : 9, 1);
            }
            missing = row;
        } else {
            const Word types[]{0, 1, 2, 3, 4, 5, 7, 11, 12, 17, 32, 255};
            m.put(headers + 14, ((n & 1) ? 0x80 : 0) | ((n >> 1) & 1), 1);
            m.put(headers + 15, types[n % std::size(types)], 1);
            m.put(headers + 26, n % 3 == 1, 1);
            m.put(body + 0xc0, n % 5 ? 0x40 : 0, 1);
            m.put(body + 0xc1, rng(), 1);
            m.put(body + 0xb4, n % 11 ? datum : ~0u);
            m.put(body + 0xd4, n % 7 ? datum : ~0u);
            m.put(0x52be5c, tables + 0x100);
            m.put(tables + 0x144, slots);
            m.put(sp + 4, datum);
            g[2] = n % 4 < 2 ? 0 : 1;
            if constexpr (Site == 0xb86c0) {
                g[6] = datum;
                m.put(0x46a0ec, n % 7 ? 0x38d1b717 : scalar());
                g[0] = n % 4 ? vectors + 16 : 0;
                m.put(sp + 4, n % 5 ? vectors : 0);
                for (Word i = 0; i < 8; ++i) m.put(vectors + i * 4, n % 3 ? scalar() : 0);
            }
            missing = n & 1 ? headers : tables;
        }
    }
    return n % 3 ? missing : sp;
}
} // namespace

int main(int argc,char **argv) {
    if(argc!=2)return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    sites += exercise_observed(count, totals, false, run_115600, update_115600, setup<0x115600>, 0x115600);
    sites += exercise_observed(count, totals, false, run_bc910, update_bc910, setup<0xbc910>, 0xbc910);
    sites += exercise_observed(count, totals, false, run_f2960, update_f2960, setup<0xf2960>, 0xf2960);
    sites += exercise_observed(count, totals, false, run_baa80, update_baa80, setup<0xbaa80>, 0xbaa80);
    sites += exercise_observed(count, totals, false, run_b86c0, update_b86c0, setup<0xb86c0>, 0xb86c0);
    sites += exercise_observed(count, totals, false, run_f1d00, update_f1d00, setup<0xf1d00>, 0xf1d00);
    sites += exercise_observed(count, totals, false, run_f11a0, update_f11a0, setup<0xf11a0>, 0xf11a0);
    sites += exercise_observed(count, totals, false, run_1105e0, update_1105e0, setup<0x1105e0>, 0x1105e0);
    sites += exercise_observed(count, totals, false, run_e7e30, update_e7e30, setup<0xe7e30>, 0xe7e30);
    sites += exercise_observed(count, totals, false, run_208ed0, update_208ed0, setup<0x208ed0>, 0x208ed0);
    if (sites < covered.size()) return 2;
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, unsigned(covered.size()), (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
