// Validate native TU1.5 Xbox VirtualAlloc wrapper (33B3AC) against
// its source body in source_renderer_transparent_storage_tu15_generated.cpp.
#include "rendering/renderer/native_tu15_virtual_alloc_wrapper.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_virtual_alloc_wrapper_detail;

namespace {
constexpr std::uint32_t nt_alloc_pc = 0x80030001u;
constexpr std::uint32_t scratch = 0x10020000u;

struct Policy {
    std::uint32_t ntstatus = 0u;
    std::uint32_t committed_base = 0x30000000u;
};

Policy active_policy{};

void child_dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    if (target == nt_alloc_pc) {
        for (std::uint32_t k = 1u; k <= 5u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    } else if (target == 0x2dbc84u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    }
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[4] += 4u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    if (target == nt_alloc_pc) {
        const std::uint32_t base_io = r(s.memory, s.gp[4] + 0u, 4);
        w(s.memory, s.observe, nt_alloc_pc, base_io, 4, active_policy.committed_base);
        s.gp[0] = active_policy.ntstatus;
        s.gp[4] += 20u;
    } else if (target == 0x2dbc84u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 4u;
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2dbc84(WorldState &s) {
    child_dispatch(s, 0x2dbc84u, 0x33b3cfu, false);
}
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
    m.put(scratch, 0u);
    m.put(0x41b6d4u, nt_alloc_pc);

    p.ntstatus = 0u;
    p.committed_base = 0x30000000u + pick(0x1000u) * 0x1000u;
    if (shape == 0u || shape == 1u) {
        p.ntstatus = 0xc0000017u; // STATUS_NO_MEMORY -> failed
    } else if (shape == 2u) {
        p.ntstatus = 0x00000102u; // positive NTSTATUS -> allocated
    } else if (shape == 7u) {
        m.drop(0x41b6d4u);
    }

    m.put(stack + 0x00u, 0x1e10du);
    m.put(stack + 0x04u, 0u);
    m.put(stack + 0x08u, 0x1000u);
    m.put(stack + 0x0cu, 0x101000u);
    m.put(stack + 0x10u, 0x4u);
    random_abi(rng, c, stack);
    return out;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_33b3ac(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            child_dispatch(v, target, site, tail);
        });
}
void reference(WorldState &s) { original::run_33b3ac(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VIRTUAL_ALLOC_WRAPPER");
    std::mt19937 rng(0x33b3acu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
