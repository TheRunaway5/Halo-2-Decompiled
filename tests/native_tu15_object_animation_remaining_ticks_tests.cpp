// Validate native TU1.5 object animation remaining ticks query (10F510).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_object_animation_remaining_ticks.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_animation_remaining_ticks_detail;

namespace {
constexpr std::uint32_t kAnimDef = 0x10040000u;
constexpr std::uint32_t kModeFlag = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0xb8780u) {
        const std::uint32_t mgr = s.gp[1];
        const std::uint32_t mode = r(s.memory, kModeFlag, 4);
        if (mode == 1u) {
            w(s.memory, s.observe, 0xb8780u, mgr + 0x0u, 4, 0xffffffffu);
        } else if (mode == 2u) {
            w(s.memory, s.observe, 0xb8780u, mgr + 0x6u, 2, 0xffffu);
        }
        s.gp[0] = kAnimDef;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 15u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x10f5cbu);

    constexpr std::uint32_t table = 0x10010000u;
    constexpr std::uint32_t entries = 0x10020000u;
    constexpr std::uint32_t obj = 0x10031000u;
    const std::uint16_t slot = std::uint16_t(1u + pick(63u));
    const std::uint32_t handle = (std::uint32_t(rng()) << 16u) | slot;

    m.put(0x4ecbd0u, table);
    m.put(table + 0x44u, entries);

    const std::uint32_t entry = entries + std::uint32_t(slot) * 12u;
    const std::uint8_t obj_type = (shape == 1u) ? std::uint8_t(pick(5u)) : 6u;
    m.put(entry + 0x3u, obj_type, 1);
    m.put(entry + 0x8u, obj);

    const std::int16_t anim_off = (shape == 2u) ? std::int16_t(-1)
        : ((n & 1u) ? std::int16_t(0x180) : std::int16_t(-0x100));
    m.put(obj + 0x12au, std::uint16_t(anim_off), 2);

    const std::uint32_t mgr = obj + std::uint32_t(std::int32_t(anim_off));
    m.put(mgr + 0x68u, (shape == 3u) ? 0xffffffffu : (std::uint32_t(rng()) & 0x7fffffffu));
    m.put(mgr + 0x0u, (shape == 4u) ? 0xffffffffu : (std::uint32_t(rng()) & 0x7fffffffu));
    m.put(mgr + 0x6u, (shape == 5u) ? 0xffffu : std::uint16_t(rng() & 0x7fffu), 2);

    const float cur_frame = (shape == 9u) ? 80.0f : ((shape == 14u) ? 8.0f : float(pick(20u)) * 0.5f);
    m.put(mgr + 0x1cu, std::bit_cast<std::uint32_t>(cur_frame));

    const float period = 1.0f / 30.0f;
    const float tps = 30.0f;
    m.put(0x46a17cu, std::bit_cast<std::uint32_t>(period));
    m.put(0x46a20cu, std::bit_cast<std::uint32_t>(tps));

    const std::int16_t frame_count = (shape == 9u) ? std::int16_t(2) : ((shape == 14u) ? std::int16_t(10) : std::int16_t(10 + int(pick(50u))));
    m.put(kAnimDef + 0x14u, std::uint16_t(frame_count), 2);

    const std::uint32_t post_mode = (shape == 6u) ? 1u : ((shape == 7u) ? 2u : 0u);
    m.put(kModeFlag, post_mode);

    if (shape >= 10u && shape < 14u) {
        const std::uint32_t drops[]{0x4ecbd0u, entries, obj, kAnimDef};
        m.drop(drops[shape - 10u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = (shape == 0u) ? 0xffffffffu : handle;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_10f510(v); }, route);
}
void reference(WorldState &s) { original::run_10f510(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_ANIMATION_REMAINING_TICKS");
    std::mt19937 rng(0x10f510u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 8u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
