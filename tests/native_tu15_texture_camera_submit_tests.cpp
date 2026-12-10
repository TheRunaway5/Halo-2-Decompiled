// Validate native TU1.5 texture-camera render-window submission (2B9F0)
// against its source body in source_texture_camera_producer. Covers camera
// override vs default fallback, alternate vs standard render pipeline,
// optional extra pass ([0x4C66F8] != -1), DF=0 and DF=1 string ops,
// stack/global aliasing, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_submit.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_submit_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;

static void mix_call(WorldState &s, std::uint32_t tag, std::uint32_t ret_bytes = 0u) {
    std::uint64_t ch = entry_hash(s, tag);
    std::uint32_t h = tag ^ s.gp[0] ^ (s.gp[1] * 3u) ^ (s.gp[2] * 5u) ^ (s.gp[3] * 7u)
                      ^ (s.gp[6] * 11u) ^ (s.gp[7] * 13u);
    if (tag == 0x2fd70u) {
        // Frustum builder reads ESI camera and writes EBX frustum.
        for (std::uint32_t off = 0u; off < 0x1du * 4u; off += 4u)
            h = (h * 16777619u) ^ r(s.memory, s.gp[6] + off, 4);
        ch = mix(ch, h);
        log_call(ch);
        w(s.memory, s.observe, tag, s.gp[3], 4, h);
    } else if (tag == 0x132b0u) {
        // Submit window reads pushed slot pointer [ESP+4] and hashes entire 0x298 packet!
        const auto slot = r(s.memory, s.gp[4] + 4u, 4);
        for (std::uint32_t off = 0u; off < 0x298u; off += 4u)
            h = (h * 16777619u) ^ r(s.memory, slot + off, 4);
        ch = mix(ch, h);
        log_call(ch);
        w(s.memory, s.observe, tag, slot + 0x290u, 4, h);
    } else if (tag == 0x14a62eu) {
        const auto aux = r(s.memory, s.gp[4] + 4u, 4);
        const auto cam_tail = r(s.memory, s.gp[4] + 8u, 4);
        h = (h * 16777619u) ^ aux ^ cam_tail;
        ch = mix(ch, h);
        log_call(ch);
    } else if (tag == 0x2c390u) {
        h ^= r(s.memory, 0x4f2d78u, 4) ^ (r(s.memory, 0x4f5bb0u, 4) * 17u);
        ch = mix(ch, h);
        log_call(ch);
    } else if (tag == 0x3fd60u) {
        h ^= r(s.memory, 0x4f5b3cu, 4);
        ch = mix(ch, h);
        log_call(ch);
    } else if (tag == 0x3d2b0u) {
        h ^= r(s.memory, 0x4c66f4u, 4) ^ r(s.memory, 0x4c66f8u, 4) ^ r(s.memory, 0x4c66fcu, 4)
             ^ r(s.memory, 0x4c6700u, 4) ^ r(s.memory, 0x4c6704u, 4) ^ r(s.memory, 0x4c6708u, 4)
             ^ r(s.memory, 0x4c670cu, 4) ^ r(s.memory, 0x4c6830u, 1) ^ r(s.memory, 0x4c6858u, 4);
        ch = mix(ch, h);
        log_call(ch);
    } else {
        log_call(ch);
    }
    s.gp[0] = h;
    s.gp[1] = h ^ 0x11223344u;
    s.gp[2] = h ^ 0x55667788u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += ret_bytes;
}

static void run_3d2b0(WorldState &s) { mix_call(s, 0x3d2b0u); }
static void run_3ea50(WorldState &s) { mix_call(s, 0x3ea50u); }
static void run_13c00(WorldState &s) { mix_call(s, 0x13c00u); }

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    std::uint32_t ret_bytes = 0u;
    if (target == 0x132b0u) ret_bytes = 4u;
    else if (target == 0x14a62eu) ret_bytes = 8u;
    mix_call(s, target, ret_bytes);
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t entry_camera_base = 0x10200000u;
constexpr std::uint32_t override_camera_base = 0x10210000u;
constexpr std::uint32_t source_view_base = 0x10220000u;
constexpr std::uint32_t extra_params_base = 0x10230000u;

