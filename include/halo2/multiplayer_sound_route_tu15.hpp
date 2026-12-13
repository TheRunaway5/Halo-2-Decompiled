#pragma once
#include "halo2/cache.hpp"
#include "halo2/multiplayer_audio.hpp"
#include "halo2/original_data.hpp"
#include "halo2/native_weapon_audio_route_tu15.hpp"
#include <algorithm>

namespace halo2 {
// 18F264 and 18F30C have filled in a real marker and velocity before
// 1902E0 chooses the owning console's perspective. Restrict reinterpretation
// to the ordinary attached animation descriptor. Other centered requests
// can contain uninitialized bytes where the marker would be.
inline bool multiplayer_unit_animation_tu15(const Cache &cache,std::span<const std::byte,160> bytes) {
    const Bytes raw(bytes);
    if(raw.u32(0)!=0x2du)return false;
    const auto original=cache.original_data();
    return original && original->first_person_sound_constants &&
        raw.u32(0x58)==original->first_person_sound_constants->ordinary_callbacks;
}

// Keep the native 10-unit gait cull, using the same local cameras as the mixer.
inline bool multiplayer_footstep_audible(Vec3 point,std::span<const Vec3> listeners) {
    return std::ranges::any_of(listeners,[&](Vec3 listener) {
        const float x=point.x-listener.x,y=point.y-listener.y,z=point.z-listener.z;
        return x*x+y*y+z*z<=100.f;
    });
}

struct MultiplayerSoundRequestTu15 {
    std::uint32_t sound;
    std::array<std::byte,160> raw;

    static std::optional<MultiplayerSoundRequestTu15> capture(std::uint32_t sound,
            std::span<const std::byte,160> raw,std::optional<std::uint32_t> zoom_unit) {
        const auto flags=Bytes(raw).u32(0);
        const auto location=std::to_integer<unsigned>(raw[15])&15u;
        // 18CEFC sends both attached and free world points. Centered and
        // listener-relative cues need a local object. Zoom and loops have
        // separate owners.
        if(sound==0xffffffffu || zoom_unit || (flags&0x10u) || location>2u ||
           (location!=1u && !(flags&8u)))return {};
        MultiplayerSoundRequestTu15 request{sound,{}};
        std::ranges::copy(raw,request.raw.begin());
        return request;
    }
    unsigned location()const {return std::to_integer<unsigned>(raw[15])&15u;}
    bool spatial()const {return location()==1;}
    std::uint32_t owner()const {
        const Bytes bytes(raw);
        return bytes.u32(0)&8u?bytes.u32(0x50):0xffffffffu;
    }
    Vec3 position()const {
        const Bytes bytes(raw);
        return {bytes.f32(0x18),bytes.f32(0x1c),bytes.f32(0x20)};
    }
    unsigned sound_class(const Cache &cache)const {
        const auto tag=cache.query_tag({.handle=TagHandle{sound},.group=TagGroup{"snd!"},
            .require_address=true,.minimum_size=3});
        if(!tag)throw FormatError("Multiplayer impulse lost its resident sound tag");
        return std::to_integer<unsigned>(cache.read_tag_bytes(tag->address,3)[2]);
    }
    template<class VehicleView>
    std::optional<unsigned> view(std::span<const NativeWeaponAudioViewTu15> views,
            VehicleView vehicle_view,unsigned sound_class)const {
        const auto object=owner();
        if(object!=0xffffffffu) {
            if(const auto local=native_weapon_audio_view_tu15(object,views))return local;
            // The grenade begin effect attaches a centered weapon_animation
            // sound to the throwing unit. Other unit cues have their own
            // placement, cooldown and audience rules.
            if(location()==0 && sound_class==12)
                for(unsigned i=0;i<views.size();++i)if(views[i].unit==object)return i;
            if(const auto seated=vehicle_view(object))return seated;
        }
        // World voices are shared. The mixer picks the closest listener
        // from the position, independent of the submission's view index.
        if(spatial())return 0;
        return {};
    }
};

// The host also reconstructs sounds from the effects it presents to peers.
// Pair only opposite producers within a simulation tick. A burst of identical
// source requests must still produce one voice per request. Either producer
// can run first because the particle frame follows the simulation step.
class MultiplayerSoundPairsTu15 {
public:
    enum class Producer { Source, Presentation };
    template<class VehicleView,class UnitOwns>
    std::optional<MultiplayerAudio::Voice> deliver(const MultiplayerSoundRequestTu15 &event,
            const Cache &cache,MultiplayerAudio &audio,std::span<const NativeWeaponAudioViewTu15> views,
            VehicleView vehicle_view,UnitOwns unit_owns,bool joined=false) {
        const auto cls=event.sound_class(cache);
        if((cls==18 || cls==19) && event.owner()!=0xffffffffu && unit_owns(event.owner(),cls))return {};
        if(joined && cls==12 && event.spatial() && multiplayer_unit_animation_tu15(cache,event.raw)) {
            // Apply 1902E0 at the recipient. Only the throwing unit's own
            // view hears the centered cue. All other consoles keep the marker.
            for(unsigned i=0;i<views.size();++i)if(views[i].unit==event.owner()) {
                auto centered=event.raw;
                centered[15]=std::byte{};
                return audio.source_impulse(event.sound,centered,MultiplayerAudioKind::FirstPerson,i);
            }
        }
        const auto view=event.view(views,vehicle_view,cls);
        if(!view)return {};
        const auto kind=event.location()?MultiplayerAudioKind::Impulse:MultiplayerAudioKind::FirstPerson;
        if(!event.spatial())return audio.source_impulse(event.sound,event.raw,kind,*view);
        std::optional<MultiplayerAudio::Voice> voice;
        play(Producer::Source,event.sound,event.owner(),event.position(),[&]{
            // A presentation copy cannot bypass an intentional priority
            // rejection. A failed submission still permits a fallback.
            bool rejected{};
            voice=audio.source_impulse(event.sound,event.raw,kind,*view,&rejected);
            return voice.has_value() || rejected;
        });
        return voice;
    }

