// Validate native TU1.5 unit cinematic state reset (111940) against
// its source bodies in source_unit_cinematic_tu15_generated.cpp,
// source_ai_frame_tu15_generated.cpp, and physics_live_support_tu15_generated.cpp.
#include "campaign/native_tu15_unit_cinematic_reset.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_cinematic_reset_detail;

namespace {
constexpr std::uint32_t obj_arr_base = 0x10000000u;
constexpr std::uint32_t obj_data_base = 0x10010000u;
constexpr std::uint32_t obj_base = 0x10020000u;
constexpr std::uint32_t tags_base = 0x10030000u;
constexpr std::uint32_t obj_def_base = 0x10040000u;
constexpr std::uint32_t scratch = 0x10050000u;

void run_child_common(WorldState &s, std::uint32_t tag, std::uint32_t slot) {
    const auto hash = entry_hash(s, tag);
    log_call(hash);
    w(s.memory, s.observe, tag, scratch + slot * 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}

void sub_child(WorldState &s) { run_child_common(s, 0x111720u, 0u); }
void node_child(WorldState &s, std::uint32_t site) { run_child_common(s, 0x1708f0u ^ (site << 1u), 1u); }
void emotion_child(WorldState &s) { run_child_common(s, 0x111000u, 2u); }
void gaze_child(WorldState &s) { run_child_common(s, 0x1102a0u, 3u); }
void dialogue_child(WorldState &s) { run_child_common(s, 0x115f50u, 4u); }
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static void run_111720(WorldState &s) { sub_child(s); }
static void run_1708f0(WorldState &s) {
    // Identify call site from pushed return address (0x1119c0 -> 0x1119bb, 0x1119d1 -> 0x1119cc).
    const std::uint32_t ret_pc = r(s.memory, s.gp[4], 4);
    node_child(s, ret_pc == 0x1119c0u ? 0x1119bbu : 0x1119ccu);
}
static void run_111000(WorldState &s) { emotion_child(s); }
static void run_1102a0(WorldState &s) { gaze_child(s); }
static void run_115f50(WorldState &s) { dialogue_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x111720u) { sub_child(s); return; }
    if (target == 0x1708f0u) { node_child(s, site); return; }
    if (target == 0x111000u) { emotion_child(s); return; }
    if (target == 0x1102a0u) { gaze_child(s); return; }
    if (target == 0x115f50u) { dialogue_child(s); return; }
    s.required(site, target, tail);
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
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    const std::uint32_t obj_idx = pick(32u);
    const std::uint32_t unit_datum = ((1u + pick(0x7ffeu)) << 16u) | obj_idx;
    const bool null_anim = (shape == 0u || shape == 1u);
    const std::uint32_t obj = null_anim ? 0x00000100u : (obj_base + pick(4u) * 0x800u);
    const std::int16_t anim_off = null_anim ? static_cast<std::int16_t>(-0x100) : static_cast<std::int16_t>(0x400);
    const std::int16_t cin_off = 0x500;
    const std::uint32_t obj_tag_idx = pick(32u);

    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_data_base);
    m.put(obj_data_base + obj_idx * 12u + 8u, obj);
    m.put(0x4f0414u, tags_base);
    m.put(tags_base + obj_tag_idx * 16u + 8u, obj_def_base);
    m.put(obj_def_base + 0x38u, std::uint32_t(rng()));

    m.put(obj + 0x00u, (rng() & 0xffff0000u) | obj_tag_idx);
    m.put(obj + 0x12au, static_cast<std::uint16_t>(anim_off), 2);
    m.put(obj + 0x33eu, static_cast<std::uint16_t>(cin_off), 2);

    const std::uint32_t cin = obj + static_cast<std::uint32_t>(static_cast<std::int32_t>(cin_off));
    for (std::uint32_t off = 0u; off < 0xa0u; off += 4u) m.put(cin + off, std::uint32_t(rng()));
    if (!null_anim) {
        const std::uint32_t anim = obj + static_cast<std::uint32_t>(static_cast<std::int32_t>(anim_off));
        m.put(anim + 0x74u, std::uint32_t(rng()));
        m.put(anim + 0x78u, std::uint32_t(rng()));
    }
    for (std::uint32_t k = 0u; k < 5u; ++k) m.put(scratch + k * 4u, 0u);

    m.put(stack + 0u, 0x111934u);
    m.put(stack + 4u, unit_datum);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x4ecbd0u, obj + 0x33eu, 0x4f0414u, obj_def_base + 0x38u};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_111940(v); },
        sub_child, node_child, emotion_child, gaze_child, dialogue_child);
}
void reference(WorldState &s) { original::run_111940(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_CINEMATIC_RESET");
    std::mt19937 rng(0x111940u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
