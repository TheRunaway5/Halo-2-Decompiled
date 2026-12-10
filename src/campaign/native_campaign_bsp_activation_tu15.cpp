#include "halo2/native_campaign_bsp_activation_tu15.hpp"

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word game = 0x4f3218u;
constexpr Word scenario = 0x4ecc20u;
constexpr Word structure = 0x474c24u;
constexpr Word load_structure_table = 0x44aee0u;
constexpr Word unload_structure_table = 0x44aee4u;
constexpr Word before_structure_table = 0x44aee8u;
constexpr Word callback_row_size = 0x24u;
constexpr Word callback_table_size = 0x990u;
constexpr Word none = 0xffffu;

Word ordinal(Word value) {
    return Word(std::bit_cast<std::int16_t>(std::uint16_t(value)));
}

void store_short(Frame &s, Word pc, Word address, Word value) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, 2u, value);
}

enum class Selection { invalid, unchanged, change };

Selection classify_selection(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x11e8e0u, game);
    s.push_word(0x11e8e5u, ebx);
    s.at(0x11e8e6u);
    ebx = s.flags.logic(0u, 4u);
    s.set(3, s.read(0x11e8e8u, eax + 2u, 2u), 2u);
    s.push_word(0x11e8ecu, ebp);
    ebp = s.read(0x11e8edu, esp + 12u);
    s.push_word(0x11e8f1u, esi);
    s.push_word(0x11e8f2u, edi);
    s.at(0x11e8f3u);
    s.set(0, s.flags.logic(0u, 1u), 1u);
    s.at(0x11e8f5u);
    edi = s.flags.logic(0u, 4u);
    s.at(0x11e8f7u);
    s.flags.minus(ebp & none, none, 2u);
    s.store(0x11e8fbu, esp + 0x14u, ebx);
    s.at(0x11e8ffu);
    if (!s.flags.zf) {
        s.at(0x11e901u);
        s.flags.minus(ebp & none, 0u, 2u);
        s.at(0x11e904u);
        if (s.flags.sf != s.flags.of)
            return Selection::invalid;
        edx = s.read(0x11e90au, scenario);
        esi = s.read(0x11e910u, edx + 0x210u);
        s.at(0x11e916u);
        ecx = ordinal(ebp);
        s.at(0x11e919u);
        s.flags.minus(ecx, esi, 4u);
        s.at(0x11e91bu);
        if (s.flags.sf == s.flags.of)
            return Selection::invalid;
    }
    s.set(1, s.read(0x11e921u, structure, 2u), 2u);
    s.at(0x11e928u);
    s.flags.minus(ecx & none, ebp & none, 2u);
    s.at(0x11e92bu);
    if (!s.flags.zf)
        return Selection::change;
    s.at(0x11e92du);
    s.flags.minus(ebx & none, ebp & none, 2u);
    s.at(0x11e930u);
    return s.flags.zf ? Selection::unchanged : Selection::change;
}

void call_empty_subsystem(Frame &s, Word site, Word continuation) {
    s.push_word(site, continuation);
    s.finish(0x31d400u, continuation);
}

void unload_subsystems(Frame &s) {
    auto &eax = s.gp[0];
    auto &esi = s.gp[6];
    s.push_word(0x13a880u, esi);
    s.at(0x13a881u);
    esi = unload_structure_table + callback_table_size - callback_row_size;
    do {
        eax = s.read(0x13a886u, esi);
        s.at(0x13a888u);
        s.flags.logic(eax, 4u);
        s.at(0x13a88au);
        if (eax == 0x31d400u) {
            call_empty_subsystem(s, 0x13a88cu, 0x13a88eu);
        } else if (!s.flags.zf) {
            s.call(0x13a88cu, eax, 0x13a88eu);
        }
        s.at(0x13a88eu);
        esi = s.flags.minus(esi, callback_row_size, 4u);
        s.at(0x13a891u);
        s.flags.minus(esi, unload_structure_table, 4u);
        s.at(0x13a897u);
    } while (s.flags.sf == s.flags.of);
    eax = s.read(0x13a899u, game);
    store_short(s, 0x13a89eu, eax + 2u, none);
    esi = s.pop_word(0x13a8a4u);
    s.finish(0x13a8a5u, 0x11e96fu);
}

