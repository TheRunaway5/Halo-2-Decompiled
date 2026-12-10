#include "halo2/native_campaign_checkpoint_prepare_profiles_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "native_campaign_checkpoint_controller_refresh_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word user_context = 0x4f54f0u;
constexpr Word user_pool = 0x4f54f4u;
constexpr Word view_settings = 0x52be64u;
constexpr Word game_options = 0x4f3218u;
constexpr Word controller_base = 0x55d770u;
constexpr Word controller_stride = 0xc74u;
constexpr Word none = 0xffffffffu;

void store(Frame &s, Word pc, Word address, Word value, unsigned bytes) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, bytes, value);
}

bool signed_less(const Frame &s) {
    return s.flags.sf != s.flags.of;
}

Word string_stride(const Frame &s, unsigned width) {
    return s.other_flags & 0x400u ? Word(0u - width) : Word(width);
}

void copy_words(Frame &s, Word site) {
    auto &count = s.gp[1];
    auto &source = s.gp[6];
    auto &destination = s.gp[7];
    const auto stride = string_stride(s, 4u);
    while (count) {
        const auto value = s.read(site, source);
        w(s.memory, s.observe, site, destination, 4u, value);
        source += stride;
        destination += stride;
        --count;
    }
}

void compare_string(Frame &s, Word site, unsigned width) {
    auto &count = s.gp[1];
    auto &source = s.gp[6];
    auto &destination = s.gp[7];
    const auto stride = string_stride(s, width);
    while (count) {
        const auto left = s.read(site, source, width);
        s.flags.minus(left, r(s.memory, destination, width), width);
        source += stride;
        destination += stride;
        --count;
        if (!s.flags.zf)
            break;
    }
}

void clear_controller_snapshot(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x1ef9abu);
    ecx = 0x78u;
    s.at(0x1ef9b0u);
    eax = s.flags.logic(0u, 4u);
    s.at(0x1ef9b2u);
    edi = esp + 0x20u;
    const auto stride = string_stride(s, 4u);
    while (ecx) {
        s.store(0x1ef9b6u, edi, eax);
        edi += stride;
        --ecx;
    }
    s.at(0x1ef9b8u);
}

