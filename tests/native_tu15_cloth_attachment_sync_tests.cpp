// Validate native TU1.5 cloth attachment sync and teleport offset (11A160).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_cloth_attachment_sync.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cloth_attachment_sync_detail;

namespace {
void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0xbc200u && site == 0x11a28fu) {
        if (policy == 5u) throw std::runtime_error("vel fault");
        const std::uint32_t out = s.gp[1];
        w(s.memory, s.observe, target, out + 0u, 4, std::bit_cast<std::uint32_t>(3.0f));
        w(s.memory, s.observe, target, out + 4u, 4, std::bit_cast<std::uint32_t>(4.0f));
        w(s.memory, s.observe, target, out + 8u, 4, std::bit_cast<std::uint32_t>(0.0f));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
        return;
    }
    if (target == 0xbad60u && site == 0x11a2f0u) {
        if (policy == 6u) throw std::runtime_error("markers fault");
        const std::uint32_t out = s.gp[3];
        const unsigned cnt = (policy == 3u) ? 0u : 2u;
        for (unsigned i = 0; i < cnt; ++i) {
            const std::uint32_t pos = out + i * 0x70u + 0x60u;
            w(s.memory, s.observe, target, pos + 0u, 4, std::bit_cast<std::uint32_t>(10.0f + float(i)));
            w(s.memory, s.observe, target, pos + 4u, 4, std::bit_cast<std::uint32_t>(20.0f + float(i)));
            w(s.memory, s.observe, target, pos + 8u, 4, std::bit_cast<std::uint32_t>(30.0f + float(i)));
        }
        std::mt19937_64 random(hash);
        s.gp[0] = (std::uint32_t(random()) & ~0xffffu) | cnt;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t ctbl = 0x20020000u;
    constexpr std::uint32_t cdata = 0x20030000u;
    constexpr std::uint32_t tags = 0x20021000u;
    constexpr std::uint32_t cdef = 0x20022000u;
    constexpr std::uint32_t otbl = 0x20023000u;
    constexpr std::uint32_t odata = 0x20024000u;
    constexpr std::uint32_t obj = 0x20025000u;
    const auto cslot = pick(3u) | 1u;
    const auto tslot = pick(7u) | 1u;
    const auto oslot = pick(7u) | 1u;
    const std::uint32_t inst = cdata + cslot * 0x1258u;

    for (std::uint32_t at = stack - 0x320u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x119eb5u);

    m.put(0x4ecc08u, ctbl);
    m.put(ctbl + 0x44u, cdata);
    m.put(0x4f0414u, tags);
    m.put(tags + (tslot << 4u) + 8u, cdef);
    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    m.put(odata + oslot * 12u + 8u, obj);
    m.put(0x46a8b8u, std::bit_cast<std::uint32_t>(4.0f)); // threshold = 4.0

    m.put(inst + 0x4u, (pick(0xffffu) << 16u) | tslot);
    m.put(inst + 0x8u, (pick(0xffffu) << 16u) | oslot);
    m.put(inst + 0x10u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(inst + 0x14u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(inst + 0x18u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(inst + 0x1cu, 0u);
    for (std::uint32_t off = 0x20u; off < 0x120u; off += 4u)
        m.put(inst + off, std::bit_cast<std::uint32_t>(0.5f));
    m.put(inst + 0x1220u, 0u);
    m.put(inst + 0x1224u, 0u);

    const bool do_shift = (shape == 2u || shape == 3u || shape >= 6u);
    m.put(obj + 0x30u, std::bit_cast<std::uint32_t>(do_shift ? 5.0f : 0.5f));
    m.put(obj + 0x34u, std::bit_cast<std::uint32_t>(do_shift ? -3.0f : 0.25f));
    m.put(obj + 0x38u, std::bit_cast<std::uint32_t>(0.0f));

    m.put(cdef + 0x4u, std::uint32_t(rng()));
    m.put(cdef + 0x4cu, 3u); // 3 vertices

    const bool has_att = (shape == 1u || shape == 3u || shape >= 4u);
    m.put(inst + 0x1254u, has_att ? 2u : 0u, 2);
    // Attachments: (vert 0, marker 0), (vert 2, marker 1)
    m.put(inst + 0x1230u, 0u, 2);
    m.put(inst + 0x1232u, 0u, 2);
    m.put(inst + 0x1236u, 2u, 2);
    m.put(inst + 0x1238u, 1u, 2);

    if (shape == 8u) m.drop(0x4ecc08u);
    else if (shape == 9u) m.drop(0x4ecbd0u);
    else if (shape == 10u) m.drop(0x46a8b8u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (pick(0xffffu) << 16u) | cslot;
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    if (shape == 4u) c.policy = 3u; // 0 live markers returned
    else if (shape == 6u) c.policy = 5u; // vel fault
    else if (shape == 7u) c.policy = 6u; // markers fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_11a160(v); }, route);
}
void reference(WorldState &s) { original::run_11a160(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CLOTH_ATTACHMENT_SYNC");
    std::mt19937 rng(0x11a160u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