const SourcePhysicsContactRuntimeServices::RequiredOwner required_owner =
    [](SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
       SourcePhysicsContactRuntimeAbi &a, const SourcePhysicsContactRecordObserver &o) {
        if (call.target != 0x2fd70u || call.tail)
            throw std::logic_error("unexpected required call in 2B9F0 test");
        SourcePhysicsWorldRuntimeServices none;
        WorldState s{m, o, none, SourcePhysicsContactImage::TitleUpdate15};
        s.load(a);
        original::mix_call(s, call.target, 0u);
        a = s.save();
    };

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 16u;
    const auto stack = 0x20040000u + std::uint32_t(rng() % 16u) * 4u;

    // Seed stack frame, arguments, globals, and buffers.
    for (auto at = stack - 0x400u; at < stack + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = entry_camera_base - 0x100u; at < entry_camera_base + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = override_camera_base - 0x100u; at < override_camera_base + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = source_view_base - 0x200u; at < source_view_base + 0x300u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = extra_params_base; at < extra_params_base + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    // Global texture camera buffers (with padding below for DF=1 tests!)
    for (auto at = 0x4c6400u; at < 0x4c6900u; at += 4u) m.put(at, std::uint32_t(rng()));
    // Window stack (slots 0..4, with room below for DF=1!)
    const std::uint32_t prev_depth = (shape == 9u) ? 1u : (rng() % 3u);
    const std::uint32_t next_slot = 0x4918f0u + (prev_depth + 1u) * 0x298u;
    for (auto at = next_slot - 0x300u; at < next_slot + 0x300u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x47357cu, prev_depth);
    m.put(0x4f2d78u, std::uint32_t(rng()));
    m.put(0x4f5bb0u, std::uint32_t(rng()));
    m.put(0x4f5b38u, std::uint32_t(rng()));
    m.put(0x4f5b3cu, std::uint32_t(rng()));

    std::uint32_t camera_override = (shape % 2u == 0u) ? 0u : override_camera_base;
    std::uint32_t alt_flag = (shape == 0u || shape == 1u || shape == 2u) ? (1u + (rng() % 3u)) : 0u;
    std::uint32_t render_mode = (shape == 3u || shape == 4u) ? 0xffffffffu : (rng() % 5u);

    m.put(0x4f5a64u, alt_flag);

    random_abi(rng, c, stack);
    c.abi.gp[0] = entry_camera_base;
    c.abi.gp[2] = std::uint32_t(rng());
    if (shape == 10u) {
        // Test Direction Flag DF=1 on all string ops!
        c.abi.eflags |= 0x400u;
        // Ensure downward stack/packet accesses stay in mapped range
        for (auto at = stack - 0x800u; at < stack - 0x400u; at += 4u) m.put(at, std::uint32_t(rng()));
    } else {
        c.abi.eflags &= ~0x400u;
    }

    // 17 stack arguments at [stack + 0x04 .. stack + 0x44]
    m.put(stack + 0x00u, 0xfeedfaceu);
    m.put(stack + 0x04u, std::uint32_t(rng()));       // window_index
    m.put(stack + 0x08u, camera_override);             // camera_override
    m.put(stack + 0x0cu, std::uint32_t(rng()));       // window_flag_17
    m.put(stack + 0x10u, std::uint32_t(rng()));       // window_flags
    m.put(stack + 0x14u, std::uint32_t(rng()));       // flag_4c6708
    m.put(stack + 0x18u, std::uint32_t(rng()));       // frustum_param
    m.put(stack + 0x1cu, std::uint32_t(rng()));       // field_12
    m.put(stack + 0x20u, render_mode);                 // render_mode
    m.put(stack + 0x24u, std::uint32_t(rng()));       // render_aux
    m.put(stack + 0x28u, std::uint32_t(rng()));       // flag_4c6709
    m.put(stack + 0x2cu, std::uint32_t(rng()));       // param_4c670c
    m.put(stack + 0x30u, source_view_base);            // source_view
    m.put(stack + 0x34u, std::uint32_t(rng()));       // field_16
    m.put(stack + 0x38u, std::uint32_t(rng()));       // field_14
    m.put(stack + 0x3cu, std::uint32_t(rng()));       // field_2a0
    m.put(stack + 0x40u, std::uint32_t(rng()));       // field_2a4
    m.put(stack + 0x44u, extra_params_base);           // extra_params

    if (shape == 11u) {
        // Alias entry_camera onto source_view
        c.abi.gp[0] = source_view_base;
        m.put(stack + 0x08u, 0u);
    } else if (shape == 12u) {
        // Memory faults at various points
        const auto pick = rng() % 5u;
        if (pick == 0u) m.drop(stack + 0x44u);
        else if (pick == 1u) m.drop(0x4c6858u);
        else if (pick == 2u) m.drop(source_view_base + 0x10u);
        else if (pick == 3u) m.drop(extra_params_base + 0x0cu);
        else m.drop(0x4f5a64u);
    }

    return c;
}

void reference(WorldState &s) { original::run_2b9f0(s); }

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2b9f0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        },
        [](auto &v, std::uint32_t site) { v.required(site, 0x2fd70u, false); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x3d2b0u: original::run_3d2b0(v); break;
            case 0x3ea50u: original::run_3ea50(v); break;
            case 0x13c00u: original::run_13c00(v); break;
            default: throw std::logic_error("unexpected 2B9F0 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_SUBMIT");
    std::mt19937 rng(0x2b9f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t, false, required_owner)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
