// Validate native TU1.5 AI reference iterator initializer (27CA60).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_workshop_script_ai_ref_iter_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_script_ai_ref_iter_init_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_20d070(WorldState &s) {
    log_call(entry_hash(s, 0x20d070u));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t iter = 0x20020000u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x27cb00u);
    for (std::uint32_t off = 0u; off < 0x24u; off += 4u) m.put(iter + off, std::uint32_t(rng()));
    if (shape == 5u) m.denied_write = iter + 0x14u;
    random_abi(rng, c, stack);
    const std::uint32_t hi = (shape % 4u) << 30u;
    c.abi.gp[0] = hi | (std::uint32_t(rng()) & 0x3fffffffu);
    c.abi.gp[1] = iter;
    c.policy = (shape == 4u) ? 3u : pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_27ca60(v); },
        [](auto &v) { original::run_20d070(v); });
}
void reference(WorldState &s) { original::run_27ca60(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_SCRIPT_AI_REF_ITER_INIT");
    std::mt19937 rng(0x27ca60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
