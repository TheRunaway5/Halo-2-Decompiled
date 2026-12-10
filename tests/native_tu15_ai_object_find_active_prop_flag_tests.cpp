// Validate native TU1.5 AI object active prop flag finder (26EEF0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_find_active_prop_flag.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_find_active_prop_flag_detail;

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
    constexpr std::uint32_t table = 0x20020000u;
    constexpr std::uint32_t data = 0x20021000u;
    constexpr std::uint32_t obj = 0x20030000u;
    constexpr std::uint32_t out_ptr = 0x20040000u;
    const auto idx = pick(4u);

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x26eef011u);
    m.put(0x4ecbd0u, table);
    m.put(table + 0x44u, data);
    m.put(data + idx * 12u + 8u, obj);
    m.put(out_ptr, std::uint32_t(rng()));

    const std::uint32_t arg_out = (shape == 0u || shape == 8u) ? 0u : out_ptr;
    m.put(stack + 4u, arg_out);

    const std::uint8_t flags = (shape < 4u) ? static_cast<std::uint8_t>(rng() & ~4u)
                                            : static_cast<std::uint8_t>(rng() | 4u);
    m.put(obj + 0x10au, flags, 1);

    const std::int16_t block_off = 0x200;
    const std::int16_t block_size = (shape == 4u) ? 0 : static_cast<std::int16_t>((1u + pick(4u)) * 8u);
    m.put(obj + 0x120u, static_cast<std::uint16_t>(block_size), 2);
    m.put(obj + 0x122u, static_cast<std::uint16_t>(block_off), 2);

    const std::uint32_t entries = obj + static_cast<std::uint32_t>(block_off);
    const std::uint32_t count = static_cast<std::uint32_t>(block_size) >> 3u;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint16_t word = 0u;
        if (shape == 5u) word = static_cast<std::uint16_t>(pick(8u));
        else if (shape >= 8u && shape < 14u)
            word = (i == count / 2u) ? static_cast<std::uint16_t>((1u + pick(100u)) << 3u) : 0u;
        else word = static_cast<std::uint16_t>(rng());
        m.put(entries + i * 8u + 4u, word, 2);
    }

    if (shape == 17u) m.drop(obj + 0x10au);
    else if (shape == 18u && count > 0u) m.drop(entries + 4u);
    else if (shape == 19u && arg_out != 0u) m.drop(arg_out);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (pick(0xffffu) << 16u) | idx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_26eef0(v); });
}
void reference(WorldState &s) { original::run_26eef0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_FIND_ACTIVE_PROP_FLAG");
    std::mt19937 rng(0x26eef0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
