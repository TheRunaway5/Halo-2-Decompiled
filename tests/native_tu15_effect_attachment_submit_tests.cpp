// Validate native TU1.5 effect attachment submission (17C710) against its
// source body in source_lens_flare. Covers all 37 branch outcomes, both direct
// children (3E9B0, 2DB80) and all 6 dispatched children (158290, 17DCE0,
// 17DD50, 17F8A0, 42840, C6120), 3x3+T node matrix transforms, lens/MGS2/tdtl
// attenuation clamps, 64-lens cap, dual-NaN scalar SSE, bit-15 handles, and
// memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_attachment_submit.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_attachment_submit_detail;

namespace {
constexpr std::uint32_t tags_base = 0x10000000u;
constexpr std::uint32_t effect_def_mem = 0x10200000u;
constexpr std::uint32_t events_mem = 0x10210000u;
constexpr std::uint32_t parts_mem = 0x10220000u;
constexpr std::uint32_t effect_mem = 0x10230000u;
constexpr std::uint32_t loc_mem = 0x10240000u;
constexpr std::uint32_t def_color_mem = 0x10250000u;
constexpr std::uint32_t lens_tag_mem = 0x10260000u;
constexpr std::uint32_t mgs2_tag_mem = 0x10261000u;
constexpr std::uint32_t mgs2_block_mem = 0x10262000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned case_shape = 0;

unsigned arg_count(std::uint32_t target) {
    if (target == 0x17dce0u) return 3u;
    if (target == 0x2db80u) return 9u;
    if (target == 0x42840u) return 4u;
    if (target == 0xc6120u) return 2u;
    return 0u; // 158290, 17dd50, 17f8a0, 3e9b0
}

void stub(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    const auto args = arg_count(target);
    for (unsigned k = 1u; k <= args; ++k) h = mix(h, r(s.memory, s.gp[4] + 4u * k));
    log_call(h);

    std::mt19937_64 rng(h);
    std::uint32_t answer = std::uint32_t(rng());
    if (target == 0x158290u) {
        answer = (case_shape == 5u) ? 0u : 1u;
    } else if (target == 0x17dce0u) {
        const std::uint32_t h_ptr = r(s.memory, s.gp[4] + 8u);
        const std::uint32_t cur = r(s.memory, h_ptr);
        if (cur == 0u) {
            answer = 0u;
        } else {
            w(s.memory, s.observe, 0x17dce1u, h_ptr, 4, cur - 1u);
            answer = loc_mem;
        }
    } else if (target == 0x17dd50u) {
        const std::uint32_t mptr = s.gp[1];
        const std::uint32_t sc_bits = (case_shape == 21u) ? 0x7fc001ffu : u((case_shape == 8u) ? 1.0f : 1.5f);
        w(s.memory, s.observe, 0x17dd51u, mptr, 4, sc_bits);
        const float mat[12]{
            0.8f, 0.2f, -0.1f,
            -0.2f, 0.9f, 0.1f,
            0.1f, -0.1f, 0.95f,
            1.25f, -2.5f, 3.75f
        };
        for (unsigned k = 0; k < 12u; ++k) {
            std::uint32_t val = u(mat[k]);
            if (case_shape == 21u) {
                if (k == 6u || k == 8u) val = u(1.0f);
                else if (k == 0u || k == 2u || k == 3u || k == 5u || k == 11u) val = u(0.0f);
                else val = 0x7fc00100u + k;
            }
            w(s.memory, s.observe, 0x17dd52u + k, mptr + 4u + k * 4u, 4, val);
        }
    } else if (target == 0x17f8a0u) {
        s.xmm[0] = _mm_set_ss(0.25f);
    }

    w(s.memory, s.observe, target + 2u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = answer;
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 4u + 4u * args;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static void run_3e9b0(WorldState &s) { stub(s, 0x3e9b0u); }
static void run_2db80(WorldState &s) { stub(s, 0x2db80u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x158290u || target == 0x17dce0u || target == 0x17dd50u ||
        target == 0x17f8a0u || target == 0x42840u || target == 0xc6120u) {
        stub(s, target);
    } else {
        throw std::runtime_error("Unbound effect attachment submit dispatch target");
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
template<class Mem>
void put_part(Mem &m, unsigned idx, std::uint32_t tag_group, std::uint32_t tag_datum,
              std::int16_t loc_idx, std::uint8_t fl30, std::uint8_t fl34) {
    const std::uint32_t p = parts_mem + idx * 0x38u;
    m.put(p + 0x04u, std::uint16_t(loc_idx), 2);
    m.put(p + 0x0cu, tag_group);
    m.put(p + 0x10u, tag_datum);
    m.put(p + 0x30u, fl30, 1);
    m.put(p + 0x34u, fl34, 1);
}

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = index % 24u;
    case_shape = shape;
    const std::uint32_t sp = 0x20020000u + pick(16u) * 4u;

    m.put(0x4f0414u, tags_base);
    m.put(0x4c66f8u, 0x00010001u);
    m.put(0x474c2cu, def_color_mem);
    m.put(0x46a0d0u, u(1.0f));

    m.put(def_color_mem + 4u, u(0.8f));
    m.put(def_color_mem + 8u, u(0.6f));
    m.put(def_color_mem + 12u, u(0.4f));

    // Tag table entries (including bit-15 index on shape 21).
    const std::uint32_t eff_tag_idx = (shape == 21u) ? 0x8001u : 1u;
    const std::uint32_t lens_tag_idx = (shape == 21u) ? 0x8002u : 2u;
    const std::uint32_t mgs2_tag_idx = (shape == 21u) ? 0x8003u : 3u;
    m.put(tags_base + eff_tag_idx * 16u + 8u, effect_def_mem);
    m.put(tags_base + lens_tag_idx * 16u + 8u, lens_tag_mem);
    m.put(tags_base + mgs2_tag_idx * 16u + 8u, mgs2_tag_mem);

    m.put(lens_tag_mem + 0x3cu, std::uint16_t(3u), 2);
    m.put(mgs2_tag_mem + 8u, 1u);
    m.put(mgs2_tag_mem + 12u, mgs2_block_mem);
    m.put(mgs2_block_mem, std::uint8_t(0u), 1);

    // Effect definition + event 0.
    m.put(effect_def_mem + 0x0cu, 4u); // loc_count
    m.put(effect_def_mem + 0x18u, events_mem);

    std::int32_t part_count = 1;
    std::uint32_t owner_obj = 0xffffffffu;
    std::uint32_t loc_iters = 1u;
    float age = 0.4f;
    float duration = 1.0f;
    std::int16_t node_idx = -1;

    // Default location struct.
    m.put(loc_mem + 0x0cu, u(1.0f));
    m.put(loc_mem + 0x10u, u(0.0f));
    m.put(loc_mem + 0x14u, u(0.0f));
    m.put(loc_mem + 0x24u, u(0.0f));
    m.put(loc_mem + 0x28u, u(0.0f));
    m.put(loc_mem + 0x2cu, u(1.0f));
    m.put(loc_mem + 0x30u, u(2.0f));
    m.put(loc_mem + 0x34u, u(-1.0f));
    m.put(loc_mem + 0x38u, u(0.5f));

    // Default part 0: 'lens'
    put_part(m, 0, 0x6c656e73u, (0x1000u << 16u) | lens_tag_idx, 0, 0u, 0u);

    switch (shape) {
    case 0: // no_parts
        part_count = 0;
        break;
    case 1: // part_tag_other, part_datum_none, loc_idx_neg, loc_idx_oob
        part_count = 4;
        put_part(m, 0, 0x70617274u, 0x00010002u, 0, 0u, 0u);
        put_part(m, 1, 0x6c656e73u, 0xffffffffu, 0, 0u, 0u);
        put_part(m, 2, 0x4d475332u, (0x1000u << 16u) | mgs2_tag_idx, -1, 0u, 0u);
        put_part(m, 3, 0x7464746cu, 0x00010004u, 4, 0u, 0u);
        break;
    case 2: // owner_obj_none + loc_first_null
        owner_obj = 0xffffffffu;
        loc_iters = 0u;
        break;
    case 3: // owner_obj_mismatch + scale_flag_set + mul_flag_set
        owner_obj = 0x00020002u;
        put_part(m, 0, 0x6c656e73u, (0x1000u << 16u) | lens_tag_idx, 0, 0x20u, 0x20u);
        break;
    case 4: // mode_158290_nonzero
        owner_obj = 0x00010001u;
        break;
    case 5: // mode_158290_zero + loc_next_present
        owner_obj = 0x00010001u;
        loc_iters = 2u;
        break;
    case 6: // lens_dur_zero
        duration = 0.0f;
        break;
    case 7: // lens_clamp_lo (age > dur -> 1 - age/dur < 0)
        age = 2.0f; duration = 1.0f;
        break;
    case 8: // node_scale_one + lens_clamp_hi (age < 0 -> 1 - age/dur > 1)
        node_idx = 0;
        age = -0.5f; duration = 1.0f;
        break;
    case 9: // node_scale_other + lens_clamp_mid
        node_idx = 1;
        age = 0.3f; duration = 1.0f;
        break;
    case 10: // lens_cap_reached (65 locations -> 64 submitted, 65th hits cap)
        loc_iters = 65u;
        duration = 0.0f;
        break;
    case 11: // mgs2_dur_zero
        put_part(m, 0, 0x4d475332u, (0x1000u << 16u) | mgs2_tag_idx, 0, 0u, 0u);
        duration = 0.0f;
        break;
    case 12: // mgs2_blocks_empty
        put_part(m, 0, 0x4d475332u, (0x1000u << 16u) | mgs2_tag_idx, 0, 0u, 0u);
        m.put(mgs2_tag_mem + 8u, 0u);
        break;
    case 13: // mgs2_block_flag10
        put_part(m, 0, 0x4d475332u, (0x1000u << 16u) | mgs2_tag_idx, 0, 0u, 0u);
        m.put(mgs2_block_mem, std::uint8_t(0x10u), 1);
        break;
    case 14: // mgs2_clamp_lo
        put_part(m, 0, 0x4d475332u, (0x1000u << 16u) | mgs2_tag_idx, 0, 0u, 0u);
        age = 2.0f; duration = 1.0f;
        break;
    case 15: // mgs2_clamp_hi
        put_part(m, 0, 0x4d475332u, (0x1000u << 16u) | mgs2_tag_idx, 0, 0u, 0u);
        age = -0.5f; duration = 1.0f;
        break;
    case 16: // mgs2_clamp_mid
        put_part(m, 0, 0x4d475332u, (0x1000u << 16u) | mgs2_tag_idx, 0, 0u, 0u);
        age = 0.25f; duration = 1.0f;
        break;
    case 17: // tdtl_dur_nonpos
        put_part(m, 0, 0x7464746cu, 0x00010004u, 0, 0u, 0u);
        duration = 0.0f;
        break;
    case 18: // tdtl_clamp_lo
        put_part(m, 0, 0x7464746cu, 0x00010004u, 0, 0u, 0u);
        age = 2.0f; duration = 1.0f;
        break;
    case 19: // tdtl_clamp_hi
        put_part(m, 0, 0x7464746cu, 0x00010004u, 0, 0u, 0u);
        age = -0.5f; duration = 1.0f;
        break;
    case 20: // tdtl_clamp_mid
        put_part(m, 0, 0x7464746cu, 0x00010004u, 0, 0u, 0u);
        age = 0.4f; duration = 1.0f;
        break;
    case 21: // dual-NaN scalar SSE in matrix + color + bit-15 tag handles
        node_idx = 2;
        part_count = 2;
        put_part(m, 0, 0x6c656e73u, (0x2000u << 16u) | lens_tag_idx, 0, 0x20u, 0x20u);
        put_part(m, 1, 0x4d475332u, (0x2000u << 16u) | mgs2_tag_idx, 0, 0u, 0u);
        m.put(loc_mem + 0x0cu, 0x7fc00011u);
        m.put(loc_mem + 0x10u, 0x7fc00022u);
        m.put(loc_mem + 0x14u, 0x7fc00033u);
        m.put(loc_mem + 0x24u, 0x7fc00044u);
        m.put(loc_mem + 0x28u, 0x7fc00055u);
        m.put(loc_mem + 0x2cu, 0x7fc00066u);
        m.put(loc_mem + 0x30u, u(1.0f));
        m.put(loc_mem + 0x34u, u(1.0f));
        m.put(loc_mem + 0x38u, 0x7fc00099u);
        m.put(def_color_mem + 4u, 0x7fc000aau);
        m.put(def_color_mem + 8u, 0x7fc000bbu);
        m.put(def_color_mem + 12u, 0x7fc000ccu);
        break;
    case 22: // randomized multi-part fuzz
        part_count = std::int32_t(1u + pick(3u));
        node_idx = pick(2u) ? std::int16_t(-1) : std::int16_t(pick(4u));
        age = float(int(pick(7u)) - 2) * 0.5f;
        duration = float(pick(4u)) * 0.5f;
        for (int k = 0; k < part_count; ++k) {
            const std::uint32_t gs[3]{0x6c656e73u, 0x4d475332u, 0x7464746cu};
            const std::uint32_t ds[3]{(0x1000u << 16u) | lens_tag_idx,
                                      (0x1000u << 16u) | mgs2_tag_idx, 0x00010004u};
            const unsigned g = pick(3u);
            put_part(m, unsigned(k), gs[g], ds[g], std::int16_t(pick(3u)),
                     pick(2u) ? 0x20u : 0u, pick(2u) ? 0x20u : 0u);
        }
        break;
    case 23: // memory fault probes
        part_count = 2;
        node_idx = 0;
        put_part(m, 0, 0x6c656e73u, (0x1000u << 16u) | lens_tag_idx, 0, 0x20u, 0x20u);
        put_part(m, 1, 0x4d475332u, (0x1000u << 16u) | mgs2_tag_idx, 0, 0u, 0u);
        break;
    }

    m.put(loc_mem + 2u, std::uint16_t(node_idx), 2);
    const std::uint16_t ev_idx = (shape == 3u) ? 1u : 0u;
    const std::uint32_t ev_ptr = events_mem + std::uint32_t(ev_idx) * 0x38u;
    m.put(ev_ptr + 0x18u, std::uint32_t(part_count));
    m.put(ev_ptr + 0x1cu, parts_mem);

    m.put(effect_mem + 0x04u, (0x1000u << 16u) | eff_tag_idx);
    m.put(effect_mem + 0x24u, u(1.0f));
    m.put(effect_mem + 0x48u, 0x12345678u);
    m.put(effect_mem + 0x58u, owner_obj);
    m.put(effect_mem + 0x5cu, ev_idx, 2);
    m.put(effect_mem + 0x60u, (shape == 21u) ? 0x7fc000eeu : u(age));
    m.put(effect_mem + 0x64u, u(duration));
    m.put(effect_mem + 0x6cu, u(0.75f));
    m.put(effect_mem + 0x70u, u(0.5f));
    for (unsigned k = 0; k < 4u; ++k) m.put(effect_mem + 0x7cu + k * 4u, loc_iters);

    for (unsigned k = 0; k < 64u; ++k) m.put(scratch + k * 4u, 0u);
    for (std::uint32_t at = sp - 0xe0u; at < sp + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(sp, 0x17c71000u);
    m.put(sp + 4u, effect_mem);
    m.put(sp + 8u, 0x00020007u);
    random_abi(rng, c, sp);

    if (shape == 23u) {
        const std::uint32_t targets[]{
            0x4f0414u, effect_mem + 4u, effect_def_mem + 0x18u, events_mem + 0x18u,
            parts_mem + 0x0cu, effect_def_mem + 0x0cu, 0x474c2cu, def_color_mem + 4u,
            loc_mem + 0x30u, loc_mem + 2u, 0x46a0d0u, lens_tag_mem + 0x3cu,
            mgs2_tag_mem + 8u, mgs2_block_mem
        };
        m.drop(targets[pick(std::uint32_t(std::size(targets)))]);
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_17c710(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x3e9b0u: original::run_3e9b0(v); break;
            case 0x2db80u: original::run_2db80(v); break;
            default: throw std::logic_error("Unbound effect attachment submit direct child");
            }
        });
}

void reference(WorldState &s) { original::run_17c710(s); }

// Stop the actual memory operand before completion. The original state
// includes preceding register copies, even if a later load faults before
// its scalar arithmetic, and any changes made by a failing child.
struct FaultMemory : Memory {
    unsigned fail;
    mutable unsigned count{};
    FaultMemory(const Memory &memory, unsigned index) : Memory(memory.clone()), fail(index) {}
    void access() const {
        if (++count == fail) throw std::runtime_error("injected attachment memory fault");
    }
    void read(std::uint32_t at, std::span<std::byte> out) const override {
        access();
        Memory::read(at, out);
    }
    void write(std::uint32_t at, std::span<const std::byte> in) override {
        access();
        Memory::write(at, in);
    }
};

bool compare_faults() {
    std::mt19937 rng(0x17c710u);
    Totals stops;
    std::set<std::uint32_t> sites;
    unsigned prefixes = 0;
    for (unsigned shape = 0; shape < 23; ++shape) {
        auto c = author(rng, shape);
        // Bound repeated locations and the 64-lens saturation case. Other
        // shapes cover the loop exit and every epilogue access.
        for (unsigned n = 1; n <= 300; ++n) {
            FaultMemory mine(c.memory, n), source(c.memory, n);
            const auto b = execute(source, c, false, native, reference);
            if (b.fault.empty()) break;
            const auto a = execute(mine, c, true, native, reference);
            if (a.fault != b.fault || a.cursor != b.cursor || a.mxcsr != b.mxcsr ||
                a.stores != b.stores || a.calls != b.calls || !same_abi(a.abi, b.abi) || !mine.same(source)) {
                std::fprintf(stderr, "17C710 fault mismatch shape %u operand %u PC %x\n", shape, n, b.cursor);
                return false;
            }
            ++prefixes;
            sites.insert(b.cursor);
        }
        // Also test a throwing observer after a successful store, including
        // CALL return words and writes performed by the dispatched children.
        auto memory = c.memory.clone();
        std::set<std::uint32_t> stores;
        for (const auto &event : execute(memory, c, false, native, reference).stores) {
            if (!stores.insert(event.instruction).second) continue;
            c.reject_after_store_pc = event.instruction;
            if (!compare(shape, c, native, reference, stops, false, {}, true)) return false;
        }
    }
    for (auto pc : {0x17c716u, 0x17c71cu, 0x17c779u, 0x17c9e6u, 0x17ca08u, 0x17ca3eu,
                    0x17ca83u, 0x17ca9du, 0x17cb84u, 0x17cba3u, 0x17cc31u, 0x17cc40u})
        if (!sites.contains(pc)) throw std::runtime_error("missing attachment fault site");
    std::fprintf(stderr, "17C710 checked %u operand faults at %zu sites and %llu observer stops\n",
                 prefixes, sites.size(), (unsigned long long)stops.faults);
    return stops.faults && stops.faults == stops.compared;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_ATTACHMENT_SUBMIT");
    std::mt19937 rng(0x17c710u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t, false, {}, true)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 9u), native);
    if (mode.empty() && !compare_faults()) return 1;
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
