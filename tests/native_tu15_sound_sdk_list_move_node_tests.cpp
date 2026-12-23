// Validate native TU1.5 sound SDK list_move_node (3886F2).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_list_move_node.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_list_move_node_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 32u) * 4u);
    fill_words(m, stack - 0x20u, 0x18u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t head = 0x30001000u;
    const std::uint32_t tail = 0x30001010u;
    const std::uint32_t prev = 0x30001020u;
    const std::uint32_t node = 0x30001030u;
    const std::uint32_t next = 0x30001040u;
    m.put(head, tail); m.put(head + 4u, tail);
    m.put(tail, head); m.put(tail + 4u, head);
    m.put(prev, node); m.put(prev + 4u, next);
    m.put(node, next); m.put(node + 4u, prev);
    m.put(next, prev); m.put(next + 4u, node);
    m.put(stack + 4u, head);
    m.put(stack + 8u, node);
    if ((n % 29u) == 28u) m.denied_write = head + 4u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_3886f2(v); });
}
void reference(WorldState &s) { original::run_3886f2(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_LIST_MOVE_NODE");
    std::mt19937 rng(0x3886f2u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
