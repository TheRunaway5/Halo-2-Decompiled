// Validate native TU1.5 character surface-slide solver (1FA510) against its
// source body in physics_live_support. Covers all 53 branch outcomes, all 3
// direct children (10F080, 1FB120, 1FAD40), 1/2/3-plane slide projection, x87
// cross-product & length normalization, FCOMIP comparisons, dual-NaN scalar
// SSE, bit-15 handles, biped object priority, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_character_surface_slide.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_character_surface_slide_detail;

namespace {
constexpr std::uint32_t havok_tbl = 0x10000000u;
constexpr std::uint32_t havok_data = 0x10001000u;
constexpr std::uint32_t obj_tbl = 0x10010000u;
constexpr std::uint32_t obj_data = 0x10011000u;
constexpr std::uint32_t contacts_mem = 0x10020000u;
constexpr std::uint32_t phys_ctx_mem = 0x10030000u;
constexpr std::uint32_t char_def_mem = 0x10031000u;
constexpr std::uint32_t vel_ctx_mem = 0x10032000u;
constexpr std::uint32_t in_dir_mem = 0x10033000u;
constexpr std::uint32_t def_up_mem = 0x10034000u;
constexpr std::uint32_t def_down_mem = 0x10035000u;
constexpr std::uint32_t out_normal_mem = 0x10040000u;
constexpr std::uint32_t out_plane_mem = 0x10041000u;
constexpr std::uint32_t out_push_mem = 0x10042000u;
constexpr std::uint32_t out_obj_mem = 0x10043000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned case_shape = 0;

unsigned arg_count(std::uint32_t target) {
    if (target == 0x10f080u) return 1u;
    if (target == 0x1fb120u) return 2u;
    if (target == 0x1fad40u) return 6u;
    return 0u;
}

void stub(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    const auto args = arg_count(target);
    for (unsigned k = 1u; k <= args; ++k) h = mix(h, r(s.memory, s.gp[4] + 4u * k));
    log_call(h);

    std::mt19937_64 rng(h);
    std::uint32_t answer = std::uint32_t(rng());
    if (target == 0x10f080u) {
        if (case_shape == 2u) {
            answer &= 0xffffff00u;
        } else {
            const std::uint32_t out_v = s.gp[7];
            w(s.memory, s.observe, 0x10f081u, out_v, 4, u(0.25f));
            w(s.memory, s.observe, 0x10f082u, out_v + 4u, 4, u(-0.5f));
            w(s.memory, s.observe, 0x10f083u, out_v + 8u, 4, u(0.125f));
            answer = (answer & 0xffffff00u) | 1u;
        }
    } else if (target == 0x1fb120u) {
        const std::uint32_t cptr = s.gp[2];
        const std::uint32_t cidx = (cptr >= contacts_mem) ? ((cptr - contacts_mem) / 0x48u) : 99u;
        bool ok = true;
        if (case_shape == 5u && cidx == 2u) ok = false;
        else if (case_shape == 15u && cidx == 0u) ok = false;
        else if (case_shape == 25u) ok = (rng() & 3u) != 0u;
        answer = ok ? ((answer & 0xffffff00u) | 1u) : (answer & 0xffffff00u);
    } else if (target == 0x1fad40u) {
        const std::uint32_t out_n = r(s.memory, s.gp[4] + 24u);
        const float out_z = (case_shape == 20u || case_shape == 21u || case_shape == 25u) ? 0.9f : 0.1f;
        w(s.memory, s.observe, 0x1fad41u, out_n, 4, u(0.0f));
        w(s.memory, s.observe, 0x1fad42u, out_n + 4u, 4, u(0.0f));
        w(s.memory, s.observe, 0x1fad43u, out_n + 8u, 4, u(out_z));
    }

    w(s.memory, s.observe, target + 2u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = answer;
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 4u + 4u * args;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_10f080(WorldState &s) { stub(s, 0x10f080u); }
static void run_1fb120(WorldState &s) { stub(s, 0x1fb120u); }
static void run_1fad40(WorldState &s) { stub(s, 0x1fad40u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
template<class Mem>
void put_contact(Mem &m, unsigned idx, std::uint32_t surf_h, std::uint32_t obj_h,
                 float depth, float nx, float ny, float nz) {
    const std::uint32_t base = contacts_mem + idx * 0x48u;
    m.put(base + 0x14u, surf_h);
    m.put(base + 0x18u, obj_h);
    m.put(base + 0x24u, u(depth));
    m.put(base + 0x28u, u(nx));
    m.put(base + 0x2cu, u(ny));
    m.put(base + 0x30u, u(nz));
}

template<class Mem>
void put_obj_type(Mem &m, std::uint32_t handle, std::uint8_t type_byte) {
    const std::uint32_t idx = handle & 0xffffu;
    m.put(obj_data + idx * 12u, std::uint32_t(type_byte) << 24u);
}

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = index % 27u;
    case_shape = shape;
    const std::uint32_t sp = 0x20020000u + pick(16u) * 4u;

    // Global constants and tables.
    m.put(0x52be5cu, havok_tbl);
    m.put(havok_tbl + 0x44u, havok_data);
    m.put(0x4ecbd0u, obj_tbl);
    m.put(obj_tbl + 0x44u, obj_data);
    m.put(0x474d10u, def_up_mem);
    m.put(def_up_mem, u(0.0f));
    m.put(def_up_mem + 4u, u(0.0f));
    m.put(def_up_mem + 8u, u(1.0f));
    m.put(0x474d1cu, def_down_mem);
    m.put(def_down_mem, u(0.0f));
    m.put(def_down_mem + 4u, u(0.0f));
    m.put(def_down_mem + 8u, u(-1.0f));

    m.put(0x46a0dcu, u(-1.0f));
    m.put(0x46a20cu, u(0.5f));
    m.put(0x46a0ecu, u(1.0e-4f));
    m.put(0x46a0d0u, u(1.0f));
    m.put(0x45695cu, u(1.0e6f));
    m.put(0x46a71cu, u(-1.0e-5f));
    m.put(0x46a180u, u(0.1f));

    for (unsigned k = 0; k < 64u; ++k) m.put(scratch + k * 4u, 0u);
    m.put(out_normal_mem, 0u);
    m.put(out_normal_mem + 4u, 0u);
    m.put(out_normal_mem + 8u, 0u);
    m.put(out_plane_mem, 0u);
    m.put(out_push_mem, 0u);
    m.put(out_obj_mem, 0u);

    const std::uint32_t h_idx = (shape == 24u) ? 0x8003u : pick(3u);
    const std::uint32_t h_handle = (std::uint32_t(rng()) << 16u) | h_idx;
    const std::uint32_t havok_entry = havok_data + (h_idx & 0xffffu) * 0xa0u;

    m.put(vel_ctx_mem, u(0.1f));
    m.put(vel_ctx_mem + 4u, u(-0.2f));
    m.put(vel_ctx_mem + 8u, u(0.05f));
    m.put(vel_ctx_mem + 0x64u, u(0.05f));
    m.put(vel_ctx_mem + 0x68u, u(-0.05f));
    m.put(vel_ctx_mem + 0x6cu, u(0.25f));

    float dir_x = 1.0f, dir_y = 0.25f, dir_z = -0.1f;
    std::uint32_t use_vel_ctx = 0u;
    std::uint32_t support_obj = 0xffffffffu;
    std::uint32_t prev_support = 0x00001234u;
    std::uint32_t pref_surf = 0xffffffffu;
    std::uint32_t def_flags = 0x8u;
    std::uint32_t phys_flags = 0x0u;
    float ovx = 1.0f, ovy = 0.0f, ovz = 0.0f;
    std::int32_t ncontacts = 1;

    put_contact(m, 0, 0x1111u, 0xffffffffu, 0.05f, -1.0f, 0.0f, 0.2f);
    put_obj_type(m, 0x00010001u, 2u);
    put_obj_type(m, 0x00020002u, 1u);
    put_obj_type(m, 0x00030003u, 0u);
    put_obj_type(m, 0x00048002u, 0u);

    switch (shape) {
    case 0:
        use_vel_ctx = 1u;
        break;
    case 1:
        use_vel_ctx = 0u;
        support_obj = 0xffffffffu;
        break;
    case 2:
        support_obj = 0x00010001u;
        break;
    case 3:
        support_obj = 0x00010001u;
        break;
    case 4:
        pref_surf = 0x1111u;
        ncontacts = 0;
        break;
    case 5:
        pref_surf = 0x1111u;
        ncontacts = 4;
        put_contact(m, 0, 0x2222u, 0xffffffffu, 0.05f, 0.0f, 0.0f, 0.9f);
        put_contact(m, 1, 0x1111u, 0xffffffffu, 0.05f, 0.0f, 0.0f, 0.2f);
        put_contact(m, 2, 0x1111u, 0xffffffffu, 0.05f, 0.0f, 0.0f, 0.9f);
        put_contact(m, 3, 0x1111u, 0xffffffffu, 0.05f, 0.0f, 0.1f, 0.95f);
        break;
    case 6:
        def_flags = 0x8u;
        phys_flags = 0x0u;
        break;
    case 7:
        def_flags = 0x8u;
        phys_flags = 0x2u;
        break;
    case 8:
        def_flags = 0x0u;
        phys_flags = 0x2u;
        break;
    case 9:
        def_flags = 0x0u;
        phys_flags = 0x0u;
        support_obj = 0xffffffffu;
        prev_support = 0xffffffffu;
        break;
    case 10:
        def_flags = 0x0u;
        phys_flags = 0x0u;
        dir_z = 0.5f;
        ovx = 1.0f;
        break;
    case 11:
        def_flags = 0x0u;
        phys_flags = 0x0u;
        dir_z = -0.5f;
        ovx = 0.0f; ovy = 0.0f; ovz = 0.0f;
        break;
    case 12:
        dir_x = 0.0f; dir_y = 0.0f; dir_z = 0.0f;
        m.put(0x46a0ecu, u(1.0e-4f));
        break;
    case 13:
        dir_x = 0.0f; dir_y = 0.0f; dir_z = 0.0f;
        m.put(0x46a0ecu, u(0.0f));
        break;
    case 14:
        ncontacts = 0;
        def_flags = 0x8u;
        break;
    case 15:
        ncontacts = 4;
        phys_flags = 0x0u;
        dir_x = 1.0f; dir_y = 0.0f; dir_z = 0.0f;
        put_contact(m, 0, 0x1111u, 0xffffffffu, 0.05f, -1.0f, 0.0f, 0.0f);
        put_contact(m, 1, 0x1111u, 0xffffffffu, 0.05f, 1.0f, 0.0f, 0.0f);
        put_contact(m, 2, 0x1111u, 0xffffffffu, 0.05f, -0.8f, 0.0f, 0.0f);
        put_contact(m, 3, 0x1111u, 0xffffffffu, 0.05f, -0.3f, 0.0f, 0.0f);
        break;
    case 16:
        phys_flags = 0x2u;
        pref_surf = 0xffffffffu;
        break;
    case 17:
        phys_flags = 0x2u;
        pref_surf = 0x1111u;
        ncontacts = 2;
        put_contact(m, 0, 0x2222u, 0xffffffffu, 0.05f, -1.0f, 0.0f, 0.0f);
        put_contact(m, 1, 0x1111u, 0xffffffffu, 0.05f, -1.0f, 0.0f, 0.0f);
        break;
    case 18:
        def_flags = 0x0u;
        phys_flags = 0x2u;
        dir_x = 1.0f; dir_y = 0.0f; dir_z = 0.0f;
        ncontacts = 1;
        put_contact(m, 0, 0x1111u, 0xffffffffu, 0.05f, 1.0f, 0.0f, 0.0f);
        break;
    case 19:
        def_flags = 0x8u;
        phys_flags = 0x0u;
        dir_x = 1.0f; dir_y = 0.0f; dir_z = 0.0f;
        ncontacts = 1;
        put_contact(m, 0, 0x1111u, 0xffffffffu, 0.05f, 1.0f, 0.0f, 0.0f);
        break;
    case 20:
        dir_x = 1.0f; dir_y = 1.0f; dir_z = 1.0f;
        ncontacts = 2;
        put_contact(m, 0, 0x1111u, 0xffffffffu, 0.05f, -1.0f, 0.0f, 0.0f);
        put_contact(m, 1, 0x1111u, 0xffffffffu, 0.05f, 0.0f, -1.0f, 0.0f);
        break;
    case 21:
        dir_x = 1.0f; dir_y = 1.0f; dir_z = 1.0f;
        ncontacts = 3;
        put_contact(m, 0, 0x1111u, 0xffffffffu, 0.05f, -1.0f, 0.0f, 0.0f);
        put_contact(m, 1, 0x1111u, 0xffffffffu, 0.05f, 0.0f, -1.0f, 0.0f);
        put_contact(m, 2, 0x1111u, 0xffffffffu, 0.05f, 0.0f, 0.0f, -1.0f);
        break;
    case 22:
        dir_x = 1.0f; dir_y = 1.0f; dir_z = 0.0f;
        m.put(0x46a0ecu, u(0.05f));
        m.put(0x46a71cu, u(0.0f));
        ncontacts = 2;
        put_contact(m, 0, 0x1111u, 0xffffffffu, 0.05f, -1.0f, 0.0f, 0.0f);
        put_contact(m, 1, 0x1111u, 0xffffffffu, 0.05f, -1.0f, -1.0e-3f, 0.0f);
        break;
    case 23:
        phys_flags = 0x2u;
        dir_x = 1.0f; dir_y = 0.0f; dir_z = 0.0f;
        ncontacts = 4;
        put_contact(m, 0, 0x1111u, 0xffffffffu, 10.0f, -1.0f, 0.0f, 0.0f);
        put_contact(m, 1, 0x1111u, 0x00010001u, 0.0f, 1.0f, 0.0f, 0.0f);
        put_contact(m, 2, 0x1111u, 0x00020002u, 0.0f, -1.0f, 0.0f, 0.0f);
        put_contact(m, 3, 0x1111u, 0x00030003u, 0.0f, -0.5f, 0.0f, 0.0f);
        break;
    case 24:
        phys_flags = 0x2u;
        use_vel_ctx = 1u;
        m.put(vel_ctx_mem, 0x7fc00011u);
        m.put(vel_ctx_mem + 4u, 0x7fc00022u);
        m.put(vel_ctx_mem + 8u, 0x7fc00033u);
        m.put(in_dir_mem, 0x7fc00044u);
        m.put(in_dir_mem + 4u, 0x7fc00055u);
        m.put(in_dir_mem + 8u, 0x7fc00066u);
        ncontacts = 2;
        put_contact(m, 0, 0x1111u, 0x00010001u, 0.0f, -1.0f, 0.0f, 0.0f);
        put_contact(m, 1, 0x1111u, 0x00048002u, 0.0f, 0.0f, -1.0f, 0.0f);
        break;
    case 25:
        use_vel_ctx = pick(2u);
        support_obj = pick(2u) ? 0xffffffffu : 0x00010001u;
        prev_support = pick(2u) ? support_obj : 0x00020002u;
        pref_surf = pick(2u) ? 0xffffffffu : 0x1111u;
        def_flags = pick(2u) ? 0x8u : 0x0u;
        phys_flags = pick(2u) ? 0x2u : 0x0u;
        dir_x = float(int(pick(9u)) - 4) * 0.5f;
        dir_y = float(int(pick(9u)) - 4) * 0.5f;
        dir_z = float(int(pick(9u)) - 4) * 0.5f;
        ovx = pick(2u) ? 0.0f : 1.0f;
        ncontacts = std::int32_t(pick(5u));
        for (int k = 0; k < ncontacts; ++k) {
            put_contact(m, unsigned(k),
                        pick(2u) ? 0x1111u : 0x2222u,
                        pick(2u) ? 0xffffffffu : (0x00010001u + pick(3u) * 0x00010001u),
                        float(pick(4u)) * 0.5f,
                        float(int(pick(5u)) - 2) * 0.5f,
                        float(int(pick(5u)) - 2) * 0.5f,
                        float(int(pick(5u)) - 2) * 0.5f);
        }
        break;
    case 26:
        use_vel_ctx = pick(2u);
        phys_flags = pick(2u) ? 0x2u : 0x0u;
        def_flags = pick(2u) ? 0x8u : 0x0u;
        pref_surf = pick(2u) ? 0x1111u : 0xffffffffu;
        ncontacts = 2;
        put_contact(m, 0, 0x1111u, 0x00010001u, 0.0f, -1.0f, 0.0f, 0.0f);
        put_contact(m, 1, 0x1111u, 0x00030003u, 0.0f, 0.0f, -1.0f, 0.0f);
        break;
    }

    if (shape != 24u) {
        m.put(in_dir_mem, u(dir_x));
        m.put(in_dir_mem + 4u, u(dir_y));
        m.put(in_dir_mem + 8u, u(dir_z));
    }

    m.put(char_def_mem, def_flags);
    m.put(char_def_mem + 0xcu, u(0.5f));
    m.put(char_def_mem + 0x54u, u(0.5f));

    m.put(phys_ctx_mem, char_def_mem);
    m.put(phys_ctx_mem + 4u, support_obj);
    m.put(phys_ctx_mem + 8u, prev_support);
    m.put(phys_ctx_mem + 0x18u, phys_flags);
    m.put(phys_ctx_mem + 0x24u, u(1.0f));
    m.put(phys_ctx_mem + 0x34u, u(ovx));
    m.put(phys_ctx_mem + 0x38u, u(ovy));
    m.put(phys_ctx_mem + 0x3cu, u(ovz));
    m.put(phys_ctx_mem + 0x40u, h_handle);
    m.put(phys_ctx_mem + 0x44u, pref_surf);

    m.put(havok_entry + 0x88u, contacts_mem);
    m.put(havok_entry + 0x8cu, std::uint32_t(ncontacts));

    for (std::uint32_t at = sp - 0xc0u; at < sp + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(sp, 0x1fa51000u);
    m.put(sp + 4u, phys_ctx_mem);
    m.put(sp + 8u, use_vel_ctx);
    m.put(sp + 12u, out_normal_mem);
    m.put(sp + 16u, out_plane_mem);
    m.put(sp + 20u, out_push_mem);
    m.put(sp + 24u, out_obj_mem);

    random_abi(rng, c, sp);
    c.abi.gp[0] = vel_ctx_mem;
    c.abi.gp[1] = in_dir_mem;
    if (c.abi.x87_depth > 5u && shape != 26u) c.abi.x87_depth = pick(5u);

    if (shape == 26u) {
        if (pick(5u) == 0u) {
            c.abi.x87_depth = 6u + pick(3u);
        } else {
            const std::uint32_t targets[]{
                0x52be5cu, havok_tbl + 0x44u, in_dir_mem + 4u, 0x474d10u,
                phys_ctx_mem + 0x40u, phys_ctx_mem + 0x44u, havok_entry + 0x8cu,
                contacts_mem + 0x28u, contacts_mem + 0x30u, 0x46a0ecu, 0x46a0d0u,
                0x45695cu, 0x46a71cu, 0x4ecbd0u, out_normal_mem + 8u, out_push_mem, out_obj_mem
            };
            m.drop(targets[pick(std::uint32_t(std::size(targets)))]);
        }
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1fa510(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x10f080u: original::run_10f080(v); break;
            case 0x1fb120u: original::run_1fb120(v); break;
            case 0x1fad40u: original::run_1fad40(v); break;
            default: throw std::logic_error("Unbound character surface slide direct child");
            }
        });
}

void reference(WorldState &s) { original::run_1fa510(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CHARACTER_SURFACE_SLIDE");
    std::mt19937 rng(0x1fa510u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 9u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
