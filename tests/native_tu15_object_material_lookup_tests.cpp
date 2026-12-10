// Validate native TU1.5 object material index lookup (18B4C0) against its
// source body in source_object_material_tu15_generated.cpp.
#include "gameplay/objects/native_tu15_object_material_lookup.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_material_lookup_detail;

namespace {
constexpr std::uint32_t headers_base = 0x10000000u;
constexpr std::uint32_t headers_data = 0x10010000u;
constexpr std::uint32_t object_base = 0x10020000u;
constexpr std::uint32_t tag_instances = 0x10030000u;
constexpr std::uint32_t obj_def_base = 0x10040000u;
constexpr std::uint32_t model_def_base = 0x10050000u;
constexpr std::uint32_t mat_block_base = 0x10060000u;
constexpr std::uint32_t out_mat_addr = 0x10070124u;
constexpr std::uint32_t scratch = 0x10080000u;

void run_bcdf0_stub(WorldState &s) {
    auto hash = entry_hash(s, 0xbcdf0u);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0xbcdf0u, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[0] = (policy & 1u) ? object_base : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_bcdf0(WorldState &s) { run_bcdf0_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(out_mat_addr, std::uint32_t(rng()));

    const std::uint32_t obj_idx = 2u + pick(16u);
    const std::uint32_t obj_tag_idx = 3u + pick(16u);
    const std::uint32_t model_tag_idx = 25u + pick(16u);
    const std::uint16_t default_mat = 0x0042u;

    m.put(0x4ecbd0u, headers_base);
    m.put(headers_base + 0x44u, headers_data);
    m.put(headers_data + obj_idx * 12u + 8u, object_base);
    m.put(object_base + 0x0u, (std::uint32_t(rng()) & 0xffff0000u) | obj_tag_idx);
    m.put(object_base + 0x10au, 0x00u, 1);

    m.put(0x4f0414u, tag_instances);
    m.put(tag_instances + obj_tag_idx * 16u + 8u, obj_def_base);
    m.put(tag_instances + model_tag_idx * 16u + 8u, model_def_base);
    m.put(0x48a0b0u, default_mat, 2);

    m.put(obj_def_base + 0x38u, (std::uint32_t(rng()) & 0xffff0000u) | model_tag_idx);
    m.put(obj_def_base + 0x280u, 0x0123u, 2);
    m.put(obj_def_base + 0x282u, 0x0456u, 2);
    m.put(model_def_base + 0x60u, 3u);
    m.put(model_def_base + 0x64u, mat_block_base);
    m.put(mat_block_base + 0xceu, 0x0789u, 2);

    std::uint32_t custom_policy = 0u;
    switch (shape) {
    case 0u: // unit_shield_material
        custom_policy = 1u;
        m.put(object_base + 0x10au, 0x04u | (pick(8u) << 3), 1);
        break;
    case 1u: // unit_body_material
        custom_policy = 1u;
        m.put(object_base + 0x10au, 0x02u, 1);
        break;
    case 2u: // unit_default_no_model
        custom_policy = 1u;
        m.put(obj_def_base + 0x280u, default_mat, 2);
        m.put(obj_def_base + 0x38u, 0xffffffffu);
        break;
    case 3u: // non_unit_no_model
        custom_policy = 0u;
        m.put(obj_def_base + 0x38u, 0xffffffffu);
        break;
    case 4u: // empty_model_default
        custom_policy = pick(2u);
        m.put(obj_def_base + 0x280u, default_mat, 2);
        m.put(model_def_base + 0x60u, 0u);
        break;
    case 5u: // model_first_material (non-unit)
        custom_policy = 0u;
        break;
    case 6u: // model_first_material (unit fallback from shield default)
        custom_policy = 1u;
        m.put(object_base + 0x10au, 0x04u, 1);
        m.put(obj_def_base + 0x282u, default_mat, 2);
        break;
    case 9u: { // fault injection
        custom_policy = pick(2u);
        const std::uint32_t targets[]{0x4ecbd0u, object_base, obj_def_base, model_def_base, mat_block_base, out_mat_addr};
        m.drop(targets[pick(6u)]);
        break;
    }
    default:
        break;
    }

    m.put(stack, 0x18b000u + pick(0x100u));
    m.put(stack + 4u, out_mat_addr);
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | obj_idx;
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18b4c0(v); }, run_bcdf0_stub);
}
void reference(WorldState &s) { original::run_18b4c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_MATERIAL_LOOKUP");
    std::mt19937 rng(0x18b4c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
