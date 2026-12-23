// Validate native TU1.5 object loop audio per-loop update (18D5A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_update_looping_sound.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_update_looping_sound_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint8_t g_eval_scale_ret = 1u;
thread_local std::uint8_t g_within_radius_ret = 1u;
thread_local std::uint8_t g_submit_ret = 0u;
thread_local std::uint32_t g_find_first = 0xffffffffu;
thread_local std::uint32_t g_find_second = 0xffffffffu;
thread_local unsigned g_find_calls = 0u;

void stub_call(WorldState &s, std::uint32_t target) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    switch (target) {
    case 0xbcb70u:
        s.gp[0] = (s.gp[0] & 0xffffff00u) | g_eval_scale_ret;
        s.gp[4] += 16u;
        break;
    case 0x18f9b0u:
        s.gp[4] += 4u;
        break;
    case 0x190460u:
        s.gp[0] = (s.gp[0] & 0xffffff00u) | g_within_radius_ret;
        s.gp[4] += 4u;
        break;
    case 0x1904d0u:
        s.xmm[0] = _mm_set_ss(0.75f);
        s.gp[4] += 4u;
        break;
    case 0x220c60u:
        s.gp[0] = (s.gp[0] & 0xffffff00u) | g_submit_ret;
        s.gp[4] += 36u;
        break;
    case 0xbbe00u:
    case 0xbbff0u:
    case 0x18bbc0u:
    case 0x16e8a0u:
        s.gp[4] += 4u;
        break;
    case 0xbc200u:
    case 0x220640u:
        s.gp[4] += 8u;
        break;
    case 0x18ffb0u:
        s.gp[0] = (g_find_calls++ == 0u) ? g_find_first : g_find_second;
        s.gp[4] += 8u;
        break;
    default:
        throw std::runtime_error("unexpected target");
    }
}

