// Validate native TU1.5 biped targeting velocity projection (1AF490)
// against its original body in source_targeting_input_tu15_reference.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_biped_targeting_velocity.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_biped_targeting_velocity_detail;

namespace {
constexpr std::uint32_t obj_array = 0x10010000u;
constexpr std::uint32_t obj_data = 0x10011000u;
constexpr std::uint32_t unit_obj = 0x10012000u;
constexpr std::uint32_t support_obj = 0x10013000u;
constexpr std::uint32_t phys_array = 0x10014000u;
constexpr std::uint32_t phys_data = 0x10015000u;
constexpr std::uint32_t zero_vec = 0x10016000u;
constexpr std::uint32_t out_vel = 0x10017000u;
constexpr std::uint32_t scratch = 0x10018000u;
constexpr std::uint32_t mode_slot = 0x10018010u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t cfg = r(s.memory, mode_slot, 4);
    if (target == 0xe65a0u) {
        s.gp[0] = (cfg & 1u) ? 1u : 0u;
        s.gp[4] += 4u;
    } else if (target == 0x10eeb0u) {
        if (cfg & 2u) {
            const std::uint32_t ref_ptr = r(s.memory, s.gp[4] + 8u, 4);
            w(s.memory, s.observe, target, ref_ptr + 0u, 4, fbits(0.5f));
            w(s.memory, s.observe, target, ref_ptr + 4u, 4, fbits(-0.25f));
            w(s.memory, s.observe, target, ref_ptr + 8u, 4, fbits(0.75f));
            s.gp[0] = 1u;
        } else {
            s.gp[0] = 0u;
        }
        s.gp[4] += 16u; // ret 12
    } else if (target == 0xbcdf0u) {
        s.gp[0] = (cfg & 4u) ? support_obj : 0u;
        s.gp[4] += 8u; // ret 4
    } else if (target == 0xbbe00u) {
        w(s.memory, s.observe, target, s.gp[6] + 0u, 4, fbits(1.0f));
        w(s.memory, s.observe, target, s.gp[6] + 4u, 4, fbits(2.0f));
        w(s.memory, s.observe, target, s.gp[6] + 8u, 4, fbits(3.0f));
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 4u;
    } else if (target == 0x1d8cd0u) {
        w(s.memory, s.observe, target, s.gp[6] + 0u, 4, fbits(-1.25f));
        w(s.memory, s.observe, target, s.gp[6] + 4u, 4, fbits(0.5f));
        w(s.memory, s.observe, target, s.gp[6] + 8u, 4, fbits(0.25f));
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 8u; // ret 4
    } else if (target == 0xbc200u) {
        const std::uint32_t dst = s.gp[1];
        w(s.memory, s.observe, target, dst + 0u, 4, (cfg & 8u) ? special_float(random) : fbits(2.5f));
        w(s.memory, s.observe, target, dst + 4u, 4, (cfg & 8u) ? special_float(random) : fbits(-1.5f));
        w(s.memory, s.observe, target, dst + 8u, 4, (cfg & 8u) ? special_float(random) : fbits(3.25f));
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 8u; // ret 4
    } else {
        s.required(site, target, tail);
        return;
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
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
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1af700u);
    m.put(scratch, 0u);

    const std::uint32_t unit_idx = 1u + pick(6u);
    const std::uint32_t unit_datum = (0xe123u << 16) | unit_idx;
    const std::uint32_t phys_idx = 1u + pick(4u);
    const std::uint32_t phys_datum = (0xa456u << 16) | phys_idx;

    m.put(0x4ecbd0u, obj_array);
    m.put(obj_array + 0x44u, obj_data);
    m.put(obj_data + unit_idx * 12u + 3u, 0u, 1); // biped type 0
    m.put(obj_data + unit_idx * 12u + 8u, unit_obj);

    m.put(0x474d04u, zero_vec);
    m.put(zero_vec + 0u, fbits(0.0f));
    m.put(zero_vec + 4u, fbits(0.0f));
    m.put(zero_vec + 8u, fbits(0.0f));

