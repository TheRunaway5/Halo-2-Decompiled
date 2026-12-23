#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"
#include "physics/runtime/native_tu15_frame_root_words.hpp"

namespace halo2::native_tu15_projectile_launch_frame {

// The pending barrel hands this frame its weapon datum and barrel index.
// Keep the authored placement and runtime barrel views separate.
template<class State, class Dispatch>
struct LaunchFrame {
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t no_datum = 0xffffffffu;

    State &state;
    Dispatch dispatch;
    decltype(state.gp) &g = state.gp;
    decltype(state.xmm) &x = state.xmm;
    decltype(state.flags) &flags = state.flags;

    std::uint32_t local(std::uint32_t offset) const { return g[esp] + offset; }
    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }
    void write(std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned width = 4) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, local(offset), width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    }
    void call(std::uint32_t pc, std::uint32_t continuation, std::uint32_t target) {
        push(pc, continuation);
        dispatch(state, target, pc);
    }

    void enter() {
        at(0x109220u); g[eax] = 0x1e98u;
        call(0x109225u, 0x10922au, 0x32a660u);
        bind_weapon_and_barrel();
        bind_owner_and_damage_scale();
        set_simulation_flags();
    }

    void select_muzzle_set() {
        at(0x10938fu); g[ecx] = g[ebp];
        at(0x109391u); g[edx] = g[esi];
        call(0x109393u, 0x109398u, 0x106be0u);
        at(0x109398u); g[ebx] = g[eax];
        at(0x10939au); g[eax] = g[esi];
        call(0x10939cu, 0x1093a1u, 0x106f90u);
        push(0x1093a1u, 64u);
        push(0x1093a3u, g[ebx]);
        push(0x1093a4u, g[eax]);
        at(0x1093a5u); state.set(ecx, flags.logic(0u, 1), 1);
        at(0x1093a7u); g[ebx] = local(0x2b4u);
        call(0x1093aeu, 0x1093b3u, 0xbad60u);
        at(0x1093b3u); g[ebp] = g[eax];
        at(0x1093b5u); flags.logic(g[ebp], 2);
        write(0x1093b8u, 0x68u, g[ebp]);
        at(0x1093bcu);
        if (flags.zf) {
            at(0x1093beu); g[ebp] = 1u;
            write(0x1093c3u, 0x68u, g[ebp]);
        }

        const auto barrel_flags = read(0x1093c7u, g[edi]);
        g[eax] = barrel_flags;
        at(0x1093c9u); g[ecx] = barrel_flags;
        at(0x1093cbu); g[ecx] = flags.right(g[ecx], 3u, 4, false);
        at(0x1093ceu); flags.logic(g[ecx] & 1u, 1);
        at(0x1093d1u);
        if (flags.zf) {
            at(0x1093d3u); g[ebp] = 1u;
            write(0x1093d8u, 0x68u, g[ebp]);
        }
        at(0x1093dcu); g[eax] = flags.right(g[eax], 8u, 4, false);
        at(0x1093dfu); flags.logic(g[eax] & 1u, 1);
        at(0x1093e1u);
        if (!flags.zf) average_muzzles();

        g[ecx] = read(0x10948du, local(0x34u));
        flags.logic(read(0x109491u, g[ecx] + 4u, 1) & 0x20u, 1);
        at(0x109495u);
        if (!flags.zf) {
            at(0x109497u); g[eax] = g[esi];
            at(0x109499u); g[eax] = flags.product(g[eax], 0x19660du);
            at(0x10949fu); g[eax] = flags.plus(g[eax], 0x3c6ef35fu, 4);
            write(0x1094a4u, 0x90u, g[eax]);
            at(0x1094abu); g[eax] = flags.right(g[eax], 16u, 4, false);
            at(0x1094aeu); g[ecx] = std::int16_t(g[ebp]);
            at(0x1094b1u); g[edx] = 0u;
            at(0x1094b2u); state.quotient(g[ecx], true);
            write(0x1094b4u, 0xa4u, g[edx]);
        }
    }

    void update_source_reporting() {
        g[edi] = read(0x1094bbu, g[edi] + 0x90u);
        at(0x1094c1u); flags.minus(g[edi], no_datum, 4);
        at(0x1094c4u);
        if (flags.zf) return;
        g[eax] = read(0x1094c6u, local(0x18u));
        at(0x1094cau); flags.minus(g[eax], no_datum, 4);
        at(0x1094cdu);
        if (flags.zf) return;
        at(0x1094cfu); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0x1094d4u); g[edx] = 3u * g[eax];
        g[eax] = read(0x1094d7u, 0x4ecbd0u);
        g[ecx] = read(0x1094dcu, g[eax] + 0x44u);
        g[eax] = read(0x1094dfu, g[ecx] + 4u * g[edx] + 8u);
        g[ecx] = read(0x1094e3u, g[eax] + 0x13cu);
        at(0x1094e9u); flags.minus(g[ecx], no_datum, 4);
        at(0x1094ecu);
        if (flags.zf) return;

        g[edx] = read(0x1094eeu, 0x4f0414u);
        at(0x1094f4u); g[edi] = flags.logic(g[edi] & 0xffffu, 4);
        at(0x1094fau); g[edi] = flags.shift(g[edi], 4u, 4);
        g[eax] = read(0x1094fdu, g[edi] + g[edx] + 8u);
        state.set(edx, read(0x109501u, g[eax] + 0x128u, 1), 1);
        at(0x109507u); g[eax] = flags.logic(0u, 4);
        state.set(eax, read(0x109509u, local(0x13u), 1), 1);
        at(0x10950du); state.set(edx, flags.logic(g[edx] ^ g[eax], 1), 1);
        at(0x10950fu); state.set(edx, flags.logic(g[edx] & 0x3fu, 1), 1);
        at(0x109512u); state.set(eax, flags.logic(g[eax] ^ g[edx], 1), 1);
        at(0x109514u); g[eax] = flags.logic(g[eax] & 0xffffff3fu, 4);
        push(0x109519u, g[eax]);
        push(0x10951au, g[ecx]);
        call(0x10951bu, 0x109520u, 0x15f6e0u);
        write(0x109520u, 0x98u, g[eax]);
    }

    bool begin_muzzle_loop() {
        at(0x109527u); flags.logic(g[ebp], 2);
        write(0x10952au, 0x88u, 0u);
        at(0x109535u);
        if (flags.zf || flags.sf != flags.of) return false;
        g[ecx] = read(0x10953bu, local(0x88u));
        g[edx] = read(0x109542u, local(0x68u));
        at(0x109546u);
        return true;
    }

    bool admit_muzzle() {
        at(0x109550u); flags.minus(g[edx], 1u, 2);
        g[eax] = read(0x109554u, 0x474d04u);
        g[esi] = read(0x109559u, g[eax]);
        at(0x10955bu); x[0] = _mm_setzero_ps();
        write(0x10955eu, 0xb4u, g[esi]);
        g[esi] = read(0x109565u, g[eax] + 4u);
        g[eax] = read(0x109568u, g[eax] + 8u);
        write(0x10956bu, 0xb8u, g[esi]);
        write(0x109572u, 0xbcu, g[eax]);
        write(0x109579u, 0x27u, 0u, 1);
        write(0x10957eu, 0x8cu, 0u);
        write(0x109587u, 0x54u, 0u);
        write(0x10958du, 0x64u, 0u);
        write(0x109593u, 0x26u, 0u, 1);
        at(0x109598u);
        if (flags.zf || flags.sf != flags.of) return true;

        g[eax] = read(0x10959au, local(0x1cu));
        g[eax] = read(0x10959eu, g[eax]);
        at(0x1095a0u); g[eax] = flags.right(g[eax], 12u, 4, false);
        at(0x1095a3u); flags.logic(g[eax] & 1u, 1);
        at(0x1095a5u);
        if (flags.zf) return true;

        g[eax] = read(0x1095a7u, local(0x34u));
        g[eax] = read(0x1095abu, g[eax] + 0x2eu, 1);
        at(0x1095afu); g[esi] = std::int16_t(g[edx]);
        at(0x1095b2u); g[edx] = 0u;
        at(0x1095b3u); state.quotient(g[esi], true);
        at(0x1095b5u); g[eax] = std::int16_t(g[ecx]);
        at(0x1095b8u); flags.minus(g[edx], g[eax], 4);
        at(0x1095bau); state.set(eax, flags.zf, 1);
        at(0x1095bdu); flags.logic(g[eax], 1);
        at(0x1095bfu);
        return !flags.zf;
    }

    bool read_muzzle_transform() {
        at(0x1095c5u); g[eax] = std::int16_t(g[ecx]);
        write(0x1095c8u, 0x38u, g[eax]);
        at(0x1095ccu); g[eax] = flags.product(g[eax], 0x70u);
        at(0x1095cfu); g[ecx] = local(0x308u + g[eax]);
        g[esi] = read(0x1095d6u, g[ecx]);
        write(0x1095d8u, 0x20u, g[eax]);
        write(0x1095dcu, 0x48u, g[esi]);
        g[esi] = read(0x1095e0u, g[ecx] + 4u);
        g[ecx] = read(0x1095e3u, g[ecx] + 8u);
        at(0x1095e6u); g[eax] = local(0x2e4u + g[eax]);
        write(0x1095edu, 0x50u, g[ecx]);
        g[ecx] = read(0x1095f1u, g[eax]);
        write(0x1095f3u, 0x28u, g[ecx]);
        g[ecx] = read(0x1095f7u, g[eax] + 4u);
        g[eax] = read(0x1095fau, g[eax] + 8u);
        write(0x1095fdu, 0x2cu, g[ecx]);
        g[ecx] = read(0x109601u, local(0x1cu));
        write(0x109605u, 0x30u, g[eax]);
        g[eax] = read(0x109609u, g[ecx]);
        at(0x10960bu); g[edx] = flags.logic(no_datum, 4);
        at(0x10960eu); g[eax] = flags.right(g[eax], 6u, 4, false);
        at(0x109611u); flags.logic(g[eax] & 1u, 1);
        write(0x109613u, 0x40u, g[edx]);
        write(0x109617u, 0x44u, g[edx], 2);
        write(0x10961cu, 0x4cu, g[esi]);
        at(0x109620u);
        return flags.zf;
    }

    bool bind_shooter() {
        g[eax] = read(0x109626u, local(0x3cu));
        at(0x10962au); flags.minus(g[eax], g[edx], 4);
        at(0x10962cu);
        if (flags.zf) return false;
        g[ecx] = read(0x109632u, 0x4ecbd0u);
        g[edi] = read(0x109638u, g[ecx] + 0x44u);
        at(0x10963bu); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0x109640u); g[eax] *= 3u;
        at(0x109643u); g[eax] = flags.shift(g[eax], 2u, 4);
        write(0x109646u, 0x18u, g[eax]);
        g[eax] = read(0x10964au, g[edi] + g[eax] + 8u);
        state.set(edx, read(0x10964eu, g[eax] + 0x10au, 1), 1);
        at(0x109654u); state.set(edx, flags.right(state.reg(edx, 1), 2u, 1, false), 1);
        at(0x109657u); flags.logic(g[edx] & 1u, 1);
        at(0x10965au);
        if (!flags.zf) return false;

        g[ecx] = read(0x109660u, g[eax]);
        g[esi] = read(0x109662u, 0x4f0414u);
        g[ebp] = read(0x109668u, g[eax] + 0x13cu);
        g[edx] = read(0x10966eu, g[eax] + 0x12cu);
        at(0x109674u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0x10967au); g[ecx] = flags.shift(g[ecx], 4u, 4);
        g[ecx] = read(0x10967du, g[esi] + g[ecx] + 8u);
        g[ecx] = read(0x109681u, g[ecx] + 0xbcu);
        g[esi] = read(0x109687u, local(0x3cu));
        at(0x10968bu); g[ecx] = flags.right(g[ecx], 3u, 4, false);
        at(0x10968eu); state.set(ecx, flags.logic(g[ecx] & 1u, 1), 1);
        at(0x109691u); flags.minus(g[ebp], no_datum, 4);
        write(0x109694u, 0x14u, g[edx]);
        at(0x109698u); g[ebx] = g[eax] + 0x1c8u;
        write(0x10969eu, 0xc4u, state.reg(ecx, 1), 1);
        write(0x1096a5u, 0x84u, 1u, 1);
        at(0x1096adu);
        if (!flags.zf) write(0x1096afu, 0x26u, 1u, 1);

        find_root_shooter();
        check_shooter_context();
        return true;
    }

    void capture_shooter_motion() {
        using physics_step_detail::u;
        using native_world_leaves_detail::ordered_add_ss;
        g[ecx] = read(0x10973du, local(0x84u));
        g[edx] = read(0x109744u, local(0xc4u));
        push(0x10974bu, 1u);
        push(0x10974du, g[ecx]);
        push(0x10974eu, g[edx]);
        push(0x10974fu, g[eax]);
        at(0x109750u); g[eax] = local(0xc4u);
        push(0x109757u, g[eax]);
        push(0x109758u, g[esi]);
        at(0x109759u); g[eax] = local(0x40u);
        at(0x10975du); g[ecx] = local(0x60u);
        call(0x109761u, 0x109766u, 0xca770u);
        push(0x109766u, 1u);
        at(0x109768u); g[ecx] = local(0xf0u);
        push(0x10976fu, g[ecx]);
        push(0x109770u, g[esi]);
        call(0x109771u, 0x109776u, 0x10eeb0u);

        x[5] = scalar(0x109776u, local(0x28u));
        x[3] = scalar(0x10977cu, local(0x30u));
        x[2] = scalar(0x109782u, local(0x2cu));
        at(0x109788u); x[0] = x[5];
        x[0] = _mm_mul_ss(x[0], scalar(0x10978bu, local(0xb4u)));
        at(0x109794u); x[1] = x[3];
        x[1] = _mm_mul_ss(x[1], scalar(0x109797u, local(0xbcu)));
        at(0x1097a0u); x[0] = ordered_add_ss(x[0], x[1]);
        at(0x1097a4u); x[1] = x[2];
        x[1] = _mm_mul_ss(x[1], scalar(0x1097a7u, local(0xb8u)));
        at(0x1097b0u); x[0] = ordered_add_ss(x[0], x[1]);
        at(0x1097b4u); x[1] = _mm_setzero_ps();
        at(0x1097b7u); flags.scalar_compare(x[1], x[0], false);
        write(0x1097bau, 0x27u, state.reg(eax, 1), 1);
        write(0x1097beu, 0x8cu, u(_mm_cvtss_f32(x[0])));
        at(0x1097c7u);
        if (!(flags.cf || flags.zf)) write(0x1097c9u, 0x8cu, u(_mm_cvtss_f32(x[1])));
    }

    void align_muzzle_position() {
        g[edx] = read(0x1097d2u, local(0x1cu));
        g[eax] = read(0x1097d6u, g[edx]);
        at(0x1097d8u); g[eax] = flags.right(g[eax], 3u, 4, false);
        at(0x1097dbu); flags.logic(g[eax] & 1u, 1);
        at(0x1097ddu);
        if (flags.zf) return;

        g[eax] = read(0x1097e3u, local(0x20u));
        g[ecx] = read(0x1097e7u, local(0x308u + g[eax]));
        g[edx] = read(0x1097eeu, local(0x30cu + g[eax]));
        g[esi] = read(0x1097f5u, local(0x3cu));
        at(0x1097f9u); g[eax] = local(0x308u + g[eax]);
        g[eax] = read(0x109800u, g[eax] + 8u);
        write(0x109803u, 0x48u, g[ecx]);
        write(0x109807u, 0x50u, g[eax]);
        at(0x10980bu); g[eax] = local(0x268u);
        at(0x109812u); g[ecx] = g[esi];
        write(0x109814u, 0x4cu, g[edx]);
        call(0x109818u, 0x10981du, 0xcd4a0u);
        at(0x10981du); g[eax] = g[esi];
        call(0x10981fu, 0x109824u, 0xbcf70u);

        at(0x109824u); g[ecx] = local(0x1c8u);
        push(0x10982bu, g[ecx]);
        at(0x10982cu); g[ecx] = flags.logic(no_datum, 4);
        at(0x10982fu); g[edx] = g[eax];
        at(0x109831u); g[edi] = local(0x4cu);
        at(0x109835u); g[esi] = local(0x26cu);
        call(0x10983cu, 0x109841u, 0x16d620u);
        at(0x109841u); flags.logic(g[eax], 1);
        x[5] = scalar(0x109843u, local(0x28u));
        x[3] = scalar(0x109849u, local(0x30u));
        x[2] = scalar(0x10984fu, local(0x2cu));
        at(0x109855u);
        if (flags.zf) return;
        g[edx] = read(0x109857u, local(0x1c8u));
        g[eax] = read(0x10985eu, local(0x1ccu));
        g[ecx] = read(0x109865u, local(0x1d0u));
        write(0x10986cu, 0x48u, g[edx]);
        write(0x109870u, 0x4cu, g[eax]);
        write(0x109874u, 0x50u, g[ecx]);
    }

    enum class AimRoute { non_player, computed, selected, skipped };

    AimRoute prepare_player_aim() {
        at(0x109878u); flags.minus(g[ebp], no_datum, 4);
        at(0x10987bu);
        if (flags.zf) return AimRoute::non_player;
        g[edx] = read(0x109881u, 0x4ecbd0u);
        g[eax] = read(0x109887u, g[edx] + 0x44u);
        g[ecx] = read(0x10988au, local(0x18u));
        g[eax] = read(0x10988eu, g[eax] + g[ecx] + 8u);
        state.set(ecx, std::int8_t(read(0x109892u, g[eax] + 0x212u, 1)), 2);
        at(0x10989au); g[edx] = flags.logic(no_datum, 4);
        at(0x10989du); flags.minus(g[ecx], no_datum, 2);
        at(0x1098a1u);
        if (!flags.zf) {
            at(0x1098a3u); g[edx] = std::int16_t(g[ecx]);
            g[edx] = read(0x1098a6u, g[eax] + 4u * g[edx] + 0x218u);
        }
        g[eax] = read(0x1098adu, local(0x1eacu));
        g[esi] = read(0x1098b4u, local(0x1cu));
        at(0x1098b8u); flags.minus(g[edx], g[eax], 4);
        at(0x1098bau); state.set(ecx, flags.zf, 1);
        write(0x1098bdu, 0xc0u, state.reg(ecx, 1), 1);

        if (use_existing_target()) {
            if (admit_existing_target()) {
                g[edx] = read(0x109901u, g[ebx]);
                state.set(eax, read(0x109903u, g[ebx] + 4u, 2), 2);
                write(0x109907u, 0x40u, g[edx]);
                write(0x10990bu, 0x44u, state.reg(eax, 2), 2);
                at(0x109910u);
            }
            return AimRoute::selected;
        }
        if (use_weapon_target()) return AimRoute::selected;

        g[eax] = read(0x109944u, local(0xc0u));
        push(0x10994bu, g[eax]);
        push(0x10994cu, g[ebx]);
        push(0x10994du, g[ebp]);
        at(0x10994eu); g[eax] = local(0x34u);
        at(0x109952u); g[ebx] = local(0x54u);
        call(0x109956u, 0x10995bu, 0x1ad7f0u);
        at(0x10995bu);
        return AimRoute::computed;
    }

    AimRoute prepare_non_player_aim() {
        g[eax] = read(0x109960u, local(0x14u));
        at(0x109964u); flags.minus(g[eax], no_datum, 4);
        g[esi] = read(0x109967u, local(0x1cu));
        at(0x10996bu);
        if (flags.zf) return AimRoute::selected;
        g[ecx] = read(0x109971u, g[esi]);
        at(0x109973u); g[ecx] = flags.right(g[ecx], 8u, 4, false);
        at(0x109976u); flags.logic(g[ecx] & 1u, 1);
        at(0x109979u); g[edi] = local(0x28u);
        at(0x10997du);
        if (!flags.zf) {
            at(0x10997fu); g[edx] = local(0x40u);
            push(0x109983u, g[edx]);
            at(0x109984u); g[ecx] = local(0x58u);
            at(0x109988u); g[edx] = local(0x68u);
            push(0x10998cu, g[ecx]);
            push(0x10998du, g[edx]);
            at(0x10998eu); g[edx] = local(0x84u);
            at(0x109995u);
        } else {
            at(0x109997u); g[ecx] = local(0x40u);
            push(0x10999bu, g[ecx]);
            at(0x10999cu); g[edx] = local(0x58u);
            push(0x1099a0u, g[edx]);
            at(0x1099a1u); g[ecx] = local(0x6cu);
            push(0x1099a5u, g[ecx]);
            at(0x1099a6u); g[edx] = local(0x54u);
        }
        call(0x1099aau, 0x1099afu, 0x206090u);
        check_non_player_target();
        at(0x1099fdu); flags.logic(g[eax], 1);
        at(0x1099ffu);
        if (flags.zf) return AimRoute::skipped;
        at(0x109a05u);
        return AimRoute::computed;
    }

    void reload_unowned_barrel() {
        g[esi] = read(0x109a07u, local(0x1cu));
    }

    void reload_aim_direction() {
        x[2] = scalar(0x109a0bu, local(0x2cu));
        x[3] = scalar(0x109a11u, local(0x30u));
        x[5] = scalar(0x109a17u, local(0x28u));
    }

    bool needs_muzzle_velocity_adjustment() {
        g[edi] = read(0x109a1du, local(0x34u));
        flags.logic(read(0x109a21u, g[edi] + 4u, 1) & 0x20u, 1);
        at(0x109a25u);
        if (flags.zf) return false;
        g[edx] = read(0x109a2bu, local(0x38u));
        flags.minus(g[edx], read(0x109a2fu, local(0xa4u)), 4);
        at(0x109a36u);
        return flags.zf;
    }

    void adjust_muzzle_for_contact() {
        using native_tu15_leaves::ordered_difference_ss;
        using physics_step_detail::u;
        at(0x16d620u); g[esp] = flags.minus(g[esp], 0x68u, 4);
        x[0] = scalar(0x16d623u, g[edi]);
        x[0] = ordered_difference_ss(x[0], scalar(0x16d627u, g[esi]));
        push(0x16d62bu, g[ebx]);
        push(0x16d62cu, g[ebp]);
        g[ebp] = read(0x16d62du, local(0x74u));
        at(0x16d631u); g[eax] = local(0x14u);
        const auto ray_result = g[eax];
        push(0x16d635u, g[eax]);
        push(0x16d636u, g[ecx]);
        write(0x16d637u, 0x10u, u(_mm_cvtss_f32(x[0])));
        x[0] = scalar(0x16d63du, g[edi] + 4u);
        x[0] = ordered_difference_ss(x[0], scalar(0x16d642u, g[esi] + 4u));
        push(0x16d647u, g[edx]);
        at(0x16d648u); g[eax] = local(0x14u);
        push(0x16d64cu, g[eax]);
        write(0x16d64du, 0x1cu, u(_mm_cvtss_f32(x[0])));
        x[0] = scalar(0x16d653u, g[edi] + 8u);
        x[0] = ordered_difference_ss(x[0], scalar(0x16d658u, g[esi] + 8u));
        push(0x16d65du, g[esi]);
        push(0x16d65eu, 0x2490000fu);
        write(0x16d663u, 0x50u, 0xffffu, 2);
        at(0x16d66au); state.set(ebx, flags.logic(0u, 1), 1);
        write(0x16d66cu, 0x28u, u(_mm_cvtss_f32(x[0])));
        push(0x16d672u, 0x16d677u);
        const native_frame_collision_ray::Arguments query{
            g[esp], 0x2490000fu, g[esi], g[eax], g[edx], g[ecx], ray_result};
        if (!native_frame_collision_ray::Scope::invoke(state, 0x16d672u, query, false))
            dispatch(state, 0x16c620u, 0x16d672u);
        at(0x16d677u); flags.logic(g[eax], 1);
        at(0x16d679u);
        if (flags.zf) {
            copy_unobstructed_muzzle();
            finish_contact_adjustment(0x16d728u, 1u);
            return;
        }
        flags.minus(read(0x16d67fu, local(0x34u), 2), no_datum, 2);
        at(0x16d685u);
        if (flags.zf) {
            finish_contact_adjustment(0x16d732u, state.reg(ebx, 1));
            return;
        }
        retreat_from_muzzle_contact();
        finish_contact_adjustment(0x16d70du, 1u);
    }

    template<class Spill, class Sin, class Cos>
    void adjust_muzzle_velocity(Spill spill, Sin sine, Cos cosine) {
        using native_tu15_leaves::ordered_mul_ss;
        using native_world_leaves_detail::ordered_add_ss;
        using physics_step_detail::ext;
        using physics_step_detail::f;
        using physics_step_detail::mul;
        using physics_step_detail::u;

        sample_muzzle_rotation();
        auto &fp = state.fp;
        auto push_angle = [&](std::uint32_t pc) {
            at(pc);
            fp.push(fp.st(0));
            fp.status &= ~0x200u;
        };
        auto trigonometric = [&](std::uint32_t pc, auto operation) {
            at(pc);
            std::uint16_t status;
            fp.st(0) = operation(fp.st(0), status);
            fp.status = (fp.status & ~0x600u) | (status & 0x600u);
        };
        auto store_angle = [&](std::uint32_t pc, std::uint32_t offset) {
            at(pc);
            physics_step_detail::w(state.memory, state.observe, pc, local(offset), 4,
                                   spill(fp.st(0), fp.status));
            fp.pop();
        };
        auto store_lane = [&](std::uint32_t pc, std::uint32_t offset, __m128 lane) {
            write(pc, offset, u(_mm_cvtss_f32(lane)));
        };

        // Move the muzzle basis around the existing aim direction before applying the sampled tilt.
        x[0] = scalar(0x109acfu, local(0x6cu));
        x[1] = scalar(0x109ad5u, local(0x74u));
        x[7] = scalar(0x109adbu, local(0x70u));
        fp.st(0) = mul(fp.st(0), ext(f(read(0x109ae1u, 0x44923cu))));
        at(0x109ae7u); x[4] = x[0];
        at(0x109aeau); x[4] = ordered_mul_ss(x[4], x[5]);
        push_angle(0x109aeeu);
        trigonometric(0x109af0u, sine);
        at(0x109af2u); x[6] = x[1];
        at(0x109af5u); x[6] = ordered_mul_ss(x[6], x[3]);
        at(0x109af9u); x[4] = ordered_add_ss(x[4], x[6]);
        at(0x109afdu); x[6] = x[7];
        at(0x109b00u); x[6] = ordered_mul_ss(x[6], x[2]);
        at(0x109b04u); x[4] = ordered_add_ss(x[4], x[6]);
        x[6] = scalar(0x109b08u, 0x46a0d0u);
        at(0x109b10u); x[1] = ordered_mul_ss(x[1], x[5]);
        at(0x109b14u); x[7] = ordered_mul_ss(x[7], x[5]);
        store_angle(0x109b18u, 0x20u);
        trigonometric(0x109b1cu, cosine);
        store_angle(0x109b1eu, 0x14u);
        x[6] = _mm_sub_ss(x[6], scalar(0x109b22u, local(0x14u)));
        push_angle(0x109b28u);
        at(0x109b2au); x[4] = ordered_mul_ss(x[4], x[6]);
        trigonometric(0x109b2eu, sine);
        at(0x109b30u); x[6] = x[3];
        at(0x109b33u); x[6] = ordered_mul_ss(x[6], x[0]);
        at(0x109b37u); x[1] = _mm_sub_ss(x[1], x[6]);
        at(0x109b3bu); x[6] = x[2];
        at(0x109b3eu); x[6] = ordered_mul_ss(x[6], x[0]);
        x[0] = ordered_mul_ss(x[0], scalar(0x109b42u, local(0x14u)));
        at(0x109b48u); x[6] = _mm_sub_ss(x[6], x[7]);
        x[7] = scalar(0x109b4cu, local(0x74u));
        store_lane(0x109b52u, 0xc8u, x[6]);
        at(0x109b5bu); x[6] = x[4];
        at(0x109b5eu); x[6] = ordered_mul_ss(x[6], x[5]);
        at(0x109b62u); x[0] = ordered_add_ss(x[0], x[6]);
        x[6] = scalar(0x109b66u, local(0x70u));
        at(0x109b6cu); x[6] = ordered_mul_ss(x[6], x[3]);
        at(0x109b70u); x[7] = ordered_mul_ss(x[7], x[2]);
        at(0x109b74u); x[6] = _mm_sub_ss(x[6], x[7]);
        x[6] = ordered_mul_ss(x[6], scalar(0x109b78u, local(0x20u)));
        x[7] = scalar(0x109b7eu, local(0x14u));
        at(0x109b84u); x[0] = _mm_sub_ss(x[0], x[6]);
        x[6] = scalar(0x109b88u, local(0x70u));
        store_lane(0x109b8eu, 0x6cu, x[0]);
        at(0x109b94u); x[6] = ordered_mul_ss(x[6], x[7]);
        at(0x109b98u); x[0] = x[2];
        at(0x109b9bu); x[0] = ordered_mul_ss(x[0], x[4]);
        at(0x109b9fu); x[0] = ordered_add_ss(x[0], x[6]);
        x[6] = scalar(0x109ba3u, local(0x20u));
        at(0x109ba9u); x[1] = ordered_mul_ss(x[1], x[6]);
        at(0x109badu); x[0] = _mm_sub_ss(x[0], x[1]);
        at(0x109bb1u); x[1] = x[3];
        at(0x109bb4u); x[1] = ordered_mul_ss(x[1], x[4]);
        x[4] = scalar(0x109bb8u, local(0x74u));
        at(0x109bbeu); x[4] = ordered_mul_ss(x[4], x[7]);
        at(0x109bc2u); x[1] = ordered_add_ss(x[1], x[4]);
        x[4] = scalar(0x109bc6u, local(0xc8u));
        at(0x109bcfu); x[4] = ordered_mul_ss(x[4], x[6]);
        at(0x109bd3u); x[1] = _mm_sub_ss(x[1], x[4]);

        x[4] = scalar(0x109bd7u, local(0x6cu));
        at(0x109bddu); x[6] = x[1];
        at(0x109be0u); x[6] = ordered_mul_ss(x[6], x[3]);
        at(0x109be4u); x[4] = ordered_mul_ss(x[4], x[5]);
        at(0x109be8u); x[4] = ordered_add_ss(x[4], x[6]);
        at(0x109becu); x[6] = x[0];
        at(0x109befu); x[6] = ordered_mul_ss(x[6], x[2]);
        store_angle(0x109bf3u, 0x38u);
        trigonometric(0x109bf7u, cosine);
        store_angle(0x109bf9u, 0x14u);
        at(0x109bfdu); x[4] = ordered_add_ss(x[4], x[6]);
        x[6] = scalar(0x109c01u, 0x46a0d0u);
        x[6] = _mm_sub_ss(x[6], scalar(0x109c09u, local(0x14u)));
        at(0x109c0fu); x[4] = ordered_mul_ss(x[4], x[6]);

        // Round and publish each cross-product component where the Xbox frame stores it.
        at(0x109c13u); x[7] = x[1];
        at(0x109c16u); x[7] = ordered_mul_ss(x[7], x[5]);
        at(0x109c1au); x[6] = x[3];
        x[6] = ordered_mul_ss(x[6], scalar(0x109c1du, local(0x6cu)));
        at(0x109c23u); x[6] = _mm_sub_ss(x[6], x[7]);
        store_lane(0x109c27u, 0xd0u, x[6]);
        at(0x109c30u); x[6] = x[0];
        at(0x109c33u); x[6] = ordered_mul_ss(x[6], x[5]);
        store_lane(0x109c37u, 0x18u, x[6]);
        x[7] = scalar(0x109c3du, local(0x18u));
        at(0x109c43u); x[6] = x[2];
        x[6] = ordered_mul_ss(x[6], scalar(0x109c46u, local(0x6cu)));
        at(0x109c4cu); x[7] = _mm_sub_ss(x[7], x[6]);
        store_lane(0x109c50u, 0xd4u, x[7]);
        x[7] = scalar(0x109c59u, local(0x14u));
        at(0x109c5fu); x[7] = ordered_mul_ss(x[7], x[5]);
        at(0x109c63u); x[5] = x[0];
        at(0x109c66u); x[6] = x[4];
        x[6] = ordered_mul_ss(x[6], scalar(0x109c69u, local(0x6cu)));
        at(0x109c6fu); x[6] = ordered_add_ss(x[6], x[7]);
        at(0x109c73u); x[7] = x[1];
        at(0x109c76u); x[7] = ordered_mul_ss(x[7], x[2]);
        at(0x109c7au); x[5] = ordered_mul_ss(x[5], x[3]);
        at(0x109c7eu); x[7] = _mm_sub_ss(x[7], x[5]);
        x[5] = scalar(0x109c82u, local(0x38u));
        at(0x109c88u); x[7] = ordered_mul_ss(x[7], x[5]);
        at(0x109c8cu); x[6] = _mm_sub_ss(x[6], x[7]);
        at(0x109c90u); x[0] = ordered_mul_ss(x[0], x[4]);
        store_lane(0x109c94u, 0x28u, x[6]);
        x[6] = scalar(0x109c9au, local(0x14u));
        at(0x109ca0u); x[2] = ordered_mul_ss(x[2], x[6]);
        at(0x109ca4u); x[0] = ordered_add_ss(x[0], x[2]);
        x[2] = scalar(0x109ca8u, local(0xd0u));
        at(0x109cb1u); x[2] = ordered_mul_ss(x[2], x[5]);
        at(0x109cb5u); x[0] = _mm_sub_ss(x[0], x[2]);
        store_lane(0x109cb9u, 0x2cu, x[0]);
        x[0] = scalar(0x109cbfu, local(0xd4u));
        at(0x109cc8u); x[1] = ordered_mul_ss(x[1], x[4]);
        at(0x109cccu); x[3] = ordered_mul_ss(x[3], x[6]);
        at(0x109cd0u); x[1] = ordered_add_ss(x[1], x[3]);
        at(0x109cd4u); x[0] = ordered_mul_ss(x[0], x[5]);
        at(0x109cd8u); x[1] = _mm_sub_ss(x[1], x[0]);
        store_lane(0x109cdcu, 0x30u, x[1]);
    }

    void select_projectile_tag() {
        at(0x109ce2u); g[ebp] = flags.logic(0u, 4);
        flags.minus(read(0x109ce4u, local(0x1eb0u), 2), g[ebp], 2);
        at(0x109cecu);
        if (flags.zf) {
            g[ebx] = read(0x109ceeu, local(0x60u));
            state.set(ecx, read(0x109cf2u, g[ebx] + 0x1a2u, 2), 2);
            at(0x109cf9u); flags.minus(g[ecx], g[ebp], 2);
            at(0x109cfcu);
            if (!flags.zf && flags.sf == flags.of) {
                g[eax] = read(0x109cfeu, local(0xccu));
                g[edx] = read(0x109d05u, g[eax] + 0x2d4u);
                g[edx] = read(0x109d0bu, g[edx] + 0x17cu);
                at(0x109d11u); g[eax] = flags.logic(0u, 4);
                state.set(eax, read(0x109d13u, g[esi] + 0x6au, 2), 2);
                at(0x109d17u);
                const auto count = std::int32_t(std::int16_t(g[eax])) * std::int16_t(g[ecx]);
                const auto short_count = std::int16_t(count);
                flags.cf = flags.of = count != short_count;
                state.set(eax, std::uint16_t(short_count), 2);
                at(0x109d1bu);
                physics_step_detail::w(state.memory, state.observe, 0x109d1bu, g[ebx] + 0x1a2u, 2, 0u);
                at(0x109d22u);
                return;
            }
        }
        g[edx] = read(0x109d24u, g[esi] + 0x90u);
        at(0x109d2au); g[eax] = flags.logic(0u, 4);
        state.set(eax, read(0x109d2cu, g[esi] + 0x6au, 2), 2);
    }

    bool admit_projectile_definition() {
        at(0x109d30u); g[ecx] = flags.logic(0u, 4);
        state.set(ecx, read(0x109d32u, g[edi] + 0x2cu, 2), 2);
        at(0x109d36u); flags.minus(g[ecx], g[ebp], 2);
        write(0x109d39u, 0xa0u, g[edx]);
        write(0x109d40u, 0x20u, g[eax]);
        at(0x109d44u);
        if (!(flags.cf || flags.zf)) {
            at(0x109d46u); g[ecx] = flags.increment(g[ecx], 4, false);
            at(0x109d47u); g[ecx] = flags.product(g[ecx], g[eax]);
            write(0x109d4au, 0x20u, g[ecx]);
            at(0x109d4eu);
            physics_step_detail::w(state.memory, state.observe, 0x109d4eu,
                                   g[edi] + 0x2cu, 2, state.reg(ebp, 2));
        }
        at(0x109d52u); flags.minus(g[edx], no_datum, 4);
        at(0x109d55u);
        if (flags.zf) return false;
        g[eax] = read(0x109d5bu, local(0x1eacu));
        call(0x109d62u, 0x109d67u, 0x107080u);
        flags.minus(read(0x109d67u, local(0x20u), 2), 0u, 2);
        write(0x109d6du, 0xdcu, g[eax]);
        write(0x109d74u, 0x14u, 0u);
        at(0x109d7cu);
        if (flags.zf || flags.sf != flags.of) return false;
        g[ebp] = read(0x109d82u, local(0x1cu));
        g[ebx] = read(0x109d86u, local(0x34u));
        at(0x109d8au);
        return true;
    }

    void prepare_placement_request() {
        g[ecx] = read(0x109d90u, local(0xdcu));
        at(0x109d97u); g[eax] = flags.logic(no_datum, 4);
        at(0x109d9au); flags.minus(g[ecx], g[eax], 4);
        write(0x109d9cu, 0x12u, 0u, 1);
        at(0x109da1u);
        if (flags.zf) {
            write(0x109dd7u, 0xacu, g[eax]);
            write(0x109ddeu, 0xa8u, g[eax]);
        } else {
            g[edx] = read(0x109da3u, 0x4ecbd0u);
            g[edx] = read(0x109da9u, g[edx] + 0x44u);
            at(0x109dacu); g[eax] = g[ecx];
            at(0x109daeu); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
            at(0x109db3u); g[eax] *= 3u;
            g[eax] = read(0x109db6u, g[edx] + 4u * g[eax] + 8u);
            g[edx] = read(0x109dbau, g[eax] + 0x13cu);
            state.set(eax, read(0x109dc0u, g[eax] + 0x138u, 2), 2);
            write(0x109dc7u, 0xacu, g[ecx]);
            write(0x109dceu, 0xa8u, g[edx]);
            at(0x109dd5u);
        }
        at(0x109de5u); g[edx] = local(0xa8u);
        push(0x109decu, g[edx]);
        write(0x109dedu, 0xb4u, state.reg(eax, 2), 2);
        g[eax] = read(0x109df5u, local(0xa4u));
        push(0x109dfcu, g[ecx]);
        push(0x109dfdu, g[eax]);
        at(0x109dfeu); g[esi] = local(0x110u);
        call(0x109e05u, 0x109e0au, 0xb9960u);

        g[eax] = read(0x109e0au, local(0x50u));
        g[ecx] = read(0x109e0eu, local(0x48u));
        g[edx] = read(0x109e12u, local(0x4cu));
        write(0x109e16u, 0x128u, g[eax]);
        g[eax] = read(0x109e1du, local(0x30u));
        write(0x109e21u, 0x134u, g[eax]);
        state.set(eax, read(0x109e28u, local(0x26u), 1), 1);
        at(0x109e2cu); flags.logic(g[eax], 1);
        write(0x109e2eu, 0x120u, g[ecx]);
        g[ecx] = read(0x109e35u, local(0x28u));
        write(0x109e39u, 0x124u, g[edx]);
        g[edx] = read(0x109e40u, local(0x2cu));
        write(0x109e44u, 0x12cu, g[ecx]);
        write(0x109e4bu, 0x130u, g[edx]);
        at(0x109e52u);
        if (!flags.zf) {
            const auto address = local(0x11cu);
            const auto value = read(0x109e54u, address);
            physics_step_detail::w(state.memory, state.observe, 0x109e54u, address, 4,
                                   flags.logic(value | 4u, 4));
        }
    }

    void prepare_spread_parameters() {
        x[0] = scalar(0x109e5cu, g[ebx] + 0x10u);
        at(0x109e61u); x[7] = _mm_setzero_ps();
        if (unequal_to_zero(x[0], 0x109e64u, 0x109e67u, 0x109e68u, 0x109e6bu) ||
            advance_barrel_sequence()) {
            write(0x109e83u, 0x12u, 1u, 1);
            at(0x109e88u);
            physics_step_detail::w(state.memory, state.observe, 0x109e88u, g[ebx] + 0xeu, 2, 0u);
        }

        x[0] = scalar(0x109e8eu, local(0x54u));
        if (unequal_to_zero(x[0], 0x109e94u, 0x109e97u, 0x109e98u, 0x109e9bu)) {
            blend_spread_bounds();
        } else {
            x[3] = scalar(0x109f22u, local(0x58u));
        }
    }

    void apply_muzzle_spread() {
        using physics_step_detail::u;
        g[eax] = read(0x109f28u, g[ebp]);
        at(0x109f2bu); g[eax] = flags.right(g[eax], 5u, 4, false);
        at(0x109f2eu); flags.logic(g[eax] & 1u, 1);
        at(0x109f30u);
        if (!flags.zf) {
            g[ecx] = read(0x109f32u, local(0x60u));
            state.set(edx, read(0x109f36u, g[ecx] + 0x16eu, 1), 1);
            at(0x109f3cu); state.set(edx, flags.right(state.reg(edx, 1), 6u, 1, false), 1);
            at(0x109f3fu); flags.logic(g[edx] & 1u, 1);
            at(0x109f42u);
            if (!flags.zf) return;
        }
        g[eax] = read(0x109f44u, local(0x54u));
        x[0] = scalar(0x109f48u, 0x46a0d0u);
        x[1] = scalar(0x109f50u, g[ebp] + 0x58u);
        g[edi] = read(0x109f55u, 0x4f3cd8u);
        push(0x109f5bu, g[eax]);
        at(0x109f5cu); x[0] = _mm_sub_ss(x[0], x[3]);
        x[0] = _mm_mul_ss(x[0], scalar(0x109f60u, g[ebp] + 0x70u));
        push(0x109f65u, g[ecx]);
        at(0x109f66u); g[eax] = local(0x134u);
        at(0x109f6du); x[1] = _mm_mul_ss(x[1], x[3]);
        at(0x109f71u); x[0] = native_world_leaves_detail::ordered_add_ss(x[0], x[1]);
        at(0x109f75u); g[ecx] = g[eax];
        write(0x109f77u, 0u, u(_mm_cvtss_f32(x[0])));
        call(0x109f7cu, 0x109f81u, 0x148e20u);
        at(0x109f81u); x[7] = _mm_setzero_ps();
    }

    template<class Spill>
    void build_spread_axis(Spill spill) {
        g[ecx] = read(0x109f84u, g[ebp]);
        at(0x109f87u); g[ecx] = flags.right(g[ecx], 7u, 4, false);
        at(0x109f8au); flags.logic(g[ecx] & 1u, 1);
        at(0x109f8du);
        if (!flags.zf) transfer_muzzle_direction();

        absolute_component(0x109fedu, 0x109ff4u, 0x109ff6u, 0x12cu, 0x38u, spill);
        absolute_component(0x109ffau, 0x10a001u, 0x10a003u, 0x130u, 0x18u, spill);
        absolute_component(0x10a007u, 0x10a00eu, 0x10a010u, 0x134u, 0x5cu, spill);
        select_perpendicular_axis();
        normalize_spread_axis(spill);
    }

    void rotate_spread_axis() {
        if constexpr (requires { typename State::FrameFiring; }) {
            if (State::FrameFiring::spread(state)) return;
        }
        g[edx] = read(0x10a114u, local(0x20u));
        g[eax] = read(0x10a118u, g[ebp] + 0x6cu);
        at(0x10a11bu); g[ecx] = flags.logic(0u, 4);
        state.set(ecx, read(0x10a11du, g[ebp] + 0x68u, 2), 2);
        push(0x10a121u, g[edx]);
        g[edx] = read(0x10a122u, local(0x18u));
        push(0x10a126u, g[eax]);
        at(0x10a127u); g[eax] = local(0x134u);
        push(0x10a12eu, g[ecx]);
        at(0x10a12fu); g[ecx] = local(0x144u);
        call(0x10a136u, 0x10a13bu, 0x10a680u);
    }

    void synchronize_attachment() {
        const auto synchronize = read(0x10a39au, local(0x11u), 1);
        state.set(eax, synchronize, 1);
        at(0x10a39eu); flags.logic(synchronize, 1);
        at(0x10a3a0u);
        if (flags.zf) return;
        flags.minus(read(0x10a3a6u, g[ebp] + 0x34u, 2), 2u, 2);
        at(0x10a3abu);
        if (!flags.zf) return;
        g[eax] = read(0x10a3b1u, g[esi] + 0x12cu);
        at(0x10a3b7u); g[ecx] = g[eax];
        at(0x10a3b9u); g[ecx] = flags.right(g[ecx], 11u, 4, false);
        at(0x10a3bcu); flags.logic(g[ecx] & 1u, 1);
        at(0x10a3bfu);
        if (flags.zf) return;
        g[edx] = read(0x10a3c5u, g[esi]);
        g[ecx] = read(0x10a3c7u, 0x4f0414u);
        at(0x10a3cdu); g[edx] = flags.logic(g[edx] & 0xffffu, 4);
        at(0x10a3d3u); g[edx] = flags.shift(g[edx], 4u, 4);
        g[edx] = read(0x10a3d6u, g[ecx] + g[edx] + 8u);
        g[ecx] = read(0x10a3dau, g[edx] + 0xbcu);
        at(0x10a3e0u); g[ecx] = flags.right(g[ecx], 5u, 4, false);
        at(0x10a3e3u); flags.logic(g[ecx] & 1u, 1);
        at(0x10a3e6u);
        if (flags.zf) return;
        at(0x10a3ecu); g[eax] = flags.right(g[eax], 13u, 4, false);
        at(0x10a3efu); flags.logic(g[eax] & 1u, 1);
        at(0x10a3f1u);
        if (flags.zf) return;

        g[edi] = read(0x10a3f7u, g[esi] + 0x150u);
        at(0x10a3fdu); g[eax] = g[edi];
        at(0x10a3ffu); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0x10a404u); g[edx] = g[eax] * 3u;
        g[eax] = read(0x10a407u, 0x4ecbd0u);
        g[ecx] = read(0x10a40cu, g[eax] + 0x44u);
        g[edx] = read(0x10a40fu, g[ecx] + 4u * g[edx] + 8u);
        flags.minus(read(0x10a413u, g[edx] + 0xd4u), no_datum, 4);
        at(0x10a41au);
        if (!flags.zf) record_attachment();
    }

    void restore_runtime_barrel() {
        g[ebx] = read(0x10a49au, local(0x34u));
    }

    bool advance_projectile() {
        g[eax] = read(0x10a49eu, local(0x14u));
        at(0x10a4a2u); g[eax] = flags.increment(g[eax], 4, false);
        flags.minus(g[eax], read(0x10a4a3u, local(0x20u), 2), 2);
        write(0x10a4a8u, 0x14u, g[eax]);
        at(0x10a4acu);
        return flags.sf != flags.of;
    }

    bool has_barrel_effect() {
        g[edx] = read(0x10a4b2u, 0x4f3218u);
        flags.minus(read(0x10a4b8u, g[edx] + 0xcu, 1), 4u, 1);
        at(0x10a4bcu);
        if (flags.zf) return false;
        g[eax] = read(0x10a4c2u, local(0x1cu));
        g[edx] = read(0x10a4c6u, g[eax] + 0x98u);
        at(0x10a4ccu); flags.minus(g[edx], no_datum, 4);
        at(0x10a4cfu);
        return !flags.zf;
    }

    void publish_barrel_effect() {
        x[0] = scalar(0x10a4d5u, 0x46a0d0u);
        at(0x10a4ddu); g[eax] = flags.logic(0u, 4);
        at(0x10a4dfu); g[ecx] = 34u;
        at(0x10a4e4u); g[edi] = local(0x1d4u);
        do {
            at(0x10a4ebu);
            physics_step_detail::w(state.memory, state.observe, 0x10a4ebu, g[edi], 4, g[eax]);
            g[edi] += state.other_flags & 0x400u ? 0xfffffffcu : 4u;
        } while (--g[ecx]);
        at(0x10a4ebu);

        state.set(ecx, read(0x10a4edu, 0x48a0b0u, 2), 2);
        g[eax] = read(0x10a4f4u, local(0x50u));
        g[edi] = read(0x10a4f8u, local(0x1d8u));
        write(0x10a4ffu, 0x250u, g[ecx], 2);
        g[ecx] = read(0x10a507u, local(0x4cu));
        write(0x10a50bu, 0x200u, g[eax]);
        write(0x10a512u, 0x20cu, g[eax]);
        g[eax] = read(0x10a519u, local(0x28u));
        write(0x10a51du, 0x1fcu, g[ecx]);
        write(0x10a524u, 0x208u, g[ecx]);
        g[ecx] = read(0x10a52bu, local(0x2cu));
        write(0x10a52fu, 0x1d4u, g[edx]);
        state.set(edx, read(0x10a536u, 0x474c24u, 2), 2);
        write(0x10a53du, 0x240u, g[eax]);
        g[eax] = read(0x10a544u, local(0x1cu));
        write(0x10a548u, 0x244u, g[ecx]);
        state.set(ecx, read(0x10a54fu, g[eax] + 0x88u, 1), 1);
        at(0x10a555u); g[esi] = flags.logic(no_datum, 4);
        write(0x10a558u, 0x1f6u, g[edx], 2);
        g[edx] = read(0x10a560u, local(0x48u));
        at(0x10a564u); g[edi] = flags.logic(g[edi] | 8u, 4);
        at(0x10a567u); state.set(ecx, flags.logic(g[ecx] & 0x3fu, 1), 1);
        write(0x10a56au, 0x1d8u, g[edi]);
        g[edi] = read(0x10a571u, local(0x3cu));
        write(0x10a575u, 0x1f8u, g[edx]);
        write(0x10a57cu, 0x204u, g[edx]);
        g[edx] = read(0x10a583u, local(0x30u));
        write(0x10a587u, 0x258u, g[ecx], 1);
        g[ecx] = read(0x10a58eu, local(0x1eacu));
        at(0x10a595u); g[eax] = local(0x1f0u);
        write(0x10a59cu, 0x1e0u, no_datum);
        write(0x10a5a3u, 0x1dcu, no_datum);
        write(0x10a5aau, 0x1e4u, no_datum, 2);
        write(0x10a5b2u, 0x1e8u, no_datum);
        write(0x10a5b9u, 0x1f0u, no_datum);
        write(0x10a5c0u, 0x1f4u, no_datum, 2);
        const auto scale = physics_step_detail::u(_mm_cvtss_f32(x[0]));
        write(0x10a5c8u, 0x22cu, scale);
        write(0x10a5d1u, 0x230u, scale);
        write(0x10a5dau, 0x252u, no_datum, 2);
        write(0x10a5e2u, 0x228u, scale);
        write(0x10a5ebu, 0x248u, g[edx]);
        write(0x10a5f2u, 0x1ecu, g[edi]);

        if (!native_frame_root_words::transfer_live(state, 0x10a5f9u, 0x10a5feu, g[ecx], g[eax]))
            call(0x10a5f9u, 0x10a5feu, 0xbc330u);
        at(0x10a5feu); flags.minus(g[edi], g[esi], 4);
        at(0x10a600u);
        if (!flags.zf) {
            at(0x10a602u); g[edx] = local(0x1dcu);
            push(0x10a609u, g[edx]);
            push(0x10a60au, g[edi]);
            call(0x10a60bu, 0x10a610u, 0xd8c20u);
        }
        push(0x10a610u, g[edi]);
        at(0x10a611u); g[eax] = local(0x1d8u);
        push(0x10a618u, g[eax]);
        call(0x10a619u, 0x10a61eu, 0xd91d0u);
    }

    bool advance_muzzle() {
        g[ecx] = read(0x10a61eu, local(0x88u));
        g[edx] = read(0x10a625u, local(0x68u));
        at(0x10a629u); g[ecx] = flags.increment(g[ecx], 4, false);
        at(0x10a62au); flags.minus(g[ecx], g[edx], 2);
        write(0x10a62du, 0x88u, g[ecx]);
        at(0x10a634u);
        return flags.sf != flags.of;
    }

    void finish() {
        const auto publish = read(0x10a63au, local(0x11u), 1);
        state.set(eax, publish, 1);
        at(0x10a63eu); flags.logic(publish, 1);
        at(0x10a640u); g[edi] = state.pop();
        at(0x10a641u); g[esi] = state.pop();
        at(0x10a642u); g[ebp] = state.pop();
        at(0x10a643u); g[ebx] = state.pop();
        at(0x10a644u);
        if (!flags.zf) {
            g[edx] = std::int16_t(read(0x10a646u, local(0x8cu), 2));
            g[eax] = read(0x10a64eu, local(0x84u));
            at(0x10a655u); g[ecx] = local(0xe8u);
            push(0x10a65cu, g[ecx]);
            g[ecx] = read(0x10a65du, local(0xccu));
            push(0x10a664u, g[edx]);
            push(0x10a665u, g[eax]);
            g[eax] = read(0x10a666u, local(0x1ea8u));
            push(0x10a66du, g[ecx]);
            call(0x10a66eu, 0x10a673u, 0xb1f80u);
        }
        at(0x10a673u); g[esp] = flags.plus(g[esp], 0x1e98u, 4);
        at(0x10a679u); state.pop(); g[esp] += 8u;
    }

