// Validate native TU1.5 effect particle frame unlink_event_list_node (177FA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_unlink_event_list_node.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_unlink_event_list_node_detail;
namespace logic = halo2::native_effect_particle_frame_unlink_event_list_node;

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
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x40u; off += 4u) m.put(stack - 0x20u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t tbl = 0x20020000u;
    const std::uint32_t data = 0x20030000u;
    const std::uint32_t head_ptr = 0x20021000u;
    const std::uint32_t tail_ptr = 0x20021010u;
    m.put(logic::kEventsTablePtrAddr, tbl);
    m.put(tbl + 0x44u, data);
    const std::uint32_t slot = 1u;
    const std::uint32_t node = data + slot * logic::kEventDatumStride;
    const std::uint16_t salt = static_cast<std::uint16_t>(0x1230u + (n & 0xffu));
    const std::uint32_t handle = (static_cast<std::uint32_t>(salt) << 16u) | slot;
    m.put(node + 0x0u, static_cast<std::uint32_t>(salt));
    const std::uint32_t mode = n % 4u;
    const std::uint32_t prev_h = (mode == 2u || mode == 3u) ? 0x11110000u : logic::kInvalidHandle;
    const std::uint32_t next_h = (mode == 1u || mode == 3u) ? 0x22220002u : logic::kInvalidHandle;
    m.put(node + 0x38u, next_h);
    m.put(node + 0x3cu, prev_h);
    m.put(data + 0u * logic::kEventDatumStride + 0x38u, handle);
    m.put(data + 2u * logic::kEventDatumStride + 0x3cu, handle);
    m.put(head_ptr, (n & 4u) ? handle : 0x11110000u);
    m.put(tail_ptr, (n & 8u) ? handle : 0x22220002u);
    m.put(stack + 4u, tail_ptr);
    c.abi.gp[1] = node;
    c.abi.gp[3] = head_ptr;
    if (n % 41u == 40u) m.drop(head_ptr);
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_177fa0(v); }); }
void reference(WorldState &s) { original::run_177fa0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_UNLINK_EVENT_LIST_NODE");
    std::mt19937 rng(0x177fa0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
