// Differential, census, verify, refusal and mutation harness for TU1.5 2EBBE0.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_temp_array_alloc.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_temp_array_alloc_detail;

constexpr std::uint32_t kFallbackVfn = 0x319930u;

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == kFallbackVfn) {
        const auto sz = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[0] = 0x20007000u + (sz & 0xffu);
        s.pop();
        s.gp[4] += 4u;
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
        [](auto &v) { original::native_frame_misc_reference_2ebbe0(v); },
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
    m.put(alloc + 8u, 0x20005000u, 4);
    m.put(alloc_vtbl + 0x24u, kFallbackVfn, 4);
    for (std::uint32_t off = 0; off < 0x18u; off += 4u) {
        m.put(arr + off, std::uint32_t(rng()), 4);
    }
    if (index & 1u) {
        m.put(sp + 4u, 0x20u + (index & 0x3fu), 4);
        m.put(alloc + 0xcu, 0x100u, 4); // fast stack has room
    } else {
        m.put(sp + 4u, 0x80u, 4);
        m.put(alloc + 0xcu, 0x20u, 4); // fallback virtual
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
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_TEMP_ARRAY_ALLOC");
    std::mt19937 rng(0x2ebbe0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2ebbe0, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
