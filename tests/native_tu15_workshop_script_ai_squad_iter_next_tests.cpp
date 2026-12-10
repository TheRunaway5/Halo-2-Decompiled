// Validate native TU1.5 AI squad-group tree iterator step (20D0D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_workshop_script_ai_squad_iter_next.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_script_ai_squad_iter_next_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t gtbl = 0x20020000u, gdata = 0x20021000u;
    constexpr std::uint32_t stbl = 0x20022000u, sdata = 0x20023000u, iter = 0x20024000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x20d200u);
    m.put(0x52be80u, gtbl);
    m.put(gtbl + 0x44u, gdata);
    m.put(0x52be7cu, stbl);
    m.put(stbl + 0x44u, sdata);
    // Node 0 = root (child=1, sq=-1, sib=-1, par=-1)
    // Node 1 = child1 (child=-1, sq=-1, sib=2, par=0)
    // Node 2 = child2 (child=3, sq=-1, sib=-1, par=0)
    // Node 3 = grandchild (child=-1, sq=1, sib=-1, par=2)
    m.put(gdata + 0u * 0x38u + 4u, 1u); m.put(gdata + 0u * 0x38u + 8u, 0xffffffffu); m.put(gdata + 0u * 0x38u + 0xcu, 0xffffffffu); m.put(gdata + 0u * 0x38u + 0x10u, 0xffffffffu);
    m.put(gdata + 1u * 0x38u + 4u, 0xffffffffu); m.put(gdata + 1u * 0x38u + 8u, 0xffffffffu); m.put(gdata + 1u * 0x38u + 0xcu, shape == 4u ? 0xffffffffu : 2u); m.put(gdata + 1u * 0x38u + 0x10u, 0u);
    m.put(gdata + 2u * 0x38u + 4u, 3u); m.put(gdata + 2u * 0x38u + 8u, 0xffffffffu); m.put(gdata + 2u * 0x38u + 0xcu, 0xffffffffu); m.put(gdata + 2u * 0x38u + 0x10u, 0u);
    m.put(gdata + 3u * 0x38u + 4u, 0xffffffffu); m.put(gdata + 3u * 0x38u + 8u, 1u); m.put(gdata + 3u * 0x38u + 0xcu, 0xffffffffu); m.put(gdata + 3u * 0x38u + 0x10u, 2u);
    for (std::uint32_t i = 0u; i < 4u; ++i) m.put(sdata + i * 0x98u + 0x74u, std::uint32_t(rng()) & 0xffffu, 2);

    m.put(iter + 0x0u, shape == 0u ? 0u : (shape == 1u ? gdata : (gdata + 1u * 0x38u)));
    m.put(iter + 0x4u, gdata);
    m.put(iter + 0x8u, std::uint32_t(rng()));
    m.put(iter + 0xcu, shape == 2u ? 1u : 0xffffffffu);
    m.put(iter + 0x10u, std::uint32_t(rng()));
    if (shape == 5u) m.drop(sdata + 0x98u + 0x74u);
    if (shape == 6u) m.denied_write = iter + 0x10u;
    random_abi(rng, c, stack);
    c.abi.gp[1] = iter;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20d0d0(v); });
}
void reference(WorldState &s) { original::run_20d0d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_SCRIPT_AI_SQUAD_ITER_NEXT");
    std::mt19937 rng(0x20d0d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
