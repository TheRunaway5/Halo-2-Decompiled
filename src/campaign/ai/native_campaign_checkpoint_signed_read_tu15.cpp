#include "halo2/native_campaign_checkpoint_signed_read_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_live_support_leaves.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word profile_table = 0x52d4a4u;
constexpr Word profile_ready = 0x56afecu;
constexpr Word fallback_ready = 0x56afefu;
constexpr Word fallback_count = 0x56b000u;
constexpr Word fallback_selectors = 0x56b004u;
constexpr Word fallback_row_bytes = 0x44u;
constexpr Word directory_bytes = 0x40u;
constexpr Word path_bytes = 0x100u;
constexpr Word auxiliary_filename = 0x4632f4u;

Word multiply_signed(Frame &s, Word value, Word multiplier) {
    const auto product = std::int64_t(std::bit_cast<std::int32_t>(value)) * multiplier;
    const Word low = Word(product);
    s.flags.cf = s.flags.of = product != std::bit_cast<std::int32_t>(low);
    return low;
}

void copy_directory(Frame &s, Word site) {
    auto &count = s.gp[1];
    auto &source = s.gp[6];
    auto &destination = s.gp[7];
    const Word stride = (s.other_flags & 0x400u) ? 0u - 4u : 4u;
    while (count) {
        const auto value = s.read(site, source);
        const auto advance = [&] {
            --count;
            source += stride;
            destination += stride;
        };
        if (s.observe) {
            w(s.memory, [&](const auto &store) { advance(); s.observe(store); }, site, destination, 4u, value);
        } else {
            w(s.memory, {}, site, destination, 4u, value);
            advance();
        }
    }
}

bool lookup_title_directory(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x21d220u);
    ecx = edx;
    s.at(0x21d222u);
    ecx = s.flags.right(ecx, 21u, 4u, false);
    s.at(0x21d225u);
    s.flags.logic(ecx & 1u, 1u);
    s.at(0x21d228u);
    if (!s.flags.zf)
        return false;

    s.at(0x21d22eu);
    ecx = edx;
    s.at(0x21d230u);
    edx = s.flags.right(edx, 4u, 4u, true);
    s.at(0x21d233u);
    edx = s.flags.logic(edx & 15u, 4u);
    s.at(0x21d236u);
    edx = multiply_signed(s, edx, 0x40004u);
    s.at(0x21d23cu);
    ecx = s.flags.right(ecx, 8u, 4u, true);
    s.at(0x21d23fu);
    ecx = s.flags.logic(ecx & 0x1fffu, 4u);
    s.at(0x21d245u);
    s.flags.logic(ecx, 4u);
    s.at(0x21d247u);
    edx += esi + 0xbef8u;
    esi = s.read(0x21d24eu, edx);
    s.at(0x21d250u); // The masked row index is nonnegative.
    s.at(0x21d256u);
    esi = s.flags.increment(esi, 4u, true);
    s.at(0x21d257u);
    s.flags.minus(ecx, esi, 4u);
    s.at(0x21d259u);
    if (!s.flags.zf && s.flags.sf == s.flags.of) {
        s.at(0x21d25bu);
        s.flags.minus(esi, ecx, 4u);
        s.at(0x21d25du);
        return false;
    }

    s.at(0x21d25fu);
    ecx = s.flags.shift(ecx, 6u, 4u);
    s.at(0x21d262u);
    esi = ecx + edx + 4u;
    s.at(0x21d266u);
    ecx = directory_bytes / 4u;
    copy_directory(s, 0x21d26bu);
    return true;
}

