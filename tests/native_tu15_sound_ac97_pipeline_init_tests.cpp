// Validate native TU1.5 MCPX APU AC97 output pipeline init (38E484) against
// its source body in source_sound_codec_initialization_tu15_generated.cpp (and
// variant in source_sound_ac97_output_tu15_generated.cpp).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_pipeline_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_pipeline_init_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t fail_step_slot = 0x10030004u;
constexpr std::uint32_t seq_slot = 0x10030008u;

void stub_hr(WorldState &s, std::uint32_t target, std::uint32_t pop_bytes, bool hr_check) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    if (hr_check) {
        const std::uint32_t seq = r(s.memory, seq_slot, 4);
        const std::uint32_t fail_at = r(s.memory, fail_step_slot, 4);
        w(s.memory, s.observe, target, seq_slot, 4, seq + 1u);
        s.gp[0] = (seq == fail_at) ? 0x80004005u : 0u;
    } else {
        s.gp[0] = std::uint32_t(random());
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + pop_bytes;
}

void c_init_dev(WorldState &s) { stub_hr(s, 0x38f45fu, 4u, true); }
void c_create_ch(WorldState &s) { stub_hr(s, 0x38eef1u, 8u, true); }
void c_start_ch(WorldState &s) { stub_hr(s, 0x38f104u, 12u, true); }
void c_attach_buf(WorldState &s) { stub_hr(s, 0x38ef59u, 8u, false); }
void c_set_mode(WorldState &s) { stub_hr(s, 0x38ee84u, 4u, false); }

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x38eef1u) c_create_ch(s);
    else if (target == 0x38f104u) c_start_ch(s);
    else if (target == 0x38ef59u) c_attach_buf(s);
    else c_set_mode(s);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38f45f(WorldState &s) { c_init_dev(s); }
static void run_38eef1(WorldState &s) { c_create_ch(s); }
static void run_38f104(WorldState &s) { c_start_ch(s); }
static void run_38ef59(WorldState &s) { c_attach_buf(s); }
static void run_38ee84(WorldState &s) { c_set_mode(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x38e600u);
    m.put(scratch, 0u);
    m.put(seq_slot, 0u);

    const std::uint32_t apu = 0x10010000u;
    m.put(0x391374u, 0x80200000u + pick(16u) * 0x1000u);
    m.put(0x390be6u, 0u, 1);
    m.put(apu + 0x14u, 0x10020000u);
    m.put(apu + 0x18u, 0x10021000u);

    std::uint32_t fail_at = 99u;
    switch (shape) {
    case 0: fail_at = 0u; break; // failed_device_init
    case 1: fail_at = 1u; break; // failed_analog_create
    case 2: fail_at = 2u; break; // failed_analog_start
    case 3: fail_at = 3u; break; // failed_digital_create
    case 4: fail_at = 4u; break; // failed_digital_start
    case 5: m.put(0x390be6u, 0u, 1); break; // initialized_pcm_digital
    case 6: m.put(0x390be6u, 1u, 1); break; // initialized_ac3_digital
    default: // fault injection
        {
            const std::uint32_t drops[]{0x391374u, apu + 0x14u, apu + 0x18u, 0x390be6u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }
    m.put(fail_step_slot, fail_at);

    random_abi(rng, c, stack);
    c.abi.gp[1] = apu;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38e484(v); },
        c_init_dev,
        [](auto &v, std::uint32_t) { c_create_ch(v); },
        [](auto &v, std::uint32_t) { c_start_ch(v); },
        [](auto &v, std::uint32_t) { c_attach_buf(v); },
        [](auto &v, std::uint32_t) { c_set_mode(v); });
}
void reference(WorldState &s) { original::run_38e484(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_PIPELINE_INIT");
    std::mt19937 rng(0x38e484u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
