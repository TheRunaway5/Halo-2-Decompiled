// Validate native TU1.5 render target slot descriptor configurator (1DF00)
// against its source body in source_renderer_target_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_render_target_slot_configure.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_render_target_slot_configure_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

void format_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x1d6d0u);
    log_call(hash);
    w(s.memory, s.observe, 0x1d6d0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall RET 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1d6d0(WorldState &s) { format_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1e100u);
    m.put(scratch, 0u);

    const std::uint32_t slot_idx = pick(8u);
    const std::uint32_t slot = 0x4c1378u + slot_idx * 0x98u;
    for (std::uint32_t off = 0u; off < 0x98u; off += 4u)
        m.put(slot + off, 0u);
    m.put(0x56e190u, pick(5u));

    std::uint32_t fmt_type = 2u;
    std::uint32_t width = 64u << pick(3u);
    std::uint32_t height = 64u << pick(3u);
    std::uint32_t fmt_var = pick(2u);
    std::uint32_t linear = pick(2u);
    std::uint32_t mips = 1u + pick(4u);
    std::uint32_t surf_ptr = 0x82000000u + pick(16u) * 0x1000u;

    switch (shape) {
    case 0: // null_surface_logged
        surf_ptr = 0u;
        m.put(0x56e190u, pick(10u));
        break;
    case 1: // null_surface_capped
        surf_ptr = 0u;
        m.put(0x56e190u, 10u + pick(5u));
        break;
    case 2: // slot_already_occupied
        if (pick(2u)) m.put(slot + 0x88u, 0x81000000u);
        else m.put(slot + 0x95u, 1u, 1);
        break;
    case 3: // configured_zero_mips (mips == 0 or negative)
        mips = (pick(2u)) ? 0u : 0xffffffffu;
        break;
    case 4: // configured_with_mips (1..4)
        mips = 1u + pick(4u);
        break;
    case 5: // configured_with_mips (clamped > 4)
        mips = 5u + pick(4u);
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{slot + 0x88u, slot + 0x04u, slot + 0x18u, 0x56e190u};
            if (pick(4u) == 0u) surf_ptr = 0u;
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(stack + 4u, fmt_type);
    m.put(stack + 8u, width);
    m.put(stack + 12u, height);
    m.put(stack + 16u, fmt_var);
    m.put(stack + 20u, linear);
    m.put(stack + 24u, mips);
    m.put(stack + 28u, surf_ptr);

    random_abi(rng, c, stack);
    c.abi.gp[0] = slot_idx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1df00(v); }, format_child);
}
void reference(WorldState &s) { original::run_1df00(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_TARGET_SLOT_CONFIGURE");
    std::mt19937 rng(0x1df00u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
