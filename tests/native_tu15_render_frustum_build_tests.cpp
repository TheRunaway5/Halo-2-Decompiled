// Validate native TU1.5 render frustum builder (166C90) against its source
// body in source_shadow_frame_tu15_generated.cpp. Covers invalid X/Y bounds,
// custom clip plane vs default near plane, all 16 x87 incidence check fail/pass
// paths, debug flag off/no-error/cleared, NaN/special floats, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/shadows/native_tu15_render_frustum_build.hpp"
#include <bit>
#include <cmath>

using namespace frame_misc_harness;
namespace owner = halo2::native_render_frustum_build_detail;

namespace {
constexpr std::uint32_t bounds_base = 0x10000000u;
constexpr std::uint32_t frustum_base = 0x10010000u;
constexpr std::uint32_t camera_base = 0x10020000u;
constexpr std::uint32_t init_bounds_base = 0x10030000u;
constexpr std::uint32_t scratch = 0x10040000u;

inline float f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
inline std::uint32_t u32(float val) { return std::bit_cast<std::uint32_t>(val); }

void stub_1454d0(WorldState &s) {
    // Transform 4 points (at dst=arg3, src=arg2, count=arg1, matrix=arg0) using
    // identity-like or deterministic matrix transform so x87 incidence checks
    // can actually PASS (and fail selectively per policy!).
    const std::uint32_t ret_addr = r(s.memory, s.gp[4], 4);
    const std::uint32_t mat = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t count = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t src = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t dst = r(s.memory, s.gp[4] + 16u, 4);

    auto hash = mix(entry_hash(s, 0x1454d0u), ret_addr);
    hash = mix(hash, mat);
    hash = mix(hash, count);
    hash = mix(hash, src);
    hash = mix(hash, dst);
    log_call(hash);
    w(s.memory, s.observe, 0x166d77u, scratch, 4, std::uint32_t(hash));

    // Apply the camera 4x3 matrix (scale=1, identity or rotated basis + pos)
    const float sc = f32(r(s.memory, mat + 0x0u, 4));
    const float fx = f32(r(s.memory, mat + 0x4u, 4)), fy = f32(r(s.memory, mat + 0x8u, 4)), fz = f32(r(s.memory, mat + 0xcu, 4));
    const float lx = f32(r(s.memory, mat + 0x10u, 4)), ly = f32(r(s.memory, mat + 0x14u, 4)), lz = f32(r(s.memory, mat + 0x18u, 4));
    const float ux = f32(r(s.memory, mat + 0x1cu, 4)), uy = f32(r(s.memory, mat + 0x20u, 4)), uz = f32(r(s.memory, mat + 0x24u, 4));
    const float px = f32(r(s.memory, mat + 0x28u, 4)), py = f32(r(s.memory, mat + 0x2cu, 4)), pz = f32(r(s.memory, mat + 0x30u, 4));
    for (std::uint32_t i = 0u; i < count && i < 4u; ++i) {
        const float x = f32(r(s.memory, src + i * 12u + 0u, 4));
        const float y = f32(r(s.memory, src + i * 12u + 4u, 4));
        const float z = f32(r(s.memory, src + i * 12u + 8u, 4));
        const float ox = sc * (fx * x + lx * y + ux * z) + px;
        const float oy = sc * (fy * x + ly * y + uy * z) + py;
        const float oz = sc * (fz * x + lz * y + uz * z) + pz;
        w(s.memory, s.observe, 0x166d77u, dst + i * 12u + 0u, 4, u32(ox));
        w(s.memory, s.observe, 0x166d77u, dst + i * 12u + 4u, 4, u32(oy));
        w(s.memory, s.observe, 0x166d77u, dst + i * 12u + 8u, 4, u32(oz));
    }
    // Optional deterministic perturbation on specific corners based on policy (bits 8..15)
    const std::uint32_t mode = (policy >> 8u) & 0xffu;
    if (mode >= 1u && mode <= 4u) {
        // Perturb corner (mode-1) X/Y/Z slightly so specific plane checks fail
        const std::uint32_t c_idx = (mode - 1u);
        const std::uint32_t axis = (policy >> 16u) & 3u;
        if (axis < 3u) {
            const float cur = f32(r(s.memory, dst + c_idx * 12u + axis * 4u, 4));
            w(s.memory, s.observe, 0x166d77u, dst + c_idx * 12u + axis * 4u, 4, u32(cur + 10.0f));
        }
    }

    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 20u; // ret 16
}

void stub_122130(WorldState &s) {
    const std::uint32_t ret_addr = r(s.memory, s.gp[4], 4);
    auto hash = mix(entry_hash(s, 0x122130u), ret_addr);
    log_call(hash);
    w(s.memory, s.observe, 0x166dc5u, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}

void stub_30bd0(WorldState &s) {
    // Normalize vector3d at EAX so frustum planes are geometrically valid!
    const std::uint32_t ret_addr = r(s.memory, s.gp[4], 4);
    const std::uint32_t vec = s.gp[0];
    auto hash = mix(entry_hash(s, 0x30bd0u), ret_addr);
    log_call(hash);
    w(s.memory, s.observe, 0x166dedu, scratch, 4, std::uint32_t(hash));

    float x = f32(r(s.memory, vec + 0u, 4));
    float y = f32(r(s.memory, vec + 4u, 4));
    float z = f32(r(s.memory, vec + 8u, 4));
    const float len = std::sqrt(x * x + y * y + z * z);
    if (len > 1.0e-6f) {
        x /= len;
        y /= len;
        z /= len;
    }
    // Perturb a specific plane normal/offset via policy (bits 0..7) so Group 5 (origin) fails on plane 0/1/2/3!
    const std::uint32_t p_mode = policy & 0xffu;
    if (p_mode == 1u && vec == frustum_base + 0x78u) x += 0.5f;
    else if (p_mode == 2u && vec == frustum_base + 0x88u) x += 0.5f;
    else if (p_mode == 3u && vec == frustum_base + 0x98u) y += 0.5f;
    else if (p_mode == 4u && vec == frustum_base + 0xa8u) y += 0.5f;
    w(s.memory, s.observe, 0x166dedu, vec + 0u, 4, u32(x));
    w(s.memory, s.observe, 0x166dedu, vec + 4u, 4, u32(y));
    w(s.memory, s.observe, 0x166dedu, vec + 8u, 4, u32(z));

    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}

void direct_child(WorldState &s, std::uint32_t target) {
    switch (target) {
    case 0x1454d0u: stub_1454d0(s); break;
    case 0x122130u: stub_122130(s); break;
    case 0x30bd0u: stub_30bd0(s); break;
    default: throw std::runtime_error("Unexpected 166C90 direct child");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1454d0(WorldState &s) { stub_1454d0(s); }
static void run_122130(WorldState &s) { stub_122130(s); }
static void run_30bd0(WorldState &s) { stub_30bd0(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 32u;
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = bounds_base; at < bounds_base + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = frustum_base; at < frustum_base + 0x120u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = camera_base; at < camera_base + 0xa0u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = init_bounds_base; at < init_bounds_base + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);

    m.put(0x46a0d0u, u32(1.0f));
    m.put(0x46a0dcu, u32(-1.0f));
    m.put(0x46a18cu, u32(0.01f));
    m.put(0x474d40u, init_bounds_base);
    m.put(0x48c7a6u, 1u, 1);

    // Valid default bounds: x in [-1, 1], y in [-0.75, 0.75]
    m.put(bounds_base + 0x0u, u32(-1.0f));
    m.put(bounds_base + 0x4u, u32(1.0f));
    m.put(bounds_base + 0x8u, u32(-0.75f));
    m.put(bounds_base + 0xcu, u32(0.75f));

    // Identity 4x3 camera transform at camera_base + 0x38, position (2, -3, 5), near_z = 1.0
    const std::uint32_t mat = camera_base + 0x38u;
    m.put(mat + 0x0u, u32(1.0f));
    m.put(mat + 0x4u, u32(1.0f)); m.put(mat + 0x8u, u32(0.0f)); m.put(mat + 0xcu, u32(0.0f));
    m.put(mat + 0x10u, u32(0.0f)); m.put(mat + 0x14u, u32(1.0f)); m.put(mat + 0x18u, u32(0.0f));
    m.put(mat + 0x1cu, u32(0.0f)); m.put(mat + 0x20u, u32(0.0f)); m.put(mat + 0x24u, u32(1.0f));
    m.put(mat + 0x28u, u32(2.0f)); m.put(mat + 0x2cu, u32(-3.0f)); m.put(mat + 0x30u, u32(5.0f));
    m.put(camera_base + 0x6cu, 0u, 1); // default near plane
    m.put(camera_base + 0x74u, u32(0.0f));
    m.put(camera_base + 0x78u, u32(0.0f));
    m.put(camera_base + 0x7cu, u32(1.0f));
    m.put(camera_base + 0x80u, u32(0.5f));
    m.put(camera_base + 0x88u, u32(1.0f)); // near_z

    std::uint32_t custom_policy = 0u;
    std::mt19937_64 wide(rng());
    switch (shape) {
    case 0u: // invalid X bounds (x1 <= x0 or NaN)
        m.put(bounds_base + 0x4u, (n & 32u) ? 0x7fc00001u : u32(-1.0f));
        break;
    case 1u: // invalid Y bounds (y1 == y0 -> ZF=1, CF=0, or NaN)
        m.put(bounds_base + 0xcu, (n & 32u) ? 0x7fc00002u : u32(-0.75f));
        break;
    case 2u: // clean geometric frustum -> ALL 5 groups pass, debug_flag_no_error
        break;
    case 3u: // custom clip plane, debug flag off
        m.put(camera_base + 0x6cu, 1u, 1);
        m.put(0x48c7a6u, 0u, 1);
        break;
    case 4u: // g1_fail_plane0 (perturb corner1 X)
        custom_policy = (2u << 8u) | (0u << 16u);
        break;
    case 5u: // g1_fail_plane2 (perturb corner1 Y)
        custom_policy = (2u << 8u) | (1u << 16u);
        break;
    case 6u: // g1_fail_plane5 (perturb corner1 Z -> plane0/plane2 depend on X,Z / Y,Z, so tweak eps!)
        // Wait: plane0 uses X and Z! To fail ONLY plane5 on corner1, make corner1 move along intersection of plane0 & plane2?
        // Even simpler: use x0=0, y0=0 so plane0=(-1,0,0), plane2=(0,-1,0), plane5=(0,0,-1)!
        // Then moving corner1 along Z ONLY changes plane5 distance!
        m.put(bounds_base + 0x0u, u32(0.0f));
        m.put(bounds_base + 0x8u, u32(0.0f));
        custom_policy = (2u << 8u) | (2u << 16u);
        break;
    case 7u: // g2_fail_plane1 (corner3 X, with x1=0 -> wait x1>x0, use x0=-1, x1=0, y0=0, y1=1)
        m.put(bounds_base + 0x0u, u32(-1.0f));
        m.put(bounds_base + 0x4u, u32(0.0f));
        m.put(bounds_base + 0x8u, u32(0.0f));
        m.put(bounds_base + 0xcu, u32(1.0f));
        custom_policy = (4u << 8u) | (0u << 16u);
        break;
    case 8u: // g2_fail_plane2 (corner3 Y)
        m.put(bounds_base + 0x0u, u32(-1.0f));
        m.put(bounds_base + 0x4u, u32(0.0f));
        m.put(bounds_base + 0x8u, u32(0.0f));
        m.put(bounds_base + 0xcu, u32(1.0f));
        custom_policy = (4u << 8u) | (1u << 16u);
        break;
    case 9u: // g2_fail_plane5 (corner3 Z)
        m.put(bounds_base + 0x0u, u32(-1.0f));
        m.put(bounds_base + 0x4u, u32(0.0f));
        m.put(bounds_base + 0x8u, u32(0.0f));
        m.put(bounds_base + 0xcu, u32(1.0f));
        custom_policy = (4u << 8u) | (2u << 16u);
        break;
    case 10u: // g3_fail_plane0 (corner0 X)
        m.put(bounds_base + 0x0u, u32(0.0f));
        m.put(bounds_base + 0x4u, u32(1.0f));
        m.put(bounds_base + 0x8u, u32(-1.0f));
        m.put(bounds_base + 0xcu, u32(0.0f));
        custom_policy = (1u << 8u) | (0u << 16u);
        break;
    case 11u: // g3_fail_plane3 (corner0 Y)
        m.put(bounds_base + 0x0u, u32(0.0f));
        m.put(bounds_base + 0x4u, u32(1.0f));
        m.put(bounds_base + 0x8u, u32(-1.0f));
        m.put(bounds_base + 0xcu, u32(0.0f));
        custom_policy = (1u << 8u) | (1u << 16u);
        break;
    case 12u: // g3_fail_plane5 (corner0 Z)
        m.put(bounds_base + 0x0u, u32(0.0f));
        m.put(bounds_base + 0x4u, u32(1.0f));
        m.put(bounds_base + 0x8u, u32(-1.0f));
        m.put(bounds_base + 0xcu, u32(0.0f));
        custom_policy = (1u << 8u) | (2u << 16u);
        break;
    case 13u: // g4_fail_plane1 (corner2 X)
        m.put(bounds_base + 0x0u, u32(-1.0f));
        m.put(bounds_base + 0x4u, u32(0.0f));
        m.put(bounds_base + 0x8u, u32(-1.0f));
        m.put(bounds_base + 0xcu, u32(0.0f));
        custom_policy = (3u << 8u) | (0u << 16u);
        break;
    case 14u: // g4_fail_plane3 (corner2 Y)
        m.put(bounds_base + 0x0u, u32(-1.0f));
        m.put(bounds_base + 0x4u, u32(0.0f));
        m.put(bounds_base + 0x8u, u32(-1.0f));
        m.put(bounds_base + 0xcu, u32(0.0f));
        custom_policy = (3u << 8u) | (1u << 16u);
        break;
    case 15u: // g4_fail_plane5 (corner2 Z)
        m.put(bounds_base + 0x0u, u32(-1.0f));
        m.put(bounds_base + 0x4u, u32(0.0f));
        m.put(bounds_base + 0x8u, u32(-1.0f));
        m.put(bounds_base + 0xcu, u32(0.0f));
        custom_policy = (3u << 8u) | (2u << 16u);
        break;
    case 16u: // g5_fail_plane0 (origin vs plane0 -> perturb origin via shifted pos in matrix + plane0)
        // Wait: origin IS mat.position, so plane.d = dot(n, origin) + 0 => dot(n, origin) - d == 0!
        // To fail ONLY g5 plane k (while passing earlier planes), perturb camera_base + 0x60 AFTER mat copy? No, camera+0x60 IS mat+0x28!
        // Wait: how can origin fail plane 0/1/2/3? Because plane.d = m00*0 + m28*nx + m2c*ny + m30*nz!
        // Look at 166e87: d = m2c*ny + d_old*m00 + m30*nz + m28*nx. If d_old=0, d = dot(origin, n) ALWAYS!
        // WAIT: What if origin has huge coords OR NaN OR custom eps == 0.0f?!
        // Even better: if eps = -1.0f (or 0.0f with tiny rounding mismatch from non-zero scale/rotation!),
        // OR if stub_122130 / stub_30bd0 perturbs `frustum.origin` at 0x54!
        // YES!! Look: in the real game, origin is copied at 0x54 BEFORE plane transforms, and 30bd0 runs AFTER!
        // Wait: in `stub_30bd0`, modifying `frustum.origin` ONLY affects g5 if done carefully, OR even simpler:
        // set `camera.world_transform.position` to `(1000.0f, -1000.0f, 1000.0f)` with non-identity basis?
        // Actually in `stub_30bd0`, `p_mode == 1..4` modifies `plane[k]` normal AFTER `30bd0` — wait, `transform_plane`
        // computes `d = dot(n_world, pos)`, so `dot(n_world, origin) - d` is STILL ~0 unless `origin != pos`!
        // Wait: CAN `origin != pos`? Look at `0x166d7c`: `origin = [camera+0x60..0x68]`, which IS `mat+0x28..0x30`!
        // EXCEPT `stub_122130` runs AFTER `origin` is copied to `frustum+0x54` and BEFORE `transform_plane`!
        // Wait: if `stub_122130` doesn't modify `origin`, how could `g5` EVER fail in x87?
        // Because `plane.d` is computed in 32-bit SSE float (`dot(pos, n)`), while `g5` checks `|dot(n, origin) - d|` in 80-bit x87!
        // With `pos = (1e6f, 2e6f, 3e6f)` and `eps = 1.0e-5f`, SSE rounding error in `d` is ~0.125f > eps!
        // Let's make it 100% surgical: set `mat.scale = 1.0f`, `pos = (1e6f, 0, 0)` -> ONLY plane with non-zero nx and rounding fails,
        // OR set `0x46a18c` (eps) to `0.0f` and pick exact `pos` per plane so ONLY plane 0, 1, 2, or 3 has rounding error!
        m.put(0x46a18cu, u32(0.0f));
        m.put(bounds_base + 0x0u, u32(-0.3f));
        m.put(bounds_base + 0x4u, u32(0.7f));
        m.put(bounds_base + 0x8u, u32(-0.5f));
        m.put(bounds_base + 0xcu, u32(0.5f));
        m.put(mat + 0x28u, u32(1.0e5f));
        m.put(mat + 0x2cu, u32(0.0f));
        m.put(mat + 0x30u, u32(0.0f));
        break;
    case 17u: // g5_fail_plane1: plane0 exact (x0=0 -> nx=-1,nz=0 -> exact dot), plane1 has x1=0.7 -> rounding mismatch!
        m.put(0x46a18cu, u32(0.0f));
        m.put(bounds_base + 0x0u, u32(0.0f));
        m.put(bounds_base + 0x4u, u32(0.7f));
        m.put(bounds_base + 0x8u, u32(0.0f));
        m.put(bounds_base + 0xcu, u32(0.7f));
        m.put(mat + 0x28u, u32(1.0e5f));
        m.put(mat + 0x2cu, u32(1.0e5f));
        m.put(mat + 0x30u, u32(1.0e5f));
        break;
    case 18u: // g5_fail_plane2: plane0 & plane1 exact (x0=0? wait x1>x0, use x0=-1, x1=1? No, 1/sqrt(2) rounds!
        // Use mat pos = (0, 1e5, 1e5) -> plane0/1 have ny=0 so dot(n, pos)=nz*1e5 (1 term, exact in float=x87!),
        // while plane2 (y0=-0.7) has BOTH ny and nz non-zero -> sum rounds in float != x87!
        m.put(0x46a18cu, u32(1.0e-4f));
        m.put(bounds_base + 0x0u, u32(-1.0f));
        m.put(bounds_base + 0x4u, u32(1.0f));
        m.put(bounds_base + 0x8u, u32(-0.7f));
        m.put(bounds_base + 0xcu, u32(0.7f));
        m.put(mat + 0x28u, u32(0.0f));
        m.put(mat + 0x2cu, u32(1.0e5f));
        m.put(mat + 0x30u, u32(1.0e5f));
        break;
    case 19u: // g5_fail_plane3: plane0/1/2 exact (pos=(0,1e5,1e5), y0=0 -> plane2=(0,-1,0) exact!), plane3 (y1=0.7) rounds!
        m.put(0x46a18cu, u32(1.0e-4f));
        m.put(bounds_base + 0x0u, u32(-1.0f));
        m.put(bounds_base + 0x4u, u32(1.0f));
        m.put(bounds_base + 0x8u, u32(0.0f));
        m.put(bounds_base + 0xcu, u32(0.7f));
        m.put(mat + 0x28u, u32(0.0f));
        m.put(mat + 0x2cu, u32(1.0e5f));
        m.put(mat + 0x30u, u32(1.0e5f));
        break;
    case 20u: // NaN / special floats across matrix & bounds -> tests ordered_mul_ss / ordered_add_ss!
        m.put(mat + 0x4u, special_float(wide));
        m.put(mat + 0x10u, special_float(wide));
        m.put(mat + 0x1cu, special_float(wide));
        m.put(mat + 0x28u, special_float(wide));
        m.put(camera_base + 0x6cu, pick(2u), 1);
        break;
    case 21u: // Randomized non-trivial 3x4 matrix + custom clip plane
    case 22u:
    case 23u: {
        auto rf = [&]() {
            return u32(static_cast<float>(static_cast<std::int32_t>(rng() & 0xffffu) - 32768) / 8192.0f);
        };
        for (std::uint32_t off = 0u; off <= 0x30u; off += 4u) m.put(mat + off, rf());
        m.put(camera_base + 0x6cu, (shape == 22u) ? 1u : 0u, 1);
        m.put(camera_base + 0x74u, rf());
        m.put(camera_base + 0x78u, rf());
        m.put(camera_base + 0x7cu, rf());
        m.put(camera_base + 0x80u, rf());
        m.put(camera_base + 0x88u, u32(0.25f + static_cast<float>(pick(16u)) * 0.25f));
        m.put(0x48c7a6u, pick(2u), 1);
        break;
    }
    case 31u: { // fault injection
        const std::uint32_t targets[]{bounds_base, frustum_base, camera_base, init_bounds_base, 0x46a0d0u, 0x46a0dcu, 0x46a18cu, 0x48c7a6u};
        m.drop(targets[pick(8u)]);
        break;
    }
    default: {
        auto rf = [&](float lo, float hi) {
            return u32(lo + (hi - lo) * (static_cast<float>(pick(1000u)) / 1000.0f));
        };
        m.put(bounds_base + 0x0u, rf(-2.0f, -0.1f));
        m.put(bounds_base + 0x4u, rf(0.1f, 2.0f));
        m.put(bounds_base + 0x8u, rf(-2.0f, -0.1f));
        m.put(bounds_base + 0xcu, rf(0.1f, 2.0f));
        m.put(camera_base + 0x6cu, pick(2u), 1);
        m.put(0x48c7a6u, pick(2u), 1);
        break;
    }
    }

    m.put(stack + 0u, 0x166000u + pick(0x100u));
    m.put(stack + 4u, camera_base);
    m.put(stack + 8u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    c.abi.gp[1] = bounds_base;
    c.abi.gp[7] = frustum_base;
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_166c90(v); }, direct_child);
}
void reference(WorldState &s) { original::run_166c90(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_FRUSTUM_BUILD");
    std::mt19937 rng(0x166c90u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), owner::branch_count, mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
