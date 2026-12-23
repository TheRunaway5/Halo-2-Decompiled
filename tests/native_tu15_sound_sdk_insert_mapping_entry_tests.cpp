// Validate native TU1.5 sound SDK insert_mapping_entry (38A2DD).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_insert_mapping_entry.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_insert_mapping_entry_detail;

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
    const std::uint32_t entry = 0x30001000u;
    const std::uint32_t after = 0x30001040u;
    const std::uint32_t next = 0x30001080u;
    fill_words(m, entry, 0x10u, rng);
    m.put(after, next); m.put(after + 4u, next);
    m.put(next, after); m.put(next + 4u, after);
    m.put(stack + 4u, entry);
    m.put(stack + 8u, std::uint32_t(rng()));
    m.put(stack + 12u, std::uint32_t(rng()));
    m.put(stack + 16u, after);
    if ((n % 29u) == 28u) m.denied_write = entry + 0xau;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a2dd(v); });
}
void reference(WorldState &s) { original::run_38a2dd(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_INSERT_MAPPING_ENTRY");
    std::mt19937 rng(0x38a2ddu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
