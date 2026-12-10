// Validate native TU1.5 sound DMA descriptor allocator (38E71C) against
// its source body in source_sound_dma_storage_tu15_generated.cpp.
#include "audio/native_tu15_sound_dma_descriptor_alloc.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dma_descriptor_alloc_detail;

namespace {
constexpr std::uint32_t phys_fn_pc = 0x80020001u;
constexpr std::uint32_t desc_base = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

struct Policy {
    std::uint32_t alloc_ret = 0x10050000u;
    std::uint32_t phys_ret = 0x00050000u;
};

Policy active_policy{};

void alloc_child(WorldState &s) {
    auto hash = entry_hash(s, 0x3879cbu);
    for (std::uint32_t k = 1u; k <= 4u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x3879cbu, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = active_policy.alloc_ret;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 20u; // ret 16
}

void child_dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = active_policy.phys_ret;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_3879cb(WorldState &s) { alloc_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    child_dispatch(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
struct Authored {
    Case c;
    Policy p;
};

Authored author_with_policy(std::mt19937 &rng, unsigned n) {
    Authored out{};
    Case &c = out.c;
    Policy &p = out.p;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t desc = desc_base + pick(16u) * 0x20u;
    m.put(scratch, 0u);
    m.put(0x41b7bcu, phys_fn_pc);
    m.put(desc + 0x00u, std::uint32_t(rng()));
    m.put(desc + 0x04u, std::uint32_t(rng()));
    m.put(desc + 0x08u, 0x100u + pick(0x1000u));

    p.alloc_ret = 0x10050000u + pick(0x1000u) * 4u;
    p.phys_ret = 0x00050000u + pick(0x1000u) * 4u;

    if (shape == 0u || shape == 1u) {
        p.alloc_ret = 0u; // alloc_failed
    } else if (shape == 7u) {
        const std::uint32_t drops[]{desc + 0x08u, 0x41b7bcu};
        m.drop(drops[pick(2u)]);
    }

    m.put(stack + 0x00u, 0x38e700u + pick(0x100u));
    m.put(stack + 0x04u, desc);
    m.put(stack + 0x08u, 0x1000u);
    m.put(stack + 0x0cu, 0x404u);
    random_abi(rng, c, stack);
    return out;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_38e71c(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            child_dispatch(v, target, site, tail);
        },
        alloc_child);
}
void reference(WorldState &s) { original::run_38e71c(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DMA_DESCRIPTOR_ALLOC");
    std::mt19937 rng(0x38e71cu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        auto authored = author_with_policy(rng, n);
        active_policy = authored.p;
        if (!compare(n, authored.c, native, reference, t)) return 1;
    }
    if (!census_mode) {
        auto authored = author_with_policy(rng, 2u);
        active_policy = authored.p;
        check_refusals(authored.c, native);
    }
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