void initialize_input_mapping(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.xmm[0] = s.scalar(0x21ee30u, 0x455a90u);
    s.push_word(0x21ee38u, esi);
    s.store(0x21ee39u, eax, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = s.scalar(0x21ee3du, 0x455a94u);
    s.at(0x21ee45u);
    ecx = eax + 8u;
    s.at(0x21ee48u);
    edx = s.flags.logic(none, 4u);
    s.store(0x21ee4bu, eax + 4u, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    s.at(0x21ee50u);
    esi = ecx;
    constexpr std::array<Word, 4> reset_sites{0x21ee52u, 0x21ee54u, 0x21ee57u, 0x21ee5au};
    for (unsigned index = 0; index < reset_sites.size(); ++index)
        s.store(reset_sites[index], esi + index * 4u, edx);
    s.at(0x21ee5du);
    edx = s.flags.logic(0u, 4u);
    store(s, 0x21ee5fu, ecx, edx, 1u);
    s.at(0x21ee61u);
    s.set(1, 1u, 1u);
    constexpr std::array<Word, 15> buttons{4u, 2u, 3u, 1u, 5u, 6u, 7u, 12u, 13u, 14u, 15u, 10u, 11u, 0u, 1u};
    constexpr std::array<Word, buttons.size()> button_sites{0x21ee63u, 0x21ee67u, 0x21ee6bu, 0x21ee6fu,
        0x21ee72u, 0x21ee76u, 0x21ee7au, 0x21ee7eu, 0x21ee82u, 0x21ee86u, 0x21ee8au,
        0x21ee8eu, 0x21ee92u, 0x21ee96u, 0x21ee99u};
    for (unsigned index = 0; index < buttons.size(); ++index)
        store(s, button_sites[index], eax + 9u + index, buttons[index], 1u);
    store(s, 0x21ee9cu, eax + 0x18u, edx, 2u);
    store(s, 0x21eea0u, eax + 0x1au, edx, 1u);
    store(s, 0x21eea3u, eax + 0x1bu, edx, 1u);
    esi = s.pop_word(0x21eea6u);
    s.finish(0x21eea7u, 0x193a6du);
}

// Convert the active profile's sensitivity, layouts and flags to the
// actual input preset. All table values are resident immutable source data.
void rebuild_input_mapping(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x193a4cu, ebp);
    s.at(0x193a4du);
    ebp = esp;
    s.at(0x193a4fu);
    esp = flags.minus(esp, 0x1cu, 4u);
    s.push_word(0x193a52u, ebx);
    s.push_word(0x193a53u, esi);
    s.push_word(0x193a54u, edi);
    s.at(0x193a55u);
    edi = eax;
    s.at(0x193a57u);
    esi = edi;
    s.at(0x193a59u);
    esi = flags.product(esi, controller_stride);
    s.at(0x193a5fu);
    eax = ebp - 0x1cu;
    s.at(0x193a62u);
    esi = flags.plus(esi, controller_base + 0x114u, 4u);
    s.push_word(0x193a68u, 0x193a6du);
    initialize_input_mapping(s);
    s.set(0, s.read(0x193a6du, esi + 6u, 1u), 1u);
    s.at(0x193a70u);
    ebx = flags.logic(0u, 4u);
    s.at(0x193a72u);
    ebx = flags.increment(ebx, 4u, false);
    const auto sensitivity = eax & 0xffu;
    s.at(0x193a73u);
    flags.minus(sensitivity, ebx, 1u);
    s.push_word(0x193a75u, 10u);
    edx = s.pop_word(0x193a77u);
    s.at(0x193a78u);
    if (flags.cf) {
        s.at(0x193a7au);
        ecx = ebx;
        s.at(0x193a7cu);
    } else {
        s.at(0x193a7eu);
        flags.minus(sensitivity, edx, 1u);
        s.at(0x193a80u);
        ecx = edx;
        s.at(0x193a82u);
        if (flags.cf || flags.zf) {
            s.at(0x193a84u);
            ecx = sensitivity;
        }
    }
    s.at(0x193a87u);
    ecx = flags.increment(ecx, 4u, true);
    s.at(0x193a88u);
    flags.minus(sensitivity, ebx, 1u);
    s.at(0x193a8au);
    if (flags.cf) {
        s.at(0x193a8cu);
        eax = ebx;
        s.at(0x193a8eu);
    } else {
        s.at(0x193a90u);
        flags.minus(sensitivity, edx, 1u);
        s.at(0x193a92u);
        if (flags.cf || flags.zf) {
            s.at(0x193a98u);
            eax = sensitivity;
        } else {
            s.at(0x193a94u);
            eax = edx;
            s.at(0x193a96u);
        }
    }
    s.at(0x193a9bu);
    eax = flags.increment(eax, 4u, true);
    s.at(0x193a9cu);
    ecx = std::bit_cast<std::int16_t>(std::uint16_t(ecx));
    s.xmm[0] = s.scalar(0x193a9fu, 0x44ecd4u + ecx * 4u);
    s.at(0x193aa8u);
    eax = std::bit_cast<std::int16_t>(std::uint16_t(eax));
    s.store(0x193aabu, ebp - 0x18u, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = s.scalar(0x193ab0u, 0x44ecfcu + eax * 4u);
    const auto stick_layout = s.read(0x193ab9u, esi + 5u, 1u);
    s.set(0, stick_layout, 1u);
    s.at(0x193abcu);
    flags.minus(stick_layout, 3u, 1u);
    s.store(0x193abeu, ebp - 0x1cu, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    s.at(0x193ac3u);
    if (flags.cf || flags.zf) {
        s.at(0x193acdu);
        s.set(0, stick_layout, 2u);
        store(s, 0x193ad1u, ebp - 4u, s.reg(0, 2u), 2u);
    } else {
        store(s, 0x193ac5u, ebp - 4u, 3u, 2u);
        s.at(0x193acbu);
    }
    eax = s.read(0x193ad5u, esi + 4u, 1u);
    s.at(0x193ad9u);
    eax = flags.increment(eax, 4u, true);
    s.push_word(0x193adau, 7u);
    ecx = s.pop_word(0x193adcu);
    s.at(0x193addu);
    if (flags.zf) {
        store(s, 0x193af7u, ebp - 0xeu, ecx, 1u);
        store(s, 0x193afau, ebp - 0xdu, 6u, 1u);
    } else {
        s.at(0x193adfu);
        eax = flags.increment(eax, 4u, true);
        s.at(0x193ae0u);
        if (flags.zf) {
            store(s, 0x193aeeu, ebp - 0x10u, 6u, 1u);
            store(s, 0x193af2u, ebp - 0xeu, ebx, 1u);
            s.at(0x193af5u);
        } else {
            s.at(0x193ae2u);
            eax = flags.increment(eax, 4u, true);
            s.at(0x193ae3u);
            if (flags.zf) {
                store(s, 0x193ae5u, ebp - 0x10u, 15u, 1u);
                store(s, 0x193ae9u, ebp - 9u, ebx, 1u);
                s.at(0x193aecu);
            }
        }
    }
    s.set(0, s.read(0x193afeu, esi, 1u), 1u);
    s.at(0x193b00u);
    edi = flags.product(edi, 0x1cu);
    s.at(0x193b03u);
    s.set(0, flags.logic(eax & ebx, 1u), 1u);
    store(s, 0x193b05u, ebp - 2u, eax, 1u);
    eax = s.read(0x193b08u, esi);
    s.at(0x193b0au);
    eax = flags.right(eax, 2u, 4u, false);
    s.at(0x193b0du);
    s.set(0, flags.logic(eax & ebx, 1u), 1u);
    s.at(0x193b0fu);
    edi = flags.plus(edi, 0x52d4a8u, 4u);
    s.at(0x193b15u);
    esi = ebp - 0x1cu;
    store(s, 0x193b18u, ebp - 1u, eax, 1u);
    copy_words(s, 0x193b1bu);
    edi = s.pop_word(0x193b1du);
    esi = s.pop_word(0x193b1eu);
    ebx = s.pop_word(0x193b1fu);
    s.at(0x193b20u);
    esp = ebp;
    ebp = s.pop();
    s.finish(0x193b21u, 0x1929bbu);
}

void query_game_ready(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    ecx = s.read(0x13b2e0u, game_options);
    s.at(0x13b2e6u);
    s.set(0, s.flags.logic(0u, 1u), 1u);
    s.at(0x13b2e8u);
    s.flags.logic(ecx, 4u);
    s.at(0x13b2eau);
    if (!s.flags.zf) {
        s.set(2, s.read(0x13b2ecu, ecx + 0x1120u, 1u), 1u);
        s.at(0x13b2f2u);
        s.flags.logic(edx & 0xffu, 1u);
        s.at(0x13b2f4u);
        if (!s.flags.zf) {
            s.at(0x13b2f6u);
            s.set(0, 1u, 1u);
        }
    }
    s.finish(0x13b2f8u, 0x192acau);
}

// 192931's active same-profile update skips cold controller acquisition and
// the old profile release. Publish the complete settings packet before the
// real controller mapping, refresh and input-owner callbacks.
void write_active_profile(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x192931u, ebp);
    s.at(0x192932u);
    ebp = esp;
    s.push_word(0x192934u, ecx);
    s.push_word(0x192935u, ebx);
    ebx = s.read(0x192936u, ebp + 8u);
    s.at(0x192939u);
    ebx = flags.product(ebx, controller_stride);
    s.at(0x19293fu);
    ebx = flags.plus(ebx, controller_base, 4u);
    eax = s.read(0x192945u, ebx);
    s.at(0x192947u);
    eax = flags.logic(eax & 0x10u, 4u);
    s.push_word(0x19294au, esi);
    s.push_word(0x19294bu, edi);
    s.at(0x19294cu);
    if (flags.zf)
        throw std::runtime_error("Checkpoint profile became inactive during its update");
    ecx = s.read(0x19294eu, ebp + 0x10u);
    flags.minus(s.read(0x192951u, ebx + 0x1f8u), ecx, 4u);
    store(s, 0x192957u, ebp - 1u, 0u, 1u);
    s.at(0x19295bu);
    if (!flags.zf)
        throw std::runtime_error("Checkpoint controller profile identity changed during its update");
    s.at(0x192961u);
    flags.logic(eax, 4u);
    s.at(0x192963u);
    flags.minus(s.read(0x192982u, ebp - 1u, 1u), 0u, 1u);
    s.at(0x192986u);
    esi = s.read(0x192998u, ebp + 0xcu);
    eax = s.read(0x19299bu, ebp + 0x10u);
    s.push_word(0x19299eu, 0x78u);
    s.at(0x1929a0u);
    edi = ebx + 0x18u;
    ecx = s.pop_word(0x1929a3u);
    copy_words(s, 0x1929a4u);
    const auto mode = s.read(0x1929a6u, ebx);
    w(s.memory, s.observe, 0x1929a6u, ebx, 4u, flags.logic(mode | 0x10u, 4u));
    edi = s.read(0x1929a9u, ebp + 8u);
    s.at(0x1929acu);
    ebx = flags.plus(ebx, 0x1f8u, 4u);
    s.store(0x1929b2u, ebx, eax);
    s.at(0x1929b4u);
    eax = edi;
    s.push_word(0x1929b6u, 0x1929bbu);
    rebuild_input_mapping(s);
    native_campaign_checkpoint_controller_refresh_detail::ControllerRefresh refresh(s);
    s.push_word(0x1929bbu, edi);
    s.push_word(0x1929bcu, 0x1929c1u);
    refresh.refresh();
    flags.minus(s.read(0x1929c1u, ebp - 1u, 1u), 0u, 1u);
    s.at(0x1929c5u);
    esi = s.read(0x1929e2u, ebp + 0xcu);
    ecx = s.read(0x1929e5u, esi + 0x148u);
    s.push_word(0x1929ebu, edi);
    s.push_word(0x1929ecu, 0x1929f1u);
    refresh.publish_first_mark();
    s.push_word(0x1929f1u, s.read(0x1929f1u, esi + 0x14cu));
    s.at(0x1929f7u);
    ecx = edi;
    s.push_word(0x1929f9u, 0x1929feu);
    refresh.publish_second_mark();
    edi = s.pop_word(0x1929feu);
    esi = s.pop_word(0x1929ffu);
    ebx = s.pop_word(0x192a00u);
    s.at(0x192a01u);
    esp = ebp;
    ebp = s.pop();
    s.finish(0x192a02u, continuation, 12u);
}

void apply_controller_profile(Frame &s, Word site, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(site, s.read(site, ebp + 0x10u));
    s.push_word(site + 3u, s.read(site + 3u, ebp + 0xcu));
    const auto selected = s.read(site + 6u, ebp + 8u);
    s.push_word(site + 6u, selected);
    const auto controller = controller_base + selected * controller_stride;
    if ((r(s.memory, controller, 1u) & 0x10u) &&
        r(s.memory, controller + 0x1f8u, 4u) == r(s.memory, esp + 8u, 4u)) {
        s.push_word(site + 9u, continuation);
        write_active_profile(s, continuation);
    } else {
        s.call(site + 9u, 0x192931u, continuation, 12u);
    }
}

void compare_profile_packet(Frame &s, Word site) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(site, esi);
    s.push_word(site + 1u, edi);
    edi = s.read(site + 2u, ebp + 0xcu);
    s.push_word(site + 5u, 0x78u);
    ecx = s.pop_word(site + 7u);
    s.at(site + 8u);
    esi = ebx + 0x18u;
    s.at(site + 0xbu);
    eax = s.flags.logic(0u, 4u);
    compare_string(s, site + 0xdu, 4u);
    edi = s.pop_word(site + 0xfu);
    esi = s.pop_word(site + 0x10u);
    s.at(site + 0x11u);
}

// 192B1D is the unchanged tail when the current game is unready or kind 3.
void apply_offline_profile(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x192b1du, ebp);
    s.at(0x192b1eu);
    ebp = esp;
    s.push_word(0x192b20u, ebx);
    ebx = s.read(0x192b21u, ebp + 8u);
    s.at(0x192b24u);
    ebx = flags.product(ebx, controller_stride);
    s.at(0x192b2au);
    ebx = flags.plus(ebx, controller_base, 4u);
    eax = s.read(0x192b30u, ebx);
    s.at(0x192b32u);
    flags.logic(eax & 0x10u, 1u);
    s.at(0x192b34u);
    if (!flags.zf) {
        s.at(0x192b36u);
        flags.logic(eax & 0x40u, 1u);
        s.at(0x192b38u);
        if (flags.zf)
            compare_profile_packet(s, 0x192b3au);
        if (!flags.zf) {
            apply_controller_profile(s, 0x192b4du, 0x192b5bu);
            flags.minus(s.read(0x192b5bu, ebp + 0x10u), none, 4u);
            s.at(0x192b5fu);
            if (!flags.zf) {
                s.push_word(0x192b61u, 0u);
                s.push_word(0x192b63u, s.read(0x192b63u, ebp + 0xcu));
                s.push_word(0x192b66u, s.read(0x192b66u, ebp + 0x10u));
                s.push_word(0x192b69u, s.read(0x192b69u, ebp + 8u));
                s.call(0x192b6cu, 0x21bdedu, 0x192b71u, 16u);
            }
            const auto mode = s.read(0x192b71u, ebx);
            w(s.memory, s.observe, 0x192b71u, ebx, 4u, flags.logic(mode & 0xffffffbfu, 4u));
        }
    }
    ebx = s.pop_word(0x192b74u);
    ebp = s.pop_word(0x192b75u);
    s.finish(0x192b76u, 0x1ef9e0u, 12u);
}

