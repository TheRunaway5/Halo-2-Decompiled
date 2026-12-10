// Validate native TU1.5 renderer D3D device create/reset request (128A0)
// against its source body in source_renderer_request_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_renderer_device_request.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_device_request_detail;

namespace {
constexpr std::uint32_t req_base = 0x10010000u;
constexpr std::uint32_t dev_obj = 0x10020000u;
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t cfg_slot = 0x10030010u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    const std::uint32_t fail = r(s.memory, cfg_slot, 4);
    if (target == 0x3ff320u) {
        const std::uint32_t out_ptr = s.gp[1];
        w(s.memory, s.observe, 0x3ff320u, out_ptr, 4, fail ? 0u : dev_obj);
        s.gp[4] += 8u; // ret 4
    } else if (target == 0x4018a0u) {
        if (fail) w(s.memory, s.observe, 0x4018a0u, 0x515e90u, 4, 0u);
        s.gp[4] += 4u; // ret 0
    }
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x140u; at < stack + 0x140u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x125afu);
    m.put(scratch, 0u);

    for (std::uint32_t i = 0u; i < 0x35u; ++i) {
        m.put(0x48c7f8u + i * 4u, std::uint32_t(rng()));
        m.put(0x491508u + i * 4u, std::uint32_t(rng()));
        if (shape == 6u) {
            m.put(0x48c7f8u - i * 4u, std::uint32_t(rng()));
            m.put(0x491508u - i * 4u, std::uint32_t(rng()));
        }
    }

    m.put(0x4922aau, static_cast<std::uint16_t>(pick(64u)), 2);
    m.put(0x4922acu, static_cast<std::uint16_t>(pick(64u)), 2);
    m.put(0x4922aeu, static_cast<std::uint16_t>(480u + pick(64u)), 2);
    m.put(0x4922b0u, static_cast<std::uint16_t>(640u + pick(64u)), 2);
    m.put(0x4922e0u, static_cast<std::uint16_t>(60u), 2);
    m.put(0x4922e8u, 0u);
    m.put(0x4922ecu, 0u);
    m.put(0x4922f0u, 0u);
    m.put(0x473568u, 0u);
    m.put(0x47356cu, 0u);
    m.put(0x515e9cu, 0u, 1);

    std::uint32_t mode = 0u;
    std::uint32_t param = pick(6u);
    std::uint32_t existing_dev = 0u;
    std::uint32_t fail = 0u;
    bool backward = false;

    switch (shape) {
    case 0: // created_mode0_in_range
        mode = 0u;
        param = pick(6u);
        break;
    case 1: // created_mode1_clamped_param (negative or > 5)
        mode = 1u;
        param = (n & 8u) ? 0xfffffffeu : (6u + pick(10u));
        break;
    case 2: // created_mode2
        mode = 2u;
        param = pick(6u);
        break;
    case 3: // created_mode_default
        mode = 3u + pick(4u);
        param = pick(6u);
        break;
    case 4: // reset_existing_device
        mode = pick(3u);
        existing_dev = dev_obj;
        break;
    case 5: // device_failed_null
        mode = pick(2u);
        fail = 1u;
        break;
    case 6: // created_backward_direction (DF=1)
        mode = 0u;
        backward = true;
        break;
    default: // fault injection
        mode = 0u;
        {
            const std::uint32_t drops[]{req_base, 0x4922acu, 0x515e90u, 0x48c7f8u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    const std::uint32_t zfmt = pick(2u);
    const std::uint32_t vsync = pick(2u);
    m.put(req_base + 0u, (mode << 16u) | (vsync << 8u) | zfmt);
    m.put(req_base + 4u, param);
    m.put(req_base + 8u, std::uint32_t(rng()));
    m.put(0x515e90u, existing_dev);
    m.put(cfg_slot, fail);

    random_abi(rng, c, stack);
    c.abi.gp[0] = req_base;
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_128a0(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_128a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_DEVICE_REQUEST");
    std::mt19937 rng(0x128a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