void publish_arena_structure(Frame &s) {
    auto &eax = s.gp[0];
    auto &ecx = s.gp[1];
    eax = s.read(0x126830u, 0x4f2964u);
    s.set(1, s.read(0x126835u, structure, 2u), 2u);
    store_short(s, 0x12683cu, eax + 0x1248u, ecx);
    s.finish(0x126843u, 0x13a86cu);
}

void load_subsystems(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edx = s.read(0x13a820u, game);
    s.push_word(0x13a826u, esi);
    s.push_word(0x13a827u, edi);
    s.at(0x13a828u);
    eax = s.flags.logic(0u, 4u);
    constexpr std::array starts{0x13a82au, 0x13a837u, 0x13a844u};
    const Word stride = (s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
    for (Word n = 0; n < starts.size(); ++n) {
        const auto site = starts[n];
        s.at(site);
        ecx = 16u;
        s.at(site + 5u);
        edi = edx + 0x1138u + n * 0x40u;
        s.at(site + 11u);
        while (ecx) {
            w(s.memory, s.observe, site + 11u, edi, 4u, eax);
            edi += stride;
            --ecx;
        }
    }
    s.set(0, s.read(0x13a851u, structure, 2u), 2u);
    store_short(s, 0x13a857u, edx + 2u, eax);
    s.at(0x13a85bu);
    esi = s.flags.logic(0u, 4u);
    s.at(0x13a85du);
    do {
        eax = s.read(0x13a860u, load_structure_table + esi);
        s.at(0x13a866u);
        s.flags.logic(eax, 4u);
        s.at(0x13a868u);
        if (eax == 0x126830u) {
            s.push_word(0x13a86au, 0x13a86cu);
            publish_arena_structure(s);
        } else if (eax == 0x31d400u) {
            call_empty_subsystem(s, 0x13a86au, 0x13a86cu);
        } else if (!s.flags.zf) {
            s.call(0x13a86au, eax, 0x13a86cu);
        }
        s.at(0x13a86cu);
        esi = s.flags.plus(esi, callback_row_size, 4u);
        s.at(0x13a86fu);
        s.flags.minus(esi, callback_table_size, 4u);
        s.at(0x13a875u);
    } while (s.flags.cf);
    edi = s.pop_word(0x13a877u);
    esi = s.pop_word(0x13a878u);
    s.finish(0x13a879u, 0x11ea7au);
}

void prepare_subsystems(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x11e93bu);
    esi = s.flags.logic(0u, 4u);
    s.at(0x11e93du);
    do {
        eax = s.read(0x11e940u, before_structure_table + esi);
        s.at(0x11e946u);
        s.flags.minus(eax, edi, 4u);
        s.at(0x11e948u);
        if (!s.flags.zf) {
            s.push_word(0x11e94au, ebp);
            s.call(0x11e94bu, eax, 0x11e94du, 4u);
            s.set(1, s.read(0x11e94du, structure, 2u), 2u);
        }
        s.at(0x11e954u);
        esi = s.flags.plus(esi, callback_row_size, 4u);
        s.at(0x11e957u);
        s.flags.minus(esi, callback_table_size, 4u);
        s.at(0x11e95du);
    } while (s.flags.cf);
    s.at(0x11e95fu);
    s.flags.minus(ebx & none, none, 2u);
    s.at(0x11e963u);
    if (s.flags.zf)
        return;
    s.at(0x11e965u);
    s.flags.minus(ebx & none, ebp & none, 2u);
    s.at(0x11e968u);
    if (s.flags.zf)
        return;
    s.push_word(0x11e96au, 0x11e96fu);
    unload_subsystems(s);
    eax = s.read(0x11e96fu, game);
    s.set(1, s.read(0x11e974u, eax + 2u, 2u), 2u);
    store_short(s, 0x11e978u, esp + 0x14u, ecx);
    s.set(1, s.read(0x11e97du, structure, 2u), 2u);
}

