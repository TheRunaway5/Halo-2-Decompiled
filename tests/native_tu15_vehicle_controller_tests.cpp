// validate_native_vehicle_controller_tu15.py supplies the pinned reference
// owners, selectors and native dispatch expressions in a private test tree.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/vehicles/native_tu15_vehicle_controller.hpp"

namespace {
using namespace frame_misc_harness;
using namespace halo2::physics_vehicle_runtime_detail;
using Word = std::uint32_t;
struct Pair {
    Word entry;
    void (*original)(VehicleState &);
    void (*native)(VehicleState &);
};
#include "vehicle-map.inc"
constexpr Word stack = 0x60080000, output = 0x61000020, table = 0x62000000;
constexpr Word object = 0x63000000, definition = 0x64000000, game_time = 0x65000000;
constexpr Word handle = 0xe0150003, tag = 0xf4310009;
Word actual(Word p) { return selected(p, SourcePhysicsContactImage::TitleUpdate15); }

// Isolate the parent. Both the reference's direct calls and routed calls
// cross the same ABI boundary. Vary child outputs independently from inputs.
void child(VehicleState &s, Word target) {
    log_call(entry_hash(s, target));
    for (unsigned i = 0; i < s.fp.count; ++i) {
        const auto &value = s.fp.st(i);
        std::array<std::uint8_t, sizeof(long double)> bytes{};
        std::memcpy(bytes.data(), &value, bytes.size());
        for (unsigned j = 0; j < 10; ++j) log_call(bytes[j]);
    }
    const auto after = s.pop();
    log_call(after);
    if (target == actual(0xf5930)) {
        s.set(0, policy & 1u, 1);
    } else if (target == actual(0xd26c0)) {
        s.xmm[0] = _mm_set_ss(policy & 1u ? 1.f : -1.f);
    } else if (target == actual(0x208e70) || target == actual(0x208d80)) {
        s.gp[4] += 8;
        if (policy & 1u)
            w(s.memory, s.observe, target, s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[3])));
    } else if (target == actual(0x379338)) {
        s.fp.pop();
        if (policy & 1u) s.fp.st(0) = static_cast<long double>(int(policy % 7) - 3);
    } else if (target == actual(0xf02d0)) {
        s.gp[4] += 4;
    } else if (target == actual(0x326af0)) {
        s.gp[4] -= s.gp[0];
        s.gp[0] = after;
    } else {
        // Callee cleanup from the selected TU1.5 returns. Include the
        // payload bytes in the child log, even for arguments later reused.
        Word args = 0;
        for (Word p : {0xbaa80u, 0xbb050u, 0xbb0c0u, 0xf3310u, 0xf8210u,
                       0xb86c0u, 0xd7c60u, 0xe7e60u})
            if (target == actual(p)) args = 4;
        for (Word p : {0x1d5e90u, 0xf0b30u, 0xf7cb0u, 0x2095a0u, 0xf35c0u,
                       0xf39a0u, 0xf5e40u, 0x112e10u})
            if (target == actual(p)) args = 8;
        if (target == actual(0xf4650)) args = 12;
        if (target == actual(0xbb6e0)) args = 16;
        if (target == actual(0x2090a0)) args = 20;
        if (target == actual(0xd9180)) args = 24;
        for (Word offset = 0; offset < args; offset += 4)
            log_call(r(s.memory, s.gp[4] + offset, 4));
        s.gp[4] += args;
        if (target == actual(0xf2960)) s.set(0, policy % 29 == 1, 1);
        if (target == actual(0x115600)) s.set(0, policy % 3 != 2, 1);
        if (target == actual(0xcd7d0)) s.set(0, policy % 17 == 2, 1);
        if (target == actual(0x2095a0)) s.set(0, policy % 9 != 1, 1);
        if (target == actual(0xf11a0)) s.set(0, policy % 5 != 3, 1);
        if (target == actual(0x208ed0)) s.set(0, policy % 7 != 3, 1);
        if (target == actual(0xbb0c0)) {
            const float limit = float(int(policy % 8) - 4);
            w(s.memory, s.observe, target, s.gp[1] + 8, 4, u(limit));
        }
    }
}
void dispatch(VehicleState &s, Word target, Word, bool tail) {
    if (tail) throw std::runtime_error("Unexpected vehicle tail");
    child(s, target);
}
bool handoff_native_vehicle_flip(VehicleState &s) {
    log_call(entry_hash(s, 0xf24d8));
    if (!(policy & 1u)) return false;
    s.pop();
    s.set(0, 1, 1);
    return true;
}
void run_326af0(VehicleState &s) { child(s, actual(0x326af0)); }
void run_f0b30(VehicleState &s) { child(s, actual(0xf0b30)); }
void run_208d80(VehicleState &s) { child(s, actual(0x208d80)); }
void run_208e70(VehicleState &s) { child(s, actual(0x208e70)); }
void run_f02d0(VehicleState &s) { child(s, actual(0xf02d0)); }
void run_f06b0(VehicleState &s) { child(s, actual(0xf06b0)); }
void run_f5930(VehicleState &s) { child(s, actual(0xf5930)); }
void run_379338(VehicleState &s) { child(s, actual(0x379338)); }
static void reference_37933a(VehicleState &);
void run_37933a(VehicleState &s) { reference_37933a(s); }
#include "vehicle-bodies.inc"

