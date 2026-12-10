// Validate native TU1.5 unit cinematic animation-graph sync (1118C0) against
// its source body in source_unit_cinematic_tu15_generated.cpp.
#include "campaign/native_tu15_unit_cinematic_graph_sync.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_cinematic_graph_sync_detail;

namespace {
constexpr std::uint32_t obj_arr_base = 0x10000000u;
constexpr std::uint32_t obj_data_base = 0x10010000u;
constexpr std::uint32_t obj_base = 0x10020000u;
constexpr std::uint32_t tags_base = 0x10030000u;
constexpr std::uint32_t obj_def_base = 0x10040000u;
constexpr std::uint32_t model_def_base = 0x10050000u;
constexpr std::uint32_t scratch = 0x10060000u;

void reset_child(WorldState &s);

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x111940u) { reset_child(s); return; }
    if (target != 0x1d3380u) { s.required(site, target, tail); return; }
    auto hash = entry_hash(s, target);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void reset_child(WorldState &s) {
    auto hash = entry_hash(s, 0x111940u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x111940u, scratch + 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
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
static void run_111940(WorldState &s) { reset_child(s); }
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
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    const std::uint32_t obj_idx = pick(32u);
    const std::uint32_t unit_datum = ((1u + pick(0x7ffeu)) << 16u) | obj_idx;
    const std::uint32_t obj = obj_base + pick(4u) * 0x800u;
    const std::uint32_t obj_tag_idx = pick(32u);
    const std::uint32_t model_tag_idx = 32u + pick(32u);
    const std::int16_t anim_off = 0x400;
    const std::int16_t cin_off = 0x500;
    const std::uint32_t model_graph = 0x20000000u | pick(0xffffu);
    const std::uint32_t cur_graph = (shape < 3u) ? model_graph : (model_graph ^ 0x1111u);

    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_data_base);
    m.put(obj_data_base + obj_idx * 12u + 8u, obj);
    m.put(0x4f0414u, tags_base);
    m.put(tags_base + obj_tag_idx * 16u + 8u, obj_def_base);
    m.put(tags_base + model_tag_idx * 16u + 8u, model_def_base);

    m.put(obj + 0x00u, (rng() & 0xffff0000u) | obj_tag_idx);
    m.put(obj + 0x12au, static_cast<std::uint16_t>(anim_off), 2);
    m.put(obj + 0x33eu, static_cast<std::uint16_t>(cin_off), 2);
    m.put(obj_def_base + 0x38u, (rng() & 0xffff0000u) | model_tag_idx);
    m.put(model_def_base + 0x14u, model_graph);

    m.put(obj + cin_off + 3u, static_cast<std::uint8_t>(rng() & 0xffu), 1);
    m.put(obj + anim_off + 0x68u, cur_graph);
    m.put(obj + anim_off + 0x74u, std::uint32_t(rng()));
    m.put(obj + anim_off + 0x78u, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);
    m.put(stack, 0x110000u);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x4ecbd0u, 0x4f0414u, obj + anim_off + 0x68u};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[3] = unit_datum;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1118c0(v); },
                         dispatch_child, reset_child);
}
void reference(WorldState &s) { original::run_1118c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_CINEMATIC_GRAPH_SYNC");
    std::mt19937 rng(0x1118c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