bool lookup_fallback_directory(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.set(1, s.read(0x21d272u, fallback_ready, 1u), 1u);
    s.at(0x21d278u);
    s.flags.logic(ecx & 255u, 1u);
    s.at(0x21d27au);
    if (s.flags.zf)
        return false;

    s.push_word(0x21d27cu, ebp);
    ebp = s.read(0x21d27du, fallback_count);
    s.at(0x21d283u);
    esi = s.flags.logic(0u, 4u);
    s.at(0x21d285u);
    s.flags.logic(ebp, 4u);
    s.at(0x21d287u);
    if (!s.flags.zf && !s.flags.sf) {
        s.push_word(0x21d289u, ebx);
        s.at(0x21d28au);
        ebx = fallback_selectors;
        s.at(0x21d28fu);
        do {
            ecx = s.read(0x21d290u, ebx);
            s.at(0x21d292u);
            s.flags.minus(ecx, 0xffffffffu, 4u);
            s.at(0x21d295u);
            if (!s.flags.zf) {
                s.at(0x21d297u);
                s.flags.minus(ecx, edx, 4u);
                s.at(0x21d299u);
                if (s.flags.zf) {
                    s.at(0x21d2a8u);
                    esi = multiply_signed(s, esi, fallback_row_bytes);
                    s.at(0x21d2abu);
                    esi = s.flags.plus(esi, fallback_selectors + 4u, 4u);
                    s.at(0x21d2b1u);
                    ecx = directory_bytes / 4u;
                    copy_directory(s, 0x21d2b6u);
                    s.at(0x21d2b8u);
                    s.set(0, 1u, 1u);
                    ebx = s.pop_word(0x21d2bau);
                    ebp = s.pop_word(0x21d2bbu);
                    return false;
                }
            }
            s.at(0x21d29bu);
            esi = s.flags.increment(esi, 4u, false);
            s.at(0x21d29cu);
            ebx = s.flags.plus(ebx, fallback_row_bytes, 4u);
            s.at(0x21d29fu);
            s.flags.minus(esi, ebp, 4u);
            s.at(0x21d2a1u);
        } while (s.flags.sf != s.flags.of);
        ebx = s.pop_word(0x21d2a3u);
        ebp = s.pop_word(0x21d2a4u);
        return true;
    }
    ebp = s.pop_word(0x21d2bbu);
    return false;
}

void lookup_directory(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0x21d210u, esi);
    esi = s.read(0x21d211u, profile_table);
    s.push_word(0x21d217u, edi);
    s.at(0x21d218u);
    edi = eax;
    s.at(0x21d21au);
    s.set(0, s.flags.logic(0u, 1u), 1u);
    s.at(0x21d21cu);
    s.flags.logic(esi, 4u);
    s.at(0x21d21eu);
    if (s.flags.zf) {
        if (lookup_fallback_directory(s)) {
            edi = s.pop_word(0x21d2a5u);
            esi = s.pop_word(0x21d2a6u);
            s.finish(0x21d2a7u, 0x21cb05u);
            return;
        }
    } else if (lookup_title_directory(s)) {
        edi = s.pop_word(0x21d26du);
        s.at(0x21d26eu);
        s.set(0, 1u, 1u);
        esi = s.pop_word(0x21d270u);
        s.finish(0x21d271u, 0x21cb05u);
        return;
    }
    edi = s.pop_word(0x21d2bcu);
    esi = s.pop_word(0x21d2bdu);
    s.finish(0x21d2beu, 0x21cb05u);
}

void copy_path(Frame &s) {
    struct Io {
        Frame &frame;
        Word rd(Word site, Word address, unsigned width) { return frame.read(site, address, width); }
        void st(Word site, Word address, unsigned width, std::uint64_t value) {
            frame.at(site);
            w(frame.memory, frame.observe, site, address, width, value);
        }
    } io{s};
    native_tu15_leaves::Machine<decltype(s.flags)> machine{s.gp, {}, s.flags};
    try {
        native_tu15_leaves::kernel_32a4e0(io, machine);
    } catch (...) {
        machine.materialize_fault_flags();
        s.gp = machine.gp;
        s.flags = machine.flags;
        throw;
    }
    s.gp = machine.gp;
    s.flags = machine.flags;
}

