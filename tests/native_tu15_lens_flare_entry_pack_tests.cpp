// Validate native TU1.5 lens flare render entry packer (2E210).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_flare_entry_pack.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_flare_entry_pack_detail;

namespace {
void ftol_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x32cc0cu);
    log_call(hash);
    const std::int32_t iv = static_cast<std::int32_t>(s.fp.st(0));
    s.fp.pop();
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(iv);
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void pack_argb_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x134a50u);
    log_call(hash);
    const std::uint32_t alpha = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t rgb = r(s.memory, s.gp[4] + 8u, 4);
    std::mt19937_64 random(hash);
    s.gp[0] = alpha ^ rgb ^ std::uint32_t(hash);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_32cc0c(WorldState &s) { ftol_stub(s); }
static void run_134a50(WorldState &s) { pack_argb_stub(s); }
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

    constexpr std::uint32_t tags = 0x10010000u;
    constexpr std::uint32_t tag_def = 0x10012000u;
    constexpr std::uint32_t pos = 0x10014000u;
    constexpr std::uint32_t dir = 0x10014020u;
    constexpr std::uint32_t out = 0x10014040u;
    constexpr std::uint32_t rgb = 0x10014080u;

    const std::uint16_t slot = std::uint16_t(1u + pick(31u));
    const std::uint32_t tag_datum = (std::uint32_t(rng()) << 16u) | slot;

    m.put(0x4f0414u, tags);
    m.put(tags + (std::uint32_t(slot) << 4u) + 8u, tag_def);
    m.put(tag_def + 0x28u, (shape == 0u || shape == 2u) ? std::uint8_t(0x40u) : std::uint8_t(0u), 1);

    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a270u, std::bit_cast<std::uint32_t>(127.5f));
    m.put(0x46a148u, std::bit_cast<std::uint32_t>(255.0f));
    m.put(0x46a26cu, std::bit_cast<std::uint32_t>(255.0f));

    for (std::uint32_t i = 0; i < 3u; ++i) {
        m.put(pos + i * 4u, std::uint32_t(rng()));
        float dv = 0.0f;
        if (shape == 2u) dv = -2.0f; // clamps below 0
        else if (shape == 3u) dv = 3.0f; // clamps above 255
        else dv = float(int(pick(201u)) - 100) * 0.01f;
        m.put(dir + i * 4u, std::bit_cast<std::uint32_t>(dv));
    }
    for (std::uint32_t off = 0; off < 0x20u; off += 4u) m.put(out + off, 0u);

    const float alpha = (shape == 2u) ? -0.5f : ((shape == 3u) ? 2.0f : float(pick(101u)) * 0.01f);
    const float inten = (shape == 2u) ? -0.5f : ((shape == 3u) ? 2.0f : float(pick(101u)) * 0.01f);
    m.put(stack, 0x2e3c4u);
    m.put(stack + 4u, rgb);
    m.put(stack + 8u, std::bit_cast<std::uint32_t>(alpha));
    m.put(stack + 0xcu, std::bit_cast<std::uint32_t>(inten));
    m.put(stack + 0x10u, std::uint32_t(rng()));

    if (shape >= 4u) {
        const std::uint32_t drops[]{0x4f0414u, pos, dir, out};
        m.drop(drops[shape - 4u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = tag_datum;
    c.abi.gp[0] = pos;
    c.abi.gp[7] = dir;
    c.abi.gp[6] = out;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_2e210(v); },
        [](auto &v) { ftol_stub(v); },
        [](auto &v) { pack_argb_stub(v); });
}
void reference(WorldState &s) { original::run_2e210(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_FLARE_ENTRY_PACK");
    std::mt19937 rng(0x2e210u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