private:
    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(read(pc, address)));
    }

    void finish_contact_adjustment(std::uint32_t first, std::uint32_t admitted) {
        at(first); g[ebp] = state.pop();
        at(first + 1u); state.set(eax, admitted, 1);
        at(first + 3u); g[ebx] = state.pop();
        at(first + 4u); g[esp] = flags.plus(g[esp], 0x68u, 4);
        at(first + 7u); state.pop(); g[esp] += 4u;
    }

    void copy_unobstructed_muzzle() {
        g[ecx] = read(0x16d717u, g[edi]);
        at(0x16d719u); physics_step_detail::w(state.memory, state.observe, 0x16d719u, g[ebp], 4, g[ecx]);
        g[edx] = read(0x16d71cu, g[edi] + 4u);
        at(0x16d71fu); physics_step_detail::w(state.memory, state.observe, 0x16d71fu, g[ebp] + 4u, 4, g[edx]);
        g[ecx] = read(0x16d722u, g[edi] + 8u);
        at(0x16d725u); physics_step_detail::w(state.memory, state.observe, 0x16d725u, g[ebp] + 8u, 4, g[ecx]);
    }

    void retreat_from_muzzle_contact() {
        using native_tu15_leaves::ordered_difference_ss;
        using native_tu15_leaves::ordered_mul_ss;
        using native_world_leaves_detail::ordered_add_ss;
        using physics_step_detail::u;
        x[0] = scalar(0x16d68bu, g[esi]);
        x[0] = ordered_difference_ss(x[0], scalar(0x16d68fu, local(0x1cu)));
        write(0x16d695u, 8u, u(_mm_cvtss_f32(x[0])));
        x[0] = scalar(0x16d69bu, g[esi] + 4u);
        x[0] = ordered_difference_ss(x[0], scalar(0x16d6a0u, local(0x20u)));
        write(0x16d6a6u, 0xcu, u(_mm_cvtss_f32(x[0])));
        x[0] = scalar(0x16d6acu, g[esi] + 8u);
        x[0] = ordered_difference_ss(x[0], scalar(0x16d6b1u, local(0x24u)));
        at(0x16d6b7u); g[eax] = local(8u);
        write(0x16d6bbu, 0x10u, u(_mm_cvtss_f32(x[0])));
        call(0x16d6c1u, 0x16d6c6u, 0x30bd0u);
        x[0] = scalar(0x16d6c6u, 0x46a18cu);

        struct Component { std::uint32_t load, multiply, add, store; };
        constexpr std::array ranges{
            Component{0x16d6ceu, 0x16d6d4u, 0x16d6d8u, 0x16d6deu},
            Component{0x16d6e3u, 0x16d6e9u, 0x16d6edu, 0x16d6f3u},
            Component{0x16d6f8u, 0x16d6feu, 0x16d702u, 0x16d708u},
        };
        unsigned offset = 0;
        for (const auto &component : ranges) {
            x[1] = scalar(component.load, local(8u + offset));
            at(component.multiply); x[1] = ordered_mul_ss(x[1], x[0]);
            x[1] = ordered_add_ss(x[1], scalar(component.add, local(0x1cu + offset)));
            at(component.store);
            physics_step_detail::w(state.memory, state.observe, component.store,
                                   g[ebp] + offset, 4, u(_mm_cvtss_f32(x[1])));
            offset += 4u;
        }
    }

    void sample_muzzle_rotation() {
        using namespace physics_step_detail;
        auto &fp = state.fp;
        auto load_angle = [&](std::uint32_t pc, std::uint32_t offset) {
            fp.push(ext(f(read(pc, g[esi] + offset))));
            fp.status &= ~0x200u;
        };
        auto advance_seed = [&](std::uint32_t multiply, std::uint32_t increment) {
            at(multiply); g[eax] = flags.product(g[eax], 0x19660du);
            at(increment); g[eax] = flags.plus(g[eax], 0x3c6ef35fu, 4);
        };
        auto sample_fraction = [&](std::uint32_t integer, std::uint32_t branch,
                                   std::uint32_t correction, std::uint32_t scale) {
            fp.push(static_cast<long double>(si(read(integer, local(0x5cu)))));
            fp.status &= ~0x200u;
            at(branch);
            if (flags.sf != flags.of) fp.st(0) = add(fp.st(0), ext(f(read(correction, 0x46a0c8u))));
            fp.st(0) = mul(fp.st(0), ext(f(read(scale, 0x46a160u))));
        };

        g[eax] = read(0x109a3cu, local(0x20u));
        load_angle(0x109a40u, 0x40u);
        fp.st(0) = mul(fp.st(0), ext(f(read(0x109a43u, 0x46a164u))));
        at(0x109a49u); g[ecx] = local(0x2fcu) + g[eax];
        g[edx] = read(0x109a50u, g[ecx]);
        load_angle(0x109a52u, 0x44u);
        g[eax] = read(0x109a55u, g[ecx] + 4u);
        fp.st(0) = mul(fp.st(0), ext(f(read(0x109a58u, 0x46a164u))));
        g[ecx] = read(0x109a5eu, g[ecx] + 8u);
        write(0x109a61u, 0x70u, g[eax]);
        g[eax] = read(0x109a65u, local(0x90u));
        advance_seed(0x109a6cu, 0x109a72u);
        write(0x109a77u, 0x6cu, g[edx]);
        at(0x109a7bu); g[edx] = g[eax];
        at(0x109a7du); g[edx] = flags.right(g[edx], 16u, 4, false);
        at(0x109a80u); flags.logic(g[edx], 4);
        at(0x109a82u); fp.st(0) = sub(fp.st(0), fp.st(1));
        write(0x109a84u, 0x5cu, g[edx]);
        write(0x109a88u, 0x74u, g[ecx]);
        sample_fraction(0x109a8cu, 0x109a90u, 0x109a92u, 0x109a98u);
        advance_seed(0x109a9eu, 0x109aa4u);
        at(0x109aa9u); fp.st(1) = mul(fp.st(1), fp.st(0)); fp.pop();
        write(0x109aabu, 0x90u, g[eax]);
        at(0x109ab2u); g[eax] = flags.right(g[eax], 16u, 4, false);
        at(0x109ab5u); flags.logic(g[eax], 4);
        at(0x109ab7u); fp.st(1) = add(fp.st(1), fp.st(0)); fp.pop();
        write(0x109ab9u, 0x5cu, g[eax]);
        sample_fraction(0x109abdu, 0x109ac1u, 0x109ac3u, 0x109ac9u);
    }

    void record_attachment() {
        at(0x10a41cu); g[eax] = local(0x18u);
        push(0x10a420u, g[eax]);
        at(0x10a421u); g[eax] = g[edi];
        write(0x10a423u, 0x1cu, 0u);
        call(0x10a42bu, 0x10a430u, 0xbac30u);
        state.set(ebx, read(0x10a430u, g[esi] + 0x154u, 2), 2);
        at(0x10a437u); flags.logic(g[ebx], 2);
        write(0x10a43au, 0x38u, g[eax]);
        at(0x10a43eu);
        if (flags.sf != flags.of) return;

        g[eax] = read(0x10a440u, local(0x18u));
        at(0x10a444u); g[ebp] = std::int16_t(g[ebx]);
        at(0x10a447u); flags.minus(g[ebp], g[eax], 4);
        at(0x10a449u);
        if (flags.sf != flags.of) {
            g[eax] = read(0x10a44bu, local(0x5cu));
            at(0x10a44fu); g[esi] = local(0x25cu);
            call(0x10a456u, 0x10a45bu, 0xbbe00u);
            g[edx] = read(0x10a45bu, local(0x38u));
            at(0x10a45fu); g[ecx] = g[ebp];
            at(0x10a461u); g[ecx] = flags.product(g[ecx], 0x34u);
            at(0x10a464u); g[ecx] = flags.plus(g[ecx], g[edx], 4);
            at(0x10a466u); g[eax] = local(0x274u);
            call(0x10a46du, 0x10a472u, 0x144090u);
            at(0x10a472u); g[ecx] = local(0x274u);
            push(0x10a479u, g[ecx]);
            at(0x10a47au); g[edx] = local(0xfcu);
            at(0x10a481u); g[eax] = g[esi];
            call(0x10a483u, 0x10a488u, 0x145070u);
            write(0x10a488u, 0x9cu, g[ebx]);
            write(0x10a48fu, 0x94u, g[edi]);
        }
        g[ebp] = read(0x10a496u, local(0x1cu));
    }

    void check_non_player_target() {
        g[edx] = read(0x1099afu, g[esi]);
        at(0x1099b1u); g[edx] = flags.right(g[edx], 13u, 4, false);
        at(0x1099b4u); flags.logic(g[edx] & 1u, 1);
        at(0x1099b7u);
        if (flags.zf) return;

        g[ecx] = read(0x1099b9u, local(0x40u));
        at(0x1099bdu); g[edi] = flags.logic(no_datum, 4);
        at(0x1099c0u); flags.minus(g[ecx], g[edi], 4);
        at(0x1099c2u);
        if (flags.zf) return;
        g[edx] = read(0x1099c4u, 0x4ecbd0u);
        g[edx] = read(0x1099cau, g[edx] + 0x44u);
        at(0x1099cdu); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0x1099d3u); g[ecx] *= 3u;
        at(0x1099d6u); g[ecx] = g[edx] + 4u * g[ecx];
        g[edx] = read(0x1099d9u, g[ecx] + 3u, 1);
        at(0x1099ddu); flags.logic(g[edx], 4);
        at(0x1099dfu);
        if (flags.zf) {
            g[ecx] = read(0x1099e1u, g[ecx] + 8u);
            flags.minus(read(0x1099e4u, g[ecx] + 0x1fcu, 2), g[edi], 2);
            at(0x1099ebu);
            if (!flags.zf) return;
            at(0x1099edu);
        } else {
            at(0x1099efu); flags.minus(g[edx], 1u, 4);
            at(0x1099f2u);
            if (flags.zf) return;
        }
        write(0x1099f4u, 0x40u, g[edi]);
        write(0x1099f8u, 0x44u, state.reg(edi, 2), 2);
    }

    bool use_existing_target() {
        flags.logic(read(0x1098c4u, g[esi], 1) & 1u, 1);
        at(0x1098c7u);
        if (flags.zf) return false;
        flags.minus(read(0x1098c9u, g[ebx]), no_datum, 4);
        at(0x1098ccu);
        if (flags.zf) return false;
        x[0] = scalar(0x1098ceu, g[ebx] + 0x1cu);
        flags.scalar_compare(x[0], scalar(0x1098d3u, 0x46a0e8u), false);
        at(0x1098dau);
        return !(flags.cf || flags.zf);
    }

    bool admit_existing_target() {
        push(0x1098dcu, 1u);
        call(0x1098deu, 0x1098e3u, 0x10b4b0u);
        at(0x1098e3u); flags.logic(g[eax], 1);
        at(0x1098e5u);
        if (flags.zf) return true;
        flags.minus(read(0x1098e7u, local(0x1eb0u), 2), 1u, 2);
        at(0x1098f0u);
        if (!flags.zf) return true;
        at(0x1098f2u); g[edi] = g[ebx];
        call(0x1098f4u, 0x1098f9u, 0x10b3d0u);
        at(0x1098f9u); flags.logic(g[eax], 1);
        at(0x1098fbu);
        return !flags.zf;
    }

    bool use_weapon_target() {
        g[ecx] = read(0x109915u, g[esi]);
        at(0x109917u); g[ecx] = flags.right(g[ecx], 13u, 4, false);
        at(0x10991au); flags.logic(g[ecx] & 1u, 1);
        at(0x10991du);
        if (flags.zf) return false;
        g[ecx] = read(0x10991fu, local(0x60u));
        g[eax] = read(0x109923u, g[ecx] + 0x194u);
        at(0x109929u); flags.minus(g[eax], no_datum, 4);
        at(0x10992cu);
        if (flags.zf) return false;
        state.set(edx, std::int8_t(read(0x10992eu, g[ecx] + 0x177u, 1)), 2);
        write(0x109936u, 0x40u, g[eax]);
        write(0x10993au, 0x44u, state.reg(edx, 2), 2);
        at(0x10993fu);
        return true;
    }

    void find_root_shooter() {
        constexpr std::uint32_t parent_offset = 0x24cu;
        g[ecx] = read(0x1096b4u, g[eax] + parent_offset);
        at(0x1096bau); g[eax] = flags.plus(g[eax], parent_offset, 4);
        at(0x1096bfu); flags.minus(g[ecx], no_datum, 4);
        at(0x1096c2u);
        if (flags.zf) return;
        do {
            g[esi] = read(0x1096c4u, g[eax]);
            at(0x1096c6u); g[eax] = g[esi];
            at(0x1096c8u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
            at(0x1096cdu); g[edx] = g[eax] * 3u;
            g[eax] = read(0x1096d0u, g[edi] + 4u * g[edx] + 8u);
            g[edx] = read(0x1096d4u, g[eax] + 0x12cu);
            g[ebp] = read(0x1096dau, g[eax] + 0x13cu);
            at(0x1096e0u); g[ebx] = g[eax] + 0x1c8u;
            at(0x1096e6u); g[eax] = flags.plus(g[eax], parent_offset, 4);
            flags.minus(read(0x1096ebu, g[eax]), no_datum, 4);
            write(0x1096eeu, 0x14u, g[edx]);
            at(0x1096f2u);
        } while (!flags.zf);
    }

    void check_shooter_context() {
        at(0x1096f4u); flags.minus(g[edx], no_datum, 4);
        at(0x1096f7u);
        if (!flags.zf) {
            g[eax] = read(0x1096f9u, 0x5020c8u);
            g[eax] = read(0x1096feu, g[eax] + 0x44u);
            at(0x109701u); g[edx] = flags.logic(g[edx] & 0xffffu, 4);
            at(0x109707u); g[edx] = flags.product(g[edx], 0x888u);
            flags.minus(read(0x10970du, g[eax] + g[edx] + 0x6feu, 2), 4u, 2);
            at(0x109716u);
            if (flags.zf) write(0x109718u, 0x84u, 0u, 1);
        }
        at(0x109720u); flags.minus(g[ecx], no_datum, 4);
        at(0x109723u);
        if (!flags.zf) write(0x109725u, 0x84u, 0u, 1);
        at(0x10972du); flags.minus(g[ebp], no_datum, 4);
        at(0x109730u);
        if (flags.zf) {
            at(0x10973bu); g[eax] = flags.logic(0u, 4);
        } else {
            g[eax] = read(0x109732u, local(0x1cu));
            at(0x109736u); g[eax] = flags.plus(g[eax], 0x7cu, 4);
            at(0x109739u);
        }
    }

    void transfer_muzzle_direction() {
        flags.minus(read(0x109f8fu, local(0x14u), 2), 0u, 2);
        at(0x109f95u);
        if (flags.zf) {
            g[edx] = read(0x109f97u, local(0x12cu));
            g[eax] = read(0x109f9eu, local(0x130u));
            g[ecx] = read(0x109fa5u, local(0x134u));
            write(0x109facu, 0xe0u, g[edx]);
            write(0x109fb3u, 0xe4u, g[eax]);
            write(0x109fbau, 0xe8u, g[ecx]);
            at(0x109fc1u);
        } else {
            g[edx] = read(0x109fc3u, local(0xe0u));
            g[eax] = read(0x109fcau, local(0xe4u));
            g[ecx] = read(0x109fd1u, local(0xe8u));
            write(0x109fd8u, 0x12cu, g[edx]);
            write(0x109fdfu, 0x130u, g[eax]);
            write(0x109fe6u, 0x134u, g[ecx]);
        }
    }

    void load_extended(std::uint32_t pc, std::uint32_t address) {
        const auto bits = read(pc, address);
        state.fp.push(native_two_bone_solve::x87::load(bits));
        state.fp.status &= ~0x200u;
    }

    template<class Spill>
    void absolute_component(std::uint32_t load, std::uint32_t absolute, std::uint32_t store,
                            std::uint32_t input, std::uint32_t output, Spill spill) {
        load_extended(load, local(input));
        at(absolute);
        state.fp.st(0) = std::fabs(state.fp.st(0));
        state.fp.status &= ~0x200u;
        at(store);
        physics_step_detail::w(state.memory, state.observe, store, local(output), 4,
                               spill(state.fp.st(0), state.fp.status));
        state.fp.pop();
    }

    void select_perpendicular_axis() {
        load_extended(0x10a014u, local(0x38u));
        x[0] = scalar(0x10a018u, local(0x5cu));
        load_extended(0x10a01eu, local(0x18u));
        at(0x10a022u); state.compare_and_pop(state.fp.st(1));
        at(0x10a024u); state.fp.status &= ~0x200u; state.fp.pop();
        at(0x10a026u);
        if (!flags.cf) {
            flags.scalar_compare(x[0], scalar(0x10a028u, local(0x38u)), false);
            at(0x10a02du);
            if (!flags.cf) {
                x[0] = scalar(0x10a02fu, local(0x134u));
                at(0x10a038u); x[1] = x[7];
                x[1] = _mm_sub_ss(x[1], scalar(0x10a03bu, local(0x130u)));
                at(0x10a044u); x[3] = x[7];
                at(0x10a047u);
                return;
            }
        }
        flags.scalar_compare(x[0], scalar(0x10a049u, local(0x18u)), false);
        at(0x10a04eu); x[0] = x[7];
        at(0x10a051u);
        if (flags.cf) {
            x[3] = scalar(0x10a06au, local(0x130u));
            x[0] = _mm_sub_ss(x[0], scalar(0x10a073u, local(0x12cu)));
            at(0x10a07cu); x[1] = x[7];
        } else {
            x[1] = scalar(0x10a053u, local(0x12cu));
            at(0x10a05cu); x[3] = x[7];
            x[3] = _mm_sub_ss(x[3], scalar(0x10a05fu, local(0x134u)));
            at(0x10a068u);
        }
    }

    template<class Spill>
    void normalize_spread_axis(Spill spill) {
        using namespace physics_step_detail;
        auto bits = [](auto value) { return u(_mm_cvtss_f32(value)); };
        auto square_top = [&](std::uint32_t pc, std::uint32_t offset) {
            const auto factor = ext(f(read(pc, local(offset))));
            state.fp.st(0) = mul(state.fp.st(0), factor);
        };
        auto accumulate = [&](std::uint32_t pc) {
            at(pc); state.fp.st(1) = add(state.fp.st(1), state.fp.st(0)); state.fp.pop();
        };
        write(0x10a07fu, 0x138u, bits(x[3]));
        load_extended(0x10a088u, local(0x138u));
        square_top(0x10a08fu, 0x138u);
        write(0x10a096u, 0x140u, bits(x[1]));
        load_extended(0x10a09fu, local(0x140u));
        write(0x10a0a6u, 0x13cu, bits(x[0]));
        square_top(0x10a0afu, 0x140u);
        accumulate(0x10a0b6u);
        load_extended(0x10a0b8u, local(0x13cu));
        square_top(0x10a0bfu, 0x13cu);
        accumulate(0x10a0c6u);
        at(0x10a0c8u); state.fp.st(0) = physics_solver_detail::root(state.fp.st(0));
        at(0x10a0cau); w(state.memory, state.observe, 0x10a0cau, local(0x18u), 4,
                         spill(state.fp.st(0), state.fp.status));
        at(0x10a0ceu); state.fp.st(0) = std::fabs(state.fp.st(0)); state.fp.status &= ~0x200u;
        load_extended(0x10a0d0u, 0x46a0ecu);
        at(0x10a0d6u); state.compare_and_pop(state.fp.st(1));
        at(0x10a0d8u); state.fp.status &= ~0x200u; state.fp.pop();
        at(0x10a0dau);
        if (!(flags.cf || flags.zf)) return;
        x[2] = scalar(0x10a0dcu, 0x46a0d0u);
        x[2] = _mm_div_ss(x[2], scalar(0x10a0e4u, local(0x18u)));
        at(0x10a0eau); x[4] = x[2];
        at(0x10a0edu); x[4] = _mm_mul_ss(x[4], x[3]);
        at(0x10a0f1u); x[0] = _mm_mul_ss(x[0], x[2]);
        at(0x10a0f5u); x[1] = _mm_mul_ss(x[1], x[2]);
        write(0x10a0f9u, 0x138u, bits(x[4]));
        write(0x10a102u, 0x13cu, bits(x[0]));
        write(0x10a10bu, 0x140u, bits(x[1]));
    }

    bool unequal_to_zero(__m128 value, std::uint32_t compare, std::uint32_t save,
                         std::uint32_t test, std::uint32_t branch) {
        at(compare); flags.scalar_compare(value, x[7], true);
        at(save); state.set(eax, flags.bits() | 2u, 1, 8);
        at(test); flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(branch);
        return !flags.pf;
    }

    bool advance_barrel_sequence() {
        state.set(ecx, read(0x109e6du, g[ebp] + 0x2eu, 2), 2);
        at(0x109e71u); g[eax] = flags.logic(0u, 4);
        state.set(eax, read(0x109e73u, g[ebx] + 0xeu, 2), 2);
        at(0x109e77u); flags.minus(g[eax], g[ecx], 2);
        at(0x109e7au); g[edx] = g[eax] + 1u;
        at(0x109e7du);
        physics_step_detail::w(state.memory, state.observe, 0x109e7du,
                               g[ebx] + 0xeu, 2, state.reg(edx, 2));
        at(0x109e81u);
        return flags.sf == flags.of;
    }

    void blend_spread_bounds() {
        using physics_step_detail::u;
        using native_world_leaves_detail::ordered_add_ss;
        x[0] = scalar(0x109ea1u, g[ebp] + 0x5cu);
        x[5] = scalar(0x109ea6u, g[ebx] + 0x1cu);
        if (unequal_to_zero(x[0], 0x109eabu, 0x109eaeu, 0x109eafu, 0x109eb2u)) {
            x[0] = scalar(0x109eb4u, g[ebp] + 0x74u);
            at(0x109eb9u);
        } else {
            x[0] = scalar(0x109ebbu, g[ebp] + 0x5cu);
        }
        x[1] = scalar(0x109ec0u, g[ebp] + 0x60u);
        if (unequal_to_zero(x[1], 0x109ec5u, 0x109ec8u, 0x109ec9u, 0x109eccu)) {
            x[4] = scalar(0x109eceu, g[ebp] + 0x78u);
            at(0x109ed3u);
        } else {
            x[4] = scalar(0x109ed5u, g[ebp] + 0x60u);
        }

        x[3] = scalar(0x109edau, local(0x58u));
        x[2] = scalar(0x109ee0u, 0x46a0d0u);
        x[1] = scalar(0x109ee8u, g[ebp] + 0x74u);
        at(0x109eedu); x[0] = _mm_mul_ss(x[0], x[3]);
        at(0x109ef1u); x[2] = _mm_sub_ss(x[2], x[3]);
        at(0x109ef5u); x[1] = _mm_mul_ss(x[1], x[2]);
        at(0x109ef9u); x[1] = ordered_add_ss(x[1], x[0]);
        x[0] = scalar(0x109efdu, g[ebp] + 0x78u);
        at(0x109f02u); x[0] = _mm_mul_ss(x[0], x[2]);
        at(0x109f06u); x[4] = _mm_mul_ss(x[4], x[3]);
        at(0x109f0au); x[0] = ordered_add_ss(x[0], x[4]);
        at(0x109f0eu); x[0] = _mm_sub_ss(x[0], x[1]);
        at(0x109f12u); x[0] = _mm_mul_ss(x[0], x[5]);
        at(0x109f16u); x[0] = ordered_add_ss(x[0], x[1]);
        write(0x109f1au, 0x54u, u(_mm_cvtss_f32(x[0])));
        at(0x109f20u);
    }

    void average_muzzles() {
        using physics_step_detail::si;
        using physics_step_detail::u;
        using native_world_leaves_detail::ordered_add_ss;
        auto bits = [](auto value) { return u(_mm_cvtss_f32(value)); };
        at(0x1093e7u); flags.logic(g[ebp], 2);
        g[edx] = read(0x1093eau, 0x474ce8u);
        g[eax] = read(0x1093f0u, g[edx]);
        g[ecx] = read(0x1093f2u, g[edx] + 4u);
        g[edx] = read(0x1093f5u, g[edx] + 8u);
        write(0x1093f8u, 0x78u, g[eax]);
        x[3] = scalar(0x1093fcu, local(0x78u));
        write(0x109402u, 0x7cu, g[ecx]);
        x[2] = scalar(0x109406u, local(0x7cu));
        write(0x10940cu, 0x80u, g[edx]);
        x[1] = scalar(0x109413u, local(0x80u));
        at(0x10941cu);
        if (!flags.zf && flags.sf == flags.of) {
            at(0x10941eu); g[eax] = local(0x310u);
            at(0x109425u); g[ecx] = state.reg(ebp, 2);
            at(0x109428u);
            do {
                x[0] = scalar(0x109430u, g[eax] - 8u);
                at(0x109435u); x[0] = ordered_add_ss(x[0], x[3]);
                at(0x109439u); x[3] = x[0];
                x[0] = scalar(0x10943cu, g[eax] - 4u);
                at(0x109441u); x[0] = ordered_add_ss(x[0], x[2]);
                at(0x109445u); x[2] = x[0];
                x[0] = scalar(0x109448u, g[eax]);
                at(0x10944cu); g[eax] = flags.plus(g[eax], 0x70u, 4);
                at(0x10944fu); g[ecx] = flags.increment(g[ecx], 4, true);
                at(0x109450u); x[0] = ordered_add_ss(x[0], x[1]);
                at(0x109454u); x[1] = x[0];
                at(0x109457u);
            } while (!flags.zf);
        }
        x[0] = scalar(0x109459u, 0x46a0d0u);
        at(0x109461u); g[eax] = std::int16_t(g[ebp]);
        at(0x109464u); x[4] = _mm_cvtsi32_ss(x[4], si(g[eax]));
        at(0x109468u); x[0] = _mm_div_ss(x[0], x[4]);
        at(0x10946cu); x[3] = _mm_mul_ss(x[3], x[0]);
        at(0x109470u); x[2] = _mm_mul_ss(x[2], x[0]);
        at(0x109474u); x[1] = _mm_mul_ss(x[1], x[0]);
        write(0x109478u, 0x78u, bits(x[3]));
        write(0x10947eu, 0x7cu, bits(x[2]));
        write(0x109484u, 0x80u, bits(x[1]));
    }

    void bind_weapon_and_barrel() {
        g[ecx] = read(0x10922au, 0x4ecbd0u);
        g[edx] = read(0x109230u, g[ecx] + 0x44u);
        push(0x109233u, g[ebx]);
        push(0x109234u, g[ebp]);
        const auto barrel_index = std::int16_t(read(0x109235u, local(0x1ea8u), 2));
        g[ebp] = barrel_index;
        at(0x10923du); g[ecx] = g[ebp];
        at(0x10923fu); g[ecx] = flags.product(g[ecx], 0x34u);
        push(0x109242u, g[esi]);
        g[esi] = read(0x109243u, local(0x1ea8u));
        at(0x10924au); g[eax] = g[esi];
        at(0x10924cu); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        push(0x109251u, g[edi]);
        at(0x109252u); g[eax] *= 3u;
        const auto weapon = read(0x109255u, g[edx] + 4u * g[eax] + 8u);
        g[eax] = weapon;
        at(0x109259u); g[edx] = weapon + g[ecx] + 0x1a4u;
        g[ecx] = read(0x109260u, weapon);
        at(0x109262u); g[edi] = g[ebp];
        at(0x109264u); g[edi] = flags.product(g[edi], 0xecu);
        at(0x10926au); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        write(0x109270u, 0x34u, g[edx]);
        g[edx] = read(0x109274u, 0x4f0414u);
        at(0x10927au); g[ecx] = flags.shift(g[ecx], 4u, 4);
        g[ebx] = read(0x10927du, g[ecx] + g[edx] + 8u);
        g[edx] = read(0x109281u, g[ebx] + 0x2d4u);
        state.set(ecx, read(0x109287u, weapon + 0x12cu, 1), 1);
        at(0x10928du); g[edi] = flags.plus(g[edi], g[edx], 4);
        at(0x10928fu); flags.logic(g[ecx] & 1u, 1);
        write(0x109292u, 0x60u, weapon);
        write(0x109296u, 0xd8u, g[ebp]);
        write(0x10929du, 0xccu, g[ebx]);
        write(0x1092a4u, 0x1cu, g[edi]);
        write(0x1092a8u, 0x3cu, no_datum);
        at(0x1092b0u);
        if (!flags.zf) {
            g[eax] = read(0x1092b2u, weapon + 0x154u);
            write(0x1092b8u, 0x3cu, g[eax]);
        }
    }

    void bind_owner_and_damage_scale() {
        using physics_step_detail::f;
        using physics_step_detail::u;
        at(0x1092bcu); g[eax] = g[esi];
        call(0x1092beu, 0x1092c3u, 0x107080u);
        write(0x1092c3u, 0x18u, g[eax]);
        at(0x1092c7u); g[eax] = flags.logic(no_datum, 4);
        push(0x1092cau, g[esi]);
        write(0x1092cbu, 0x94u, g[esi]);
        write(0x1092d2u, 0xa8u, g[eax]);
        write(0x1092d9u, 0x29u, 1u, 1);
        write(0x1092deu, 0x17u, 0u, 1);
        write(0x1092e3u, 0x15u, 0u, 1);
        write(0x1092e8u, 0x9cu, g[eax]);
        call(0x1092efu, 0x1092f4u, 0x106760u);
        write(0x1092f4u, 0x12u, state.reg(eax, 1), 1);
        g[eax] = read(0x1092f8u, local(0x3cu));
        call(0x1092fcu, 0x109301u, 0xd39d0u);
        g[edx] = read(0x109301u, g[ebx] + 0x12cu);
        at(0x109307u); g[ecx] = flags.logic(0u, 4);
        at(0x109309u); g[eax] = flags.logic(no_datum, 4);
        at(0x10930cu); g[edx] = flags.right(g[edx], 27u, 4, false);
        at(0x10930fu); flags.logic(g[edx] & 1u, 1);
        write(0x109312u, 0x58u, u(_mm_cvtss_f32(x[0])));
        at(0x109318u); x[0] = _mm_setzero_ps();
        write(0x10931bu, 0xfcu, g[ecx]);
        write(0x109322u, 0x94u, g[eax]);
        write(0x109329u, 0x9cu, g[eax]);
        write(0x109330u, 0xf8u, u(_mm_cvtss_f32(x[0])));
        write(0x109339u, 0x100u, g[ecx]);
        at(0x109340u);
        if (!flags.zf) {
            const auto alternate = read(0x109342u, local(0x12u), 1);
            state.set(eax, alternate, 1);
            at(0x109346u); flags.logic(alternate, 1);
            at(0x109348u);
            if (alternate) x[0] = _mm_set_ss(f(read(0x10934au, 0x46a0d0u)));
            write(0x109352u, 0x58u, u(_mm_cvtss_f32(x[0])));
        }
    }

    void set_simulation_flags() {
        g[eax] = read(0x109358u, 0x4f3218u);
        g[eax] = std::int8_t(read(0x10935du, g[eax] + 0xcu, 1));
        at(0x109361u); flags.minus(g[eax], 4u, 4);
        at(0x109364u);
        if (flags.sf != flags.of) return;
        at(0x109366u); flags.minus(g[eax], 5u, 4);
        at(0x109369u);
        if (!flags.zf && flags.sf == flags.of) return;

        g[ecx] = std::int16_t(read(0x10936bu, g[edi] + 0x34u, 2));
        at(0x10936fu); g[ecx] = flags.increment(g[ecx], 4, true);
        at(0x109370u);
        if (flags.zf) return;
        at(0x109372u); g[ecx] = flags.increment(g[ecx], 4, true);
        write(0x109373u, 0x11u, 1u, 1);
        at(0x109378u);
        if (flags.zf) return;
        at(0x10937au); state.set(ecx, flags.logic(0u, 1), 1);
        at(0x10937cu); flags.minus(g[eax], 4u, 4);
        write(0x10937fu, 0x13u, 1u, 1);
        at(0x109384u);
        if (flags.zf) {
            at(0x109386u); state.set(ecx, 1u, 1);
        }
        at(0x109388u); flags.logic(g[ecx] & 0xffu, 1);
        write(0x10938au, 0x25u, flags.zf, 1);
    }
};

} // namespace halo2::native_tu15_projectile_launch_frame