void find_profile_path(Frame &s, Word return_pc) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x21cac0u);
    esp = s.flags.minus(esp, directory_bytes, 4u);
    s.at(0x21cac3u);
    eax = edi;
    s.push_word(0x21cac5u, ebx);
    s.at(0x21cac6u);
    eax = s.flags.right(eax, 21u, 4u, false);
    s.at(0x21cac9u);
    ebx = s.flags.logic(0u, 4u);
    s.at(0x21cacbu);
    s.flags.logic(eax & 1u, 1u);
    s.at(0x21cacdu);
    if (s.flags.zf) {
        s.flags.minus(s.read(0x21cacfu, profile_ready, 1u), ebx, 1u);
        s.at(0x21cad5u);
        w(s.memory, s.observe, 0x21cad5u, esp + 4u, 1u, ebx);
        s.at(0x21cad9u);
        w(s.memory, s.observe, 0x21cad9u, esp + 0x18u, 2u, ebx);
        s.at(0x21cadeu);
        if (s.flags.zf) {
            s.flags.minus(s.read(0x21cae0u, profile_ready, 1u), ebx, 1u);
            s.at(0x21cae6u);
            while (s.flags.zf) {
                s.call(0x21cae8u, 0x2dbf74u, 0x21caedu);
                s.call(0x21caedu, 0x128870u, 0x21caf2u);
                s.flags.minus(s.read(0x21caf2u, profile_ready, 1u), ebx, 1u);
                s.at(0x21caf8u);
            }
        }
        s.at(0x21cafau);
        eax = esp + 4u;
        s.at(0x21cafeu);
        edx = edi;
        s.push_word(0x21cb00u, 0x21cb05u);
        lookup_directory(s);
        s.at(0x21cb05u);
        s.flags.logic(eax & 255u, 1u);
        s.at(0x21cb07u);
        if (!s.flags.zf) {
            s.push_word(0x21cb09u, path_bytes);
            s.at(0x21cb0eu);
            ecx = esp + 8u;
            s.push_word(0x21cb12u, ecx);
            s.push_word(0x21cb13u, esi);
            s.push_word(0x21cb14u, 0x21cb19u);
            copy_path(s);
            s.at(0x21cb19u);
            esp = s.flags.plus(esp, 12u, 4u);
            s.at(0x21cb1cu);
            w(s.memory, s.observe, 0x21cb1cu, esi + 0xffu, 1u, ebx);
            s.at(0x21cb22u);
            s.set(0, 1u, 1u);
            ebx = s.pop_word(0x21cb24u);
            s.at(0x21cb25u);
            esp = s.flags.plus(esp, directory_bytes, 4u);
            s.finish(0x21cb28u, return_pc);
            return;
        }
    }
    s.at(0x21cb29u);
    s.set(0, ebx, 1u);
    ebx = s.pop_word(0x21cb2bu);
    s.at(0x21cb2cu);
    esp = s.flags.plus(esp, directory_bytes, 4u);
    s.finish(0x21cb2fu, return_pc);
}

void append_filename(Frame &s, Word return_pc) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    constexpr Word read_sites[]{0x125204u, 0x12520bu, 0x125212u, 0x125219u};
    s.at(0x125200u);
    ecx = esi;
    s.at(0x125202u);
    eax = s.flags.logic(0u, 4u);
    bool terminated = false;
    while (eax < path_bytes && !terminated) {
        for (Word lane = 0; lane < 4u; ++lane) {
            const auto site = read_sites[lane];
            s.set(2, s.read(site, ecx, 1u), 1u);
            s.at(site + 2u);
            ecx = s.flags.increment(ecx, 4u, false);
            s.at(site + 3u);
            s.flags.logic(edx & 255u, 1u);
            s.at(site + 5u);
            if (s.flags.zf) {
                eax += lane;
                terminated = true;
                break;
            }
        }
        if (!terminated) {
            s.at(0x125220u);
            eax = s.flags.plus(eax, 4u, 4u);
            s.at(0x125223u);
            s.flags.minus(eax, path_bytes, 4u);
            s.at(0x125228u);
        }
    }
    edx = s.read(0x125237u, esp + 4u);
    s.at(0x12523bu);
    ecx = path_bytes;
    s.at(0x125240u);
    ecx = s.flags.minus(ecx, eax, 4u);
    s.push_word(0x125242u, ecx);
    s.push_word(0x125243u, edx);
    s.at(0x125244u);
    eax = s.flags.plus(eax, esi, 4u);
    s.push_word(0x125246u, eax);
    s.push_word(0x125247u, 0x12524cu);
    copy_path(s);
    s.at(0x12524cu);
    esp = s.flags.plus(esp, 12u, 4u);
    s.at(0x12524fu);
    w(s.memory, s.observe, 0x12524fu, esi + 0xffu, 1u, 0u);
    s.at(0x125256u);
    eax = esi;
    s.finish(0x125258u, return_pc, 4u);
}

