// Validate native TU1.5 object loop audio looping sound submission (220C60).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_submit_looping_sound.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_submit_looping_sound_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local std::uint32_t g_find_loop_ret = 0x00010001u;
thread_local std::uint32_t g_create_loop_ret = 0x00010001u;
thread_local std::uint32_t g_nearest_ret = 0u;
thread_local std::uint32_t g_find_track_ret = 0xffffffffu;
thread_local std::uint32_t g_start_track_ret = 0x00020001u;
thread_local std::uint32_t g_spawn_alt_ret = 0x00020002u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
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
    case 0x223990u:
        s.gp[0] = g_find_loop_ret;
        s.gp[4] += 12u;
        break;
    case 0x2218c0u:
        s.gp[0] = g_create_loop_ret;
        s.gp[4] += 16u;
        break;
    case 0x223a70u:
    case 0x12d6f0u:
    case 0x145200u:
    case 0x30bd0u:
    case 0x221a80u:
        s.gp[4] += 4u;
        break;
    case 0x12d320u:
        s.gp[0] = 0x00001000u;
        s.gp[4] += 4u;
        break;
    case 0x21f960u:
        s.gp[0] = 0x00000001u;
        s.gp[4] += 4u;
        break;
    case 0x12a810u: {
        const std::uint32_t dist_ptr = r(s.memory, s.gp[4] + 12u, 4);
        if (dist_ptr) w(s.memory, s.observe, target, dist_ptr, 4, std::bit_cast<std::uint32_t>(5.0f));
        s.gp[0] = g_nearest_ret;
        s.gp[4] += 16u;
        break;
    }
    case 0x198d80u:
        s.xmm[0] = _mm_set_ss(0.8f);
        s.gp[4] += 16u;
        break;
    case 0x198cf0u: {
        const std::uint32_t quad = r(s.memory, s.gp[4] + 4u, 4);
        for (unsigned i = 0; i < 4; ++i) w(s.memory, s.observe, target, quad + i * 4u, 4, std::bit_cast<std::uint32_t>(0.6f));
        s.gp[4] += 12u;
        break;
    }
    case 0x222280u:
        s.gp[0] = g_find_track_ret;
        s.gp[4] += 8u;
        break;
    case 0x222350u:
        s.gp[0] = g_start_track_ret;
        s.gp[4] += 28u;
        break;
    case 0x222830u:
    case 0x222710u:
        s.gp[4] += 12u;
        break;
    case 0x222320u:
        s.gp[0] = g_spawn_alt_ret;
        s.gp[4] += 16u;
        break;
    case 0x129900u:
        s.gp[4] += 8u;
        break;
    default:
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put_f32(Memory &m, std::uint32_t a, float v) { m.put(a, std::bit_cast<std::uint32_t>(v)); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t sound_state = 0x10010000u;
    const std::uint32_t tag_tbl = 0x10010800u;
    const std::uint32_t tag_def = 0x10010c00u;
    const std::uint32_t sound_tag = 0x10010e00u;
    const std::uint32_t tracks = 0x10011000u;
    const std::uint32_t loop_hdr = 0x10011800u;
    const std::uint32_t loop_data = 0x10011c00u;
    const std::uint32_t chan_hdr = 0x10012400u;
    const std::uint32_t chan_data = 0x10012800u;
    const std::uint32_t def_mix = 0x10013000u;
    const std::uint32_t meta = 0x10013200u;
    const std::uint32_t meta_p1 = 0x10013400u;
    const std::uint32_t meta_p2 = 0x10013600u;
    const std::uint32_t in_params = 0x10014000u;

    for (std::uint32_t a = stack - 0x140u; a < stack + 0x100u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = sound_state; a < sound_state + 0x200u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = loop_data - 0x80u; a < loop_data + 0x300u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = chan_data; a < chan_data + 0x300u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = tracks; a < tracks + 0x100u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = in_params - 0x80u; a < in_params + 0x100u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    // Static track state machine tables (7 states: 0..6)
    const std::uint32_t next_norm[7] = {1u, 1u, 2u, 1u, 1u, 5u, 6u};
    const std::uint32_t next_alt[7]  = {3u, 3u, 2u, 4u, 4u, 5u, 6u};
    const std::uint32_t snd_off[7]   = {0x14u, 0x1cu, 0x24u, 0x2cu, 0x34u, 0x40u, 0x48u};
    for (unsigned i = 0; i < 7u; ++i) {
        m.put(0x455ba8u + i * 4u, next_norm[i]);
        m.put(0x455bc4u + i * 4u, next_alt[i]);
        m.put(0x455be0u + i * 4u, snd_off[i]);
    }
    put_f32(m, 0x46a0d0u, 1.0f);
    put_f32(m, 0x46a0e8u, 0.0f);
    put_f32(m, 0x46a180u, 0.0001f);
    put_f32(m, 0x46a1dcu, 1000.0f);

    m.put(0x4f2c50u, sound_state);
    m.put(sound_state + 0x78u, 1u, 1);
    m.put(sound_state + 0x79u, 1u, 1);
    m.put(sound_state + 0x7au, 1u, 1);
    m.put(sound_state + 0x7fu, 5u, 1);

    m.put(0x4f0414u, tag_tbl);
    m.put(tag_tbl + 0x10u + 8u, tag_def);
    m.put(tag_tbl + 0x20u + 8u, sound_tag);
    m.put(tag_def + 0u, (n & 1u) ? 0x90u : 0x00u, 1);
    put_f32(m, tag_def + 0xcu, 2.0f);
    put_f32(m, tag_def + 0x10u, 20.0f);
    m.put(tag_def + 0x1cu, 1u); // 1 track
    m.put(tag_def + 0x20u, tracks);

    m.put(sound_tag + 6u, 0u, 2);
    m.put(sound_tag + 0xbu, 0u, 1);

    m.put(0x50ebe8u, loop_hdr);
    m.put(loop_hdr + 0x44u, loop_data);
    m.put(0x4f2c4cu, chan_hdr);
    m.put(chan_hdr + 0x44u, chan_data);
    m.put(0x4f3cd8u, def_mix);
    m.put(0x52d664u, meta);
    m.put(meta + 4u, meta_p1);
    m.put(meta + 0xcu, meta_p2);
    m.put(meta_p1 + 0x18u, 0u, 2);
    m.put(meta_p2 + 8u, 0u, 2);
    m.put(meta_p2 + 0xau, 100u, 2);

    // Track 0 setup
    m.put(tracks + 4u, 0x05u); // flags: bit 0 + bit 2
    put_f32(m, tracks + 0xcu, 0.5f);
    put_f32(m, tracks + 0x10u, 0.5f);
    m.put(tracks + 0x18u, 0x00010002u); // in sound
    m.put(tracks + 0x20u, 0x00010002u); // loop sound
    m.put(tracks + 0x28u, 0x00010002u); // out sound
    m.put(tracks + 0x30u, 0x00010002u); // alt loop sound
    m.put(tracks + 0x38u, 0x00010002u); // alt out sound
    m.put(tracks + 0x44u, 0xffffffffu);
    m.put(tracks + 0x4cu, 0xffffffffu);
    put_f32(m, tracks + 0x50u, 0.5f);
    put_f32(m, tracks + 0x54u, 0.5f);

    // Loop instance 1 setup (stride 0xd4)
    const std::uint32_t inst = loop_data + 1u * 0xd4u;
    m.put(inst + 4u, 0x00010001u);
    m.put(inst + 0xfu, 1u, 1); // spatial mode 1
    m.put(inst + 0x50u, 0u, 1);
    m.put(inst + 0x51u, 1u, 1); // active count
    m.put(inst + 0x52u, 1u, 1);
    m.put(inst + 0x53u, 4u, 1);
    m.put(inst + 0x88u + 0u, 0x00010001u); // track 0 channel handle
    m.put(inst + 0x88u + 0xcu, 1u, 1);     // state = 1
    m.put(inst + 0x88u + 0xdu, 1u, 1);     // target state = 1
    put_f32(m, inst + 0x88u + 0x10u, 0.5f);

    // Channel 1 setup (stride 0xbc)
    const std::uint32_t chan = chan_data + 1u * 0xbcu;
    m.put(chan + 0xcu, 0x00090009u);
    m.put(chan + 0xacu, 1u, 2);

    m.put(in_params + 0u, 0u, 1);
    m.put(in_params + 3u, 1u, 1);

    const unsigned sc = n % 7u;
    std::uint32_t arg_tag = 0x00010001u;
    std::uint32_t arg_action = 1u; // 0=start, 1=update, 2=stop
    std::uint32_t arg_flags = (n & 2u) ? 0x07u : 0x00u;
    float arg_fade = 0.0f;
    g_find_loop_ret = 0x00010001u;
    g_create_loop_ret = 0x00010001u;
    g_nearest_ret = 0u;
    g_find_track_ret = 0xffffffffu;
    g_start_track_ret = 0x00020001u;
    g_spawn_alt_ret = 0x00020002u;

    if (sc == 0u) {
        arg_tag = (n & 1u) ? 0xffffffffu : 0x00010001u;
        m.put(sound_state + 0x78u, 0u, 1);
    } else if (sc == 1u) {
        g_find_loop_ret = 0xffffffffu;
        g_create_loop_ret = 0xffffffffu;
        arg_action = 0u;
    } else if (sc == 2u) {
        arg_action = 2u;
        m.put(inst + 0x51u, 0u, 1);
    } else if (sc == 3u) {
        arg_action = 0u;
        g_find_track_ret = (n & 1u) ? 0x00010001u : 0xffffffffu;
        m.put(tracks + 4u, (n & 1u) ? 0x05u : 0x04u);
    } else if (sc == 4u) {
        // Alt crossfade: existing channel != new sound, alt bit toggled, flag bit 2 set
        arg_action = 1u;
        arg_flags = 1u; // alt=1, while state=1 (normal) -> switches to alt!
        m.put(tracks + 4u, 0x04u); // bit 2 set, bit 1 clear -> returns alt sound in ebx
        m.put(inst + 0x88u + 0xcu, 1u, 1);
        m.put(inst + 0x88u + 0xdu, 1u, 1);
    } else if (sc == 5u) {
        // Loop transition: channel == -1 -> starts loop sound!
        arg_action = 1u;
        arg_flags = 0u;
        m.put(inst + 0x88u + 0u, 0xffffffffu);
        m.put(tracks + 4u, 0x00u);
    } else {
        // Stop path (action == 2) with active track
        arg_action = 2u;
        arg_fade = (n & 1u) ? 0.5f : 0.0f;
        m.put(tracks + 4u, (n & 2u) ? 0x12u : 0x00u);
    }

    m.put(stack, 0x221640u);
    m.put(stack + 4u, arg_tag);
    m.put(stack + 8u, 0u);
    m.put(stack + 12u, 0x00010001u);
    m.put(stack + 16u, 0x00020002u);
    m.put(stack + 20u, in_params);
    m.put(stack + 24u, arg_action);
    m.put(stack + 28u, arg_flags);
    put_f32(m, stack + 32u, arg_fade);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s, [](auto &v) { original::native_frame_misc_reference_220c60(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_SUBMIT_LOOPING_SOUND");
    std::mt19937 rng(0x220c60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_220c60, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x4f2c50u);
    if (!compare(cases, fc, native, original::run_220c60, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
