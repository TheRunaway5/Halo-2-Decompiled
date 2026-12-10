// Validate native TU1.5 object looping sound detach (218190).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_object_looping_sound_detach.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_looping_sound_detach_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0x217310u) {
        // Returns cluster index in ax (int16); ret 0.
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, 0x217310u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
        s.gp[0] = (std::uint32_t(random()) & 0xffff0000u) | (std::uint32_t(random()) % 4u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x215840u) {
        // Pops 2 stack args (+4 ret = 12 bytes).
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, 0x215840u, kScratch, 4, acc ^ a0 ^ a1 ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}

void mark_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x218070u);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x218070u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void prune_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x2180f0u);
    log_call(hash);
    const std::uint32_t arg = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x2180f0u, kScratch, 4, acc ^ arg ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_218070(WorldState &s) { mark_child(s); }
static void run_2180f0(WorldState &s) { prune_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x21821cu);

    constexpr std::uint32_t obj_table = 0x10010000u;
    constexpr std::uint32_t obj_headers = 0x10012000u;
    constexpr std::uint32_t obj = 0x10014000u;
    constexpr std::uint32_t snd_table = 0x10016000u;
    constexpr std::uint32_t snd_entries = 0x10018000u;
    constexpr std::uint32_t clusters_base = 0x10020000u;
    constexpr std::uint32_t stride = 0x54u;

    const std::uint16_t obj_slot = std::uint16_t(1u + pick(31u));
    const std::uint32_t obj_handle = (std::uint32_t(rng()) << 16u) | obj_slot;
    const std::uint16_t snd_slot = std::uint16_t(1u + pick(15u));
    const std::uint32_t snd_datum = (std::uint32_t(rng()) << 16u) | snd_slot;

    m.put(0x4ecbd0u, obj_table);
    m.put(obj_table + 0x44u, obj_headers);
    m.put(obj_headers + std::uint32_t(obj_slot) * 12u + 8u, obj);
    m.put(obj + 0x138u, std::uint16_t(int(pick(16u)) - 4), 2);

    m.put(0x505e70u, snd_table);
    m.put(0x505e74u, clusters_base);
    m.put(snd_table + 0x44u, snd_entries);

    const std::uint32_t entry = snd_entries + std::uint32_t(snd_slot) * stride;
    m.put(entry + 0x4u, obj_handle);
    m.put(entry + 0x2cu, (shape == 2u) ? (std::uint32_t(rng()) | 1u) : 0u);
    m.put(entry + 0x41u, (shape == 3u) ? std::uint8_t(1u + pick(7u)) : 0u, 1);
    m.put(entry + 0x48u, 0u, 1);
    m.put(kScratch, 0u);

    if (shape >= 4u && shape <= 6u) {
        const std::uint32_t drops[]{0x4ecbd0u, obj, snd_entries};
        m.drop(drops[shape - 4u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = obj_handle;
    c.abi.gp[7] = (shape == 0u) ? 0xffffffffu : snd_datum;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_218190(v); }, route, mark_child, prune_child);
}
void reference(WorldState &s) { original::run_218190(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOPING_SOUND_DETACH");
    std::mt19937 rng(0x218190u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