void setup(Case &c, std::mt19937 &rng, Word entry, Word n) {
    random_abi(rng, c, stack);
    c.full_observation = true;
    c.policy = n;
    auto &m = c.memory;
    c.abi.gp[0] = handle;
    m.put(stack - 0x2000, 0);
    m.put(stack - 0x1000, 0);
    m.put(stack, rng());
    m.put(stack + 4, entry == 0xf02d0 ? output : handle);
    m.put(stack + 8, output);
    m.put(output, rng());
    if (entry == 0x379338 || entry == 0x37933a) {
        c.abi.x87_depth = 2 + rng() % 5;
        c.abi.x87[0] = static_cast<long double>(int(rng() % 201) - 100) / 7;
        c.abi.x87[1] = static_cast<long double>(int(rng() % 501) - 250) / 3;
        return;
    }
    const auto scalar = [&]() -> Word {
        return n % 11 ? u(float(int(rng() % 13) - 6) * .25f) : Word(rng());
    };
    const auto numeric64 = [&](Word symbol, double value) {
        const auto bits = std::bit_cast<std::uint64_t>(value);
        m.put(actual(symbol), Word(bits));
        m.put(actual(symbol) + 4, Word(bits >> 32));
    };
    m.put(actual(0x4e78d0), table);
    m.put(table + 0x44, table + 0x100);
    m.put(table + 0x108 + 12 * (handle & 0xffff), object);
    m.put(actual(0x4eb114), table + 0x500);
    m.put(table + 0x508 + 16 * (tag & 0xffff), definition);
    m.put(actual(0x518444), game_time);
    m.put(game_time + 4, n % 3 ? u(1.f / 30.f) : scalar());
    m.put(actual(0x46ed5c), scalar());
    m.put(actual(0x46ed60), scalar());
    m.put(actual(0x46ed74), scalar());
    m.put(actual(0x4653e8), u(-1.25f));
    m.put(actual(0x46524c), u(1.25f));
    m.put(actual(0x465030), u(1.f));
    m.put(actual(0x46503c), u(-1.f));
    m.put(actual(0x4650c4), n % 4 ? u(.017f) : scalar());
    numeric64(0x465130, 1.0);
    numeric64(0x465548, .75);
    for (const auto symbol : {0x46fc48u, 0x46fc4cu, 0x46fc58u}) {
        auto pos = table + 0x600u + (symbol & 255u) * 4;
        m.put(actual(symbol), pos);
        for (Word i = 0; i < 12; i += 4) m.put(pos + i, scalar());
    }
    for (Word i = 0; i <= 0x3f8; i += 4) m.put(object + i, scalar());
    for (Word i = 0; i <= 0x258; i += 4) m.put(definition + i, scalar());
    m.put(object, tag);
    m.put(object + 0x116, 0x40, 2);
    m.put(object + 0x148, rng());
    m.put(object + 0x348, rng());
    m.put(object + 0x350, n % 5, 1);
    m.put(object + 0x351, rng() % 37, 1);
    m.put(object + 0x38b, rng() % 2, 1);
    m.put(definition + 0x1f0, n % 2 ? 5 : 1, 2);
    m.put(definition + 0x1f2, n % 3, 2);
    m.put(definition + 0xbc, rng());
    m.put(definition + 0x1ec, rng());
    if (entry == 0xf06b0) {
        m.put(actual(0x46504c), u(.0001f));
        m.put(actual(0x46fc18), table + 0x680);
        m.put(table + 0x680, u(1.f));
        m.put(table + 0x684, u(0.f));
        m.put(actual(0x465540), scalar());
        m.put(actual(0x465478), u(-1.f));
        m.put(actual(0x4654b0), u(1.f));
        m.put(actual(0x46553c), scalar());
        m.put(actual(0x465420), scalar());
        if (n % 4 == 0) { m.put(object + 0x70, 0); m.put(object + 0x74, 0); }
        if (n % 4 == 1) { m.put(object + 0x150, 0); m.put(object + 0x154, 0); }
        if (n % 4 == 2)
            for (Word i = 0; i < 12; i += 4) m.put(object + 0x1b0 + i, 0);
        if (n == 0) {
            m.put(table + 0x680, 0);
            m.put(object + 0x150, 0);
            m.put(object + 0x154, 0);
        }
    }
    if (entry != 0xf1420) return;

    // Seven selected jump targets in table order at TU1.5 F2BFC. The
    // seventh slot is normally gated upstream. Vary the table to cover
    // the dispatch default and the sixth motion implementation as well.
    const Word targets[]{0xf25df, 0xf25f0, 0xf2649, 0xf2600, 0xf2610, 0xf2625, 0xf2635};
    for (Word i = 0; i < 7; ++i)
        m.put(actual(0xf1cdc) + i * 4, targets[(i + n / 128) % 7]);
    m.put(actual(0x526248), table + 0x800);
    m.put(table + 0x844, table + 0x900);
    m.put(actual(0x4edf18), table + 0xb00);
    m.put(table + 0xb0c, n % 5);
    m.put(actual(0x4e7918), definition + 0x400);
    m.put(actual(0x4e791c), definition + 0x800);
    m.put(definition + 0x944, definition + 0xa00);
    m.put(definition + 0xa5c, scalar());
    m.put(actual(0x465048), u(.5f));
    m.put(actual(0x46506c), scalar());
    numeric64(0x465ab8, .75);
    for (Word i : {0x41cu, 0x420u, 0x5c0u, 0x5c4u, 0x5c8u, 0x5ccu})
        m.put(definition + i, scalar());
    m.put(definition + 0x1f0, n % 13 == 1 ? 0xffffu : n % 7, 2);
    m.put(definition + 0x2ac, n % 17 == 3);
    m.put(definition + 0x2e8, n % 10 - 1);
    m.put(definition + 0x2f0, n % 5);
    m.put(definition + 0x2f4, definition + 0xc00);
    for (Word i = 0; i < 4; ++i) {
        m.put(definition + 0xc04 + i * 0x4c, i ? rng() : 0x10);
        m.put(definition + 0xc48 + i * 0x4c, i ? rng() : ~0u);
    }
    m.put(object + 0xc0, (rng() & 0x1500) | (n % 19 ? 0x40 : 0));
    m.put(object + 0x14, n % 23 ? ~0u : 4u);
    m.put(object + 0xb4, n % 11 ? 2u : ~0u);
    m.put(object + 0x10a, n % 7 == 0 ? 4 : 0, 1);
    m.put(object + 0x25c, n % 5 ? u(1.f) : scalar());
    m.put(object + 0x348, rng() & (n % 9 ? ~4u : ~0u));
    m.put(object + 0x10, n % 3 ? 4u : ~0u);
    m.put(table + 0x108 + 12 * 4, object + 0x900);
    m.put(object + 0x90c, ~0u);
    m.put(object + 0x9aa, (n / 5u) % 2u, 1);
    m.put(object + 0xa0a, n % 7 ? 0u : 0x80u, 1);
    m.put(object + 0x12a, 0x600, 2);
    m.put(object + 0x668, n % 8 == 1 ? ~0u : 4u);
    m.put(object + 0x600, n % 8 == 2 ? ~0u : 2u);
    m.put(object + 0x606, n % 8 == 3 ? 0xffffu : 1u, 2);
    m.put(object + 0x67c, n % 8 == 4 ? 0x400000cu : 0u);
    if (n == 7 || n == 14) {
        m.put(game_time + 4, u(.25f));
        m.put(object + 0x148, n == 7);
        m.put(object + 0x2c4, u(.5f));
        m.put(definition + 0x25c, u(4.f));
    }
}

