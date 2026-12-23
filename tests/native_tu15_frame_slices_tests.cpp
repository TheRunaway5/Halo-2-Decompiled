#include "native_tu15_movement_differential.hpp"
#include "gameplay/units/native_tu15_biped_impulse_selection.hpp"
#include "gameplay/units/native_tu15_biped_impulse_mass.hpp"
#include "gameplay/weapons/native_tu15_projectile_motion_variance.hpp"
#include "rendering/models/native_tu15_bitmap_residency.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x20010c00, row = 0x10000020, table = 0x10001020, source = 0x10002000;
constexpr Word bank = 0x10003000, entries = 0x10004000, manager = 0x10005000;
constexpr Word cache = 0x10006000, stamps = 0x10007000, output = 0x10008000;
constexpr Word one = 0x3f800000, half = 0x3f000000, negative = 0xbf800000, nan = 0x7fc00001;

void service(WorldState& s, Word target) {
    const auto after = Word(r(s.memory, s.gp[4], 4));
    returns.insert(after);
    log_call(mix(entry_hash(s, target), after));
    if (after == reject_child) {
        s.gp[2] = 0xcafed00d;
        s.flags.minus(1, 2, 4);
        throw std::runtime_error("Interrupted callback");
    }
    switch (target) {
    case 0x1d9f10: s.gp[2] = s.gp[6]; break;
    case 0x148e20:
        s.xmm[5] = _mm_set1_ps(-1.f);
        s.gp[4] += 8;
        break;
    case 0x12f7c0:
        s.set(0, policy % 32 != 8, 1);
        break;
    case 0x12f470:
        s.gp[0] = 0x10203040;
        if (policy % 32 == 7) w(s.memory, s.observe, target, row + 0x70, 4, 0);
        break;
    default: throw std::logic_error("Unexpected frame service");
    }
    s.gp[4] += 4;
    s.flags.minus(policy & 3, 2, 4);
    if (after == trace_after && activate_trace) activate_trace();
}
void run_1d9f10(WorldState& s) { service(s, 0x1d9f10); }
void run_148e20(WorldState& s) { service(s, 0x148e20); }
void run_12f7c0(WorldState& s) { service(s, 0x12f7c0); }
void run_12f470(WorldState& s) { service(s, 0x12f470); }

#include "slices.inc"

Case fixture(Word entry, Word n) {
    Case c;
    std::mt19937 rng(n ^ entry);
    std::mt19937_64 values(n + entry);
    random_abi(rng, c, stack);
    c.policy = n;
    auto& memory = c.memory;
    auto& gp = c.abi.gp;
    const Word k = n % 32;
    const auto scalar = [&](Word usual) { return n >= 32 && rng() % 4 == 0 ? special_float(values) : usual; };
    memory.put(stack, 0x740122);
    gp[6] = row;
    memory.put(row, 0x22221111);
    switch (entry) {
    case 0x1cd966:
        gp[0] = (gp[0] & 0xffffff00) | (k % 3 == 1 ? 1 : k % 3 == 2 ? 0x80 : 0);
        break;
    case 0x1cd99a:
        if (k == 4) gp[6] = stack + 0x34 - 0x74;
        memory.put(gp[6] + 0x74, k == 1 ? 0xffffffff : k == 2 ? 0x80000000 : k);
        break;
    case 0x1cd8ae:
        gp[0] = 0x22220002;
        gp[2] = output;
        memory.put(output, 0x22220001);
        memory.put(0x4f0414, table);
        memory.put(table + 0x28, row);
        memory.put(table + 0x18, source);
        memory.put(row + 0x14, scalar(k == 1 ? 0 : k == 2 ? negative : k == 3 ? nan : one));
        memory.put(source + 0x14, scalar(k == 4 ? nan : half));
        memory.put(0x46a180, scalar(k == 10 ? one : 0));
        memory.put(stack + 0x144, k & 1);
        memory.put(stack + 0x148, k & 2);
        for (Word i = 0; i < 6; ++i) memory.put(stack + 0x18 + i * 4, scalar(one + i * 0x4000));
        break;
    case 0x10050b: case 0x100533:
        memory.put(stack + 0x14, row);
        memory.put(row + 0x38, scalar(k == 0 ? 0 : k == 1 ? negative : k == 2 ? nan : one));
        memory.put(row + 0x3c, scalar(k == 0 ? 0 : k == 1 ? negative : k == 2 ? nan : half));
        memory.put(0x4f3cd8, source);
        c.abi.xmm[5][0] = scalar(k == 4 ? nan : 0);
        break;
    case 0x1006af:
        memory.put(0x474d04, source);
        for (Word i = 0; i != 3; ++i) memory.put(source + 4 * i, Word(rng()));
        if (k & 1) gp[6] = source + 4;
        break;
    case 0x12f800:
        memory.put(0x474da1, k == 4 || k == 12, 1);
        memory.put(0x46a18c, half);
        memory.put(0x4f2d4c, half);
        gp[2] = k == 6 || k == 10 ? 4 : 0;
        c.abi.xmm[1][0] = scalar(k == 11 ? one : k == 13 ? 0x40400000 : k == 9 ? nan : half);
        memory.put(row + 0xf, k < 3 ? 0 : 2, 1);
        memory.put(row + 0x16, 2, 1);
        memory.put(row + 0x17, 0x97, 1);
        memory.put(0x4f2d4b, k >= 5 && k <= 8, 1);
        memory.put(row + 0x50, k == 1 || k == 6 ? 0 : output);
        memory.put(row + 0x70, k % 3 == 0 ? 29 : 31);
        memory.put(0x4f2d58, 30);
        memory.put(row + 0x58, scalar(k == 14 ? 0 : 0x41200000));
        memory.put(0x46a11c, 0x40000000);
        memory.put(0x46a0d0, one);
        memory.put(0x4f2d24, bank);
        memory.put(bank + 0x44, entries);
        memory.put(0x4f2d34, manager);
        memory.put(manager + 0x64, cache);
        memory.put(cache + 0x44, stamps);
        memory.put(manager + 0x38, 48);
        memory.put(stamps, 0);
        for (Word i = 0; i < 3; ++i) {
            memory.put(row + 0x28 + i * 4, k == 15 ? 0xffffffff : 0x20000 + i);
            memory.put(entries + 40 * i + 3, k == 16 ? 0 : 1, 1);
        }
        break;
    default: throw std::logic_error("Missing frame fixture");
    }
    return c;
}

