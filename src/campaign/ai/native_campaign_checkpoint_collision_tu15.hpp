#pragma once

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2::native_campaign_checkpoint_collision_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

struct Product {
    Word load, multiply, store;
    Word first, second, destination;
    bool integer;
};

inline void store_product(Frame &s, Product p) {
    native_raw_x87_detail::Scope scope(s);
    Word operand;
    scope.io([&] { operand = s.read(p.load, p.first); });
    if (p.integer)
        asm volatile("fildl %0" :: "m"(operand) : "st");
    else
        asm volatile("flds %0" :: "m"(operand) : "st");
    scope.io([&] { operand = s.read(p.multiply, p.second); });
    asm volatile("fmuls %0" :: "m"(operand) : "st");
    const auto spill = scope.stage_single(true);
    SourcePhysicsContactRecordStore event{p.store, p.destination};
    scope.io([&] {
        s.at(p.store);
        if (s.observe) {
            event.before.resize(4);
            s.memory.read(p.destination, event.before);
            const auto bytes = std::as_bytes(std::span(&spill.bits, 1));
            event.written.assign(bytes.begin(), bytes.end());
        }
        w(s.memory, {}, p.store, p.destination, 4u, spill.bits);
    });
    scope.commit(spill);
    if (s.observe)
        scope.io([&] { s.observe(event); });
}

struct Profile {
    Word label, stamp, spill, reload, write, advance, cursor, value;
    Word scratch_offset;
    bool reload_edx;
};

inline void emit_profile(Frame &s, Profile p) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.store(p.label, ecx, p.value);
    s.at(p.stamp);
    if (!s.services.timestamp_counter)
        throw std::runtime_error("Checkpoint physics profiling requires its actual timestamp source");
    const auto ticks = s.services.timestamp_counter();
    eax = Word(ticks);
    edx = Word(ticks >> 32u);
    const auto scratch = esp + p.scratch_offset;
    s.store(p.spill, scratch, eax);
    auto &counter = p.reload_edx ? edx : eax;
    counter = s.read(p.reload, scratch);
    s.store(p.write, ecx + 4u, counter);
    s.at(p.advance);
    ecx = s.flags.plus(ecx, 12u, 4u);
    s.store(p.cursor, 0x48c974u, ecx);
}

inline bool at_most(const Frame &s) { return s.flags.zf || s.flags.sf != s.flags.of; }

inline void flush_work(Frame &s, Word read, Word test, Word branch, Word receiver, Word call, Word continuation) {
    auto &eax = s.gp[0];
    eax = s.read(read, s.gp[6] + 0x24u);
    s.at(test);
    s.flags.logic(eax, 4u);
    s.at(branch);
    if (!at_most(s)) {
        s.at(receiver);
        s.gp[1] = s.gp[6];
        s.call(call, 0x319750u, continuation);
    }
}

inline void collision_listeners(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    const auto count = r(s.memory, esi + 0x94u, 4u);
    if (std::bit_cast<std::int32_t>(count) > 0 || count == 0x80000000u) {
        s.call(0x319f55u, 0x3228c0u, 0x319f5au);
        return;
    }
    s.push_word(0x319f55u, 0x319f5au);
    s.push_word(0x3228c0u, ebx);
    s.push_word(0x3228c1u, esi);
    esi = s.read(0x3228c2u, esp + 0xcu);
    s.push_word(0x3228c6u, edi);
    edi = s.read(0x3228c7u, esi + 0x94u);
    s.at(0x3228cdu);
    edi = s.flags.increment(edi, 4u, true);
    s.at(0x3228ceu);
    edx = s.read(0x3228ebu, esi + 0x94u);
    s.at(0x3228f1u);
    edx = s.flags.increment(edx, 4u, true);
    s.at(0x3228f2u);
    edi = s.pop_word(0x32293du);
    esi = s.pop_word(0x32293eu);
    ebx = s.pop_word(0x32293fu);
    s.finish(0x322940u, 0x319f5au);
}