void retire_resources(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x11e984u);
    s.flags.minus(ecx & none, none, 2u);
    s.at(0x11e988u);
    if (s.flags.zf)
        return;
    s.at(0x11e98au);
    s.flags.minus(ecx & none, ebp & none, 2u);
    s.at(0x11e98du);
    if (s.flags.zf)
        return;
    s.set(0, s.read(0x11e98fu, esp + 0x18u, 1u), 1u);
    s.at(0x11e993u);
    s.flags.logic(eax & 0xffu, 1u);
    s.at(0x11e995u);
    if (!s.flags.zf) {
        edx = s.read(0x11e997u, scenario);
        eax = s.read(0x11e99du, edx + 0x214u);
        s.at(0x11e9a3u);
        edi = ordinal(ecx);
        s.at(0x11e9a6u);
        edi = s.flags.product(edi, 0x44u);
        s.at(0x11e9a9u);
        edi = s.flags.plus(edi, eax, 4u);
        s.call(0x11e9abu, 0x1256e0u, 0x11e9b0u);
        s.at(0x11e9b0u);
        edi = s.flags.logic(0u, 4u);
    }
    s.at(0x11e9b2u);
    s.set(1, s.flags.logic(none, 2u), 2u);
    store_short(s, 0x11e9b6u, structure, ecx);
    s.store(0x11e9bdu, 0x4ecc18u, edi);
    s.store(0x11e9c3u, 0x4ecc14u, edi);
    s.store(0x11e9c9u, 0x4ecc10u, edi);
    s.store(0x11e9cfu, 0x4ecc0cu, edi);
}

void initialize_mopp_shape(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edx = s.read(0x24ff70u, eax + 0x28u);
    s.at(0x24ff73u);
    s.flags.logic(edx, 4u);
    s.at(0x24ff75u);
    if (!s.flags.zf && s.flags.sf == s.flags.of) {
        edx = s.read(0x24ff77u, ecx + 0x68u);
        s.store(0x24ff7au, ecx + 0xcu, eax);
        s.at(0x24ff7du);
        eax = ecx + 0x50u;
        s.at(0x24ff80u);
        s.flags.logic(eax, 4u);
        s.store(0x24ff82u, ecx + 8u, 0u);
        s.store(0x24ff89u, ecx, 0x4621acu);
        store_short(s, 0x24ff8fu, ecx + 6u, 0x80u);
        s.at(0x24ff95u);
        if (!s.flags.zf) {
            s.store(0x24ff97u, eax + 8u, 0u);
            s.store(0x24ff9eu, eax + 0xcu, ecx);
            s.store(0x24ffa1u, eax + 0x10u, edx);
            s.store(0x24ffa4u, eax, 0x461f30u);
            store_short(s, 0x24ffaau, eax + 6u, 0x80u);
        }
        s.at(0x24ffb0u);
        ecx = s.flags.plus(ecx, 0x40u, 4u);
        s.at(0x24ffb3u);
        if (!s.flags.zf) {
            store_short(s, 0x24ffb5u, ecx + 6u, 1u);
            s.store(0x24ffbbu, ecx, 0x461558u);
            s.store(0x24ffc1u, ecx + 8u, 0u);
            s.store(0x24ffc8u, ecx + 0xcu, eax);
            const auto references = s.read(0x24ffcbu, eax + 6u, 2u);
            w(s.memory, s.observe, 0x24ffcbu, eax + 6u, 2u, s.flags.increment(references, 2u, false));
            s.store(0x24ffcfu, ecx, 0x461558u);
            store_short(s, 0x24ffd5u, ecx + 6u, 0x80u);
        }
    }
    s.finish(0x24ffdbu, 0x171171u);
}

