// Validate native TU1.5 CTF flag position query (FCE50) against its source body
// in source_ctf_flag_position_tu15_generated.cpp. Covers attached marker path
// (BAD60), unattached world position path (BBE00), and memory faults.
#include "gameplay/multiplayer/native_tu15_ctf_flag_position.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ctf_flag_position_detail;

namespace {
constexpr std::uint32_t headers_base = 0x10000000u;
constexpr std::uint32_t headers_data = 0x10010000u;
constexpr std::uint32_t object_base = 0x10020000u;
constexpr std::uint32_t out_pos_base = 0x10030000u;
constexpr std::uint32_t scratch = 0x10040000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected FCE50 tail dispatch");
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    if (target == 0xbad60u && site == 0xfce8cu) {
        // BAD60 takes 3 stack args (ret 12); writes marker matrix into buffer at EBX
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t a2 = r(s.memory, s.gp[4] + 12u, 4);
        hash = mix(mix(mix(hash, a0), a1), a2);
        std::mt19937_64 r2(hash);
        const std::uint32_t dst = s.gp[3]; // EBX
        w(s.memory, s.observe, site, dst + 0x60u, 4, std::uint32_t(r2()));
        w(s.memory, s.observe, site, dst + 0x64u, 4, std::uint32_t(r2()));
        w(s.memory, s.observe, site, dst + 0x68u, 4, std::uint32_t(r2()));
        s.gp[0] = std::uint32_t(r2());
        s.gp[1] = std::uint32_t(r2());
        s.gp[2] = std::uint32_t(r2());
        s.flags.load(std::uint32_t(r2()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12
        return;
    }
    if (target == 0xbbe00u && site == 0xfceabu) {
        w(s.memory, s.observe, site, s.gp[6] + 0u, 4, std::uint32_t(random()));
        w(s.memory, s.observe, site, s.gp[6] + 4u, 4, std::uint32_t(random()));
        w(s.memory, s.observe, site, s.gp[6] + 8u, 4, std::uint32_t(random()));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 0
        return;
    }
    throw std::runtime_error("Unexpected FCE50 dispatch target");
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
    const auto stack = 0x20010100u + pick(32u) * 4u;

    for (std::uint32_t at = object_base; at < object_base + 0x180u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = out_pos_base; at < out_pos_base + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = stack - 0xb0u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);

    const std::uint32_t idx = ((n & 8u) ? 0x1000u : 0u) + 1u + pick(32u);
    m.put(0x4ecbd0u, headers_base);
    m.put(headers_base + 0x44u, headers_data);
    m.put(headers_data + idx * 0xcu + 8u, object_base);
    m.put(object_base + 0x154u, 0xabcd0000u | pick(100u));

    if (shape < 4u) {
        m.put(object_base + 0x12cu, 0x1u | (pick(128u) << 1u), 1); // attached
    } else if (shape < 7u) {
        m.put(object_base + 0x12cu, (pick(128u) << 1u), 1); // unattached
    } else {
        m.put(object_base + 0x12cu, 0x1u, 1);
        const std::uint32_t targets[]{0x4ecbd0u, headers_base + 0x44u, headers_data + idx * 0xcu + 8u, object_base + 0x12cu};
        m.drop(targets[pick(4u)]);
    }

    m.put(stack, 0xfc0000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | idx;
    c.abi.gp[1] = out_pos_base;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_fce50(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_fce50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CTF_FLAG_POSITION");
    std::mt19937 rng(0xfce50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
