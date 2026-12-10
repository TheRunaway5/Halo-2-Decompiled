#pragma once

#include "physics/runtime/native_tu15_animation_translation.hpp"
#include <bit>
#include <type_traits>

namespace halo2::native_tu15_animation_vector_sample {
using native_tu15_animation_translation::Frame;
using native_tu15_animation_translation::Word;
using native_tu15_animation_translation::WorldState;
using native_tu15_animation_translation::eax;
using native_tu15_animation_translation::ebp;
using native_tu15_animation_translation::ebx;
using native_tu15_animation_translation::ecx;
using native_tu15_animation_translation::edi;
using native_tu15_animation_translation::edx;
using native_tu15_animation_translation::esi;
using native_tu15_animation_translation::ordered_difference_ss;

template<class Narrow>
Word signed_word(Word bits) {
    return Word(std::bit_cast<Narrow>(std::make_unsigned_t<Narrow>(bits)));
}

inline void run(WorldState &state) {
    Frame frame{state};
    auto &g=frame.gp;
    auto &x=frame.xmm;
    auto &flags=frame.flags;

    frame.push(0x213010u,g[ebp]);
    frame.push(0x213011u,g[esi]);
    frame.at(0x213012u);
    g[esi]=g[eax];

    g[eax]=frame.read(0x213014u,0x474ce8u);
    g[ebp]=frame.read(0x213019u,g[eax]);
    frame.at(0x21301bu);
    g[ecx]=g[edx];
    frame.store(0x21301du,g[ecx],g[ebp]);
    g[ebp]=frame.read(0x21301fu,g[eax]+4u);
    frame.store(0x213022u,g[ecx]+4u,g[ebp]);
    g[eax]=frame.read(0x213025u,g[eax]+8u);
    frame.store(0x213028u,g[ecx]+8u,g[eax]);

    g[ecx]=frame.read(0x21302bu,0x474d04u);
    g[ebp]=frame.read(0x213031u,g[ecx]);
    frame.at(0x213033u);
    g[eax]=g[ebx];
    frame.store(0x213035u,g[eax],g[ebp]);
    g[ebp]=frame.read(0x213037u,g[ecx]+4u);
    frame.store(0x21303au,g[eax]+4u,g[ebp]);
    g[ecx]=frame.read(0x21303du,g[ecx]+8u);
    frame.store(0x213040u,g[eax]+8u,g[ecx]);

    g[ecx]=frame.read(0x213043u,g[edi]+4u);
    flags.minus(frame.read(0x213046u,g[ecx]+4u,2),0u,2);
    frame.at(0x21304bu);
    if (!flags.zf) {
        g[ebp]=signed_word<std::int16_t>(frame.read(0x21304du,g[ecx]+2u,2));
        g[eax]=signed_word<std::int16_t>(frame.read(0x213051u,g[ecx]+6u,2));
        frame.at(0x213055u);
        g[eax]=flags.plus(g[eax],g[ebp],4);
        g[ebp]=signed_word<std::int8_t>(frame.read(0x213057u,g[ecx]+1u,1));
        frame.at(0x21305bu);
        g[eax]=flags.plus(g[eax],g[ebp],4);
        g[ebp]=frame.read(0x21305du,g[ecx]+0xcu);
        g[ecx]=signed_word<std::int8_t>(frame.read(0x213060u,g[ecx],1));
        frame.at(0x213063u);
        g[eax]=flags.plus(g[eax],g[ebp],4);
        g[ebp]=frame.read(0x213065u,g[edi]);
        frame.at(0x213067u);
        g[eax]=flags.plus(g[eax],g[ecx],4);
        frame.at(0x213069u);
        g[eax]=flags.plus(g[eax],g[ebp],4);
        frame.at(0x21306bu);
        g[ecx]=g[esi]*3u;
        frame.at(0x21306eu);
        g[eax]+=g[ecx]*4u;
        frame.at(0x213071u);
        g[ecx]=g[eax];

        g[ebp]=frame.read(0x213073u,g[ecx]);
        frame.store(0x213075u,g[edx],g[ebp]);
        g[ebp]=frame.read(0x213077u,g[ecx]+4u);
        frame.store(0x21307au,g[edx]+4u,g[ebp]);
        g[ecx]=frame.read(0x21307du,g[ecx]+8u);
        frame.store(0x213080u,g[edx]+8u,g[ecx]);

        g[edx]=signed_word<std::int16_t>(frame.read(0x213083u,g[edi]+0xau,2));
        frame.at(0x213087u);
        g[esi]=flags.increment(g[esi],4,false);
        frame.at(0x213088u);
        flags.minus(g[esi],g[edx],4);
        frame.at(0x21308au);
        if (flags.sf!=flags.of) {
            x[0]=frame.scalar(0x21308cu,g[eax]+0xcu);
            const auto x_previous=frame.scalar(0x213091u,g[eax]);
            x[0]=ordered_difference_ss(x[0],x_previous);
            frame.store_scalar(0x213095u,g[ebx],x[0]);

            x[0]=frame.scalar(0x213099u,g[eax]+0x10u);
            const auto y_previous=frame.scalar(0x21309eu,g[eax]+4u);
            x[0]=ordered_difference_ss(x[0],y_previous);
            frame.store_scalar(0x2130a3u,g[ebx]+4u,x[0]);

            x[0]=frame.scalar(0x2130a8u,g[eax]+0x14u);
            const auto z_previous=frame.scalar(0x2130adu,g[eax]+8u);
            x[0]=ordered_difference_ss(x[0],z_previous);
            frame.store_scalar(0x2130b2u,g[ebx]+8u,x[0]);
        }
    }

    g[esi]=frame.pop(0x2130b7u);
    g[ebp]=frame.pop(0x2130b8u);
    frame.finish(0x2130b9u);
}
} // namespace halo2::native_tu15_animation_vector_sample
