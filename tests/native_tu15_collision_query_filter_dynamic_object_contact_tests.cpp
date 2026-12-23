// Differential, census, verify, refusal and mutation harness for TU1.5 1CE2C0.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_filter_dynamic_object_contact.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_filter_dynamic_object_contact_detail;

constexpr std::uint32_t kFilterVfn = 0x319910u;
constexpr std::uint32_t kFilterResPtr = 0x20004600u;
thread_local std::uint32_t g_resolved_handle = 0xffffffffu;

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == 0x3161e0u) {
        s.gp[0] = 0x20004500u;
        s.pop();
        return;
    }
    if (target == kFilterVfn) {
        s.gp[0] = kFilterResPtr;
        s.pop();
        s.gp[4] += 12u;
        return;
    }
    if (target == 0x1d7530u) {
        s.gp[0] = g_resolved_handle;
        s.pop();
        return;
    }
    if (target == 0xbbbc0u) {
        const auto arg = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[0] = arg ^ s.gp[2] ^ 0x55aa1122u;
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
        [](auto &v) { original::native_frame_misc_reference_1ce2c0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_dispatch(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    if (c.abi.x87_depth > 3u) c.abi.x87_depth = 3u;
    const std::uint32_t sp = 0x20001000u;
    const std::uint32_t entity = 0x20004000u;
    const std::uint32_t world = 0x20004100u;
    const std::uint32_t filter_obj = 0x20004200u;
    const std::uint32_t filter_vtbl = 0x20004300u;
    const std::uint32_t obj_arr = 0x20004400u;
    const std::uint32_t obj_data = 0x20005000u;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x40u; off += 4u) {
        m.put(sp - 0x20u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 8u, std::uint32_t(rng()), 4);
    m.put(0x52be48u, world, 4);
    m.put(world + 0xd0u, filter_obj - 8u, 4);
    m.put(filter_obj, filter_vtbl, 4);
    m.put(filter_vtbl, kFilterVfn, 4);
    m.put(0x52be5cu, obj_arr, 4);
    m.put(obj_arr + 0x44u, obj_data, 4);
    m.put(0x46a0d0u, 0x3f800000u, 4);

    const unsigned scenario = index % 6u;
    if (scenario == 0) {
        m.put(sp + 4u, 0u, 4);
        m.put(kFilterResPtr, 0u, 1);
    } else if (scenario == 1) {
        m.put(sp + 4u, entity + 0x10u, 4);
        m.put(kFilterResPtr, 0u, 1);
    } else if (scenario == 2) {
        m.put(sp + 4u, entity + 0x10u, 4);
        m.put(kFilterResPtr, 1u, 1);
        m.put(entity + 0x18u, 2u, 4);
    } else if (scenario == 3) {
        m.put(sp + 4u, entity + 0x10u, 4);
        m.put(kFilterResPtr, 1u, 1);
        m.put(entity + 0x18u, 1u, 4);
        m.put(entity + 0x20u, 0u, 4);
    } else if (scenario == 4) {
        m.put(sp + 4u, entity + 0x10u, 4);
        m.put(kFilterResPtr, 1u, 1);
        m.put(entity + 0x18u, 1u, 4);
        m.put(entity + 0x20u, 0x20004800u, 4);
        g_resolved_handle = 0xffffffffu;
    } else {
        m.put(sp + 4u, entity + 0x10u, 4);
        m.put(kFilterResPtr, 1u, 1);
        m.put(entity + 0x18u, 1u, 4);
        m.put(entity + 0x20u, 0x20004800u, 4);
        const std::uint32_t slot = index & 7u;
        g_resolved_handle = 0x12340000u | slot;
        m.put(obj_data + slot * 0xa0u + 8u, std::uint32_t(rng()), 4);
    }
    if (index == 0) {
        m.put(0x52be48u, 0xdeadbeefu, 4);
    }
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_FILTER_DYNAMIC_OBJECT_CONTACT");
    std::mt19937 rng(0x1ce2c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_1ce2c0, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