using Slice = void(*)(WorldState&);
bool qualify(Word entry, Word count, Slice original, Slice typed) {
    std::set<Word> sites, resumed;
    Word compared{}, faults{}, direct{}, views{};
    const auto active = [&](WorldState& state) { typed(state); return true; };
    for (Word n = 0; n < count; ++n) {
        auto c = fixture(entry, n);
        const auto compare = [&](Storage kind, Word reject = 0, bool fault = false) {
            Bank left(c.memory), right(c.memory, kind);
            left.reject = right.reject = reject;
            auto a = execute(left, c, false, active, original);
            auto b = execute(right, c, true, active, original);
            if (!match(entry, n, a, left, b, right)) throw std::runtime_error("Frame slice mismatch");
            if (fault != !a.fault.empty()) throw std::runtime_error("Unexpected failure: " + a.fault);
            ++compared;
            faults += fault;
            direct += kind == Storage::pages && right.log.size() < left.log.size();
            views += right.views;
            return a;
        };
        returns.clear();
        const auto sample = compare(Storage::ordered);
        const auto children = returns;
        compare(Storage::pages);
        compare(Storage::view);
        if (n >= 32) continue;
        Bank log(c.memory);
        execute(log, c, false, active, original);
        for (Word i = 1; i <= log.log.size(); ++i) compare(Storage::ordered, i, true);
        std::set<Word> written;
        for (const auto& store : sample.stores) written.insert(store.instruction);
        for (Word pc : written) {
            c.reject_after_store_pc = pc;
            compare(Storage::view, 0, true);
        }
        c.reject_after_store_pc = 0;
        for (Word pc : children) {
            reject_child = pc;
            compare(Storage::pages, 0, true);
            reject_child = 0;
            if (entry == 0x1cd966 || !resumed.insert(pc).second) continue;
            for (Word policy_change = 0; policy_change != 3; ++policy_change) {
                Bank left(c.memory), right(c.memory);
                auto a = switch_trace(left, c, original, active, false, pc, policy_change);
                auto b = switch_trace(right, c, original, active, true, pc, policy_change);
                if (!match(entry, n, a, left, b, right) || a.instructions.empty() || a.instructions.front() != pc)
                    throw std::runtime_error("Unmatched instruction after child");
                ++compared;
            }
        }
        c.full_observation = true;
        const auto observed = compare(Storage::ordered);
        for (Word pc : observed.instructions) {
            if (!sites.insert(pc).second) continue;
            c.reject_instruction = pc;
            compare(Storage::ordered, 0, true);
        }
    }
    std::printf("{\"entry\":\"%x\",\"compared\":%u,\"faults\":%u,\"sites\":%zu,\"direct\":%u,"
                "\"view_reads\":%u,\"resumed\":[", entry, compared, faults, sites.size(), direct, views);
    bool comma = false;
    for (Word pc : resumed) {
        std::printf("%s\"%x\"", comma ? "," : "", pc);
        comma = true;
    }
    std::puts("]}");
    return true;
}
bool run(Word entry, Word count) {
    switch (entry) {
#include "slice_cases.inc"
    }
    return false;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    for (Word entry : {
#include "slice_entries.inc"
    }) if (!run(entry, Word(std::stoul(argv[1])))) return 1;
}