    template<class Submit>
    void play(Producer producer,std::uint32_t sound,std::uint32_t owner,std::optional<Vec3> point,Submit submit,
              bool deferred=false) {
        const auto compatible=[&](const Entry &other) {
            if(other.producer==producer || other.sound!=sound)return false;
            if(owner!=0xffffffffu && other.owner!=0xffffffffu && owner!=other.owner)return false;
            // Device events carry the exact object handle but no point.
            if(!point || !other.point)return owner!=0xffffffffu && owner==other.owner;
            return point->x==other.point->x && point->y==other.point->y && point->z==other.point->z;
        };
        // Preserve an unowned match for another object at the same point.
        const auto consume=[&](auto &bank,bool exact) {
            auto match=std::ranges::find_if(bank,[&](const Entry &other){
                return (other.owner==owner)==exact && compatible(other);
            });
            if(match==bank.end())return false;
            bank.erase(match);
            return true;
        };
        for(bool exact:{true,false})
            if(consume(played_,exact) || (deferred && consume(earlier_sources_,exact)))return;
        if(submit()) {
            // A same-tick refresh can append a source before this frame's
            // first advancing receipt. Keep it for the deferred drain too.
            played_.push_back({producer,sound,owner,point,frame_});
        }
    }
    // Script and prop audio drain once per display frame. A frame may
    // consume several host ticks or received snapshots before that drain.
    // Immediate effects never look back into another tick.
    void begin_frame(){earlier_sources_.clear();++frame_;}
    void begin_tick(){
        for(const auto &e:played_)
            if(e.producer==Producer::Source && e.frame==frame_)earlier_sources_.push_back(e);
        played_.clear();
    }
private:
    struct Entry {Producer producer;std::uint32_t sound,owner;std::optional<Vec3> point;std::uint64_t frame;};
    std::vector<Entry> played_,earlier_sources_;
    std::uint64_t frame_{};
};
}
