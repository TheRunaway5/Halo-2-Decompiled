// Validate native TU1.5 object loop audio sound-effect garbage collector (223DA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_gc_sound_effects.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_gc_sound_effects_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint8_t g_should_stop = 0u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    if (target == 0x223fb0u) {
        s.gp[0] = (s.gp[0] & 0xffffff00u) | g_should_stop;
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x16e8a0u) {
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x224040u) {
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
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
    const std::uint32_t sfx_hdr = 0x10010000u;
    const std::uint32_t sfx_data = 0x10011000u;
    const std::uint32_t sfx_bits = 0x10012000u;
    const std::uint32_t par_hdr = 0x10013000u;
    const std::uint32_t par_data = 0x10014000u;

    for (std::uint32_t a = stack - 0x80u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = sfx_data; a < sfx_data + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = par_data; a < par_data + 0x200u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x52d670u, sfx_hdr);
    m.put(0x52d668u, par_hdr);
    m.put(sfx_hdr + 0x24u, 0x14u);
    m.put(sfx_hdr + 0x38u, 4u);
    m.put(sfx_hdr + 0x44u, sfx_data);
    m.put(sfx_hdr + 0x48u, sfx_bits);
    m.put(par_hdr + 0x44u, par_data);

    const unsigned sc = n % 6u;
    g_should_stop = (sc == 2u) ? 1u : 0u;
    if (sc == 0u) {
        m.put(sfx_bits, 0u);
    } else {
        const std::uint32_t idx = n % 4u;
        m.put(sfx_bits, 1u << idx);
        const std::uint32_t elem = sfx_data + idx * 0x14u;
        m.put(elem + 0u, std::uint16_t(0x1234u + n), 2);
        if (sc == 1u || sc == 2u) {
            m.put(elem + 4u, 0u, 1);
        } else {
            m.put(elem + 4u, 1u, 1);
            if (sc == 3u) {
                m.put(elem + 8u, 0xffffffffu);
            } else {
                const std::uint32_t pidx = (n + 1u) % 4u;
                m.put(elem + 8u, 0x00030000u | pidx);
                const std::uint8_t high_bit = (n & 1u) ? 0x80u : 0x00u;
                const std::uint8_t refs = (sc == 5u) ? 1u : 3u;
                m.put(par_data + pidx * 0x1cu + 2u, high_bit | refs, 1);
            }
        }
    }

    m.put(stack, 0x223ea0u);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s, [](auto &v) { original::native_frame_misc_reference_223da0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_GC_SOUND_EFFECTS");
    std::mt19937 rng(0x223da0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_223da0, t)) return 1;
    }
    auto fc = author(rng, 5u);
    fc.memory.drop(0x52d670u);
    if (!compare(cases, fc, native, original::run_223da0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
