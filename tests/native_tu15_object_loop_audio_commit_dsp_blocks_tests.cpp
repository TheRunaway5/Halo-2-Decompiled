// Validate native TU1.5 object loop audio DSP block commit (226370).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_commit_dsp_blocks.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_commit_dsp_blocks_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    if (target == 0x385b4fu) {
        s.gp[4] += 16u;
    } else if (target == 0x3856edu) {
        s.gp[4] += 28u;
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) {
    dispatch_stub(s, t, p, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t buf = 0x10010400u;
    const std::uint32_t dsp_state = 0x10011000u;
    const std::uint32_t dsp_slots = 0x10011400u;
    const std::uint32_t shadow = 0x10012400u;
    const std::uint32_t dev_tbl = 0x10013000u;

    for (std::uint32_t a = stack - 0x80u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    // Map below and above buf and shadow so DF=0 and DF=1 repe cmpsb both stay mapped.
    for (std::uint32_t a = buf - 0x80u; a < buf + 0x100u; a += 4u) m.put(a, 0x11223344u);
    for (std::uint32_t a = shadow - 0x80u; a < shadow + 0x100u; a += 4u) m.put(a, 0x11223344u);
    for (std::uint32_t a = dsp_slots; a < dsp_slots + 0x400u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x51df90u, dsp_state);
    m.put(dsp_state + 0u, dsp_slots);
    m.put(dsp_state + 0x22u, std::uint16_t(rng() & 0xffffu), 2);
    m.put(0x52d674u, dev_tbl);
    m.put(dev_tbl + 0x2ab0u, 0x12345678u);

    const std::uint32_t slot = n % 4u;
    m.put(dsp_slots + slot * 0x20u + 0x10u, shadow);
    m.put(dsp_slots + slot * 0x20u + 0x14u, 8u); // 32 bytes capacity

    const unsigned sc = n % 6u;
    std::uint32_t arg_buf = buf;
    std::uint32_t arg_size = 0x18u; // (0x18 - 4) >> 2 = 5 dwords (exact 1 record: 3 header + 2 payload)
    if (sc == 0u) {
        if ((n / 6u) % 3u == 0u) arg_buf = 0u;
        else if ((n / 6u) % 3u == 1u) arg_size = 0u;
        else arg_size = 4u;
    } else if (sc == 1u) {
        m.put(buf + 8u, 2u, 1); // skipped
        m.put(buf + 0xeu, 0xcu, 2);
    } else {
        m.put(buf + 4u, 1u << slot);
        m.put(buf + 0xcu, 4u, 2);
        m.put(buf + 0xeu, 8u, 2);
        if (sc == 2u) {
            m.put(buf + 8u, 1u, 1); // immediate
        } else if (sc == 3u) {
            m.put(buf + 8u, 0u, 1);
            m.put(buf + 0xcu, 0x24u, 2); // out of range (> 32)
        } else if (sc == 4u) {
            m.put(buf + 8u, 0u, 1); // matching payload & shadow
        } else {
            m.put(buf + 8u, 0u, 1);
            m.put(buf + 0x10u, 0x55667788u); // mismatch payload vs shadow
            m.put(buf + 0x0cu, 0x55667788u); // also mismatch below for DF=1
        }
    }

    m.put(stack, 0x226490u);
    m.put(stack + 4u, arg_buf);
    random_abi(rng, c, stack);
    c.abi.gp[0] = arg_size;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s, [](auto &v) { original::native_frame_misc_reference_226370(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_COMMIT_DSP_BLOCKS");
    std::mt19937 rng(0x226370u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_226370, t)) return 1;
    }
    auto fc = author(rng, 5u);
    fc.memory.drop(0x51df90u);
    if (!compare(cases, fc, native, original::run_226370, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
