// Validate native TU1.5 sound allocator free-node list insertion (38A313)
// against its source body in source_sound_hardware_storage_tu15_generated.cpp.
#include "audio/native_tu15_sound_allocator_free_link.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_allocator_free_link_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t node_base = 0x10010000u;
constexpr std::uint32_t head_base = 0x10020000u;
constexpr std::uint32_t first_base = 0x10030000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x38a65au);

    const std::uint32_t node = node_base + pick(8u) * 0x20u;
    const std::uint32_t head = head_base + pick(8u) * 0x20u;
    const std::uint32_t old_first = (shape == 1u) ? head : (first_base + pick(8u) * 0x20u);
    const std::uint32_t size = 0x40u + pick(0x10000u);

    m.put(stack + 4u, node);
    m.put(stack + 8u, size);
    m.put(stack + 12u, head);
    for (std::uint32_t off = 0u; off < 0x10u; off += 4u) {
        m.put(node + off, std::uint32_t(rng()));
        m.put(head + off, std::uint32_t(rng()));
        m.put(old_first + off, std::uint32_t(rng()));
    }
    m.put(head + 0u, old_first);

    if (shape == 7u) {
        const std::uint32_t drops[]{stack + 4u, head, node + 0xcu};
        if (n & 8u) m.drop(drops[pick(3u)]);
        else m.denied_write = old_first + 4u;
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a313(v); });
}
void reference(WorldState &s) { original::run_38a313(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_ALLOCATOR_FREE_LINK");
    std::mt19937 rng(0x38a313u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
