// Validate native TU1.5 startup sound cache storage allocator (21EFE0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_startup_sound_alloc_cache_storage.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_startup_sound_alloc_cache_storage_detail;

namespace {
constexpr std::uint32_t kAllocObj = 0x20020000u;
constexpr std::uint32_t kVtable = 0x20020100u;
constexpr std::uint32_t kAllocFn = 0x111100u;
constexpr std::uint32_t kTable = 0x20022000u;
constexpr std::uint32_t kBlock = 0x20024000u;

void stub_2db4ca(WorldState &s) {
    const auto hash = entry_hash(s, 0x2db4cau);
    log_call(hash);
    if (policy == 4u) throw std::runtime_error("commit fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall ret 12
}

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u && target == kAllocFn) throw std::runtime_error("alloc fault");
    if (policy == 3u && target == 0x13fc50u) throw std::runtime_error("init block fault");
    std::mt19937_64 random(hash);
    if (target == kAllocFn) {
        const std::uint32_t sz = r(s.memory, s.gp[4] + 4u, 4);
        if (sz == 0x208cu) s.gp[0] = (policy == 5u) ? 0u : kTable;
        else s.gp[0] = kBlock;
    } else {
        s.gp[0] = std::uint32_t(random());
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    if (target == 0x13fc50u) s.gp[4] += 40u;      // stdcall ret 36
    else if (target == 0x16e450u) s.gp[4] += 16u; // stdcall ret 12
    else s.gp[4] += 8u;                           // stdcall ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_2db4ca(WorldState &s) { stub_2db4ca(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t pc, bool b) {
    stub_dispatch(s, target, pc, b);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x21f100u);

    m.put(0x474cb8u, kAllocObj);
    m.put(kAllocObj, kVtable);
    m.put(kVtable, kAllocFn);
    for (std::uint32_t at = kTable; at < kTable + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = kBlock; at < kBlock + 0x40u; at += 4u) m.put(at, 0u);
    m.put(0x50ebdcu, 0u);
    m.put(0x50ebe4u, 0u);
    m.put(0x50ebe0u, 0u);

    const std::uint32_t idx = pick(3u);
    m.put(0x4f2cf0u, idx);
    if (shape == 0u) {
        // pool_underflow: top - 0x300000 < floor
        m.put(0x4f2d10u + idx * 4u, 0x00500000u);
        m.put(0x4f2cfcu + idx * 4u, 0x00400000u);
    } else if (shape == 1u) {
        // pool_zero_base: top == 0x300000, floor == 0
        m.put(0x4f2d10u + idx * 4u, 0x00300000u);
        m.put(0x4f2cfcu + idx * 4u, 0u);
    } else {
        m.put(0x4f2d10u + idx * 4u, 0x01000000u + pick(16u) * 0x10000u);
        m.put(0x4f2cfcu + idx * 4u, 0x00100000u);
    }

    if (shape == 8u) m.drop(0x4f2cf0u);
    random_abi(rng, c, stack);
    if (shape == 2u) c.policy = 5u;      // first_null_carved
    else if (shape == 4u) c.policy = 2u; // alloc fault
    else if (shape == 5u) c.policy = 3u; // init block fault
    else if (shape == 6u) c.policy = 4u; // commit fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21efe0(v); },
        [](auto &v) { stub_2db4ca(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_21efe0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_STARTUP_SOUND_ALLOC_CACHE_STORAGE");
    std::mt19937 rng(0x21efe0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
