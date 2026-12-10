// Validate native TU1.5 sound APU PIO storage initializer (38E0CE).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_apu_pio_storage_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_apu_pio_storage_init_detail;

namespace {
void pio_write_stub(WorldState &s, std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
    SourcePhysicsContactRecordStore row{pc, address, {}, {}};
    row.written.resize(4u);
    for (unsigned i = 0u; i < 4u; ++i) row.written[i] = std::byte(value >> (8u * i));
    s.memory.write(address, row.written);
    if (s.observe) s.observe(row);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void pio_action(WorldState &s, std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
    pio_write_stub(s, pc, address, value);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38e1a0u);

    constexpr std::uint32_t voices = 0x10100000u;
    constexpr std::uint32_t mix_tbl = 0x10020000u;

    m.put(0xfe820010u, 0x20u + pick(32u) * 4u + pick(4u));
    m.put(0x391390u, voices);
    for (std::uint32_t i = 0u; i < 256u; ++i) {
        m.put(voices + i * 0x80u + 0x7cu, 0u);
    }

    m.put(0x391394u, std::uint32_t(rng()));
    m.put(0x3913a4u, std::uint32_t(rng()));
    m.put(0x3913b4u, std::uint32_t(rng()));
    m.put(0x3913c4u, std::uint32_t(rng()));
    m.put(0x3913d4u, std::uint32_t(rng()));
    m.put(0x3913e4u, std::uint32_t(rng()));
    m.put(0x391414u, std::uint32_t(rng()));
    m.put(0x38f988u, mix_tbl);
    m.put(mix_tbl + 0x00u, std::uint32_t(rng()));
    m.put(mix_tbl + 0x08u, std::uint32_t(rng()));
    m.put(mix_tbl + 0x10u, std::uint32_t(rng()));
    m.put(mix_tbl + 0x18u, std::uint32_t(rng()));

    for (std::uint32_t reg : {0xfe80115cu, 0xfe80202cu, 0xfe802030u, 0xfe802034u, 0xfe802038u, 0xfe80203cu,
                              0xfe8202a0u, 0xfe8202a4u, 0xfe8202a8u, 0xfe8202acu, 0xfe8202b0u, 0xfe8202c0u,
                              0xfe820804u, 0xfe820808u}) {
        m.put(reg, 0u);
    }

    if (n % 7u == 6u) {
        const std::uint32_t drops[]{0xfe820010u, 0x391390u, 0x38f988u, mix_tbl};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38e0ce(v); }, pio_write_stub);
}
void reference(WorldState &s) { original::run_38e0ce(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_APU_PIO_STORAGE_INIT");
    std::mt19937 rng(0x38e0ceu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
