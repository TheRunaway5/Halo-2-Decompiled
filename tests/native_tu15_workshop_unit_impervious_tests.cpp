// Validate native TU1.5 workshop unit impervious-flag setter builtin (2AD5B0)
// against its source body in source_workshop_unit_controls_tu15_generated.cpp.
#include "campaign/scripting/native_tu15_workshop_unit_impervious.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_unit_impervious_detail;

namespace {
constexpr std::uint32_t fn_table_base = 0x480c00u;
constexpr std::uint32_t fn_def_base = 0x10010000u;
constexpr std::uint32_t args_base = 0x10020000u;
constexpr std::uint32_t obj_arr_base = 0x10030000u;
constexpr std::uint32_t obj_data_base = 0x10040000u;
constexpr std::uint32_t unit_base = 0x10050000u;
constexpr std::uint32_t scratch = 0x10060000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target);
    if (target == 0x212010u) {
        for (std::uint32_t k = 1u; k <= 4u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, target, scratch + 4u, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = r(s.memory, scratch, 4);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 20u; // ret 16
        return;
    }
    if (target == 0x211da0u) {
        log_call(hash);
        w(s.memory, s.observe, target, scratch + 8u, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 0
        return;
    }
    s.required(site, target, tail);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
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

    const std::int16_t fn_idx = (shape == 5u) ? -3 : static_cast<std::int16_t>(pick(16u));
    const std::uint32_t fn_def = fn_def_base + pick(8u) * 0x40u;
    const std::uint32_t obj_idx = pick(32u);
    const std::uint32_t unit_ptr = unit_base + pick(8u) * 0x200u;

    std::uint32_t args_ptr = args_base + pick(8u) * 0x20u;
    std::uint32_t unit_datum = ((1u + pick(0x7ffeu)) << 16u) | obj_idx;
    std::uint8_t enabled = 1u;

    if (shape == 0u) {
        args_ptr = 0u;
    } else if (shape == 1u) {
        unit_datum = 0xffffffffu;
    } else if (shape == 2u || shape == 3u) {
        enabled = static_cast<std::uint8_t>(1u + pick(255u));
    } else if (shape == 4u || shape == 5u) {
        enabled = 0u;
    }

    m.put(fn_table_base + static_cast<std::uint32_t>(static_cast<std::int32_t>(fn_idx)) * 4u, fn_def);
    m.put(fn_def + 0x0cu, static_cast<std::uint16_t>(int(pick(9u)) - 2), 2);
    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_data_base);
    m.put(obj_data_base + obj_idx * 12u + 8u, unit_ptr);
    m.put(unit_ptr + 0x134u, std::uint32_t(rng()));

    if (args_ptr) {
        m.put(args_ptr + 0u, unit_datum);
        m.put(args_ptr + 4u, enabled, 1);
    }
    m.put(scratch, args_ptr);
    m.put(scratch + 4u, 0u);
    m.put(scratch + 8u, 0u);

    m.put(stack + 0u, 0x212345u);
    m.put(stack + 4u, (std::uint32_t(rng()) & 0xffff0000u) | static_cast<std::uint16_t>(fn_idx));
    m.put(stack + 8u, std::uint32_t(rng()));
    m.put(stack + 12u, std::uint32_t(rng()));

    if (shape == 7u && args_ptr) {
        const std::uint32_t drops[]{0x4ecbd0u, unit_ptr + 0x134u};
        m.drop(drops[pick(2u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2ad5b0(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_2ad5b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_UNIT_IMPERVIOUS");
    std::mt19937 rng(0x2ad5b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
