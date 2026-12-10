// Validate native TU1.5 object region permutation setter (BC440).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_object_set_region_permutation.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_set_region_permutation_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kFindRegionRet = 0x10050004u;
constexpr std::uint32_t kFindPermRet = 0x10050008u;

void find_region_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x170030u);
    log_call(hash);
    std::mt19937_64 random(hash);
    s.gp[0] = r(s.memory, kFindRegionRet, 4);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void find_perm_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x170080u);
    log_call(hash);
    std::mt19937_64 random(hash);
    s.gp[0] = r(s.memory, kFindPermRet, 4);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x1ce340u || target == 0x17e060u) {
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x1ce0e0u) {
        const std::uint32_t arg = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ arg ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_170030(WorldState &s) { find_region_stub(s); }
static void run_170080(WorldState &s) { find_perm_stub(s); }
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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t obj_table = 0x10010000u;
    constexpr std::uint32_t obj_headers = 0x10012000u;
    constexpr std::uint32_t tags = 0x10014000u;
    constexpr std::uint32_t obj_def = 0x10016000u;
    constexpr std::uint32_t obj = 0x10021000u;

    const std::uint16_t obj_slot = std::uint16_t(1u + pick(31u));
    const std::uint32_t obj_handle = (std::uint32_t(rng()) << 16u) | obj_slot;
    const std::uint16_t def_slot = std::uint16_t(1u + pick(31u));
    const std::uint32_t def_datum = (std::uint32_t(rng()) << 16u) | def_slot;
    const std::uint32_t model_datum = (shape == 0u) ? 0xffffffffu : (0x40000000u | (1u + pick(63u)));

    const std::uint32_t region_name = (shape == 4u) ? 0u : (0x50000000u | (1u + pick(63u)));
    const std::uint32_t perm_name = (shape == 5u) ? 0u : (0x60000000u | (1u + pick(63u)));

    m.put(stack, 0xbc568u);
    m.put(stack + 4u, obj_handle);
    m.put(stack + 8u, region_name);
    m.put(stack + 0xcu, perm_name);

    m.put(0x4ecbd0u, obj_table);
    m.put(obj_table + 0x44u, obj_headers);
    m.put(0x4f0414u, tags);

    const std::uint32_t hdr = obj_headers + std::uint32_t(obj_slot) * 12u;
    m.put(hdr + 0x3u, (shape == 3u) ? std::uint8_t(6u) : std::uint8_t(pick(5u)), 1);
    m.put(hdr + 0x8u, obj);

    m.put(tags + (std::uint32_t(def_slot) << 4u) + 8u, obj_def);
    m.put(obj_def + 0x38u, model_datum);

    m.put(obj + 0x0u, def_datum);
    m.put(obj + 0x1au, (shape == 3u) ? std::uint16_t(0x1234u) : std::uint16_t(0xffffu), 2);
    const std::int16_t reg_cnt = (shape == 1u) ? std::int16_t(0) : std::int16_t(1 + int(pick(6u)));
    const std::int16_t block_size = std::int16_t(reg_cnt * 10);
    const std::int16_t block_off = 0x200;
    m.put(obj + 0x118u, std::uint16_t(block_size), 2);
    m.put(obj + 0x11au, std::uint16_t(block_off), 2);
    m.put(obj + 0x12cu, (shape == 3u) ? ((n & 1u) ? std::uint8_t(0u) : std::uint8_t(2u)) : std::uint8_t(2u), 1);

    const std::uint32_t perms_base = obj + std::uint32_t(std::int32_t(block_off));
    for (std::uint32_t off = 0; off < 0xc0u; off += 4u) {
        m.put(perms_base - 0x40u + off, std::uint32_t(rng()));
    }

    m.put(kScratch, std::uint32_t(rng()));
    const std::uint32_t find_reg_ret = (shape == 6u) ? 0xffffffffu : (reg_cnt > 0 ? pick(std::uint32_t(reg_cnt)) : 0u);
    const std::uint32_t find_perm_ret = (shape == 5u || shape == 6u) ? 0xffffffffu : pick(16u);
    m.put(kFindRegionRet, find_reg_ret);
    m.put(kFindPermRet, find_perm_ret);

    if (shape >= 7u) {
        const std::uint32_t drops[]{0x4ecbd0u, obj_headers, obj, obj_def};
        m.drop(drops[shape - 7u]);
    }

    random_abi(rng, c, stack);
    // Avoid DF=1 clobbering stack locals when copying > 3 bytes on non-fault shapes.
    if (shape < 7u && reg_cnt > 3) c.abi.eflags &= ~1024u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_bc440(v); },
        route,
        [](auto &v) { find_region_stub(v); },
        [](auto &v) { find_perm_stub(v); });
}
void reference(WorldState &s) { original::run_bc440(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_SET_REGION_PERMUTATION");
    std::mt19937 rng(0xbc440u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
