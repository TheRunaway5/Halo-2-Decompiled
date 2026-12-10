// Validate native TU1.5 AI clump prop lookup for object (274E30).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_clump_find_prop_for_object.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_clump_find_prop_for_object_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 20u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t obj_table = 0x20020000u;
    constexpr std::uint32_t obj_data = 0x20021000u;
    constexpr std::uint32_t obj = 0x20022000u;
    constexpr std::uint32_t props_table = 0x20023000u;
    constexpr std::uint32_t props_data = 0x20030000u;
    constexpr std::uint32_t clumps_table = 0x20024000u;
    constexpr std::uint32_t clumps_data = 0x20025000u;

    const auto obj_idx = pick(4u);
    const auto obj_handle = (pick(0xffffu) << 16u) | obj_idx;
    const auto clump_idx = pick(4u);
    const auto clump_handle = (pick(0xffffu) << 16u) | clump_idx;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x274e3011u);

    m.put(0x4ecbd0u, obj_table);
    m.put(obj_table + 0x44u, obj_data);
    m.put(obj_data + obj_idx * 12u + 8u, obj);
    m.put(0x50eef4u, props_table);
    m.put(props_table + 0x44u, props_data);
    m.put(0x50eef8u, clumps_table);
    m.put(clumps_table + 0x44u, clumps_data);

    const std::uint32_t sec_id = 0x12340000u | pick(16u);
    m.put(obj + 0xaau, (shape < 10u) ? 0x0cu : static_cast<std::uint8_t>(pick(16u)), 1);
    m.put(obj + 0x134u, (shape == 1u) ? 1u : 0u);
    m.put(obj + 0x13au, 0x180u, 2);
    m.put(obj + 0x180u + 4u, sec_id);

    const std::uint32_t list_len = (shape == 14u) ? 0u : (1u + pick(3u));
    const std::uint32_t clump_ptr = clumps_data + clump_idx * 0x50u;
    if (list_len == 0u) {
        m.put(clump_ptr + 0x14u, 0xffffffffu);
    } else {
        m.put(clump_ptr + 0x14u, 0x00010000u);
        for (std::uint32_t i = 0; i < list_len; ++i) {
            const std::uint32_t prop = props_data + i * 0xc4u;
            const std::uint32_t next_h = (i + 1u < list_len) ? (0x00010000u | (i + 1u)) : 0xffffffffu;
            m.put(prop + 0x14u, next_h);
            m.put(prop + 0x08u, (shape >= 10u && shape < 14u && i + 1u == list_len) ? obj_handle : (obj_handle ^ 1u));
            m.put(prop + 0x22u, (shape < 6u && i + 1u == list_len) ? 1u : 0u, 1);
            m.put(prop + 0x1cu, (shape < 5u && i + 1u == list_len) ? sec_id : (sec_id ^ 1u));
        }
    }

    if (shape == 17u) m.drop(obj + 0xaau);
    else if (shape == 18u) m.drop(clump_ptr + 0x14u);
    else if (shape == 19u && list_len > 0u) m.drop(props_data + 0x08u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = clump_handle;
    c.abi.gp[7] = obj_handle;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_274e30(v); });
}
void reference(WorldState &s) { original::run_274e30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_CLUMP_FIND_PROP_FOR_OBJECT");
    std::mt19937 rng(0x274e30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