    m.put(0x52be5cu, phys_array);
    m.put(phys_array + 0x44u, phys_data);
    const std::uint32_t phys_rec = phys_data + (phys_idx * 5u << 5);
    m.put(phys_rec + 0x74u, 4u);

    m.put(unit_obj + 0x14u, 0xffffffffu);
    m.put(unit_obj + 0xc1u, 0u, 1);
    m.put(unit_obj + 0x3dcu, 1u, 1);
    m.put(unit_obj + 0x40cu, 1u);
    m.put(unit_obj + 0x448u, 0x12340002u);

    std::mt19937_64 frng(rng());
    const bool special = (shape == 9u);
    m.put(unit_obj + 0x450u, special ? special_float(frng) : fbits(0.0f));
    m.put(unit_obj + 0x454u, special ? special_float(frng) : fbits(0.6f));
    m.put(unit_obj + 0x458u, special ? special_float(frng) : fbits(0.8f));

    m.put(support_obj + 0xb4u, phys_datum);
    for (std::uint32_t off = 0u; off < 12u; off += 4u)
        m.put(out_vel + off, 0u);

    std::uint32_t cfg = 4u; // try_get returns support_obj by default
    switch (shape) {
    case 0: // not biped type
        m.put(obj_data + unit_idx * 12u + 3u, static_cast<std::uint8_t>(1u + pick(4u)), 1);
        break;
    case 1: // has parent
        m.put(unit_obj + 0x14u, 0x11110001u);
        break;
    case 2: // flag c1 bit 0 set
        m.put(unit_obj + 0xc1u, 1u, 1);
        break;
    case 3: // ground state != 1
        m.put(unit_obj + 0x3dcu, static_cast<std::uint8_t>(pick(2u) ? 0u : 2u), 1);
        break;
    case 4: // exempt query returns 1
        cfg |= 1u;
        break;
    case 5: // direct surface vel succeeded
        cfg |= 2u;
        break;
    case 6: // standing physics vel succeeded
        m.put(unit_obj + 0x40cu, pick(4u));
        break;
    case 7: // standing_obj invalid / null / phys invalid
        if (pick(3u) == 0u) m.put(unit_obj + 0x448u, 0xffffffffu);
        else if (pick(2u) == 0u) cfg = 0u;
        else m.put(support_obj + 0xb4u, 0xffffffffu);
        break;
    case 8: // body index out of range (negative or >= count)
        m.put(unit_obj + 0x40cu, pick(2u) ? 0xffffffffu : 5u);
        break;
    case 9: // special float NaN/Inf/subnormal stress
        cfg = (n & 16u) ? (4u | 8u) : (2u | 8u);
        break;
    case 10: // negative/edge body index 0 with count 1
        m.put(phys_rec + 0x74u, 1u);
        m.put(unit_obj + 0x40cu, 0u);
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{0x4ecbd0u, obj_data, unit_obj, zero_vec, out_vel};
            m.drop(drops[pick(5u)]);
        }
        break;
    }

    m.put(mode_slot, cfg);
    m.put(stack + 4u, unit_datum);
    m.put(stack + 8u, out_vel);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1af490(v); }, dispatch_child);
}
bool native_with_observation(WorldState &s) {
    owner::run_native(s, dispatch_child);
    return true;
}
void reference(WorldState &s) { original::run_1af490(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BIPED_TARGETING_VELOCITY");
    std::mt19937 rng(0x1af490u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    std::set<std::uint32_t> visited;
    for (unsigned n = 0; n < cases; ++n) {
        auto c = author(rng, n);
        if (mode == "full-observation") {
            if (!compare_instruction_interruptions(n, c, native_with_observation, reference, t, visited)) return 1;
        } else if (!compare(n, c, native, reference, t)) return 1;
    }
    if (mode == "full-observation") {
        if (cases >= 120 && visited.size() != 129) throw std::runtime_error("Incomplete velocity instruction coverage");
    } else if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
