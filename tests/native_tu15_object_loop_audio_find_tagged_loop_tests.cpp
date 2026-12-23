// Validate native TU1.5 object loop audio find-tagged-loop (18FFB0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_find_tagged_loop.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_find_tagged_loop_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint32_t g_first_slot = 0xffffffffu;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    if (target == 0x16ea60u) {
        s.gp[0] = g_first_slot;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t pool = 0x10010000u;
    const std::uint32_t data = 0x10011000u;
    const std::uint32_t bits = 0x10012000u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = data; a < data + 16u * 24u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(0x4f9b5cu, pool);
    m.put(pool + 0x24u, 24u);
    m.put(pool + 0x38u, 8u);
    m.put(pool + 0x44u, data);
    m.put(pool + 0x48u, bits);

    const std::uint32_t want_tag = 0x12345678u;
    // Populate 3 slots: 0, 2, 5
    m.put(bits, (1u << 0u) | (1u << 2u) | (1u << 5u));
    for (unsigned idx : {0u, 2u, 5u}) {
        m.put(data + idx * 24u + 0u, 0x1000u + idx, 2);
        m.put(data + idx * 24u + 4u, 0u, 1);
        m.put(data + idx * 24u + 0xcu, 0x11111111u);
    }

    const unsigned sc = n % 4u;
    if (sc == 0u) {
        g_first_slot = 0xffffffffu; // empty_pool
    } else if (sc == 1u) {
        g_first_slot = 0u;
        m.put(data + 0u * 24u + 0xcu, want_tag);
        m.put(data + 0u * 24u + 4u, 0x20u, 1); // bit 5 set -> found_on_first_slot
    } else if (sc == 2u) {
        g_first_slot = 0u;
        m.put(data + 0u * 24u + 0xcu, want_tag); // bit 5 clear -> skip!
        m.put(data + 5u * 24u + 0xcu, want_tag);
        m.put(data + 5u * 24u + 4u, 0x20u, 1); // found_after_scan
    } else {
        g_first_slot = 0u; // not_found_after_scan
    }

    m.put(stack, 0x190080u);
    m.put(stack + 4u, want_tag);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18ffb0(v); }, route);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_FIND_TAGGED_LOOP");
    std::mt19937 rng(0x18ffb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18ffb0, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10011000u);
    if (!compare(cases, fc, native, original::run_18ffb0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
