// Validate native TU1.5 renderer debug storage initializer (1EFD0) against its
// source body in source_renderer_debug_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_renderer_debug_storage_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_debug_storage_init_detail;

namespace {
constexpr std::uint32_t bmp_mem = 0x10020000u;
constexpr std::uint32_t mode_slot = 0x10040000u;
constexpr std::uint32_t scratch = 0x10040100u;

void mock_1383c0(WorldState &s) {
    const auto hash = entry_hash(s, 0x1383c0u);
    log_call(hash);
    w(s.memory, s.observe, 0x1383c0u, scratch, 4, std::uint32_t(hash));
    const std::uint32_t cfg = r(s.memory, mode_slot, 4);
    s.pop();
    s.gp[4] += 16u;
    s.gp[0] = (cfg & 1u) ? 0u : bmp_mem;
    std::mt19937_64 random(hash);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}

void mock_1cfe0(WorldState &s) {
    const auto hash = entry_hash(s, 0x1cfe0u);
    log_call(hash);
    w(s.memory, s.observe, 0x1cfe0u, scratch + 4u, 4, std::uint32_t(hash));
    const std::uint32_t cfg = r(s.memory, mode_slot, 4);
    s.pop();
    s.gp[0] = (cfg & 2u) ? 0u : 1u;
    std::mt19937_64 random(hash);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1383c0(WorldState &s) { mock_1383c0(s); }
static void run_1cfe0(WorldState &s) { mock_1cfe0(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void map_range(Memory &m, std::uint32_t lo, std::uint32_t hi, std::uint32_t fill) {
    const std::uint32_t start = lo & ~4095u;
    const std::uint32_t end = (hi + 4095u) & ~4095u;
    for (std::uint32_t p = start; p < end; p += 4096u) m.put(p, fill, 4);
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1f080u);
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);

    const bool backward = (shape == 3u);
    const std::uint32_t fill = std::uint32_t(rng());
    if (backward) {
        map_range(m, 0x4c2ac0u - 0x404u * 4u, 0x4c2ac4u, fill);
    }
    map_range(m, 0x4c2ac0u, 0x4c2ad0u + 0x200u * 8u, fill);

    std::uint32_t cfg = 0u;
    switch (shape) {
    case 0: // alloc_failed
        cfg = 1u;
        break;
    case 1: // surface_create_failed
        cfg = 2u;
        break;
    case 2: // initialized_ok
        cfg = 0u;
        break;
    case 3: // backward_zero_fill
        cfg = 0u;
        break;
    default: // fault injection
        cfg = 0u;
        {
            const std::uint32_t drops[]{0x4c2ac0u, 0x4c2accu, 0x4c2ad0u, 0x4c32d0u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(mode_slot, cfg);
    random_abi(rng, c, stack);
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1efd0(v); },
        mock_1383c0, mock_1cfe0);
}
void reference(WorldState &s) { original::run_1efd0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_DEBUG_STORAGE_INIT");
    std::mt19937 rng(0x1efd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