unsigned exercise(Word count, Totals &totals) {
    std::mt19937 rng(0xf2340);
    std::set<Word> visited, committed;
    for (const auto &pair : calls) for (Word n = 0; n < count; ++n) {
        Case c;
        setup(c, rng, pair.entry, n);
        auto native = [&](VehicleState &s) { pair.native(s); return true; };
        const auto check = [&] {
            if (!compare<VehicleState>(n, c, native, pair.original, totals, false, {}, true)) {
                std::fprintf(stderr, "controller %x instruction=%x store=%x\n",
                             pair.entry, c.reject_instruction, c.reject_after_store_pc);
                throw std::runtime_error("Vehicle comparison failed");
            }
        };
        check();
        if (n < 1024) {
            auto memory = c.memory.clone();
            const auto result = execute<VehicleState>(memory, c, false, native, pair.original);
            if (!result.fault.empty()) {
                std::fprintf(stderr, "entry %x case %u at %x: %s\n", pair.entry, n, result.cursor, result.fault.c_str());
                throw std::runtime_error("Invalid vehicle fixture");
            }
            for (auto pc : result.instructions) if (visited.insert(pc).second) {
                c.reject_instruction = pc;
                check();
                c.reject_instruction = 0;
            }
            for (auto &store : result.stores) if (committed.insert(store.instruction).second) {
                c.reject_after_store_pc = store.instruction;
                check();
                c.reject_after_store_pc = 0;
            }
            if (!result.stores.empty() && n % 3 == 1) {
                c.memory.denied_write = result.stores[rng() % result.stores.size()].address;
                check();
                c.memory.denied_write.reset();
            }
        }
        c.full_observation = false;
        if (n % 17 == 2) c.activate_trace_at_store = 0xf0341;
        check();
    }
    for (auto pc : expected)
        if (!visited.count(pc)) std::fprintf(stderr, "unvisited controller site %x\n", pc);
    return visited.size();
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    Totals totals;
    const auto sites = exercise(std::stoul(argv[1]), totals);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"child_log_entries\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