const SourcePhysicsContactRuntimeServices::RequiredOwner required_cb =
    [](SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
       SourcePhysicsContactRuntimeAbi &a, const SourcePhysicsContactRecordObserver &o) {
        if (call.target != 0x220c60u) throw std::runtime_error("unexpected required target");
        SourcePhysicsWorldRuntimeServices none;
        WorldState s{m, o, none, SourcePhysicsContactImage::TitleUpdate15};
        s.load(a);
        stub_call(s, call.target);
        a = s.save();
    };
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t, bool) { stub_call(s, t); }
static void run_18f9b0(WorldState &s) { stub_call(s, 0x18f9b0u); }
static void run_190460(WorldState &s) { stub_call(s, 0x190460u); }
static void run_1904d0(WorldState &s) { stub_call(s, 0x1904d0u); }
static void run_220640(WorldState &s) { stub_call(s, 0x220640u); }
static void run_18ffb0(WorldState &s) { stub_call(s, 0x18ffb0u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put_f32(Memory &m, std::uint32_t a, float v) { m.put(a, std::bit_cast<std::uint32_t>(v)); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t tag_tbl = 0x10010000u;
    const std::uint32_t tag_def = 0x10010400u;
    const std::uint32_t loop_hdr = 0x10011000u;
    const std::uint32_t loop_data = 0x10011400u;
    const std::uint32_t obj_hdr = 0x10012000u;
    const std::uint32_t obj_data = 0x10012400u;
    const std::uint32_t env_override = 0x10012800u;

    for (std::uint32_t a = stack - 0x200u; a < stack + 0x100u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = loop_data; a < loop_data + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = obj_data; a < obj_data + 0x100u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    put_f32(m, 0x46a18cu, 0.5f);
    m.put(0x4f0414u, tag_tbl);
    m.put(tag_tbl + 0x10u + 8u, tag_def);
    m.put(tag_def + 0u, 0x10u); // flags: bit 4 (parent object)
    put_f32(m, tag_def + 0x10u, 25.0f);
    m.put(0x4f9b5cu, loop_hdr);
    m.put(loop_hdr + 0x44u, loop_data);
    m.put(0x4ecbd0u, obj_hdr);
    m.put(obj_hdr + 0x44u, obj_data);
    m.put(0x51df50u, (n & 1u) ? env_override : 0u);
    m.put(env_override + 5u, (n & 2u) ? 1u : 0u, 1);

    const std::uint32_t idx = 1u;
    const std::uint32_t handle = 0x12340000u | idx;
    const std::uint32_t elem = loop_data + idx * 0x18u;
    m.put(elem + 0u, 0x1234u, 2);
    m.put(elem + 2u, 0u, 1); // state
    m.put(elem + 3u, 1u, 1); // type = 1 (object)
    m.put(elem + 4u, 0x0100u, 2); // bit8 = 1 (fade flag)
    put_f32(m, elem + 8u, 1.0f);
    m.put(elem + 0xcu, 0x00010001u); // tag handle (index 1)
    m.put(elem + 0x10u, 0x00050001u); // object handle (index 1)
    m.put(elem + 0x14u, 0x00000002u);
    m.put(obj_data + 1u * 12u + 3u, (n & 4u) ? 1u : 0u, 1);

    const unsigned sc = n % 7u;
    g_eval_scale_ret = 1u;
    g_within_radius_ret = 1u;
    g_submit_ret = 0u;
    g_find_first = handle;
    g_find_second = 0x22220002u;
    m.put(loop_data + 2u * 0x18u + 0xcu, 0x00010001u);
    m.put(loop_data + 2u * 0x18u + 4u, 0xffu, 1);

    if (sc == 0u) {
        g_eval_scale_ret = 0u;
        m.put(elem + 2u, 3u, 1); // already stopped
        m.put(elem + 4u, 0x0000u, 2);
    } else if (sc == 1u) {
        g_eval_scale_ret = 0u;
        m.put(elem + 2u, 0u, 1);
        m.put(elem + 4u, 0x0003u, 2); // bit0=1, bit1=1 => [esp+0x13]=0, bit8=0 -> stopped & freed!
    } else if (sc == 2u) {
        g_eval_scale_ret = 1u;
        g_within_radius_ret = 0u;
        m.put(tag_def + 0u, 0x10u); // bit 6 clear -> ebx bit 1 set -> calls 190460!
        m.put(elem + 4u, 0x0100u, 2);
    } else if (sc == 3u) {
        g_eval_scale_ret = 1u;
        g_within_radius_ret = 1u;
        g_submit_ret = 1u;
        m.put(elem + 3u, (n & 1u) ? 0u : 4u, 1);
        m.put(elem + 4u, 0x0190u, 2);
    } else if (sc == 4u) {
        g_eval_scale_ret = 1u;
        g_within_radius_ret = 1u;
        g_submit_ret = 0u;
        m.put(elem + 3u, 1u, 1);
        m.put(tag_def + 0u, 0x10u);
    } else if (sc == 5u) {
        g_eval_scale_ret = 0u;
        g_submit_ret = 0u;
        m.put(elem + 4u, 0x0104u, 2); // bit8=1, bit2=1 -> calls 1904d0, submits fadeout
    } else {
        g_eval_scale_ret = 0u;
        g_submit_ret = 1u;
        m.put(elem + 4u, (n & 1u) ? 0x0108u : 0x0100u, 2);
    }

    m.put(stack, 0x18d958u);
    m.put(stack + 4u, handle);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    g_find_calls = 0u;
    return owner::bridge(
        s, [](auto &v) { g_find_calls = 0u; original::native_frame_misc_reference_18d5a0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) {
            if (t == 0x220c60u) { v.required(p, t, false); return; }
            stub_call(v, t);
        });
}
void orig_run(WorldState &s) {
    g_find_calls = 0u;
    original::run_18d5a0(s);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_LOOPING_SOUND");
    std::mt19937 rng(0x18d5a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, orig_run, t, false, required_cb)) return 1;
    }
    auto fc = author(rng, 4u);
    fc.memory.drop(0x4f0414u);
    if (!compare(cases, fc, native, orig_run, t, false, required_cb)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
