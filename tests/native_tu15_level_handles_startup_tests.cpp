// Validate native TU1.5 level handles startup (1A5410) against
// its source body in source_level_handles_startup_tu15_generated.cpp.
#include "campaign/native_tu15_level_handles_startup.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_level_handles_startup_detail;

namespace {
constexpr std::uint32_t alloc_obj_base = 0x10000000u;
constexpr std::uint32_t alloc_vtable_base = 0x10010000u;
constexpr std::uint32_t pool1_mem = 0x10020000u;
constexpr std::uint32_t pool2_mem = 0x10030000u;
constexpr std::uint32_t scratch = 0x10040000u;
constexpr std::uint32_t fake_alloc_fn = 0x00199990u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target);
    if (target == fake_alloc_fn) {
        const std::uint32_t sz = r(s.memory, s.gp[4] + 4u, 4);
        hash = mix(hash, sz);
        log_call(hash);
        const std::uint32_t call_idx = r(s.memory, scratch, 4);
        w(s.memory, s.observe, target, scratch, 4, call_idx + 1u);
        w(s.memory, s.observe, target, scratch + 4u + (call_idx & 3u) * 4u, 4, std::uint32_t(hash));
        const std::uint32_t ret_ptr = r(s.memory, scratch + 0x20u + (call_idx & 1u) * 4u, 4);
        std::mt19937_64 random(hash);
        s.gp[0] = ret_ptr;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
        return;
    }
    if (target == 0x16e450u) {
        for (std::uint32_t k = 1u; k <= 3u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, target, scratch + 0x30u, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12
        return;
    }
    s.required(site, target, tail);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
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
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    m.put(0x474cb8u, alloc_obj_base);
    m.put(alloc_obj_base, alloc_vtable_base);
    m.put(alloc_vtable_base, fake_alloc_fn);
    m.put(0x4fafb8u, std::uint32_t(rng()));
    m.put(0x4fafbcu, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < 0x200u; off += 4u)
        m.put(0x4fadb8u + off, std::uint32_t(rng()));

    m.put(pool1_mem + 0x2au, static_cast<std::uint8_t>(rng() & 0xffu), 1);
    m.put(pool2_mem + 0x2au, static_cast<std::uint8_t>(rng() & 0xffu), 1);

    std::uint32_t r1 = pool1_mem, r2 = pool2_mem;
    if (shape == 0u) { r1 = 0u; r2 = 0u; }
    else if (shape == 1u) { r1 = pool1_mem; r2 = 0u; }
    else if (shape == 2u) { r1 = 0u; r2 = pool2_mem; }

    m.put(scratch, 0u);
    m.put(scratch + 0x20u, r1);
    m.put(scratch + 0x24u, r2);
    m.put(scratch + 0x30u, 0u);
    m.put(stack, 0x123456u);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x474cb8u, alloc_vtable_base, pool1_mem + 0x2au, 0x4fadb8u};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1a5410(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_1a5410(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LEVEL_HANDLES_STARTUP");
    std::mt19937 rng(0x1a5410u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
