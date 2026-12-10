// Validate native TU1.5 sound DMA contiguous buffer allocator (3879CB) against
// its source body in source_sound_dma_storage_tu15_generated.cpp.
#include "audio/native_tu15_sound_dma_alloc.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dma_alloc_detail;

namespace {
constexpr std::uint32_t alloc_fn_pc = 0x80010001u;
constexpr std::uint32_t size_fn_pc = 0x80010002u;
constexpr std::uint32_t buf_base = 0x10020000u;
constexpr std::uint32_t counter_addr = 0x10030000u;
constexpr std::uint32_t scratch = 0x10040000u;

struct Policy {
    std::uint32_t alloc_ret = buf_base;
    std::uint32_t actual_size = 19u;
};

Policy active_policy{};

void child_dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    if (target == alloc_fn_pc) {
        for (std::uint32_t k = 1u; k <= 5u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    } else if (target == size_fn_pc) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    }
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[4] += 4u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    if (target == alloc_fn_pc) {
        s.gp[0] = active_policy.alloc_ret;
        s.gp[4] += 20u;
    } else if (target == size_fn_pc) {
        s.gp[0] = active_policy.actual_size;
        s.gp[4] += 4u;
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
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
    m.put(0x41b640u, alloc_fn_pc);
    m.put(0x41b644u, size_fn_pc);
    m.put(0x3912a0u, counter_addr);
    m.put(counter_addr, std::uint32_t(rng()));

    const std::uint32_t buf_mid = buf_base + 0x80u;
    for (std::uint32_t at = buf_base; at < buf_base + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));

    p.alloc_ret = buf_mid;
    p.actual_size = 1u + pick(24u);
    std::uint32_t zero_flag = 1u;
    bool set_df = false;

    if (shape == 0u) {
        p.alloc_ret = 0u; // alloc_failed
    } else if (shape == 1u) {
        zero_flag = 0u; // allocated_no_zero
    } else if (shape == 2u) {
        p.actual_size = 15u; // dwords + 3 tail bytes, DF=0
    } else if (shape == 3u) {
        p.actual_size = 13u; // dwords + 1 tail byte, DF=1
        set_df = true;
    } else if (shape == 4u) {
        p.actual_size = 0u; // zero bytes
    } else if (shape == 7u) {
        const std::uint32_t drops[]{0x41b640u, 0x41b644u, 0x3912a0u, counter_addr};
        m.drop(drops[pick(4u)]);
    }

    m.put(stack + 0x00u, 0x38e734u);
    m.put(stack + 0x04u, p.actual_size);
    m.put(stack + 0x08u, 0x1000u);
    m.put(stack + 0x0cu, 0x404u);
    m.put(stack + 0x10u, zero_flag);
    random_abi(rng, c, stack);
    if (set_df) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return out;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_3879cb(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            child_dispatch(v, target, site, tail);
        });
}
void reference(WorldState &s) { original::run_3879cb(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DMA_ALLOC");
    std::mt19937 rng(0x3879cbu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