void refresh_controller_profile(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x192ac1u, ebp);
    s.at(0x192ac2u);
    ebp = esp;
    s.push_word(0x192ac4u, ebx);
    s.push_word(0x192ac5u, 0x192acau);
    query_game_ready(s);
    s.at(0x192acau);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x192accu);
    if (!flags.zf) {
        eax = s.read(0x192aceu, game_options);
        flags.minus(s.read(0x192ad3u, eax + 8u), 3u, 4u);
        s.at(0x192ad7u);
    }
    if (flags.zf) {
        ebx = s.pop_word(0x192b16u);
        ebp = s.pop_word(0x192b17u);
        s.at(0x192b18u);
        apply_offline_profile(s);
        return;
    }
    ebx = s.read(0x192ad9u, ebp + 8u);
    s.at(0x192adcu);
    ebx = flags.product(ebx, controller_stride);
    s.at(0x192ae2u);
    ebx = flags.plus(ebx, controller_base, 4u);
    flags.logic(s.read(0x192ae8u, ebx, 1u) & 0x10u, 1u);
    s.at(0x192aebu);
    if (!flags.zf) {
        compare_profile_packet(s, 0x192aedu);
        if (!flags.zf) {
            apply_controller_profile(s, 0x192b00u, 0x192b0eu);
            const auto mode = s.read(0x192b0eu, ebx);
            w(s.memory, s.observe, 0x192b0eu, ebx, 4u, flags.logic(mode | 0x40u, 4u));
        }
    }
    ebx = s.pop_word(0x192b11u);
    ebp = s.pop_word(0x192b12u);
    s.finish(0x192b13u, 0x1ef9e0u, 12u);
}

