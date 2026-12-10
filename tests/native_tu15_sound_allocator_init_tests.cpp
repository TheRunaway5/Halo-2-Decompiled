// Validate native TU1.5 DirectSound free-block allocator constructor (38A57D)
// against its source body in source_sound_hardware_storage_tu15_generated.cpp.
#include "audio/native_tu15_sound_allocator_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_allocator_init_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38ea8fu);

    const std::uint32_t self = 0x10010000u + pick(16u) * 0x40u;
    for (std::uint32_t off = 0u; off < 0x20u; off += 4u) m.put(self + off, std::uint32_t(rng()));
    m.put(0x3911ecu, std::uint32_t(rng()));
    if ((n % 8u) == 7u) m.denied_write = self + pick(6u) * 4u;

    random_abi(rng, c, stack);
    c.abi.gp[1] = self;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a57d(v); });
}
void reference(WorldState &s) { original::run_38a57d(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_ALLOCATOR_INIT");
    std::mt19937 rng(0x38a57du + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
