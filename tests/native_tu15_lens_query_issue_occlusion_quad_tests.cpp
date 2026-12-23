// Validate native TU1.5 lens query issue_occlusion_quad (2E520).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_query_issue_occlusion_quad.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_query_issue_occlusion_quad_detail;
namespace logic = halo2::native_lens_query_issue_occlusion_quad;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }

static std::uint64_t native_read64(const SourcePhysicsContactMemory &memory, std::uint32_t address) {
    std::array<std::byte, 8> bytes; memory.read(address, bytes); std::uint64_t result = 0;
    for (unsigned i = 0; i < 8; ++i) result |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return result;
}
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
static std::uint64_t native_double_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::double_spill(x, status);
}
static long double native_fcos(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fcos(x, status);
}
static long double native_fsin(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fsin(x, status);
}
static long double native_fpatan(long double y, long double x) {
    std::uint16_t dummy = 0;
    return halo2::native_tu15_x87::fpatan(y, x, dummy);
}

static void run_48af0(WorldState &s) {
    log_call(entry_hash(s, 0x48af0u));
    s.pop();
    const std::uint32_t out_rad = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    const std::uint32_t out_pt = s.gp[6];
    w(s.memory, s.observe, 0x2e600u, out_pt + 0u, 4, 0x43a00000u); // 320.0
    w(s.memory, s.observe, 0x2e600u, out_pt + 4u, 4, 0x43700000u); // 240.0
    w(s.memory, s.observe, 0x2e600u, out_pt + 8u, 4, 0x3f000000u); // 0.5
    w(s.memory, s.observe, 0x2e600u, out_pt + 12u, 4, 0x3f000000u); // 0.5
    if (out_rad != 0u) {
        w(s.memory, s.observe, 0x2e600u, out_rad + 0u, 4, 0x41200000u); // 10.0
        w(s.memory, s.observe, 0x2e600u, out_rad + 4u, 4, 0x41200000u); // 10.0
    }
    s.gp[0] = (policy == 0u) ? 0u : 1u;
}
static void run_40b080(WorldState &s) { log_call(entry_hash(s, 0x40b080u)); s.pop(); }
static void run_405560(WorldState &s) { log_call(entry_hash(s, 0x405560u)); s.pop(); }
static void run_32b199(WorldState &s) {
    log_call(entry_hash(s, 0x32b199u));
    s.pop();
    const double d = std::bit_cast<double>(native_read64(s.memory, s.gp[4]));
    s.fp.push(static_cast<long double>(std::floor(d)));
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x48af0u) { run_48af0(s); return; }
    if (target == 0x40b080u) { run_40b080(s); return; }
    if (target == 0x405560u) { run_405560(s); return; }
    if (target == 0x32b199u) { run_32b199(s); return; }
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x404bc0u) throw std::runtime_error("Quad flush fault");
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] = 0x20022000u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put64(Memory &m, std::uint32_t addr, std::uint64_t v) {
    m.put(addr, std::uint32_t(v & 0xffffffffu));
    m.put(addr + 4u, std::uint32_t(v >> 32u));
}
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
std::uint32_t rand_f32(std::mt19937 &rng, bool allow_special) {
    if (allow_special) {
        std::mt19937_64 f(rng());
        return special_float(f);
    }
    const float v = float(int(rng() % 401) - 200) * 0.05f;
    return std::bit_cast<std::uint32_t>(v);
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0xc0u, 0x60u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    c.abi.x87_depth = std::uint32_t(rng() % 3u);

    const std::uint32_t desc = 0x20020000u;
    const std::uint32_t tags = 0x20021000u;
    const std::uint32_t tdef = 0x20024000u;
    const std::uint32_t dev = 0x20025000u;
    const std::uint32_t pb = 0x20022000u;
    const std::uint32_t cam_flags = 0x20026000u;
    fill_words(m, desc, 0x20u, rng);
    fill_words(m, tags, 0x40u, rng);
    fill_words(m, tdef, 0x40u, rng);
    fill_words(m, dev, 0x40u, rng);
    fill_words(m, pb, 0x80u, rng);

    const unsigned shape = n % 10u;
    const bool sp = (n % 29u == 0u);
    c.policy = (shape == 2u) ? 0u : ((shape == 9u && n % 19u == 18u) ? 3u : 1u);
    m.put(stack + 4u, cam_flags);
    m.put(stack + 8u, desc);
    m.put(cam_flags, (shape == 5u) ? 0x20u : (shape % 4u));
    m.put(desc + 0u, (shape == 0u) ? 0xffffffffu : 0x00010001u);
    m.put(desc + 4u, rand_f32(rng, sp));
    m.put(desc + 8u, rand_f32(rng, sp));
    m.put(desc + 0xcu, rand_f32(rng, sp));
    m.put(desc + 0x10u, 0x7fu, 1); m.put(desc + 0x11u, 0x00u, 1); m.put(desc + 0x12u, 0x00u, 1);
    m.put(desc + 0x14u, (shape == 3u) ? 0x00000000u : 0x3f800000u);

    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(tags + 1u * 16u + 8u, tdef);
    m.put(tags + 0xffffu * 16u + 8u, tdef); // when tag_h == 0xffffffffu, low16=0xffff still looks up tdef1!
    for (std::uint32_t k = 0; k < 16u; ++k) m.put(tdef + k * 4u, rand_f32(rng, sp));
    m.put(tdef + 0x10u, 0x3f800000u); // tag_radius
    m.put(tdef + 0x14u, (shape % 3u), 2); // offset mode 0, 1, 2
    m.put(tdef + 0x16u, (shape % 7u), 2); // scale idx 0..6
    m.put(tdef + 0x28u, (shape == 1u) ? 2u : (shape % 2u), 1);

    m.put(logic::kCameraFwdXAddr, 0x3f800000u);
    m.put(logic::kCameraFwdYAddr, 0x00000000u);
    m.put(logic::kCameraFwdZAddr, 0x00000000u);

    m.put(logic::kD3dDeviceGlobalPtrAddr, dev);
    m.put(dev + 0x0u, pb);
    m.put(dev + 0x4u, (shape == 8u || shape == 9u) ? pb : (pb + 0x100u));
    m.put(logic::kPushBufferMinSpaceAddr, 0x200u);
    m.put(logic::kNormalUnpackScaleAddr, 0x3c010204u);
    m.put(logic::kOneFloatAddr, 0x3f800000u);
    m.put(logic::kHalfFloatAddr, 0x3f000000u);
    m.put(logic::kScaleTbl2Addr, 0x3f800000u);
    m.put(logic::kScaleTbl3Addr, 0x3f800000u);
    m.put(logic::kScaleTbl4Addr, 0x3f800000u);
    m.put(logic::kScaleTbl5Addr, 0x3f800000u);
    m.put(logic::kScaleTbl6Addr, 0x3f800000u);
    m.put(logic::kBillboardOffsetScaleAddr, 0x3f800000u);
    m.put(logic::kMinScreenRadiusAddr, 0x3f800000u);
    m.put(logic::kMaxScreenRadiusAddr, 0x42c80000u);
    m.put(logic::kMaxQuadAreaAddr, (shape == 4u) ? 0x3f800000u : 0x461c4000u);
    m.put(logic::kMaxDepthClampAddr, 0x3f800000u);

    if (n % 23u == 22u) m.drop(desc);
    if (n % 31u == 30u) m.denied_write = pb;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2e520(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_2e520(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_QUERY_ISSUE_OCCLUSION_QUAD");
    std::mt19937 rng(0x2e520u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
