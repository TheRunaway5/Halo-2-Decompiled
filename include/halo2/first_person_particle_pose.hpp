#pragma once
#include "halo2/particle_render_inputs.hpp"
#include "halo2/transform.hpp"
#include <span>

namespace halo2 {
// A draw-only change of frame for a local effect whose markers share a
// weapon node. Both node banks use the same view's current camera.
struct FirstPersonParticlePose {
    std::uint32_t weapon,effect;
    Transform delta;

    static FirstPersonParticlePose sample(std::uint32_t weapon,std::uint32_t effect,
        const Transform &camera,const Transform &completed,const Transform &shown) {
        const auto local=inverse_transform(camera);
        return {weapon,effect,compose_transform(compose_transform(local,shown),
            inverse_transform(compose_transform(local,completed)))};
    }
};

// Move the copied emitter frames before 175610 applies the current camera.
// The simulation, detached particles and world-space trajectories stay intact.
inline void present_first_person_emitters(ParticleRenderState &state,
    const ParticleSystemRenderDefinition &definition,std::uint32_t weapon,std::uint32_t effect,
    std::span<const FirstPersonParticlePose> poses) {
    if(!state.first_person || definition.coordinates!=1 || weapon==0xffffffffu)return;
    for(const auto &pose:poses)if(pose.weapon==weapon && pose.effect==effect) {
        for(auto &emitter:state.emitters) {
            auto &r=emitter.rotation;
            const auto shown=compose_transform(pose.delta,{1,{r.forward,r.left,r.up},emitter.position});
            r={shown.basis[0],shown.basis[1],shown.basis[2]};
            emitter.position=shown.position;
        }
        return;
    }
}
} // namespace halo2
