// Validate native TU1.5 Havok conveyor memory requirements wrapper A (31F740).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_havok_conveyor_mem_requirements_a.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_conveyor_mem_requirements_a_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void base_req_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x325e90u);
    log_call(hash);
    const std::uint32_t out = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, 0x325e90u, out + 0x8u, 4, std::uint32_t(random()) & 0xfffcu);
    w(s.memory, s.observe, 0x325e90u, kScratch, 4, acc ^ out ^ s.gp[1] ^ std::uint32_t(hash));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_325e90(WorldState &s) { base_req_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t out = 0x10030000u;
    m.put(stack, 0x31f760u);
    m.put(stack + 4u, out);
    for (std::uint32_t off = 0u; off < 0x10u; off += 4u)
        m.put(out + off, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_31f740(v); },
        [](auto &v) { base_req_stub(v); });
}
void reference(WorldState &s) { original::run_31f740(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_CONVEYOR_MEM_REQUIREMENTS_A");
    std::mt19937 rng(0x31f740u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10030008u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
