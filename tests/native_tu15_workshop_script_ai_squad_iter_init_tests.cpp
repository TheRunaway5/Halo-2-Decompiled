// Validate native TU1.5 AI squad-group tree iterator initializer (20D070).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_workshop_script_ai_squad_iter_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_script_ai_squad_iter_init_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t tbl = 0x20020000u, data = 0x20021000u, iter = 0x20022000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x20d100u);
    m.put(0x52be80u, tbl);
    m.put(tbl + 0x44u, data);
    for (std::uint32_t i = 0u; i < 4u; ++i) {
        m.put(data + i * 0x38u + 4u, (shape == 0u || i == 3u) ? 0xffffffffu : (i + 1u));
        m.put(data + i * 0x38u + 8u, 0x100u + i);
    }
    for (std::uint32_t off = 0u; off < 0x20u; off += 4u) m.put(iter + off, std::uint32_t(rng()));
    if (shape == 3u) m.drop(data + 4u);
    if (shape == 4u) m.denied_write = iter + 0xcu;
    random_abi(rng, c, stack);
    c.abi.gp[0] = 0u;
    c.abi.gp[1] = iter;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20d070(v); });
}
void reference(WorldState &s) { original::run_20d070(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_SCRIPT_AI_SQUAD_ITER_INIT");
    std::mt19937 rng(0x20d070u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