inline void collide(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x319d50u, ecx);
    eax = s.read(0x319d51u, 0x48c978u);
    s.push_word(0x319d56u, ebx);
    s.push_word(0x319d57u, ebp);
    s.push_word(0x319d58u, esi);
    s.at(0x319d59u);
    esi = ecx;
    ecx = s.read(0x319d5bu, 0x48c974u);
    s.at(0x319d61u);
    flags.minus(ecx, eax, 4u);
    s.push_word(0x319d63u, edi);
    s.at(0x319d64u);
    if (flags.cf)
        emit_profile(s,{0x319d66u,0x319d6cu,0x319d6eu,0x319d72u,0x319d76u,0x319d79u,0x319d7cu,0x41d9d4u,0x10u,false});
    eax = s.read(0x319d82u, esi + 0xccu);
    ebp = s.read(0x319d88u, esp + 0x18u);
    ecx = s.read(0x319d8cu, ebp);
    s.store(0x319d8fu, esi + 0x150u, ecx);
    edx = s.read(0x319d95u, ebp + 4u);
    s.store(0x319d98u, esi + 0x154u, edx);
    edx = s.read(0x319d9eu, eax);
    s.at(0x319da0u);
    ebx = esi + 0x140u;
    s.at(0x319da6u);
    ecx = ebx;
    s.store(0x319da8u, ecx, edx);
    edx = s.read(0x319daau, eax + 4u);
    s.store(0x319dadu, ecx + 4u, edx);
    edx = s.read(0x319db0u, eax + 8u);
    s.store(0x319db3u, ecx + 8u, edx);
    eax = s.read(0x319db6u, eax + 0xcu);
    s.store(0x319db9u, ecx + 0xcu, eax);
    store_product(s,{0x319dbcu,0x319dbfu,0x319dc5u,ebp,esi + 0x180u,esi + 0x170u,false});
    ecx = s.read(0x319dcbu, esi + 0x170u);
    store_product(s,{0x319dd1u,0x319dd7u,0x319ddau,esi + 0x17cu,ebp + 4u,esi + 0x174u,true});
    s.store(0x319de0u, esi + 0x198u, ecx);
    edx = s.read(0x319de6u, esi + 0x174u);
    s.store(0x319decu, esi + 0x19cu, edx);
    store_product(s,{0x319df2u,0x319df8u,0x319dfeu,esi + 0x17cu,esi + 0x170u,esi + 0x1a0u,true});
    store_product(s,{0x319e04u,0x319e0au,0x319e10u,esi + 0x180u,esi + 0x174u,esi + 0x1a4u,false});
    eax = s.read(0x319e16u, esi + 0x24u);
    s.at(0x319e19u);
    flags.logic(eax, 4u);
    s.at(0x319e1bu);
    w(s.memory, s.observe, 0x319e1bu, esi + 0x12cu, 1u, 1u);
    s.at(0x319e22u);
    if (!at_most(s)) {
        s.at(0x319e24u);
        ecx = esi;
        s.call(0x319e26u, 0x319750u, 0x319e2bu);
    }
    eax = s.read(0x319e2bu, esi + 0xcu);
    s.at(0x319e2eu);
    edi = flags.logic(0u, 4u);
    s.at(0x319e30u);
    flags.logic(eax, 4u);
    s.at(0x319e32u);
    w(s.memory, s.observe, 0x319e32u, esi + 0x12du, 1u, 1u);
    s.at(0x319e39u);
    if (!at_most(s)) {
        s.at(0x319e3fu);
        for (;;) {
            eax = s.read(0x319e40u, esi + 0xc4u);
            ecx = s.read(0x319e46u, esi + 8u);
            ecx = s.read(0x319e49u, ecx + edi * 4u);
            s.push_word(0x319e4cu, ebx);
            s.push_word(0x319e4du, eax);
            s.call(0x319e4eu, 0x321e50u, 0x319e53u, 8u);
            eax = s.read(0x319e53u, esi + 0xacu);
            s.at(0x319e59u);
            flags.logic(eax, 4u);
            s.at(0x319e5bu);
            if (!flags.zf) {
                ecx = s.read(0x319e5du, 0x48c974u);
                flags.minus(ecx, s.read(0x319e63u, 0x48c978u), 4u);
                s.at(0x319e69u);
                if (flags.cf)
                    emit_profile(s,{0x319e6bu,0x319e71u,0x319e73u,0x319e77u,0x319e7bu,0x319e7eu,0x319e81u,0x41d9bcu,0x18u,true});
                eax = s.read(0x319e87u, esi + 8u);
                s.at(0x319e8au);
                w(s.memory, s.observe, 0x319e8au, esi + 0x12du, 1u, 0u);
                ecx = s.read(0x319e91u, eax + edi * 4u);
                s.push_word(0x319e94u, ebp);
                s.push_word(0x319e95u, ecx);
                s.push_word(0x319e96u, esi);
                s.call(0x319e97u, 0x3229e0u, 0x319e9cu);
                s.at(0x319e9cu);
                w(s.memory, s.observe, 0x319e9cu, esi + 0x12du, 1u, 1u);
                ecx = s.read(0x319ea3u, 0x48c974u);
                eax = s.read(0x319ea9u, 0x48c978u);
                s.at(0x319eaeu);
                esp = flags.plus(esp, 12u, 4u);
                s.at(0x319eb1u);
                flags.minus(ecx, eax, 4u);
                s.at(0x319eb3u);
                if (flags.cf)
                    emit_profile(s,{0x319eb5u,0x319ebbu,0x319ebdu,0x319ec1u,0x319ec5u,0x319ec8u,0x319ecbu,0x41c394u,0x10u,true});
            }
            eax = s.read(0x319ed1u, esi + 0xcu);
            s.at(0x319ed4u);
            edi = flags.increment(edi, 4u, false);
            s.at(0x319ed5u);
            flags.minus(edi, eax, 4u);
            s.at(0x319ed7u);
            if (flags.sf == flags.of)
                break;
        }
    }
    eax = s.read(0x319eddu, esi + 0x24u);
    s.at(0x319ee0u);
    flags.logic(eax, 4u);
    s.at(0x319ee2u);
    w(s.memory, s.observe, 0x319ee2u, esi + 0x12du, 1u, 0u);
    s.at(0x319ee9u);
    w(s.memory, s.observe, 0x319ee9u, esi + 0x12cu, 1u, 0u);
    s.at(0x319ef0u);
    if (!at_most(s)) {
        s.at(0x319ef2u);
        ecx = esi;
        s.call(0x319ef4u, 0x319750u, 0x319ef9u);
    }
    eax = s.read(0x319ef9u, esi + 0xf4u);
    s.at(0x319effu);
    flags.logic(eax, 4u);
    s.at(0x319f01u);
    if (!flags.zf) {
        s.at(0x319f03u);
        ecx = esi;
        s.call(0x319f05u, 0x319cd0u, 0x319f0au);
    }
    eax = s.read(0x319f0au, esi + 0x100u);
    s.at(0x319f10u);
    flags.logic(eax, 4u);
    s.at(0x319f12u);
    if (!flags.zf) {
        s.at(0x319f14u);
        ecx = esi;
        s.call(0x319f16u, 0x316e10u, 0x319f1bu);
    }
    flush_work(s, 0x319f1bu, 0x319f1eu, 0x319f20u, 0x319f22u, 0x319f24u, 0x319f29u);
    ecx = s.read(0x319f29u, 0x48c974u);
    flags.minus(ecx, s.read(0x319f2fu, 0x48c978u), 4u);
    s.at(0x319f35u);
    if (flags.cf)
        emit_profile(s,{0x319f37u,0x319f3du,0x319f3fu,0x319f43u,0x319f47u,0x319f4au,0x319f4du,0x41d9acu,0x18u,false});
    s.push_word(0x319f53u, ebp);
    s.push_word(0x319f54u, esi);
    collision_listeners(s);
    ecx = s.read(0x319f5au, 0x48c974u);
    eax = s.read(0x319f60u, 0x48c978u);
    s.at(0x319f65u);
    esp = flags.plus(esp, 8u, 4u);
    s.at(0x319f68u);
    flags.minus(ecx, eax, 4u);
    edi = s.pop_word(0x319f6au);
    esi = s.pop_word(0x319f6bu);
    ebp = s.pop_word(0x319f6cu);
    ebx = s.pop_word(0x319f6du);
    s.at(0x319f6eu);
    if (flags.cf)
        emit_profile(s,{0x319f70u,0x319f76u,0x319f78u,0x319f7cu,0x319f80u,0x319f83u,0x319f86u,0x41cabcu,0x08u,true});
    ecx = s.pop_word(0x319f8cu);
    s.finish(0x319f8du, 0x31b1aeu, 4u);
}
} // namespace halo2::native_campaign_checkpoint_collision_tu15
