// validate_native_vehicle_motion_tu15.py supplies the pinned reference
// owners, selectors and native dispatch expressions in a private test tree.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/vehicles/native_tu15_vehicle_motion.hpp"

namespace {
using namespace frame_misc_harness;
using namespace halo2::physics_vehicle_motion_detail;
using Word = std::uint32_t;
struct Pair {
    Word entry;
    void (*original)(MotionState &);
    void (*native)(MotionState &);
};
#include "motion-map.inc"
constexpr Word stack = 0x60080000, output = 0x61000020, table = 0x62000000;
constexpr Word object = 0x63000000, definition = 0x64000000, game_time = 0x65000000;
constexpr Word handle = 0xe0150003, tag = 0xf4310009;
Word actual(Word p) { return selected(p, SourcePhysicsContactImage::TitleUpdate15); }

// Isolate the parent. Both the reference's direct calls and routed calls
// cross the same ABI boundary. Vary child outputs independently from inputs.
void child(MotionState &s, Word target) {
    log_call(entry_hash(s, target));
    for (unsigned i = 0; i < s.fp.count; ++i) {
        const auto &value = s.fp.st(i);
        std::array<std::uint8_t, sizeof(long double)> bytes{};
        std::memcpy(bytes.data(), &value, bytes.size());
        for (unsigned j = 0; j < 10; ++j) log_call(bytes[j]);
    }
    const auto after = s.pop();
    log_call(after);
    // Cleanup sizes come from the TU1.5 child returns. Simulate only
    // interfaces here. Live tests use the actual children.
    Word args = 0;
    for (Word p : {0xbb0c0u, 0xf2d80u, 0x1441d0u, 0xa8380u})
        if (target == actual(p)) args = 4;
    if (target == actual(0xf2f90)) args = 12;
    if (target == actual(0x2090a0)) args = 20;
    for (Word offset = 0; offset < args; offset += 4)
        log_call(r(s.memory, s.gp[4] + offset, 4));
    if (target == actual(0xbb0c0)) {
        const auto angular = r(s.memory, s.gp[4], 4);
        for (Word axis = 0; axis < 3; ++axis) {
            const float component = float(int((policy + axis) % 9) - 4);
            w(s.memory, s.observe, target, angular + 4 * axis, 4, u(-component));
            w(s.memory, s.observe, target, s.gp[1] + 4 * axis, 4, u(component));
        }
    }
    s.gp[4] += args;
    if (target == actual(0x37a15a)) {
        s.fp.pop();
        s.fp.st(0) = static_cast<long double>(int(policy % 7) - 3);
    }
    if (target == actual(0x30bd0) || target == actual(0xd26c0) ||
        target == actual(0xf2b30) || target == actual(0xf7440))
        s.xmm[0] = _mm_set_ss(float(int(policy % 11) - 5) / 4.f);
    if (policy % 5) {
        s.gp[0] = after ^ 0xfedc0012u;
        s.gp[1] += policy;
        s.gp[2] -= policy;
    }
}
void dispatch(MotionState &s, Word target, Word, bool tail) {
    if (tail) throw std::runtime_error("Unexpected motion tail");
    child(s, target);
}
void run_2b3e0(MotionState &s) { child(s, actual(0x2b3e0)); }
void run_30bd0(MotionState &s) { child(s, actual(0x30bd0)); }
void run_a8380(MotionState &s) { child(s, actual(0xa8380)); }
void run_f2b30(MotionState &s) { child(s, actual(0xf2b30)); }
void run_f2d80(MotionState &s) { child(s, actual(0xf2d80)); }
void run_f2f90(MotionState &s) { child(s, actual(0xf2f90)); }
void run_f32c0(MotionState &s) { child(s, actual(0xf32c0)); }
void run_f7230(MotionState &s) { child(s, actual(0xf7230)); }
void run_f7440(MotionState &s) { child(s, actual(0xf7440)); }
void run_f7520(MotionState &s) { child(s, actual(0xf7520)); }
void run_143580(MotionState &s) { child(s, actual(0x143580)); }
void run_1441d0(MotionState &s) { child(s, actual(0x1441d0)); }
void run_2090a0(MotionState &s) { child(s, actual(0x2090a0)); }
#include "motion-bodies.inc"

void setup(Case &c, std::mt19937 &rng, Word entry, Word n) {
    random_abi(rng, c, stack);
    c.abi.x87_depth %= 4;
    c.full_observation = true;
    c.policy = n;
    auto &m = c.memory;
    m.put(stack - 0x1000, 0);
    m.put(stack, rng());
    m.put(stack + 4, handle);
    m.put(stack + 8, output);
    m.put(stack + 12, u(float(int(n % 21) - 10) / 7.f));
    m.put(actual(0x4e78d0), table);
    m.put(table + 0x44, table + 0x100);
    m.put(table + 0x108 + 12 * (handle & 0xffff), object);
    m.put(actual(0x4eb114), table + 0x500);
    m.put(table + 0x508 + 16 * (tag & 0xffff), definition);
    m.put(actual(0x518444), game_time);
    m.put(game_time + 4, n % 3 ? u(1.f / 30.f) : u(float(n % 7) * .25f));

    // Scalar operands from the selected TU1.5 executable.
    m.put(actual(0x465354), 0xbe4ccccdu);
    m.put(actual(0x465030), 0x3f800000u);
    m.put(actual(0x418a2c), 0x3fc90fdbu);
    m.put(actual(0x46571c), 0x3f22f983u);
    m.put(actual(0x465048), 0x0u);
    m.put(actual(0x46503c), 0xbf800000u);
    m.put(actual(0x465aac), 0x401428a5u);
    m.put(actual(0x4656a4), 0x3ea8f5c3u);
    m.put(actual(0x451ff8), 0x3f4ccccdu);
    m.put(actual(0x4654b0), 0x3f490fdbu);
    m.put(actual(0x46510c), 0x3f7ae148u);
    m.put(actual(0x46508c), 0x3d4ccccdu);
    m.put(actual(0x46502c), 0x3f000000u);
    m.put(actual(0x4650f4), 0x3f666666u);
    m.put(actual(0x46524c), 0x40490fdbu);
    m.put(actual(0x465aa8), 0x4096cbe4u);
    m.put(actual(0x465a0c), 0x41600000u);
    m.put(actual(0x46507c), 0x40000000u);
    m.put(actual(0x452000), 0x3e99999au);
    m.put(actual(0x465064), 0x40200000u);
    m.put(actual(0x465aa4), 0x3fb2b8c2u);
    m.put(actual(0x465aa0), 0x405f66f3u);
    m.put(actual(0x465a9c), 0xc0a78d36u);
    m.put(actual(0x465a98), 0x40666667u);
    m.put(actual(0x465a94), 0x3fe66667u);
    m.put(actual(0x465a90), 0x3f666667u);
    m.put(actual(0x4651a0), 0x3ecccccdu);
    m.put(actual(0x4650d8), 0x3dcccccdu);
    m.put(actual(0x44c804), 0xbdcccccdu);
    m.put(actual(0x4650e0), 0x3a83126fu);
    m.put(actual(0x46fc44), table + 0x700);
    m.put(actual(0x46fc14), table + 0x720);
    m.put(actual(0x46fc50), table + 0x740);
    const auto scalar = [&]() -> Word {
        return n % 11 ? u(float(int(rng() % 25) - 12) * .25f) : Word(rng());
    };
    for (Word i = 0; i < 12; i += 4) {
        m.put(table + 0x700 + i, scalar());
        m.put(table + 0x720 + i, scalar());
        m.put(table + 0x740 + i, scalar());
    }
    for (Word i = 0; i < 0x390; i += 4) {
        m.put(object + i, scalar());
        m.put(definition + i, scalar());
        m.put(output + i, scalar());
    }
    m.put(object, tag);
    m.put(object + 0x84, n % 4 ? u(float(n % 8) * .2f) : scalar());
    m.put(object + 0x348, rng());
    m.put(object + 0x34c, n % 7 ? rng() : 0u);
    m.put(object + 0x352, rng(), 2);
    m.put(object + 0x370, n % 5 ? u(float(n % 7) * .2f) : scalar());
    m.put(object + 0x384, n % 4 ? rng() % 20 : 0, 1);
    m.put(object + 0x38b, n % 3 ? 3 : 255, 1);
    if (n % 7 == 0) {
        m.put(object + 0x1b0, 0);
        m.put(object + 0x1b4, 0);
    }
    m.put(output + 8, n % 3 ? scalar() : u(1.f));
    m.put(output + 4, definition + 0x800);
    if (entry == 0xf35c0) {
        m.put(definition + 0x844, n % 5);
        m.put(definition + 0x848, definition + 0x900);
        for (Word i = 0; i < 4; ++i) {
            m.put(definition + 0x904 + i * 0x4c, ((n + i) % 3) << 2);
            m.put(output + 0xb38 + i * 0xd8, scalar());
        }
    } else {
        m.put(object + 0x118, n % 9 ? 30u : 0xfff6u, 2);
        m.put(object + 0x11a, 0x500, 2);
        m.put(definition + 0x218, n % 5, 2);
        // Unordered elevation, intercepted sign spill, and a reversed
        // time delta exercise the remaining clamp paths independently.
        if (n == 1) {
            m.put(output + 0x14, 0x7fc0abcd);
            m.put(output + 0x20, 0x7fc01234);
        }
        if (n == 2) m.write_clear_dword_addr = stack - 0x84 + 0x14;
        if (n == 6) {
            m.put(game_time + 4, u(-.25f));
            m.put(object + 0x348, 8, 1);
            m.put(object + 0x34c, 1, 1);
        }
        m.put(definition + 0x2e8, n % 5);
        m.put(definition + 0x2ec, definition + 0x400);
        for (Word i = 0; i < 4; ++i) {
            m.put(object + 0x507 + i * 8, (i + n) % 3, 1);
            m.put(definition + 0x404 + i * 0x4c, (n + i) % 2);
            m.put(definition + 0x432 + i * 0x4c, (n + i) % 6 - 1, 2);
            m.put(definition + 0x438 + i * 0x4c, scalar());
            m.put(output + 0x110 + i * 0xa8, i < n % 5 ? 1 : 0, 1);
        }
    }
}

unsigned exercise(Word count, Totals &totals) {
    std::mt19937 rng(0xf5570);
    std::set<Word> visited, committed;
    for (const auto &pair : calls) for (Word n = 0; n < count; ++n) {
        Case c;
        setup(c, rng, pair.entry, n);
        auto native = [&](MotionState &s) { pair.native(s); return true; };
        const auto check = [&] {
            if (!compare<MotionState>(n, c, native, pair.original, totals, false, {}, true)) {
                std::fprintf(stderr, "motion %x instruction=%x store=%x\n",
                             pair.entry, c.reject_instruction, c.reject_after_store_pc);
                throw std::runtime_error("Vehicle comparison failed");
            }
        };
        check();
        if (n < 1024) {
            auto memory = c.memory.clone();
            const auto result = execute<MotionState>(memory, c, false, native, pair.original);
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
        if (n % 17 == 2) c.activate_trace_at_store = pair.entry == 0xf35c0 ? 0xf3746 : 0xf46bd;
        check();
    }
    for (auto pc : expected)
        if (!visited.count(pc)) std::fprintf(stderr, "unvisited motion site %x\n", pc);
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