void handle_matching_profile(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x1ef960u);
    eax = ebx + ecx + 0x170u;
    s.at(0x1ef967u);
    ecx = 0x20u;
    s.at(0x1ef96cu);
    edi = eax;
    s.at(0x1ef96eu);
    esi = esp + 0x148u;
    s.at(0x1ef975u);
    edx = flags.logic(0u, 4u);
    compare_string(s, 0x1ef977u, 1u);
    store(s, 0x1ef979u, esp + 0x13u, 0u, 1u);
    s.at(0x1ef97eu);
    if (!flags.zf) {
        s.at(0x1ef980u);
        edx = flags.borrow(edx, edx, 4u);
        s.at(0x1ef982u);
        edx = flags.borrow(edx, none, 4u);
    }
    s.at(0x1ef985u);
    flags.logic(edx, 4u);
    s.at(0x1ef987u);
    if (!flags.zf) {
        edx = s.read(0x1ef989u, view_settings);
        s.at(0x1ef98fu);
        esi = eax;
        s.at(0x1ef991u);
        ecx = 8u;
        s.at(0x1ef996u);
        edi = esp + 0x148u;
        copy_words(s, 0x1ef99du);
        store(s, 0x1ef99fu, ebx + edx + 0x19du, 1u, 1u);
        s.at(0x1ef9a7u);
        s.set(0, 1u, 1u);
        s.at(0x1ef9a9u);
    } else {
        s.set(0, s.read(0x1ef9bau, esp + 0x13u, 1u), 1u);
    }
    ecx = s.read(0x1ef9beu, ebp + 8u);
    s.at(0x1ef9c1u);
    flags.logic(ecx, 4u);
    s.at(0x1ef9c3u);
    s.at(0x1ef9c5u);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x1ef9c7u);
    if (!flags.zf) {
        eax = s.read(0x1ef9c9u, esp + 0x18u);
        edx = s.read(0x1ef9cdu, esp + 0x1cu);
        s.push_word(0x1ef9d1u, eax);
        eax = s.read(0x1ef9d2u, edx + 0x24u);
        s.at(0x1ef9d5u);
        ecx = esp + 0x24u;
        s.push_word(0x1ef9d9u, ecx);
        s.push_word(0x1ef9dau, eax);
        s.push_word(0x1ef9dbu, 0x1ef9e0u);
        refresh_controller_profile(s);
        s.at(0x1ef9e0u);
    }
    edx = s.read(0x1efa17u, esp + 0x14u);
}

