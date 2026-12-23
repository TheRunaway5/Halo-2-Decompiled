#pragma once

#include "rendering/models/native_tu15_lightmap_bsp_hit.hpp"
#include "rendering/models/native_tu15_lightmap_object_hit.hpp"
#include "rendering/models/native_tu15_lightmap_hit_color.hpp"

namespace halo2::native_model_bitmap {

// D4350 decodes the surface reached by 14DA70. Keep one caller-visible
// frame across the BSP and dynamic object paths, including their early
// returns and the common "no sampled lighting" status at [esp+24h].
template<class State> void lightmap_hit(State& s,const HitCalls<State>& calls) {
    HitFrame<State> frame{{s},calls};
    auto& gp=s.gp;
    auto& flags=s.flags;
    frame.at(0xd4350); gp[esp]=flags.minus(gp[esp],0x90,4);
    frame.push(0xd4356,gp[ebx]);
    frame.push(0xd4357,gp[ebp]);
    gp[ebp]=frame.read(0xd4358,gp[esp]+0x9c);
    gp[eax]=frame.read(0xd435f,gp[ebp]+8);
    frame.at(0xd4362); flags.minus(gp[eax],~0u,4);
    frame.push(0xd4365,gp[esi]);
    frame.push(0xd4366,gp[edi]);
    frame.store(0xd4367,gp[esp]+0x24,4,2);
    frame.at(0xd436f);
    if (flags.zf) {
        if (BspHit<State>{frame}.process()) return;
    } else {
        ObjectHit<State> object{frame};
        if (object.prepare()) {
            HitColor<State>{frame}.evaluate();
            if (object.complete()) return;
        }
    }
    gp[eax]=frame.read(0xd4f79,gp[esp]+0x24);
    frame.pop(0xd4f7d,edi);
    frame.pop(0xd4f7e,esi);
    frame.pop(0xd4f7f,ebp);
    frame.pop(0xd4f80,ebx);
    frame.at(0xd4f81); gp[esp]=flags.plus(gp[esp],0x90,4);
    frame.finish(0xd4f87,16);
}

} // namespace halo2::native_model_bitmap
