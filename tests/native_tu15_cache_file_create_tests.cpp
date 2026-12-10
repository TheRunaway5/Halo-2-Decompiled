// Validate native TU1.5 cache file or directory creator (1392B0) against
// its source body in source_cache_startup_tu15_generated.cpp.
#include "assets/native_tu15_cache_file_create.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cache_file_create_detail;

namespace {
constexpr std::uint32_t file_ref_base = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u));
    std::uint32_t clean = 4u;
    std::uint32_t ret_eax = 0u;
    std::mt19937_64 random(hash);
    if (target == 0x139fa0u) {
        log_call(hash);
        w(s.memory, s.observe, site, scratch + 8u, 4, std::uint32_t(hash));
        ret_eax = std::uint32_t(random());
        clean = 4u;
    } else if (target == 0x2dc640u) {
        for (std::uint32_t k = 1u; k <= 7u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch + 12u, 4, std::uint32_t(hash));
        ret_eax = r(s.memory, scratch, 4);
        clean = 32u; // stdcall ret 28
    } else if (target == 0x2dbe2au) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch + 16u, 4, std::uint32_t(hash));
        ret_eax = 1u;
        clean = 8u; // stdcall ret 4
    } else if (target == 0x33bb15u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch + 20u, 4, std::uint32_t(hash));
        ret_eax = r(s.memory, scratch + 4u, 4);
        clean = 12u; // stdcall ret 8
    } else if (target == 0x2dbc2eu) {
        log_call(hash);
        w(s.memory, s.observe, site, scratch + 24u, 4, std::uint32_t(hash));
        ret_eax = std::uint32_t(random());
        clean = 4u;
    } else if (target == 0x2dbc56u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch + 28u, 4, std::uint32_t(hash));
        ret_eax = std::uint32_t(random());
        clean = 8u; // stdcall ret 4
    } else {
        s.required(site, target, tail);
        return;
    }
    s.gp[0] = ret_eax;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += clean;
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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x280u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x21cea4u);

    std::uint8_t fl = static_cast<std::uint8_t>(rng() & 0xfeu);
    std::uint32_t file_handle = 0x100u + pick(0x1000u);
    std::uint32_t dir_ok = 1u;

    switch (shape) {
    case 0: // file_created_forward
    case 1: // file_created_backward
        fl |= 1u;
        break;
    case 2: // file_failed
        fl |= 1u;
        file_handle = 0xffffffffu;
        break;
    case 3: // dir_created
    case 4:
        dir_ok = 1u;
        break;
    case 5: // dir_failed
        dir_ok = 0u;
        break;
    case 6: // random flags
        fl |= static_cast<std::uint8_t>(n & 1u);
        break;
    default: // fault injection
        fl |= 1u;
        break;
    }

    m.put(file_ref_base + 4u, fl, 1);
    m.put(scratch, file_handle);
    m.put(scratch + 4u, dir_ok);
    for (std::uint32_t k = 2u; k < 8u; ++k) m.put(scratch + k * 4u, 0u);

    if (shape == 7u) {
        m.drop(file_ref_base + 4u);
    }

    random_abi(rng, c, stack);
    c.abi.gp[3] = file_ref_base;
    if (shape == 0u) c.abi.eflags &= ~0x400u;
    else if (shape == 1u) c.abi.eflags |= 0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1392b0(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_1392b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CACHE_FILE_CREATE");
    std::mt19937 rng(0x1392b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
