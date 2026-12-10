#include "halo2/native_campaign_save_player_heal_tu15.hpp"

#include "halo2/native_tu15_data_array_iteration.hpp"
#include "halo2/raw_datum_pool.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word players = 0x4f54f4u;
constexpr Word objects = 0x4ecbd0u;
constexpr Word minimum_health = 0x46a0d0u;
constexpr Word no_datum = 0xffffffffu;
constexpr Word heal_return = 0x22cb3du;

__m128 scalar(Word bits) {
    return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
}

void heal(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    auto &flags = frame.flags;
    frame.xmm[0] = scalar(frame.read(0x22ccd0u, minimum_health));
    frame.push_word(0x22ccd8u, ebx);
    ebx = frame.read(0x22ccd9u, objects);
    frame.push_word(0x22ccdfu, ebp);
    frame.push_word(0x22cce0u, esi);
    frame.push_word(0x22cce1u, edi);
    frame.at(0x22cce2u);
    ebp = flags.logic(no_datum, 4u);
    for (;;) {
        frame.at(0x22cce5u);
        eax = ebp + 1u;
        frame.at(0x22cce8u);
        flags.logic(eax, 4u);
        frame.at(0x22cceau);
        if (flags.sf)
            break;
        ecx = frame.read(0x22ccecu, players);
        esi = frame.read(0x22ccf2u, ecx + 0x38u);
        frame.at(0x22ccf5u);
        flags.minus(eax, esi, 4u);
        frame.at(0x22ccf7u);
        if (flags.sf == flags.of)
            break;
        edx = frame.read(0x22ccf9u, ecx + 0x48u);
        frame.at(0x22ccfcu);
        for (;;) {
            frame.at(0x22cd00u);
            ecx = eax;
            frame.at(0x22cd02u);
            ecx = flags.logic(ecx & 31u, 4u);
            frame.at(0x22cd05u);
            edi = 1u;
            frame.at(0x22cd0au);
            edi = flags.shift(edi, ecx, 4u);
            frame.at(0x22cd0cu);
            ecx = eax;
            frame.at(0x22cd0eu);
            ecx = flags.right(ecx, 5u, 4u, true);
            flags.logic(frame.read(0x22cd11u, edx + ecx * 4u) & edi, 4u);
            frame.at(0x22cd14u);
            if (!flags.zf)
                break;
            frame.at(0x22cd16u);
            eax = flags.increment(eax, 4u, false);
            frame.at(0x22cd17u);
            flags.minus(eax, esi, 4u);
            frame.at(0x22cd19u);
            if (flags.sf == flags.of)
                break;
        }
        if (std::bit_cast<std::int32_t>(eax) >= std::bit_cast<std::int32_t>(esi))
            break;
        frame.at(0x22cd20u);
        flags.minus(eax, no_datum, 4u);
        frame.at(0x22cd23u);
        if (flags.zf)
            break;
        edx = frame.read(0x22cd25u, players);
        ecx = frame.read(0x22cd2bu, edx + 0x24u);
        esi = frame.read(0x22cd2eu, edx + 0x44u);
        frame.at(0x22cd31u);
        ecx = flags.product(ecx, eax);
        frame.at(0x22cd34u);
        ecx = flags.plus(ecx, esi, 4u);
        frame.at(0x22cd36u);
        ebp = eax;
        frame.at(0x22cd38u);
        if (!ecx)
            break;
        esi = frame.read(0x22cd3au, ecx + 0x2cu);
        frame.at(0x22cd3du);
        flags.minus(esi, no_datum, 4u);
        frame.at(0x22cd40u);
        if (flags.zf)
            continue;

        // Original inlined object lookup. Restore the full-salt selection
        // and exact masked shift in the returned raw frame.
        eax = frame.read(0x22cd42u, ebx + 0x38u);
        frame.at(0x22cd45u);
        edx = esi;
        frame.at(0x22cd47u);
        edx = flags.logic(edx & 0xffffu, 4u);
        frame.at(0x22cd4du);
        edi = flags.logic(0u, 4u);
        frame.at(0x22cd4fu);
        flags.minus(edx, eax, 4u);
        frame.at(0x22cd51u);
        if (flags.sf != flags.of) {
            ecx = frame.read(0x22cd53u, ebx + 0x24u);
            frame.at(0x22cd56u);
            ecx = flags.product(ecx, edx);
            ecx = flags.plus(ecx, frame.read(0x22cd59u, ebx + 0x44u), 4u);
            frame.set(2, frame.read(0x22cd5cu, ecx, 2u), 2u);
            frame.at(0x22cd5fu);
            flags.logic(frame.reg(2, 2u), 2u);
            frame.at(0x22cd62u);
            if (!flags.zf) {
                frame.at(0x22cd64u);
                edx = std::bit_cast<std::int16_t>(std::uint16_t(edx));
                frame.at(0x22cd67u);
                esi = flags.right(esi, 16u, 4u, true);
                frame.at(0x22cd6au);
                flags.minus(edx, esi, 4u);
                frame.at(0x22cd6cu);
                if (flags.zf) {
                    frame.at(0x22cd6eu);
                    edi = ecx;
                }
            }
        }
        frame.at(0x22cd70u);
        flags.logic(edi, 4u);
        frame.at(0x22cd72u);
        if (!edi)
            continue;
        frame.set(1, frame.read(0x22cd78u, edi + 3u, 1u), 1u);
        frame.at(0x22cd7bu);
        eax = 1u;
        frame.at(0x22cd80u);
        eax = flags.shift(eax, frame.reg(1, 1u), 4u);
        frame.at(0x22cd82u);
        flags.logic(eax & 3u, 1u);
        frame.at(0x22cd84u);
        if (flags.zf)
            continue;
        edi = frame.read(0x22cd8au, edi + 8u);
        frame.at(0x22cd8du);
        flags.logic(edi, 4u);
        frame.at(0x22cd8fu);
        if (!edi)
            continue;
        flags.scalar_compare(frame.xmm[0], scalar(frame.read(0x22cd95u, edi + 0xecu)), false);
        frame.at(0x22cd9cu);
        if (flags.cf || flags.zf)
            continue;
        frame.store(0x22cda2u, edi + 0xecu, std::bit_cast<std::array<Word, 4>>(frame.xmm[0])[0]);
        frame.at(0x22cdaau);
        w(frame.memory, frame.observe, 0x22cdaau, edi + 0x106u, 2u, 0u);
        frame.at(0x22cdb3u);
    }
    edi = frame.pop_word(0x22cd1bu);
    esi = frame.pop_word(0x22cd1cu);
    ebp = frame.pop_word(0x22cd1du);
    ebx = frame.pop_word(0x22cd1eu);
    frame.finish(0x22cd1fu, heal_return);
}

} // namespace

