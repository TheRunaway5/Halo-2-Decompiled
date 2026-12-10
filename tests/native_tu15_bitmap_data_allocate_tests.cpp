// Validate native TU1.5 bitmap descriptor & pixel allocator (1383C0) against
// its source body in source_renderer_debug_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_bitmap_data_allocate.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_bitmap_data_allocate_detail;

namespace {
constexpr std::uint32_t bmp_mem = 0x10020000u;
constexpr std::uint32_t pix_mem = 0x10030000u;
constexpr std::uint32_t mode_slot = 0x10040000u;
constexpr std::uint32_t scratch = 0x10040100u;

void mock_33b3ac(WorldState &s) {
    const auto hash = entry_hash(s, 0x33b3acu);
    log_call(hash);
    w(s.memory, s.observe, 0x33b3acu, scratch, 4, std::uint32_t(hash));
    const std::uint32_t bytes = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t cfg = r(s.memory, mode_slot, 4);
    s.pop();
    s.gp[4] += 16u;
    if (bytes == 0x74u) {
        s.gp[0] = (cfg & 1u) ? 0u : bmp_mem;
    } else {
        s.gp[0] = (cfg & 2u) ? 0u : pix_mem;
    }
    std::mt19937_64 random(hash);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch + 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    if (target == 0x2dbc2eu) {
        s.pop();
        s.gp[0] = std::uint32_t(random());
    } else if (target == 0x138f70u) {
        s.pop();
        s.gp[0] = 0x4000u;
    } else {
        s.required(site, target, tail);
        return;
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static void run_33b3ac(WorldState &s) { mock_33b3ac(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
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
    m.put(stack + 0u, 0x138500u);
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);

    const bool backward = (shape == 5u);
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t p = bmp_mem;
    for (std::uint32_t i = 0u; i < 0x1du; ++i, p += step) m.put(p, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < 0x74u; off += 4u) m.put(bmp_mem + off, std::uint32_t(rng()));

    std::uint16_t width = 256u;
    std::uint16_t height = 256u;
    std::uint16_t mips = 4u;
    std::uint16_t fmt = 0x0bu;
    std::uint32_t flags = 0x10u;
    std::uint32_t cfg = 0u;

    switch (shape) {
    case 0: // header_alloc_failed
        cfg = 1u;
        break;
    case 1: // skip_pixels_pow2_uncomp
        flags = 0x810u;
        break;
    case 2: // pixels_allocated_dxt
        fmt = static_cast<std::uint16_t>(0x0eu + pick(3u));
        break;
    case 3: // pixels_allocated_palettized
        fmt = 0x11u;
        break;
    case 4: // pixel_alloc_failed_non_pow2
        width = 300u; height = 200u; cfg = 2u;
        break;
    case 5: // backward_zero_fill
        flags = 0x810u;
        break;
    default: // fault injection
        fmt = 0x0eu;
        {
            const std::uint32_t drops[]{bmp_mem + 0x0eu, bmp_mem + 0x54u, stack + 0x10u};
            m.drop(drops[pick(3u)]);
        }
        break;
    }

    m.put(mode_slot, cfg);
    m.put(stack + 0x04u, static_cast<std::uint32_t>(height));
    m.put(stack + 0x08u, static_cast<std::uint32_t>(mips));
    m.put(stack + 0x0cu, static_cast<std::uint32_t>(fmt));
    m.put(stack + 0x10u, flags);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (c.abi.gp[0] & ~0xffffu) | width;
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1383c0(v); },
        dispatch_child, mock_33b3ac);
}
void reference(WorldState &s) { original::run_1383c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BITMAP_DATA_ALLOCATE");
    std::mt19937 rng(0x1383c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