void prepare_collision_shapes(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    ecx = s.read(0x171120u, 0x4f0414u);
    s.at(0x171126u);
    eax = s.flags.logic(eax & none, 4u);
    s.push_word(0x17112bu, ebx);
    s.at(0x17112cu);
    eax = s.flags.shift(eax, 4u, 4u);
    s.push_word(0x17112fu, esi);
    esi = s.read(0x171130u, eax + ecx + 8u);
    eax = s.read(0x171134u, esi + 0x138u);
    s.at(0x17113au);
    ebx = s.flags.logic(0u, 4u);
    s.at(0x17113cu);
    s.flags.logic(eax, 4u);
    s.at(0x17113eu);
    if (!s.flags.zf && s.flags.sf == s.flags.of) {
        s.push_word(0x171140u, edi);
        s.at(0x171141u);
        edi = s.flags.logic(0u, 4u);
        s.at(0x171143u);
        do {
            ecx = s.read(0x171150u, esi + 0x13cu);
            eax = s.read(0x171156u, ecx + edi + 0x98u);
            s.at(0x17115du);
            ecx = s.flags.plus(ecx, edi, 4u);
            s.at(0x17115fu);
            s.flags.logic(eax, 4u);
            s.at(0x171161u);
            if (!s.flags.zf && s.flags.sf == s.flags.of) {
                s.at(0x171163u);
                eax = ecx + 0x70u;
                ecx = s.read(0x171166u, ecx + 0xb4u);
                s.push_word(0x17116cu, 0x171171u);
                initialize_mopp_shape(s);
            }
            eax = s.read(0x171171u, esi + 0x138u);
            s.at(0x171177u);
            ebx = s.flags.increment(ebx, 4u, false);
            s.at(0x171178u);
            edi = s.flags.plus(edi, 0xc8u, 4u);
            s.at(0x17117eu);
            s.flags.minus(ebx, eax, 4u);
            s.at(0x171180u);
        } while (s.flags.sf != s.flags.of);
        edi = s.pop_word(0x171182u);
    }
    esi = s.pop_word(0x171183u);
    ebx = s.pop_word(0x171184u);
    s.finish(0x171185u, continuation);
}

void bind_structure_tags(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x11ea1du, esi + 0x14u);
    s.push_word(0x11ea20u, 0x11ea25u);
    prepare_collision_shapes(s, 0x11ea25u);
    eax = s.read(0x11ea25u, esi + 0x1cu);
    s.at(0x11ea28u);
    s.flags.minus(eax, 0xffffffffu, 4u);
    ecx = s.read(0x11ea2bu, 0x4f0414u);
    s.at(0x11ea31u);
    if (!s.flags.zf) {
        s.at(0x11ea33u);
        eax = s.flags.logic(eax & none, 4u);
        s.at(0x11ea38u);
        eax = s.flags.shift(eax, 4u, 4u);
        edx = s.read(0x11ea3bu, ecx + eax + 8u);
        s.store(0x11ea3fu, 0x4ecc14u, edx);
        s.at(0x11ea45u);
    } else {
        s.store(0x11ea47u, 0x4ecc14u, edi);
    }
    eax = s.read(0x11ea4du, esi + 0x14u);
    s.at(0x11ea50u);
    eax = s.flags.logic(eax & none, 4u);
    s.at(0x11ea55u);
    eax = s.flags.shift(eax, 4u, 4u);
    eax = s.read(0x11ea58u, ecx + eax + 8u);
    s.store(0x11ea5cu, 0x4ecc18u, eax);
    eax = s.read(0x11ea61u, eax + 0x18u);
    s.store(0x11ea64u, 0x4ecc10u, eax);
    s.store(0x11ea69u, 0x4ecc0cu, edi);
}

