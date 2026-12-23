// Validate native TU1.5 sound frontend DPC service_voice_lists (388978).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_service_voice_lists.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_service_voice_lists_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_388915(WorldState &s) {
    log_call(mix(entry_hash(s, 0x388915u), 0x388981u));
    s.pop();
    s.gp[0] = 0u;
}
static void run_383d40(WorldState &s) {
    log_call(mix(entry_hash(s, 0x383d40u), 0x3889d2u));
    s.pop();
    const std::uint32_t entry = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    const std::uint32_t next = r(s.memory, entry, 4);
    const std::uint32_t prev = r(s.memory, entry + 4u, 4);
    w(s.memory, s.observe, 0x383d40u, prev, 4, next);
    w(s.memory, s.observe, 0x383d40u, next + 4u, 4, prev);
    s.gp[0] = entry;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x388915u) { run_388915(s); return; }
    if (target == 0x383d40u) { run_383d40(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x80010001u) {
        // Simulate self-unlink during active callback (node->flink = node, head->flink = head)
        const std::uint32_t node = s.gp[1] + 0x4cu;
        const std::uint32_t next = r(s.memory, node, 4);
        w(s.memory, s.observe, 0x80010001u, node, 4, node);
        w(s.memory, s.observe, 0x80010001u, s.gp[3], 4, next);
    }
    s.gp[0] = target ^ policy;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 32u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t apu = 0x30001000u;
    fill_words(m, apu, 0x140u, rng);
    c.abi.gp[1] = apu;
    const unsigned shape = n % 4u;
    const bool has_active = (shape == 1u || shape == 3u);
    const bool has_deferred = (shape == 2u || shape == 3u);

    const std::uint32_t vtbl_norm = 0x30004000u;
    const std::uint32_t vtbl_self = 0x30004100u;
    m.put(vtbl_norm + 0x18u, 0x80010000u);
    m.put(vtbl_self + 0x18u, 0x80010001u);

    for (std::uint32_t k = 0; k < 3u; ++k) {
        const std::uint32_t head = apu + 0x488u + k * 8u;
        if (has_active && (k == (n % 3u))) {
            const std::uint32_t v1 = 0x30002000u + k * 0x200u;
            const std::uint32_t n1 = v1 + 0x4cu;
            m.put(v1, (n % 8u == 1u) ? vtbl_self : vtbl_norm);
            m.put(head, n1);
            m.put(head + 4u, n1);
            m.put(n1, head);
            m.put(n1 + 4u, head);
        } else {
            m.put(head, head);
            m.put(head + 4u, head);
        }
    }
    const std::uint32_t dhead = apu + 0x4a0u;
    if (has_deferred) {
        const std::uint32_t dv = 0x30003000u;
        const std::uint32_t dn = dv + 0x54u;
        m.put(dv, vtbl_norm);
        m.put(dhead, dn);
        m.put(dhead + 4u, dn);
        m.put(dn, dhead);
        m.put(dn + 4u, dhead);
    } else {
        m.put(dhead, dhead);
        m.put(dhead + 4u, dhead);
    }
    if ((n % 31u) == 30u) m.denied_write = apu + 0x84u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_388978(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_388978(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_SERVICE_VOICE_LISTS");
    std::mt19937 rng(0x388978u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
