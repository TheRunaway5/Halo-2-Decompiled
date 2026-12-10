// Validate native TU1.5 sound class gain blend (127CF0) against its source
// body in source_sound_gain_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_class_gain_blend.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_class_gain_blend_detail;

namespace {
constexpr std::uint32_t sound_def = 0x10010000u;
constexpr std::uint32_t scratch = 0x10030000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void mock_child(WorldState &s, std::uint32_t target, std::uint32_t cleanup, bool push_x87) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.pop();
    s.gp[4] += cleanup;
    if (push_x87) {
        const float amp = float(1u + (std::uint32_t(random()) % 1000u)) * 0.001f;
        s.fp.push(static_cast<long double>(amp));
        s.fp.status &= ~0x200u;
    } else {
        const float db = -float(std::uint32_t(random()) % 400u) * 0.1f;
        s.gp[0] = fbits(db);
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}

void mock_21f7f0(WorldState &s) { mock_child(s, 0x21f7f0u, 0u, false); }
void mock_21f780(WorldState &s) { mock_child(s, 0x21f780u, 0u, false); }
void mock_220000(WorldState &s) { mock_child(s, 0x220000u, 4u, true); }
void mock_220200(WorldState &s) { mock_child(s, 0x220200u, 0u, false); }
void mock_129b20(WorldState &s) { mock_child(s, 0x129b20u, 0u, false); }
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
namespace x87 = halo2::native_sound_x87_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static std::uint32_t native_single_spill(long double x, std::uint16_t &s) { return x87::single_spill(x, s); }
static void run_21f7f0(WorldState &s) { mock_21f7f0(s); }
static void run_21f780(WorldState &s) { mock_21f780(s); }
static void run_220000(WorldState &s) { mock_220000(s); }
static void run_220200(WorldState &s) { mock_220200(s); }
static void run_129b20(WorldState &s) { mock_129b20(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x127d80u);
    m.put(scratch, 0u);

    const std::uint8_t cls = static_cast<std::uint8_t>((pick(2u) == 0u) ? pick(32u) : (0x80u | pick(32u)));
    m.put(sound_def + 2u, cls, 1);

    float gain_off = -float(pick(200u)) * 0.1f;
    float blend_t = float(pick(101u)) * 0.01f;
    if (shape == 1u) {
        gain_off = 0.0f;
        blend_t = 0.0f;
    } else if (shape == 2u) {
        blend_t = 1.0f;
    } else if (shape == 3u) {
        std::mt19937_64 frng(rng());
        m.put(stack + 4u, special_float(frng));
        m.put(stack + 8u, fbits(0.5f));
        random_abi(rng, c, stack);
        c.abi.gp[6] = sound_def;
        return c;
    } else if (shape == 4u) {
        m.drop(sound_def + 2u);
    }

    m.put(stack + 4u, fbits(gain_off));
    m.put(stack + 8u, fbits(blend_t));
    random_abi(rng, c, stack);
    c.abi.gp[6] = sound_def;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_127cf0(v); },
        mock_21f7f0, mock_21f780, mock_220000, mock_220200, mock_129b20);
}
void reference(WorldState &s) { original::run_127cf0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CLASS_GAIN_BLEND");
    std::mt19937 rng(0x127cf0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