void synchronize_user(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x1ef8c5u);
    flags.minus(edx, none, 4u);
    s.at(0x1ef8c8u);
    if (flags.zf)
        return;
    eax = s.read(0x1ef8ceu, user_context);
    eax = s.read(0x1ef8d3u, eax + edx * 4u + 0xcu);
    s.at(0x1ef8d7u);
    flags.minus(eax, none, 4u);
    s.at(0x1ef8dau);
    if (flags.zf)
        return;
    ecx = s.read(0x1ef8e0u, user_pool);
    esi = s.read(0x1ef8e6u, ecx + 0x44u);
    s.at(0x1ef8e9u);
    eax = flags.logic(eax & 0xffffu, 4u);
    s.at(0x1ef8eeu);
    eax = flags.product(eax, 0x21cu);
    ecx = s.read(0x1ef8f4u, eax + esi + 0x24u);
    s.at(0x1ef8f8u);
    eax = flags.plus(eax, esi, 4u);
    s.at(0x1ef8fau);
    flags.minus(ecx, none, 4u);
    s.store(0x1ef8fdu, esp + 0x1cu, eax);
    s.at(0x1ef901u);
    if (flags.zf)
        return;
    s.at(0x1ef907u);
    ecx = flags.product(ecx, controller_stride);
    s.at(0x1ef90du);
    ecx = flags.plus(ecx, controller_base, 4u);
    s.at(0x1ef913u);
    eax = ecx;
    s.at(0x1ef915u);
    if (!flags.zf) {
        flags.logic(s.read(0x1ef91bu, eax, 1u) & 0x10u, 1u);
        s.at(0x1ef91eu);
    }
    if (flags.zf) {
        clear_controller_snapshot(s);
        return;
    }
    s.at(0x1ef924u);
    esi = eax + 0x18u;
    eax = s.read(0x1ef927u, eax + 0x1f8u);
    s.at(0x1ef92du);
    flags.minus(eax, none, 4u);
    s.at(0x1ef930u);
    ecx = 0x78u;
    s.at(0x1ef935u);
    edi = esp + 0x20u;
    copy_words(s, 0x1ef939u);
    s.store(0x1ef93bu, esp + 0x18u, eax);
    s.at(0x1ef93fu);
    if (flags.zf)
        return;
    ecx = s.read(0x1ef945u, view_settings);
    s.at(0x1ef94bu);
    ebx = edx;
    s.at(0x1ef94du);
    ebx = flags.product(ebx, 0x1b0u);
    flags.minus(s.read(0x1ef953u, ebx + ecx + 0x190u), eax, 4u);
    s.at(0x1ef95au);
    if (flags.zf)
        handle_matching_profile(s);
}