void native_campaign_save_player_heal_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        heal(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

void native_campaign_heal_players_for_save_tu15(SourcePhysicsContactMemory &memory,
    NativeTu15PhysicsFrameFp &fp, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls({fp.control_word, fp.mxcsr});
    const auto healthy = r(memory, minimum_health);
    const auto object_pool = r(memory, objects);
    std::array<std::byte, 4> lookup_bytes{};
    const SourceRawDatumPoolServices lookup{.read = [&](auto address, auto count) {
        const auto bytes = std::span(lookup_bytes).first(count);
        memory.read(address, bytes);
        return std::span<const std::byte>(bytes);
    }};
    physics_contact_runtime_detail::Flags comparison{};
    Word index = no_datum;
    for (;;) {
        const auto pool = r(memory, players);
        index = native_tu15_data_array_next(memory, pool, std::bit_cast<std::int32_t>(index + 1u));
        if (index == no_datum)
            break;
        const auto stride = r(memory, pool + 0x24u);
        const auto row = r(memory, pool + 0x44u) + stride * index;
        if (!row)
            break;
        const auto header = source_raw_datum_lookup(object_pool, r(memory, row + 0x2cu), lookup);
        if (!header || ((1u << (r(memory, header + 3u, 1u) & 31u)) & 3u) == 0)
            continue;
        const auto body = r(memory, header + 8u);
        if (!body)
            continue;
        comparison.scalar_compare(scalar(healthy), scalar(r(memory, body + 0xecu)), false);
        if (comparison.cf || comparison.zf)
            continue;
        w(memory, observe, 0x22cda2u, body + 0xecu, 4u, healthy);
        w(memory, observe, 0x22cdaau, body + 0x106u, 2u, 0u);
    }
    fp.mxcsr = _mm_getcsr();
}

} // namespace halo2
