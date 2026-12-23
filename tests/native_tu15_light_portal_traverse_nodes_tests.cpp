// Validate native TU1.5 portal cluster node traverse & callback (175F00).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_traverse_nodes.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_traverse_nodes_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kCallbackTarget = 0x175d40u;

void callback_stub(WorldState &s) {
    const auto hash = entry_hash(s, kCallbackTarget);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kCallbackTarget, kScratch, 4, acc ^ kCallbackTarget ^ std::uint32_t(hash));
    // 175d40 consumes 7 stack args (28 bytes) + return address = 32 bytes
    s.gp[0] = (policy == 1u) ? 0u : 1u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 32u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_175d40(WorldState &s) { callback_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x176000u);
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(stack + 8u, std::uint32_t(rng()));
    m.put(stack + 0xcu, std::uint32_t(rng()));
    m.put(stack + 0x10u, std::uint32_t(rng()));

    const std::uint32_t pool = 0x10010000u;
    const std::uint32_t table = 0x10020000u;
    for (std::uint32_t at = pool; at < pool + 12u * 0x6cu + 0x20u; at += 4u) m.put(at, 0u);
    for (std::uint32_t at = table; at < table + 0x240u; at += 4u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    const unsigned scenario = n % 4u;
    if (scenario == 0u) {
        m.put(pool, 0u);
    } else {
        const unsigned count = 1u + pick(6u);
        m.put(pool, count);
        for (unsigned i = 0; i < count; ++i) {
            const std::uint16_t key = std::uint16_t(pick(128u));
            m.put(pool + 0xcu + i * 0x6cu, key, 2);
            const std::uint32_t word_addr = table + (key >> 5u) * 4u;
            const std::uint32_t bit = 1u << (key & 31u);
            if (scenario == 1u) {
                // Leave either unoccupied or mismatched head
                if (i % 2u == 0u) {
                    m.put(word_addr, r(m, word_addr, 4) | bit);
                    m.put(table + 0x40u + key * 2u, std::uint16_t(i + 1u), 2);
                }
            } else {
                // Ensure at least one node matches its bucket head
                if (i == 0u || pick(2u)) {
                    m.put(word_addr, r(m, word_addr, 4) | bit);
                    m.put(table + 0x40u + key * 2u, std::uint16_t(i), 2);
                }
            }
        }
        c.policy = (scenario == 3u) ? 1u : 0u;
    }

    random_abi(rng, c, stack);
    c.abi.gp[3] = pool;
    c.abi.gp[7] = table;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_175f00(v); },
        [](auto &v) { callback_stub(v); });
}
void reference(WorldState &s) { original::run_175f00(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_TRAVERSE_NODES");
    std::mt19937 rng(0x175f00u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