// Both source loops search four live slots and reread their context pointer
// after each selected controller, since a native refresh can change it.
bool find_user(Frame &s, Word site) {
    auto &eax = s.gp[0];
    auto &ecx = s.gp[1];
    auto &flags = s.flags;
    do {
        flags.minus(s.read(site, ecx), none, 4u);
        s.at(site + 3u);
        if (!flags.zf)
            return true;
        s.at(site + 5u);
        eax = flags.increment(eax, 4u, false);
        s.at(site + 6u);
        ecx = flags.plus(ecx, 4u, 4u);
        s.at(site + 9u);
        flags.minus(eax, 4u, 4u);
        s.at(site + 12u);
    } while (signed_less(s));
    s.at(site + 14u);
    return false;
}

void checkpoint_profiles(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.store(0x1eeda0u, esp + 4u, 0u);
    s.at(0x1eeda8u);
    s.push_word(0x1ef880u, ebp);
    s.at(0x1ef881u);
    ebp = esp;
    s.at(0x1ef883u);
    esp = flags.logic(esp & ~7u, 4u);
    s.at(0x1ef886u);
    esp = flags.minus(esp, 0x1f4u, 4u);
    ecx = s.read(0x1ef88cu, user_context);
    s.push_word(0x1ef892u, ebx);
    s.push_word(0x1ef893u, esi);
    s.at(0x1ef894u);
    edx = flags.logic(none, 4u);
    s.at(0x1ef897u);
    eax = flags.logic(0u, 4u);
    s.push_word(0x1ef899u, edi);
    s.at(0x1ef89au);
    ecx = flags.plus(ecx, 0xcu, 4u);
    s.at(0x1ef89du);
    if (find_user(s, 0x1ef8a0u)) {
        s.at(0x1ef8b0u);
        edx = eax;
    }
    s.at(0x1ef8b2u);
    flags.minus(edx, none, 4u);
    s.store(0x1ef8b5u, esp + 0x14u, edx);
    s.at(0x1ef8b9u);
    if (!flags.zf) {
        s.at(0x1ef8bfu);
        for (;;) {
            synchronize_user(s);
            s.at(0x1efa1bu);
            esi = flags.logic(none, 4u);
            s.at(0x1efa1eu);
            flags.minus(edx, none, 4u);
            s.at(0x1efa21u);
            if (flags.zf) {
                s.at(0x1efa23u);
                eax = flags.logic(0u, 4u);
                s.at(0x1efa25u);
            } else {
                s.at(0x1efa27u);
                eax = edx + 1u;
            }
            s.at(0x1efa2au);
            flags.minus(eax, 4u, 4u);
            s.at(0x1efa2du);
            if (signed_less(s)) {
                ecx = s.read(0x1efa2fu, user_context);
                s.at(0x1efa35u);
                ecx += eax * 4u + 0xcu;
                s.at(0x1efa39u);
                if (find_user(s, 0x1efa40u)) {
                    s.at(0x1efa50u);
                    esi = eax;
                }
            }
            s.at(0x1efa52u);
            flags.minus(esi, none, 4u);
            s.store(0x1efa55u, esp + 0x14u, esi);
            s.at(0x1efa59u);
            if (flags.zf)
                break;
            edx = s.read(0x1ef8c1u, esp + 0x14u);
        }
    }
    edi = s.pop_word(0x1efa5fu);
    esi = s.pop_word(0x1efa60u);
    ebx = s.pop_word(0x1efa61u);
    s.at(0x1efa62u);
    esp = ebp;
    ebp = s.pop_word(0x1efa64u);
    s.finish(0x1efa65u, 0x126944u, 4u);
}
void run(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe,
    void (*body)(Frame &)) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        body(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace

void native_campaign_checkpoint_prepare_profiles_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (r(memory, abi.gp[4], 4u) != 0x126944u)
        throw std::runtime_error("Checkpoint profiles require the original prepare-table callback frame");
    run(memory, abi, fp, services, observe, checkpoint_profiles);
}

void native_campaign_checkpoint_input_mapping_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (abi.gp[0] >= 4u || r(memory, abi.gp[4], 4u) != 0x1929bbu)
        throw std::runtime_error("Input mapping requires its original checkpoint controller frame");
    run(memory, abi, fp, services, observe, rebuild_input_mapping);
}
} // namespace halo2
