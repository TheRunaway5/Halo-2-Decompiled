// Validate native TU1.5 object damage receiver registration (E89B0) against its
// source body in source_damage_receiver_tu15_generated.cpp.
#include "gameplay/objects/native_tu15_damage_receiver_register.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_damage_receiver_register_detail;

namespace {
constexpr std::uint32_t array_base = 0x10000000u;
constexpr std::uint32_t headers_base = 0x10010000u;
constexpr std::uint32_t obj_base = 0x10020000u;
constexpr std::uint32_t tags_base = 0x10030000u;
constexpr std::uint32_t tag_def_base = 0x10040000u;
constexpr std::uint32_t scratch = 0x10050000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0xbbe00u || site != 0xe8a05u) {
        throw std::runtime_error("Unexpected e89b0 dispatch");
    }
    auto hash = mix(entry_hash(s, target), site);
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    w(s.memory, s.observe, site, s.gp[6] + 0u, 4, std::uint32_t(hash));
    w(s.memory, s.observe, site, s.gp[6] + 4u, 4, std::uint32_t(hash >> 16));
    w(s.memory, s.observe, site, s.gp[6] + 8u, 4, std::uint32_t(hash >> 32));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}

void create_child(WorldState &s) {
    auto hash = entry_hash(s, 0x1e9290u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
    hash = mix(hash, r(s.memory, s.gp[0] + 0u, 4));
    hash = mix(hash, r(s.memory, s.gp[0] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[0] + 8u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x1e9290u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // ret 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1e9290(WorldState &s) { create_child(s); }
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
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    const std::uint32_t slot = (shape == 3u) ? (0x8002u + pick(16u)) : (2u + pick(16u));
    const std::uint32_t tag_idx = (shape == 4u) ? (0x8003u + pick(16u)) : (3u + pick(16u));
    m.put(0x4ecbd0u, array_base);
    m.put(array_base + 0x44u, headers_base);
    m.put(headers_base + slot * 12u + 8u, obj_base);
    m.put(obj_base + 0x0u, 0xabcd0000u | tag_idx);
    m.put(0x4f0414u, tags_base);
    m.put(tags_base + tag_idx * 16u + 8u, tag_def_base);
    m.put(tag_def_base + 0x30cu, 0x11223344u);
    m.put(tag_def_base + 0x1f0u, 0x00000100u);
    m.put(tag_def_base + 0x310u, std::uint32_t(rng()) & 0xffffu, 2);

    if (shape == 0u) {
        m.put(tag_def_base + 0x30cu, 0xffffffffu); // no_receiver_tag
    } else if (shape == 1u) {
        m.put(tag_def_base + 0x1f0u, 0xfffffeffu); // receiver_flag_clear
    } else if (shape == 7u) {
        const std::uint32_t targets[]{0x4ecbd0u, obj_base, 0x4f0414u, tag_def_base + 0x30cu};
        m.drop(targets[pick(4u)]);
    }

    m.put(stack + 0x0u, 0xe8900u + pick(0x100u));
    m.put(stack + 0x4u, (std::uint32_t(rng()) & 0xffff0000u) | slot);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_e89b0(v); },
        dispatch_child, create_child);
}
void reference(WorldState &s) { original::run_e89b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_DAMAGE_RECEIVER_REGISTER");
    std::mt19937 rng(0xe89b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
