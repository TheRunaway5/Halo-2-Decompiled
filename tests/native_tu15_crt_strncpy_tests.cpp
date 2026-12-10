// Validate native TU1.5 CRT strncpy (32A4E0)
// against its source body in source_renderer_transparent_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_crt_strncpy.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_crt_strncpy_detail;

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
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x32a700u);

    const std::uint32_t src_base = 0x10010000u;
    const std::uint32_t dst_base = 0x10020000u;
    for (std::uint32_t i = 0u; i < 96u; ++i) {
        m.put(src_base + i, static_cast<std::uint8_t>(0x41u + (rng() % 26u)), 1);
        m.put(dst_base + i, static_cast<std::uint8_t>(0xaau), 1);
    }

    std::uint32_t src = src_base;
    std::uint32_t dst = dst_base + pick(4u);
    std::uint32_t count = 12u + pick(20u);

    switch (shape) {
    case 0: // zero_count
        count = 0u;
        break;
    case 1: // unaligned_exhausted
        src = src_base + 1u + pick(3u);
        count = 1u + pick(3u);
        break;
    case 2: // unaligned_nul_padded
        src = src_base + 1u + pick(3u);
        dst = dst_base + pick(4u);
        m.put(src + pick(2u), 0u, 1);
        count = 4u + pick(20u);
        break;
    case 3: // dword_nul_byte0
        src = src_base;
        m.put(src + 4u * pick(3u) + 0u, 0u, 1);
        count = 16u + pick(12u);
        break;
    case 4: // dword_nul_byte1
        src = src_base;
        m.put(src + 4u * pick(3u) + 1u, 0u, 1);
        count = 16u + pick(12u);
        break;
    case 5: // dword_nul_byte2
        src = src_base;
        m.put(src + 4u * pick(3u) + 2u, 0u, 1);
        count = 16u + pick(12u);
        break;
    case 6: // dword_nul_byte3
        src = src_base;
        m.put(src + 4u * pick(3u) + 3u, 0u, 1);
        count = 16u + pick(12u);
        break;
    case 7: // dword_false_positive_done (0x80 high bit triggers 0x81010100 with no NUL)
        src = src_base;
        m.put(src + 0u, 0x80808080u);
        m.put(src + 4u, 0x81010181u);
        count = 8u + pick(4u);
        break;
    case 8: // tail_nul_padded (aligned src, small count or tail after dword loop)
        src = src_base;
        count = (n & 16u) ? (1u + pick(3u)) : (4u + 1u + pick(3u));
        m.put(src + count - 1u - (pick(2u) % count), 0u, 1);
        break;
    case 9: // full_nonnull_copy (aligned or unaligned, exact count with tail 0..3)
        src = src_base + pick(4u);
        count = 4u + pick(24u);
        break;
    case 10: // random NUL + alignment mix
        src = src_base + pick(4u);
        dst = dst_base + pick(4u);
        count = pick(32u);
        if (pick(2u)) m.put(src + pick(24u), 0u, 1);
        break;
    default: // fault injection
        src = src_base + pick(4u);
        dst = dst_base + pick(4u);
        count = 8u + pick(16u);
        if (pick(2u)) m.drop(src);
        else m.drop(dst);
        break;
    }

    m.put(stack + 4u, dst);
    m.put(stack + 8u, src);
    m.put(stack + 12u, count);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_32a4e0(v); });
}
void reference(WorldState &s) { original::run_32a4e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CRT_STRNCPY");
    std::mt19937 rng(0x32a4e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
