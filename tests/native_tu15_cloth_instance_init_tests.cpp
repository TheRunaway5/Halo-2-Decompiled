// Validate native TU1.5 cloth instance initializer and warm-up relaxer (119AC0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_cloth_instance_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cloth_instance_init_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void bind_attachments_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x119880u);
    log_call(hash);
    if (policy == 4u) throw std::runtime_error("bind fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x119880u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((policy == 0u) ? 0u : 1u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void relax_cloth_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x119e70u);
    log_call(hash);
    if (policy == 5u) throw std::runtime_error("relax fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x119e70u, kScratch, 4, acc ^ r(s.memory, s.gp[4] + 4u, 4) ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_119880(WorldState &s) { bind_attachments_stub(s); }
static void run_119e70(WorldState &s) { relax_cloth_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ctbl = 0x20020000u;
    constexpr std::uint32_t cdata = 0x20030000u;
    constexpr std::uint32_t tags = 0x20021000u;
    constexpr std::uint32_t cdef = 0x20022000u;
    constexpr std::uint32_t vbuf = 0x20023000u;
    constexpr std::uint32_t otbl = 0x20024000u;
    constexpr std::uint32_t odata = 0x20025000u;
    constexpr std::uint32_t obj = 0x20026000u;
    const auto cslot = pick(3u) | 1u;
    const auto tslot = pick(7u) | 1u;
    const auto oslot = pick(7u) | 1u;
    const std::uint32_t inst = cdata + cslot * 0x1258u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1190b0u);
    m.put(stack + 4u, (pick(0xffffu) << 16u) | cslot);

    m.put(0x4ecc08u, ctbl);
    m.put(ctbl + 0x44u, cdata);
    m.put(0x4f0414u, tags);
    m.put(tags + (tslot << 4u) + 8u, cdef);
    m.put(inst + 0x4u, (pick(0xffffu) << 16u) | tslot);
    for (std::uint32_t off = 0x20u; off < 0x100u; off += 4u) m.put(inst + off, 0u);
    m.put(inst + 0x1220u, 0xffffffffu);
    m.put(inst + 0x1224u, 0xffffffffu);

    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    m.put(odata + oslot * 12u + 8u, obj);
    m.put(obj + 0x30u, std::bit_cast<std::uint32_t>(1.5f));
    m.put(obj + 0x34u, std::bit_cast<std::uint32_t>(-2.0f));
    m.put(obj + 0x38u, std::bit_cast<std::uint32_t>(3.25f));

    const std::uint32_t vcnt = (shape == 1u) ? 0u : (1u + pick(4u));
    m.put(cdef + 0x4cu, vcnt);
    m.put(cdef + 0x50u, vbuf);
    for (unsigned i = 0; i < vcnt; ++i) {
        m.put(vbuf + i * 0x14u + 0u, std::bit_cast<std::uint32_t>(float(i) * 0.25f));
        m.put(vbuf + i * 0x14u + 4u, std::bit_cast<std::uint32_t>(float(i) * -0.5f));
        m.put(vbuf + i * 0x14u + 8u, std::bit_cast<std::uint32_t>(float(i) * 0.125f));
    }
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 7u) m.drop(0x4ecc08u);
    else if (shape == 8u) m.drop(0x4ecbd0u);
    else if (shape == 9u) m.drop(cdef + 0x4cu);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (pick(0xffffu) << 16u) | oslot;
    if (shape == 0u) c.policy = 0u; // attachments failed
    else if (shape == 5u) c.policy = 4u; // bind fault
    else if (shape == 6u) c.policy = 5u; // relax fault
    else c.policy = 1u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_119ac0(v); },
        [](auto &v) { bind_attachments_stub(v); },
        [](auto &v) { relax_cloth_stub(v); });
}
void reference(WorldState &s) { original::run_119ac0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CLOTH_INSTANCE_INIT");
    std::mt19937 rng(0x119ac0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
