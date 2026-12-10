// Validate native TU1.5 sound startup silence buffer allocator (227EA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_startup_alloc_silence_buffer.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_startup_alloc_silence_buffer_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const auto clobber = [&](std::uint32_t pop_bytes) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += pop_bytes;
    };
    if (target == 0x3878beu && site == 0x227f49u) {
        if (policy == 2u) throw std::runtime_error("create buf fault");
        const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, out_ptr, 4, 0x43000000u | (std::uint32_t(hash) & 0xffffu));
        clobber(12u); // stdcall ret 8 + ret addr
        return;
    }
    if (target == 0x166a80u && site == 0x227f82u) {
        const std::uint32_t delta = r(s.memory, s.gp[0], 4);
        w(s.memory, s.observe, target, kScratch, 4, delta ^ std::uint32_t(hash));
        clobber(8u);
        return;
    }
    if (target == 0x386d2au && site == 0x227f9du) {
        if (policy == 3u) throw std::runtime_error("set data fault");
        const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
        w(s.memory, s.observe, target, kScratch + 4u, 4, acc ^ std::uint32_t(hash));
        clobber(16u); // stdcall ret 12 + ret addr
        return;
    }
    if ((target == 0x385787u && site == 0x227fa8u) || (target == 0x38574fu && site == 0x227fb7u)) {
        const std::uint32_t acc = r(s.memory, kScratch + 8u, 4);
        w(s.memory, s.observe, target, kScratch + 8u, 4, acc ^ site ^ std::uint32_t(hash));
        clobber(12u);
        return;
    }
    if (target == 0x3857bfu && site == 0x227fc4u) {
        const std::uint32_t acc = r(s.memory, kScratch + 12u, 4);
        w(s.memory, s.observe, target, kScratch + 12u, 4, acc ^ std::uint32_t(hash));
        clobber(20u);
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t arena_base = 0x30021000u;
    constexpr std::uint32_t out_slot = 0x20030000u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x227fe0u);
    m.put(stack + 4u, out_slot);
    m.put(out_slot, 0u);

    // Map pages below and above arena_base + offset so both DF=0 and DF=1 REP STOSD stay mapped.
    for (std::uint32_t at = arena_base - 0x800u; at < arena_base + 0x1000u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x51db00u, arena_base);
    m.put(0x51db04u, pick(0x40u));
    for (std::uint32_t i = 0u; i < 4u; ++i) m.put(kScratch + i * 4u, std::uint32_t(rng()));

    if (shape == 5u) m.drop(out_slot);
    else if (shape == 6u) m.drop(0x51db00u);

    random_abi(rng, c, stack);
    if (shape == 2u) c.abi.eflags |= 0x400u; // DF=1
    else c.abi.eflags &= ~0x400u;
    if (shape == 3u) c.policy = 2u;      // fault create buf
    else if (shape == 4u) c.policy = 3u; // fault set data
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_227ea0(v); }, route);
}
void reference(WorldState &s) { original::run_227ea0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_STARTUP_ALLOC_SILENCE_BUFFER");
    std::mt19937 rng(0x227ea0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
