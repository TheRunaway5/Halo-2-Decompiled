// Validate native TU1.5 sound APU hardware memory regions init (38E996)
// against its source body in source_sound_hardware_storage_tu15_generated.cpp.
#include "audio/native_tu15_sound_hardware_regions_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_hardware_regions_init_detail;

namespace {
constexpr std::uint32_t hw_obj_base = 0x10010000u;
constexpr std::uint32_t alloc_singleton_obj = 0x10020000u;
constexpr std::uint32_t alloc_new_obj = 0x10021000u;
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t cfg_slot = 0x10030010u;

void scratch_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38f53eu);
    log_call(hash);
    w(s.memory, s.observe, 0x38f53eu, scratch, 4, std::uint32_t(hash));
    s.gp[0] = 0xf458u;
    s.gp[4] += 4u;
}

void init_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38a57du);
    log_call(hash);
    const std::uint32_t self = s.gp[1];
    w(s.memory, s.observe, 0x38a57du, scratch, 4, std::uint32_t(hash));
    s.gp[0] = self;
    s.gp[4] += 4u;
}

void add_block_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38a603u);
    log_call(hash);
    w(s.memory, s.observe, 0x38a603u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random()) & 1u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + 12u; // ret 12
}

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    const std::uint32_t mode = r(s.memory, cfg_slot, 4);
    std::mt19937_64 random(hash);
    std::uint32_t cleanup = 0u;
    if (target == 0x38524fu) {
        s.gp[0] = r(s.memory, s.gp[4] + 4u, 4);
        cleanup = 4u;
    } else if (target == 0x387a32u) {
        s.gp[0] = (mode == 2u) ? 0u : alloc_new_obj;
        cleanup = 12u;
    } else if (target == 0x38e71cu) {
        const std::uint32_t entry_ptr = r(s.memory, s.gp[4] + 4u, 4);
        if (mode == 3u && entry_ptr == 0x391380u) {
            s.gp[0] = 0x8007000eu;
        } else {
            w(s.memory, s.observe, 0x38e71cu, entry_ptr, 4, 0x10080000u + (entry_ptr - 0x391360u) * 0x100u);
            s.gp[0] = 0u;
        }
        cleanup = 12u;
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + cleanup;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38f53e(WorldState &s) { scratch_child(s); }
static void run_38a57d(WorldState &s) { init_child(s); }
static void run_38a603(WorldState &s) { add_block_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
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
    for (std::uint32_t at = stack - 0x140u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38e900u);
    m.put(scratch, 0u);

    const std::uint32_t obj = hw_obj_base + pick(4u) * 0x20u;
    m.put(obj + 8u, 0u);
    m.put(0x390b70u, 0x4000u + pick(8u) * 0x1000u);
    m.put(0x390b74u, 0x2000u + pick(8u) * 0x1000u);
    for (std::uint32_t i = 0u; i < 0x100u; i += 4u) {
        m.put(0x391360u + i, std::uint32_t(rng()));
    }

    std::uint32_t singleton = 0u;
    std::uint32_t cfg = 0u;
    switch (shape) {
    case 0: // reused_allocator_succeeded
    case 1:
        singleton = alloc_singleton_obj;
        cfg = 0u;
        break;
    case 2: // created_allocator_succeeded
    case 3:
        singleton = 0u;
        cfg = 1u;
        break;
    case 4: // allocator_oom_failed
        singleton = 0u;
        cfg = 2u;
        break;
    case 5: // region_alloc_failed (fails on 3rd region)
    case 6:
        singleton = (n & 8u) ? alloc_singleton_obj : 0u;
        cfg = 3u;
        break;
    default: // fault injection
        singleton = alloc_singleton_obj;
        cfg = 0u;
        {
            const std::uint32_t drops[]{0x390b70u, 0x3911ecu, 0x391368u};
            if (n & 8u) m.drop(drops[pick(3u)]);
            else m.denied_write = obj + 8u;
        }
        break;
    }

    m.put(0x3911ecu, singleton);
    m.put(cfg_slot, cfg);
    random_abi(rng, c, stack);
    c.abi.gp[1] = obj;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38e996(v); },
        scratch_child, init_child, add_block_child, dispatch_child);
}
void reference(WorldState &s) { original::run_38e996(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_HARDWARE_REGIONS_INIT");
    std::mt19937 rng(0x38e996u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
