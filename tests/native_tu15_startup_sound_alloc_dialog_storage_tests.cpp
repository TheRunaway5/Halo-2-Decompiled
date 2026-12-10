// Validate native TU1.5 startup sound dialog storage allocator (18B5C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_startup_sound_alloc_dialog_storage.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_startup_sound_alloc_dialog_storage_detail;

namespace {
constexpr std::uint32_t kAllocObj = 0x20020000u;
constexpr std::uint32_t kVtable = 0x20020100u;
constexpr std::uint32_t kAllocFn = 0x111100u;
constexpr std::uint32_t kDialogTable = 0x20022000u;

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u && target == kAllocFn) throw std::runtime_error("alloc fault");
    if (policy == 3u && target == 0x16e450u) throw std::runtime_error("init fault");
    if (policy == 4u && target == 0x166a80u) throw std::runtime_error("account fault");
    std::mt19937_64 random(hash);
    s.gp[0] = (target == kAllocFn) ? ((policy == 5u) ? 0u : kDialogTable) : std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += (target == 0x16e450u) ? 16u : 8u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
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
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x18b660u);
    m.put(0x51df2cu, kAllocObj);
    m.put(kAllocObj, kVtable);
    m.put(kVtable, kAllocFn);
    for (std::uint32_t at = kDialogTable; at < kDialogTable + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x4f2950u, 0x30000000u + pick(256u) * 4u);
    m.put(0x4f2954u, pick(4096u) * 4u);
    m.put(0x4f9b5cu, 0u);
    m.put(0x4f9b58u, 0u);
    if (shape == 6u) m.drop(0x51df2cu);
    random_abi(rng, c, stack);
    if (shape == 1u) c.policy = 5u;
    else if (shape == 2u) c.policy = 2u;
    else if (shape == 3u) c.policy = 3u;
    else if (shape == 4u) c.policy = 4u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18b5c0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_18b5c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_STARTUP_SOUND_ALLOC_DIALOG_STORAGE");
    std::mt19937 rng(0x18b5c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
