// Validate native TU1.5 object function override setter (10FC30).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_object_function_override_set.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_function_override_set_detail;

namespace {
constexpr std::uint32_t kQueryMode = 0x10050000u;

void query_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x10fb70u);
    log_call(hash);
    const std::uint32_t out_val_ptr = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t out_slot_ptr = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t mode = r(s.memory, kQueryMode, 4);
    std::mt19937_64 random(hash);
    if (mode == 1u) {
        w(s.memory, s.observe, 0x10fb70u, out_val_ptr, 4, std::bit_cast<std::uint32_t>(0.35f));
        w(s.memory, s.observe, 0x10fb70u, out_slot_ptr, 4, 5u);
        s.gp[0] = (std::uint32_t(random()) & ~0xffu) | 1u;
    } else {
        w(s.memory, s.observe, 0x10fb70u, out_slot_ptr, 4, 0xffffffffu);
        s.gp[0] = std::uint32_t(random()) & ~0xffu;
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_10fb70(WorldState &s) { query_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t globals = 0x10010000u;
    constexpr std::uint32_t obj_table = 0x10020000u;
    constexpr std::uint32_t obj_headers = 0x10022000u;
    constexpr std::uint32_t obj = 0x10024000u;
    constexpr std::uint32_t time_g = 0x10026000u;

    const std::uint16_t obj_slot = std::uint16_t(1u + pick(63u));
    const std::uint32_t obj_handle = (shape == 0u) ? 0xffffffffu : ((std::uint32_t(rng()) << 16u) | obj_slot);
    const std::uint32_t func_name = (shape == 1u) ? 0u : ((shape == 2u) ? 0xffffffffu : (0x30000000u | (1u + pick(1023u))));
    const float target_val = float(pick(100u)) * 0.05f;

    m.put(stack, 0x10fd4au);
    m.put(stack + 4u, obj_handle);
    m.put(stack + 8u, func_name);
    m.put(stack + 0xcu, std::bit_cast<std::uint32_t>(target_val));

    m.put(0x46a17cu, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    m.put(0x51daf4u, globals);
    m.put(0x4ecbd0u, obj_table);
    m.put(obj_table + 0x44u, obj_headers);
    m.put(obj_headers + std::uint32_t(obj_slot) * 12u + 8u, obj);
    m.put(obj + 0xc1u, std::uint8_t(rng() & 0xfdu), 1);

    m.put(0x51df54u, time_g);
    m.put(time_g + 0x2u, std::uint16_t(30), 2);
    m.put(time_g + 0x8u, 1000u + pick(500u));

    m.put(kQueryMode, (shape == 3u) ? 1u : 0u);

    const std::uint32_t free_idx = pick(32u);
    for (std::uint32_t i = 0; i < 32u; ++i) {
        const bool is_free = (shape == 4u || shape == 6u) && (i == free_idx);
        m.put(globals + 0x280u + i * 4u, is_free ? 0xffffffffu : (0x1000u + i));
        const std::uint32_t e = globals + i * 0x14u;
        m.put(e + 0x0u, std::uint32_t(rng()));
        m.put(e + 0x4u, std::uint32_t(rng()));
        m.put(e + 0x8u, std::uint32_t(rng()));
        m.put(e + 0xcu, 100u + pick(900u));
        m.put(e + 0x10u, std::uint32_t(rng()));
    }

    if (shape >= 7u) {
        const std::uint32_t drops[]{0x46a17cu, 0x51daf4u, 0x4ecbd0u, obj};
        m.drop(drops[shape - 7u]);
    }

    random_abi(rng, c, stack);
    const float dur = (shape == 6u) ? -2.5f : (float(pick(60u)) * 0.25f);
    c.abi.xmm[4][0] = std::bit_cast<std::uint32_t>(dur);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_10fc30(v); },
        [](auto &v) { query_stub(v); });
}
void reference(WorldState &s) { original::run_10fc30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_FUNCTION_OVERRIDE_SET");
    std::mt19937 rng(0x10fc30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
