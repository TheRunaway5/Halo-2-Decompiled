// Validate native TU1.5 AC97 codec device initialization (38F45F) against its
// source body in source_sound_codec_initialization_tu15_generated.cpp (and
// variant in source_sound_ac97_output_tu15_generated.cpp).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_device_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_device_init_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t mode_slot = 0x10030004u;
constexpr std::uint32_t write_seq_slot = 0x10030008u;

constexpr std::uint32_t fn_dpc = 0x410100u;
constexpr std::uint32_t fn_vec = 0x410200u;
constexpr std::uint32_t fn_init_irq = 0x410300u;
constexpr std::uint32_t fn_conn_irq = 0x410400u;
constexpr std::uint32_t fn_shut = 0x410500u;

void stub_base(WorldState &s, std::uint32_t target, std::uint32_t pop_bytes, std::uint32_t ret_eax) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = ret_eax;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + pop_bytes;
}

void probe_child(WorldState &s) {
    const std::uint32_t m = r(s.memory, mode_slot, 4);
    stub_base(s, 0x38ed2cu, 0u, (m == 0u) ? 0u : 1u);
}
void reset_child(WorldState &s) {
    const std::uint32_t m = r(s.memory, mode_slot, 4);
    stub_base(s, 0x38edadu, 0u, (m == 1u) ? 0x80004005u : 0u);
}
void write_child(WorldState &s) {
    const std::uint32_t m = r(s.memory, mode_slot, 4);
    const std::uint32_t seq = r(s.memory, write_seq_slot, 4);
    w(s.memory, s.observe, 0x38ed90u, write_seq_slot, 4, seq + 1u);
    std::uint32_t ok = 1u;
    if (m == 3u && seq == 0u) ok = 0u;
    if (m == 4u && seq == 1u) ok = 0u;
    stub_base(s, 0x38ed90u, 8u, ok);
}
void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const std::uint32_t m = r(s.memory, mode_slot, 4);
    if (target == 0x38ed2cu) { probe_child(s); return; }
    if (target == fn_dpc) { stub_base(s, target, 12u, 0u); return; }
    if (target == fn_vec) { stub_base(s, target, 8u, 0x36u); return; }
    if (target == fn_init_irq) { stub_base(s, target, 28u, 0u); return; }
    if (target == fn_conn_irq) { stub_base(s, target, 4u, (m == 2u) ? 0u : 1u); return; }
    stub_base(s, target, 8u, 0u);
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
static void run_38ed2c(WorldState &s) { probe_child(s); }
static void run_38edad(WorldState &s) { reset_child(s); }
static void run_38ed90(WorldState &s) { write_child(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x38f600u);
    m.put(scratch, 0u);
    m.put(write_seq_slot, 0u);

    const std::uint32_t dev = 0x10010000u;
    for (std::uint32_t off = 0u; off < 0x40u; off += 4u) m.put(dev + off, 0u);
    m.put(0x390b94u, 0x10u);
    m.put(0x390b98u, 0x20u);
    m.put(0xfec0010bu + 0x10u, 0u, 1);
    m.put(0xfec0010bu + 0x20u, 0u, 1);
    m.put(0x41b70cu, fn_dpc);
    m.put(0x41b7a8u, fn_vec);
    m.put(0x41b7b4u, fn_init_irq);
    m.put(0x41b7b0u, fn_conn_irq);
    m.put(0x41b670u, fn_shut);

    std::uint32_t flags = (shape == 6u) ? 1u : 0u;
    std::uint32_t mode = shape;
    if (shape == 7u) {
        mode = 5u;
        const std::uint32_t drops[]{0x390b94u, 0x41b70cu, 0x41b7a8u, 0x41b7b4u, 0x41b7b0u, 0x41b670u};
        m.drop(drops[pick(6u)]);
    }
    m.put(mode_slot, mode);
    m.put(stack + 4u, flags);

    random_abi(rng, c, stack);
    c.abi.gp[1] = dev;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f45f(v); },
        probe_child, reset_child, write_child, dispatch_stub, codec_write_dispatch);
}
void reference(WorldState &s) { original::run_38f45f(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_DEVICE_INIT");
    {
        std::mt19937 probe_rng(0x38f45fu);
        auto probe = author(probe_rng, 5u);
        auto pm = probe.memory.clone();
        (void)execute(pm, probe, false, native, reference);
    }
    std::mt19937 rng(0x38f45fu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
