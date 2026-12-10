// Validate native TU1.5 AC97 codec register write (38ED90) against its source
// body in source_sound_codec_initialization_tu15_generated.cpp (and variant
// in source_sound_ac97_output_tu15_generated.cpp).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_codec_write.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_codec_write_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

void wait_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38ecffu);
    log_call(hash);
    w(s.memory, s.observe, 0x38ecffu, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (r(s.memory, scratch + 4u, 4) != 0u) ? 1u : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

bool use_codec_action = false;

void codec_write_dispatch(WorldState &s, std::uint32_t site, std::uint32_t address, unsigned n, std::uint64_t value) {
    if (use_codec_action) {
        SourcePhysicsContactRecordStore row{site, address, {}, {}};
        row.written.resize(n);
        for (unsigned i = 0; i < n; ++i) row.written[i] = std::byte(value >> (8u * i));
        s.memory.write(address, row.written);
        if (s.observe) s.observe(row);
    } else {
        w(s.memory, s.observe, site, address, n, value);
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38ecff(WorldState &s) { wait_child(s); }
static void dispatch(WorldState &s, std::uint32_t, std::uint32_t, bool) { wait_child(s); }
static void codec_action_write(SourcePhysicsContactMemory &m, const SourcePhysicsContactRecordObserver &o,
                               std::uint32_t site, std::uint32_t address, unsigned n, std::uint64_t value) {
    use_codec_action = true;
    SourcePhysicsContactRecordStore row{site, address, {}, {}};
    row.written.resize(n);
    for (unsigned i = 0; i < n; ++i) row.written[i] = std::byte(value >> (8u * i));
    m.write(address, row.written);
    if (o) o(row);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x38ee00u);
    m.put(scratch, 0u);

    const std::uint32_t reg_idx = pick(0x20u);
    m.put(0xfec00000u + reg_idx * 2u, 0u, 2);
    m.put(stack + 4u, reg_idx);
    m.put(stack + 8u, pick(0x10000u));
    m.put(scratch + 4u, (shape == 0u || shape == 2u) ? 0u : 1u);

    if (shape == 4u) {
        m.put(scratch + 4u, 1u);
        m.drop(0xfec00000u + reg_idx * 2u);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38ed90(v); },
        wait_child, codec_write_dispatch);
}
void reference(WorldState &s) { original::run_38ed90(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_CODEC_WRITE");
    {
        std::mt19937 probe_rng(0x38ed90u);
        auto probe = author(probe_rng, 1u);
        auto pm = probe.memory.clone();
        (void)execute(pm, probe, false, native, reference);
    }
    std::mt19937 rng(0x38ed90u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
