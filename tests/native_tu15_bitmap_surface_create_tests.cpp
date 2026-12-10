// Validate native TU1.5 D3D bitmap surface header builder (1CFE0) against its
// source body in source_renderer_debug_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_bitmap_surface_create.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_bitmap_surface_create_detail;

namespace {
constexpr std::uint32_t bmp_mem = 0x10020000u;
constexpr std::uint32_t scratch = 0x10040100u;

void mock_359d0(WorldState &s) {
    const auto hash = entry_hash(s, 0x359d0u);
    log_call(hash);
    w(s.memory, s.observe, 0x359d0u, scratch, 4, std::uint32_t(hash));
    s.pop();
    s.gp[4] += 16u;
    s.gp[0] = (s.gp[0] & ~0xffffu) | 3u;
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
    if (target == 0x158d0u || target == 0x15a40u) {
        s.pop();
        s.gp[4] += 16u;
        s.gp[0] = std::uint32_t(random()) & 1u;
    } else if (target == 0x15990u) {
        s.pop();
        s.gp[4] += 8u;
        s.gp[0] = std::uint32_t(random()) & 1u;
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
static void run_359d0(WorldState &s) { mock_359d0(s); }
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
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1d100u);
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);

    m.put(bmp_mem + 0x04u, static_cast<std::uint16_t>(256u), 2);
    m.put(bmp_mem + 0x06u, static_cast<std::uint16_t>(128u), 2);
    m.put(bmp_mem + 0x08u, static_cast<std::uint8_t>(1u + pick(4u)), 1);
    m.put(bmp_mem + 0x0cu, static_cast<std::uint16_t>(0x0bu), 2);
    m.put(bmp_mem + 0x0eu, static_cast<std::uint16_t>((pick(2u) ? 0x10u : 0x00u) | 0x100u), 2);
    m.put(bmp_mem + 0x14u, static_cast<std::uint16_t>(8u), 2);
    m.put(bmp_mem + 0x50u, 0xdeadbeefu);

    std::uint32_t ready = 1u;
    std::uint16_t btype = 0u;
    switch (shape) {
    case 0: // device_not_ready_ok
        ready = 0u; btype = 0u;
        break;
    case 1: // created_2d_surface
        ready = 1u; btype = 0u;
        break;
    case 2: // created_3d_volume
        ready = 1u; btype = 1u;
        break;
    case 3: // created_cubemap_surface
        ready = 1u; btype = static_cast<std::uint16_t>(2u + pick(3u));
        break;
    default: // fault injection
        ready = 1u; btype = static_cast<std::uint16_t>(pick(3u));
        {
            const std::uint32_t drops[]{bmp_mem + 0x06u, bmp_mem + 0x50u, 0x515e90u, bmp_mem + 0x0au};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(0x515e90u, ready);
    m.put(bmp_mem + 0x0au, btype, 2);

    random_abi(rng, c, stack);
    c.abi.gp[6] = bmp_mem;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1cfe0(v); },
        dispatch_child, mock_359d0);
}
void reference(WorldState &s) { original::run_1cfe0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BITMAP_SURFACE_CREATE");
    std::mt19937 rng(0x1cfe0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
