// Validate native TU1.5 hash table storage allocator (140C80) against
// its source body in source_renderer_transparent_storage_tu15_generated.cpp.
#include "rendering/renderer/native_tu15_hash_table_alloc.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_hash_table_alloc_detail;

namespace {
constexpr std::uint32_t alloc_fn_pc = 0x80040001u;
constexpr std::uint32_t allocator_base = 0x10010000u;
constexpr std::uint32_t vtable_base = 0x10020000u;
constexpr std::uint32_t table_base = 0x10030000u;
constexpr std::uint32_t name_base = 0x10040000u;
constexpr std::uint32_t scratch = 0x10050000u;

struct Policy {
    std::uint32_t alloc_ret = table_base;
};

Policy active_policy{};

void strncpy_child(WorldState &s);

void child_dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x32a4e0u) { strncpy_child(s); return; }
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = active_policy.alloc_ret;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void strncpy_child(WorldState &s) {
    auto hash = entry_hash(s, 0x32a4e0u);
    for (std::uint32_t k = 1u; k <= 3u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x32a4e0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // cdecl ret 0
}

void reset_child(WorldState &s) {
    auto hash = entry_hash(s, 0x140cf0u);
    log_call(hash);
    w(s.memory, s.observe, 0x140cf0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_32a4e0(WorldState &s) { strncpy_child(s); }
static void run_140cf0(WorldState &s) { reset_child(s); }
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
    m.put(allocator_base, vtable_base);
    m.put(vtable_base, alloc_fn_pc);
    for (std::uint32_t off = 0u; off < 0x40u; off += 4u) m.put(table_base + off, std::uint32_t(rng()));

    p.alloc_ret = table_base;
    if (shape == 0u || shape == 1u) {
        p.alloc_ret = 0u; // alloc_failed
    } else if (shape == 7u) {
        const std::uint32_t drops[]{allocator_base, vtable_base};
        m.drop(drops[pick(2u)]);
    }

    m.put(stack + 0x00u, 0x1e18cu);
    m.put(stack + 0x04u, name_base);
    m.put(stack + 0x08u, 0x10u + pick(0x40u));
    m.put(stack + 0x0cu, 0x10u + pick(0x100u));
    m.put(stack + 0x10u, 0x1e8a0u);
    m.put(stack + 0x14u, 0x1e8d0u);
    random_abi(rng, c, stack);
    c.abi.gp[3] = 0x20u + pick(0x200u); // EBX = max_count
    c.abi.gp[7] = allocator_base;       // EDI = allocator
    return out;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_140c80(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            child_dispatch(v, target, site, tail);
        },
        strncpy_child,
        reset_child);
}
void reference(WorldState &s) { original::run_140c80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HASH_TABLE_ALLOC");
    std::mt19937 rng(0x140c80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