bool load_structure_resources(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x11e9e0u, scenario);
    edx = s.read(0x11e9e5u, eax + 0x214u);
    s.at(0x11e9ebu);
    esi = ordinal(ebp);
    s.at(0x11e9eeu);
    esi = s.flags.product(esi, 0x44u);
    s.at(0x11e9f1u);
    esi = s.flags.plus(esi, edx, 4u);
    s.at(0x11e9f3u);
    eax = esi;
    s.store(0x11e9f5u, 0x4ecc18u, edi);
    s.store(0x11e9fbu, 0x4ecc14u, edi);
    s.store(0x11ea01u, 0x4ecc10u, edi);
    s.store(0x11ea07u, 0x4ecc0cu, edi);
    store_short(s, 0x11ea0du, structure, ebp);
    s.call(0x11ea14u, 0x1255c0u, 0x11ea19u);
    s.at(0x11ea19u);
    s.flags.logic(eax & 0xffu, 1u);
    s.at(0x11ea1bu);
    if (!s.flags.zf) {
        bind_structure_tags(s);
        return true;
    }
    store_short(s, 0x11ea9bu, structure, none);
    s.at(0x11eaa4u);
    s.set(3, s.flags.logic(0u, 1u), 1u);
    s.at(0x11eaa6u);
    return false;
}

void switch_structure(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    prepare_subsystems(s);
    retire_resources(s);
    s.at(0x11e9d5u);
    s.flags.minus(ecx & none, ebp & none, 2u);
    s.at(0x11e9d8u);
    s.set(3, 1u, 1u);
    s.at(0x11e9dau);
    if (s.flags.zf || load_structure_resources(s)) {
        s.flags.minus(s.read(0x11ea6eu, esp + 0x14u, 2u), ebp & none, 2u);
        s.at(0x11ea73u);
        if (!s.flags.zf) {
            s.push_word(0x11ea75u, 0x11ea7au);
            load_subsystems(s);
        }
    }
    ecx = s.read(0x11ea7au, 0x4922d0u);
    edx = s.read(0x11ea80u, 0x4922d4u);
    s.store(0x11ea86u, 0x4f2c68u, ecx);
    s.store(0x11ea8cu, 0x4f2c6cu, edx);
    s.at(0x11ea92u);
    s.set(0, ebx, 1u);
}

void select_structure(Frame &s, Word continuation) {
    const auto selected = classify_selection(s);
    if (selected == Selection::unchanged) {
        s.gp[7] = s.pop_word(0x11e932u);
        s.gp[6] = s.pop_word(0x11e933u);
        s.gp[5] = s.pop_word(0x11e934u);
        s.at(0x11e935u);
        s.set(0, 1u, 1u);
        s.gp[3] = s.pop_word(0x11e937u);
        s.finish(0x11e938u, continuation, 8u);
    } else {
        if (selected == Selection::change)
            switch_structure(s);
        s.gp[7] = s.pop_word(0x11ea94u);
        s.gp[6] = s.pop_word(0x11ea95u);
        s.gp[5] = s.pop_word(0x11ea96u);
        s.gp[3] = s.pop_word(0x11ea97u);
        s.finish(0x11ea98u, continuation, 8u);
    }
}
} // namespace

void native_campaign_bsp_activation_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    const auto continuation = r(memory, abi.gp[4], 4u);
    constexpr std::array callers{0x126b41u, 0x126c4eu, 0x126f34u, 0x12e866u, 0x191543u, 0x1919c3u, 0x191e24u};
    if (std::ranges::find(callers, continuation) == callers.end())
        throw std::runtime_error("Structure BSP activation requires an original caller frame");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        select_structure(frame, continuation);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

void native_campaign_bsp_prepare_collision_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    const auto continuation = r(memory, abi.gp[4], 4u);
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        prepare_collision_shapes(frame, continuation);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2
