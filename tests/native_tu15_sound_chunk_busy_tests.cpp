// Validate native TU1.5 sound cache chunk busy/in-use predicate (21F3B0)
// against its source body in source_sound_chunk_readiness_tu15_generated.cpp.
#include "audio/native_tu15_sound_chunk_busy.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_chunk_busy_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t arr_base = 0x10000000u;
constexpr std::uint32_t data_base = 0x10010000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t slot = (shape == 5u) ? (0x8000u + pick(16u)) : pick(64u);
    const std::uint32_t datum = ((rng() & 0xffffu) << 16u) | slot;
    const std::uint32_t entry = data_base + slot * 16u;

    m.put(0x50ebdcu, arr_base);
    m.put(arr_base + 0x44u, data_base);
    m.put(entry + 0x2u, 1u, 1);
    m.put(entry + 0x4u, 0u, 1);
    m.put(entry + 0x5u, 0u, 1);

    if (shape == 0u) {
        m.put(entry + 0x4u, 1u + pick(7u), 1); // pinned_nonzero
    } else if (shape == 1u) {
        m.put(entry + 0x5u, 1u + pick(7u), 1); // pending_nonzero
    } else if (shape == 2u) {
        m.put(entry + 0x2u, 0u, 1);            // not_ready_busy
    } else if (shape == 7u) {
        const std::uint32_t drops[]{0x50ebdcu, arr_base + 0x44u, entry + 0x4u};
        m.drop(drops[pick(3u)]);
    }

    m.put(stack + 0x0u, 0x21f300u + pick(0x100u));
    m.put(stack + 0x4u, datum);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21f3b0(v); }); }
void reference(WorldState &s) { original::run_21f3b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CHUNK_BUSY");
    std::mt19937 rng(0x21f3b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
