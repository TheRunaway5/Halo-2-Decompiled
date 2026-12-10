// Validate native TU1.5 render visibility batch submitter (2CBD0) against its
// source body in source_shadow_frame. Covers cap/group rollback, bucket max
// update/skip, full/near/30270 plane paths, object slot cap, LOD floor (<0,
// >255, 16AC0), alt/base draw-context alpha clamping, 44930/2CFE0/449D0
// rollback & commit, secondary count increment, bit-6 135DC0 pass resolution
// & null fallback, dual-NaN SSE ordering, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/shadows/native_tu15_render_visibility_batch_submit.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_render_visibility_batch_submit_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static constexpr std::uint32_t pass_meta_buf = 0x10180000u;

static void run_16ac0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x16ac0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = (h & 0xffffff00u) | (h & 0xffu);
    s.gp[1] = h ^ 0x11112222u;
    s.gp[2] = h ^ 0x33334444u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_44930(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x44930u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = pass_meta_buf;
    s.gp[1] = h ^ 0x22223333u;
    s.gp[2] = h ^ 0x44445555u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_2cfe0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x2cfe0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = (h & 7u);
    s.gp[1] = h ^ 0x55556666u;
    s.gp[2] = h ^ 0x77778888u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_449d0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x449d0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = ((policy & 1u) != 0u) ? 0u : 1u;
    s.gp[1] = h ^ 0x88889999u;
    s.gp[2] = h ^ 0xaaaabbbbu;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_135dc0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x135dc0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = ((policy & 2u) != 0u) ? 0u : (0x30000000u | (h & 0xffffu));
    s.gp[1] = h ^ 0xccccddddu;
    s.gp[2] = h ^ 0xeeeeffffu;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x30270u || site != 0x2cd49u || tail) {
        throw std::logic_error("Unexpected 2CBD0 dispatched child");
    }
    std::uint64_t ch = entry_hash(s, target);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    // Write plane floats into [esi + 0..12]
    for (std::uint32_t off = 0u; off < 16u; off += 4u) {
        w(s.memory, s.observe, 0x30271u, s.gp[6] + off, 4, h ^ (off * 0x10101u));
    }
    s.gp[0] = h;
    s.gp[1] = h ^ 0x12341234u;
    s.gp[2] = h ^ 0x56785678u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 4u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t draw_ctx_buf = 0x10100000u;
constexpr std::uint32_t center_buf = 0x10110000u;
constexpr std::uint32_t rglob_buf = 0x10120000u;

