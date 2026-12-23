// Validate native TU1.5 campaign camera object transform block copy (16F550).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_copy_object_camera_block.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_copy_object_camera_block_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    const std::uint32_t mask = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    s.gp[0] = ((s.gp[0] & 0x80000000u) == 0u && mask == 0xffffffffu) ? 0x10040000u : 0u;
    s.flags.logic(s.gp[0] & s.gp[0], 4);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t header_tbl = 0x10010000u;
    const std::uint32_t entries = 0x10012000u;
    const std::uint32_t obj = 0x10020000u;
    const std::uint32_t fallback = 0x10030000u;
    const std::uint32_t dst = 0x10040080u;
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4ecbd0u, header_tbl);
    m.put(header_tbl + 0x44u, entries);
    m.put(0x474d30u, fallback + 0x40u);
    const std::uint32_t slot = rng() % 8u;
    m.put(entries + slot * 12u + 8u, obj);
    m.put(obj + 0x116u, 0x200u, 2);
    for (std::uint32_t off = 0x180u; off < 0x280u; off += 4u) m.put(obj + off, std::uint32_t(rng()));
    for (std::uint32_t off = 0x0u; off < 0xc0u; off += 4u) m.put(fallback + off, std::uint32_t(rng()));
    for (std::uint32_t off = 0x0u; off < 0x100u; off += 4u) m.put(dst - 0x60u + off, std::uint32_t(rng()));
    m.put(stack, 0x16f5a0u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = dst;
    c.abi.gp[1] = ((n % 2u) == 0u ? 0x00010000u : 0x80010000u) | slot;
    if ((n % 4u) == 3u) c.abi.eflags |= 0x400u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16f550(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_COPY_OBJECT_CAMERA_BLOCK");
    std::mt19937 rng(0x16f550u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_16f550, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x10020200u);
    if (!compare(cases, fc, native, original::run_16f550, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
