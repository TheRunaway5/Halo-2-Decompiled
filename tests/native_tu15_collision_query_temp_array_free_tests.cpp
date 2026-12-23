// Differential, census, verify, refusal and mutation harness for TU1.5 2EBC70.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_temp_array_free.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_temp_array_free_detail;

constexpr std::uint32_t kStackFreeVfn = 0x319940u;
constexpr std::uint32_t kHeapFreeVfn = 0x319950u;

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == kStackFreeVfn) {
        const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
        const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
        s.gp[0] = a0 ^ a1 ^ 0x11223344u;
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    if (target == kHeapFreeVfn) {
        const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
        const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
        const auto a2 = r(s.memory, s.gp[4] + 12u, 4);
        s.gp[0] = a0 ^ a1 ^ a2 ^ 0x55667788u;
        s.pop();
        s.gp[4] += 12u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    stub_dispatch(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2ebc70(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_dispatch(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u;
    const std::uint32_t fs = 0x20008000u;
    const std::uint32_t arr = 0x20004000u;
    const std::uint32_t alloc = 0x20004100u;
    const std::uint32_t alloc_vtbl = 0x20004200u;
    c.abi.gp[1] = arr;
    c.abi.gp[4] = sp;
    c.abi.fs_base = fs;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x60u; off += 4u) {
        m.put(sp - 0x40u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(fs, std::uint32_t(rng()), 4);
    m.put(0x48c938u, alloc, 4);
    m.put(alloc + 0u, alloc_vtbl, 4);
    m.put(alloc + 8u, 0x20005100u, 4);
    m.put(alloc + 0xcu, 0x40u, 4);
    m.put(alloc_vtbl + 0x14u, kHeapFreeVfn, 4);
    m.put(alloc_vtbl + 0x28u, kStackFreeVfn, 4);
    m.put(arr + 0u, 0x20006000u, 4);
    m.put(arr + 0xcu, 0x20005000u, 4);

    const unsigned sc = index % 5u;
    if (sc == 0) {
        m.put(arr + 0x10u, 0u, 4); // aligned size == 0
        m.put(arr + 8u, 0x80000010u, 4);
        m.put(alloc + 0x14u, 0x20004900u, 4);
    } else if (sc == 1) {
        m.put(arr + 0x10u, 0x20u, 4);
        m.put(arr + 8u, 0x80000020u, 4);
        m.put(alloc + 0x14u, 0x20004900u, 4); // non-zero & != ptr -> fast unwind
    } else if (sc == 2) {
        m.put(arr + 0x10u, 0x20u, 4);
        m.put(arr + 8u, 0x80000020u, 4);
        m.put(alloc + 0x14u, (index & 1u) ? 0x20005000u : 0u, 4); // virtual unwind
    } else if (sc == 3) {
        m.put(arr + 0x10u, 0x20u, 4);
        m.put(arr + 8u, 0x00000040u, 4); // heap free!
        m.put(alloc + 0x14u, 0x20004900u, 4);
    } else {
        m.put(arr + 0x10u, 0x20u, 4);
        m.put(arr + 8u, 0x00000040u, 4); // heap free + virtual unwind
        m.put(alloc + 0x14u, 0x20005000u, 4);
    }
    if (index == 0) {
        m.put(0x48c938u, 0xdeadbeefu, 4);
    }
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_TEMP_ARRAY_FREE");
    std::mt19937 rng(0x2ebc70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2ebc70, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
