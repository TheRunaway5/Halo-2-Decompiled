#pragma once

#include "halo2/physics_contact_record.hpp"

namespace halo2 {
// The authority runs the original effect and material selectors once, even
// when no local controller is attached. Additional ears belong only to this
// bank and synchronous match step. Never write a remote into an Xbox user
// slot or change the local renderer's visibility mask.
class MultiplayerSoundListenersTu15 {
public:
    struct Point {float x,y,z;};
    MultiplayerSoundListenersTu15(const SourcePhysicsContactMemory *bank,std::span<const Point> points)
        :bank_(bank),points_(points),previous_(current_) {current_=this;}
    ~MultiplayerSoundListenersTu15(){current_=previous_;}
    MultiplayerSoundListenersTu15(const MultiplayerSoundListenersTu15 &)=delete;
    MultiplayerSoundListenersTu15 &operator=(const MultiplayerSoundListenersTu15 &)=delete;

    static std::span<const Point> remote(const SourcePhysicsContactMemory &bank) {
        if(!current_ || current_->bank_!=&bank)return {};
        return current_->points_;
    }
    // 18B252 calls 1755B0 with EAX=0 (unscaled) and a strict radius.
    static bool impact_in_range(std::span<const Point> ears,Point at,float radius_squared) {
        for(const auto ear:ears) {
            const float x=ear.x-at.x,y=ear.y-at.y,z=ear.z-at.z;
            if((x*x+z*z)+y*y<radius_squared)return true;
        }
        return false;
    }
    // 1790A0 uses a different summation order. The near limit is exclusive
    // and the far limit inclusive. Only the intervening band needs PVS.
    template<class Visible>
    static bool effect_in_range(std::span<const Point> ears,Point at,float near_radius,
                                float far_radius,Visible visible) {
        bool in_band=false;
        for(const auto ear:ears) {
            const float x=at.x-ear.x,y=at.y-ear.y,z=at.z-ear.z;
            const float d2=(x*x+y*y)+z*z;
            if(d2<near_radius*near_radius)return true;
            if(d2<=far_radius*far_radius)in_band=true;
        }
        return in_band && visible();
    }
    // 13B6F0 publishes a 512-bit set for all players in addition to its
    // local-only set. Leave both masks intact for their original consumers.
    template<class Read>
    static bool visible_to_players(std::uint32_t cluster,Read read) {
        if(cluster>=512u)return false;
        const auto game=read(0x4f3218u);
        return (read(game+0x1138u+4u*(cluster>>5))&(1u<<(cluster&31u)))!=0;
    }
private:
    const SourcePhysicsContactMemory *bank_;
    std::span<const Point> points_;
    MultiplayerSoundListenersTu15 *previous_;
    static inline thread_local MultiplayerSoundListenersTu15 *current_{};
};
}
