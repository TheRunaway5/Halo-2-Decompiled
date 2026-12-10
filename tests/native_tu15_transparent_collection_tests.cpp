// Validate native TU1.5 transparent geometry collector (44C80) against its
// source body in source_transparent_collection_tu15_generated.cpp.
#include "rendering/native_tu15_transparent_collection.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_transparent_collection_detail;

namespace {
constexpr std::uint32_t tag_instances = 0x10000000u;
constexpr std::uint32_t model_def_base = 0x10010000u;
constexpr std::uint32_t sections_base = 0x10020000u;
constexpr std::uint32_t bsp_base = 0x10030000u;
constexpr std::uint32_t clusters_base = 0x10040000u;
constexpr std::uint32_t insts_base = 0x10050000u;
constexpr std::uint32_t inst_defs_base = 0x10060000u;
constexpr std::uint32_t parts_base = 0x10070000u;
constexpr std::uint32_t material_base = 0x10080000u;
constexpr std::uint32_t scratch = 0x10090000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in 44c80");
    auto hash = mix(entry_hash(s, target), site);
    if (target == 0x45cd0u && site == 0x44e0cu) {
        hash = mix(hash, r(s.memory, s.gp[4], 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        std::uint32_t res = std::uint32_t(random());
        const bool accept = ((policy & 3u) == 0u) ? true : ((policy & 3u) == 1u ? false : ((s.gp[6] & 1u) == 0u));
        s.gp[0] = (res & 0xffffff00u) | (accept ? 1u : 0u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
    } else if (target == 0x41030u && site == 0x44e50u) {
        for (std::uint32_t off = 0u; off <= 0x1cu; off += 4u) {
            hash = mix(hash, r(s.memory, s.gp[4] + off, 4));
        }
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 32u;
    } else {
        throw std::runtime_error("Unexpected 44c80 dispatch");
    }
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
    const unsigned shape = n % 16u;
    const auto stack = 0x20010100u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(0x4f0414u, tag_instances);
    m.put(0x4ecc18u, bsp_base);

    const std::uint32_t tag_idx = 2u + pick(8u);
    m.put(tag_instances + tag_idx * 16u + 8u, model_def_base);
    m.put(model_def_base + 0x28u, sections_base);
    m.put(sections_base + 2u * 0x5cu + 0x34u, parts_base);

    m.put(bsp_base + 0xa0u, clusters_base);
    m.put(clusters_base + 3u * 0xb0u + 0x50u, parts_base);
    m.put(bsp_base + 0x13cu, inst_defs_base);
    m.put(bsp_base + 0x144u, insts_base);
    m.put(insts_base + 4u * 0x58u + 0x34u, 2u, 2);
    m.put(inst_defs_base + 2u * 0xc8u + 0x50u, parts_base);

    m.put(parts_base, 2u);
    m.put(material_base + 0x76u, 0x05u, 1);

    // Populate entries 0..3
    m.put(0x4cd39cu, 2u); // split
    m.put(0x4cd398u, 4u); // total
    for (unsigned i = 0u; i < 4u; ++i) {
        const std::uint32_t e = 0x4c6958u + i * 0x20u;
        m.put(e + 0x0u, 0x00000003u); // bit0 active, layer bit 1
        m.put(e + 0x4u, 0x12340000u | tag_idx);
        m.put(e + 0xcu, (4u << 18) | (2u << 9) | (5u << 4) | (i & 0xfu));
        m.put(e + 0x10u, material_base);
        m.put(e + 0x1au, 1u, 1);
        m.put(0x4cd3a4u + i, 0x10u + i, 1);
        m.put(0x4cd6f6u + i, i, 1);
        m.put(0x4cda48u + i * 4u, 0xaaaa0000u + i);
    }

    std::uint32_t arg0 = 0u;
    std::uint32_t arg1 = 0x00000002u;
    std::uint32_t arg2 = 5u;
    std::uint32_t arg3 = 0x1fu;
    std::uint32_t arg4 = 0x11111111u;
    std::uint32_t arg5 = 0x22222222u;
    std::uint32_t arg6 = 0x33333333u;
    std::uint32_t arg7 = 0u;
    std::uint32_t custom_policy = 0u;

    const std::uint32_t e0 = 0x4c6958u;
    switch (shape) {
    case 0u: // pass 0, empty range (split == 0)
        m.put(0x4cd39cu, 0u);
        break;
    case 1u: // pass != 0, empty range (split == total)
        arg0 = 1u;
        m.put(0x4cd398u, 2u);
        break;
    case 2u: // pass != 0, BSP cluster source (entry 2), material override 0xff, arg7 != 0
        arg0 = 1u;
        arg7 = 1u;
        m.put(0x4c6958u + 2u * 0x20u + 0x4u, 0xffffffffu);
        m.put(0x4c6958u + 2u * 0x20u + 0xcu, (3u << 9) | (5u << 4) | 2u);
        m.put(material_base + 0x76u, 0xffu, 1);
        break;
    case 3u: // pass 0, BSP instanced source, ah sign bit set (0x8000), sort_idx == 0xff
        m.put(e0 + 0x0u, 0x00009003u); // bit12 instanced | bit15 ah-sign | bit0 | bit1
        m.put(e0 + 0x4u, 0xffffffffu);
        m.put(0x4cd6f6u, 0xffu, 1);
        arg2 = 0x1fu;
        m.put(e0 + 0xcu, (4u << 18) | (0x1fu << 4) | 3u);
        break;
    case 4u: // skip layer_mask
        arg1 = 0x00000010u;
        break;
    case 5u: // skip render_layer
        arg2 = 7u;
        break;
    case 6u: // skip bit0 clear
        m.put(e0 + 0x0u, 0x00000002u);
        break;
    case 7u: // skip visible byte == 0
        m.put(e0 + 0x1au, 0u, 1);
        break;
    case 8u: // skip null parts
        m.put(sections_base + 2u * 0x5cu + 0x34u, 0u);
        break;
    case 9u: // skip nonpositive part count (0 or -1)
        m.put(parts_base, pick(2u) ? 0u : 0xffffffffu);
        break;
    case 10u: // filter reject (policy 1)
        custom_policy = 1u;
        break;
    case 11u: // mixed accept/reject (policy 2) + 3 parts
        custom_policy = 2u;
        m.put(parts_base, 3u);
        break;
    case 12u: // layer_mask high bit 20 (exercises 0x1fffffu mask vs 0x0fffffu)
        m.put(e0 + 0x0u, 0x00100001u);
        arg1 = 0x00100000u;
        break;
    case 13u: // positive non-zero ah byte (0x10: zf==0, sf==0; distinguishes sf!=0 from zf==0)
        m.put(e0 + 0x0u, 0x00001003u);
        m.put(e0 + 0x4u, 0xffffffffu);
        m.put(e0 + 0xcu, (4u << 18) | (5u << 4) | 3u);
        break;
    case 15u: { // fault injection
        const std::uint32_t targets[]{0x4cd39cu, 0x4c6958u, 0x4f0414u, model_def_base, parts_base, material_base};
        m.drop(targets[pick(6u)]);
        break;
    }
    default:
        m.put(parts_base, 2u);
        break;
    }

    m.put(stack + 0x0u, 0x44c00u + pick(0x100u));
    m.put(stack + 0x4u, arg0);
    m.put(stack + 0x8u, arg1);
    m.put(stack + 0xcu, arg2);
    m.put(stack + 0x10u, arg3);
    m.put(stack + 0x14u, arg4);
    m.put(stack + 0x18u, arg5);
    m.put(stack + 0x1cu, arg6);
    m.put(stack + 0x20u, arg7);
    random_abi(rng, c, stack);
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_44c80(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_44c80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TRANSPARENT_COLLECTION");
    std::mt19937 rng(0x44c80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