inline std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 24u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x60u; at < stack + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = draw_ctx_buf; at < draw_ctx_buf + 0x90u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = center_buf; at < center_buf + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = original::pass_meta_buf; at < original::pass_meta_buf + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(rglob_buf + 0x2a78u, 0u);

    // Batch table entries 0..3, bucket table entries 0..3, object tables, globals
    const std::uint32_t batch_idx = rng() % 4u;
    const std::uint32_t b_addr = 0x4c6958u + batch_idx * 0x20u;
    for (auto at = b_addr; at < b_addr + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t k = 0; k < 4u; ++k) {
        const std::uint32_t bk = 0x4cdd4cu + k * 0x24u;
        for (auto at = bk; at < bk + 0x24u; at += 4u) m.put(at, std::uint32_t(rng()));
    }
    m.put(0x4cd398u, batch_idx);
    m.put(0x4cd39cu, 7u);
    m.put(0x4cd3a0u, rglob_buf);
    m.put(0x4cd3a4u + batch_idx, 0u, 1);
    m.put(0x4cd6f6u + batch_idx, 0u, 1);
    m.put(0x4cdd48u, 5u);
    m.put(0x4cda48u + 5u * 4u, 0u);
    m.put(0x4ce1ccu, 2u);
    m.put(0x515ef0u, 0u, 1);
    m.put(0x515ef1u, 0u, 1);
    m.put(0x44aac8u, fbits(-1.0f));
    m.put(0x45695cu, fbits(1.0f));
    m.put(0x46a0e8u, fbits(0.0f));
    m.put(0x46a130u, fbits(255.0f));
    m.put(0x46a26cu, fbits(255.0f));

    m.put(original::pass_meta_buf + 0x14u, 3u, 2);
    m.put(original::pass_meta_buf + 0x24u, 4u, 2);

    std::uint32_t group_idx = 5u;
    std::uint32_t shader_pass = 12u;
    std::uint32_t batch_type = 2u;
    std::uint32_t flags_packed = 0x40u; // bit 6 set by default
    std::uint32_t bucket_slot = 2u;     // extends max (2+1=3 > 2)
    std::uint32_t dctx = draw_ctx_buf;
    std::uint32_t obj_h = 0xaa000001u;
    std::uint32_t lod_alpha = fbits(0.5f);
    std::uint32_t force_full = 0u;
    std::uint32_t force_near = 0u;
    std::uint32_t use_alt = 0u;
    std::uint32_t alt_alpha = fbits(0.5f);
    std::uint32_t base_alpha = fbits(0.5f);
    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        m.put(0x4cd398u, ((index / 24u) & 1u) ? 0x353u : 0x352u); // cap reached / exceeded -> early rollback
    } else if (shape == 1u) {
        group_idx = 0xffffffffu; // invalid group -> early rollback
    } else if (shape == 2u) {
        bucket_slot = 0x1fu; // invalid bucket -> skip both bucket blocks
    } else if (shape == 3u) {
        bucket_slot = 0u; // bucket+1 <= max (kept)
        obj_h = 0xffffffffu; // invalid obj handle -> skip bucket pop, obj reg, alpha
    } else if (shape == 4u) {
        force_full = 1u; // bucket force full LOD
        m.put(0x4cdd48u, 0xc0u); // obj cap reached
    } else if (shape == 5u) {
        m.put(0x515ef0u, 1u, 1); // global force full LOD
    } else if (shape == 6u) {
        force_near = 1u; // bucket force near LOD
    } else if (shape == 7u) {
        m.put(0x515ef1u, 1u, 1); // global force near LOD
    } else if (shape == 8u) {
        lod_alpha = fbits(-0.5f); // floor negative -> 0
        use_alt = 1u;
        alt_alpha = fbits(-0.2f); // alpha_alt_neg
    } else if (shape == 9u) {
        lod_alpha = fbits(2.0f); // floor > 255 -> 255
        use_alt = 1u;
        alt_alpha = fbits(2.0f); // alpha_alt_over_255
    } else if (shape == 10u) {
        use_alt = 1u;
        alt_alpha = fbits(0.5f); // alpha_alt_in_range
    } else if (shape == 11u) {
        base_alpha = fbits(-0.3f); // alpha_base_neg
    } else if (shape == 12u) {
        base_alpha = fbits(2.0f); // alpha_base_over_255
    } else if (shape == 13u) {
        dctx = 0u; // dctx null -> skip alpha + dctx_2cfe0_null
    } else if (shape == 14u) {
        custom_policy = 1u; // 449d0 returns 0 -> rollback!
        override_policy = true;
    } else if (shape == 15u) {
        m.put(rglob_buf + 0x2a78u, 1u); // rglob flag nonzero -> skip inc
        flags_packed = 0x00u;           // bit 6 clear -> early finish
    } else if (shape == 16u) {
        m.put(original::pass_meta_buf + 0x24u, 0u, 2); // extra_index == 0 -> skip 135dc0 -> null fallback!
    } else if (shape == 17u) {
        custom_policy = 2u; // 135dc0 returns 0 -> null fallback!
        override_policy = true;
    } else if (shape == 18u) {
        // Dual-NaN SSE ordering stress for lod_alpha / alt_alpha / base_alpha!
        lod_alpha = 0x7fc00101u;
        m.put(0x46a130u, 0x7fc00202u);
        use_alt = (index / 24u) % 2u;
        alt_alpha = 0x7fc00303u;
        base_alpha = 0x7fc00404u;
        m.put(0x46a26cu, 0x7fc00505u);
    } else if (shape == 19u) {
        // Memory faults
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x4cd398u);
        else if (drop == 1u) m.drop(b_addr);
        else if (drop == 2u) m.drop(draw_ctx_buf);
        else if (drop == 3u) m.drop(0x4cd3a0u);
        else m.drop(original::pass_meta_buf);
    } else if (shape == 20u) {
        // Boundary batch_idx == 0x351 (< max_batches == 0x352)
        const std::uint32_t last_b = 0x351u;
        const std::uint32_t last_addr = 0x4c6958u + last_b * 0x20u;
        for (auto at = last_addr; at < last_addr + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
        m.put(0x4cd398u, last_b);
        m.put(0x4cd3a4u + last_b, 0u, 1);
        m.put(0x4cd6f6u + last_b, 0u, 1);
    } else if (shape == 21u) {
        // Boundary obj_count == 0xbf (< max_objects == 0xc0)
        m.put(0x4cdd48u, 0xbfu);
        m.put(0x4cda48u + 0xbfu * 4u, 0u);
    } else if (shape == 22u) {
        // Boundary valid bucket_slot == 0x1e (< invalid_bucket == 0x1f)
        bucket_slot = 0x1eu;
        const std::uint32_t bk = 0x4cdd4cu + bucket_slot * 0x24u;
        for (auto at = bk; at < bk + 0x24u; at += 4u) m.put(at, std::uint32_t(rng()));
    }

    m.put(stack + 0x00u, 0x22223333u);
    m.put(stack + 0x04u, flags_packed);
    m.put(stack + 0x08u, 0xbb000001u); // geom_key
    m.put(stack + 0x0cu, 0x11223344u); // vertex_data
    m.put(stack + 0x10u, 0x00000005u); // mat_flags
    m.put(stack + 0x14u, dctx);
    m.put(stack + 0x18u, 0x1234u);     // sort_key
    m.put(stack + 0x1cu, 0x5au);       // sub_index
    m.put(stack + 0x20u, 0x55667788u); // extra_ptr
    m.put(stack + 0x24u, obj_h);
    m.put(stack + 0x28u, lod_alpha);
    m.put(stack + 0x2cu, bucket_slot);
    m.put(stack + 0x30u, 0x99aabbcdu); // render_data
    m.put(stack + 0x34u, force_full);
    m.put(stack + 0x38u, force_near);
    m.put(stack + 0x3cu, use_alt);
    m.put(stack + 0x40u, alt_alpha);
    m.put(stack + 0x44u, base_alpha);
    m.put(stack + 0x48u, fbits(0.125f)); // depth_bias
    m.put(stack + 0x4cu, 0x0bu);         // nibble_flags
    m.put(stack + 0x50u, center_buf);
    m.put(stack + 0x54u, fbits(3.5f));   // bounds_radius

    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    c.abi.gp[0] = group_idx;
    c.abi.gp[1] = shader_pass;
    c.abi.gp[2] = batch_type;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_2cbd0(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x16ac0u: original::run_16ac0(v); break;
            case 0x44930u: original::run_44930(v); break;
            case 0x2cfe0u: original::run_2cfe0(v); break;
            case 0x449d0u: original::run_449d0(v); break;
            default: original::run_135dc0(v); break;
            }
        },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        });
}
void reference(WorldState &s) { original::run_2cbd0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_VISIBILITY_BATCH_SUBMIT");
    std::mt19937 rng(0x2cbd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