// The two original controllers have the same instruction layout, shifted
// by 0x70. Their queue targets and incoming caller admission are distinct.
void begin_signed_transfer(Frame &s, Word offset, Word queue_target, Word return_pc) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x21dec0u + offset);
    esp = s.flags.minus(esp, path_bytes, 4u);
    s.push_word(0x21dec6u + offset, ebx);
    s.push_word(0x21dec7u + offset, esi);
    s.at(0x21dec8u + offset);
    ebx = s.flags.logic(0u, 4u);
    s.at(0x21decau + offset);
    esi = esp + 8u;
    s.at(0x21deceu + offset);
    w(s.memory, s.observe, 0x21deceu + offset, esp + 8u, 1u, ebx);
    s.push_word(0x21ded2u + offset, 0x21ded7u + offset);
    find_profile_path(s, 0x21ded7u + offset);
    s.at(0x21ded7u + offset);
    s.flags.logic(eax & 255u, 1u);
    s.at(0x21ded9u + offset);
    if (!s.flags.zf) {
        s.push_word(0x21dedbu + offset, auxiliary_filename);
        s.push_word(0x21dee0u + offset, 0x21dee5u + offset);
        append_filename(s, 0x21dee5u + offset);
        eax = s.read(0x21dee5u + offset, esp + 0x118u);
        ecx = s.read(0x21deecu + offset, esp + 0x114u);
        edx = s.read(0x21def3u + offset, esp + 0x110u);
        esi = s.read(0x21defau + offset, esp + 0x11cu);
        s.push_word(0x21df01u + offset, ebx);
        s.push_word(0x21df02u + offset, eax);
        eax = s.read(0x21df03u + offset, esp + 0x114u);
        s.push_word(0x21df0au + offset, ecx);
        s.push_word(0x21df0bu + offset, edx);
        s.push_word(0x21df0cu + offset, eax);
        s.at(0x21df0du + offset);
        eax = esp + 0x1cu;
        s.call(0x21df11u + offset, queue_target, 0x21df16u + offset, 20u);
        esi = s.pop_word(0x21df16u + offset);
        ebx = s.pop_word(0x21df17u + offset);
        s.at(0x21df18u + offset);
        esp = s.flags.plus(esp, path_bytes, 4u);
        s.finish(0x21df1eu + offset, return_pc, 20u);
        return;
    }
    esi = s.pop_word(0x21df21u + offset);
    s.at(0x21df22u + offset);
    s.set(0, ebx, 1u);
    ebx = s.pop_word(0x21df24u + offset);
    s.at(0x21df25u + offset);
    esp = s.flags.plus(esp, path_bytes, 4u);
    s.finish(0x21df2bu + offset, return_pc, 20u);
}

void run(Word caller, Word offset, Word queue_target, SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        begin_signed_transfer(frame, offset, queue_target, caller);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace

void native_campaign_checkpoint_signed_read_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    const auto caller = r(memory, abi.gp[4], 4u);
    if (caller != 0x1272c1u && caller != 0x127325u && caller != 0x126e83u)
        throw std::runtime_error("Checkpoint signed read requires an original durable read caller");
    run(caller, 0u, 0x2b7780u, memory, abi, fp, services, observe);
}

void native_campaign_checkpoint_signed_write_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    const auto caller = r(memory, abi.gp[4], 4u);
    if (caller != 0x126e04u && caller != 0x12737cu)
        throw std::runtime_error("Checkpoint signed write requires an original durable publication caller");
    run(caller, 0x70u, 0x2b7bd0u, memory, abi, fp, services, observe);
}

} // namespace halo2
