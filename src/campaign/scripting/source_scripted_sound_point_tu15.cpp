#include "halo2/source_scripted_sound_point_tu15.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/native_campaign_script_world_tu15.hpp"
#include "halo2/native_tu15_constraint_effect_location.hpp"
#include "halo2/native_tu15_render_object_ownership.hpp"
#include "halo2/sound_object_request.hpp"
#include "halo2/cache.hpp"
#include <algorithm>

namespace halo2 {
namespace {
constexpr auto marker_address=NativeCampaignScriptScratch::base;
void resolve_marker(NativeCampaignScriptBank &bank,std::uint32_t object) {
    native_campaign_script_tu15::object_get_markers(bank,object,0x04000095u,1,false,marker_address);
}
}
Vec3 source_scripted_sound_point_tu15(PhysicsLiveWorldTu15 &world,std::uint32_t object) {
    NativeCampaignScriptScratch scratch(world.memory(),0x70u);
    NativeCampaignScriptBank bank(scratch,{},native_campaign_script_floating_point(world));
    resolve_marker(bank,object);
    const Bytes marker(scratch.bytes());
    return {marker.f32(0x60),marker.f32(0x64),marker.f32(0x68)};
}

namespace {
template<class Visit>
auto with_script_sound_world(PhysicsLiveWorldTu15 &world,Visit visit) {
    auto &memory=world.memory();
    const auto source_fp=native_campaign_script_floating_point(world);
    NativeTu15PhysicsFrameFp fp{source_fp.x87_control_word,0,source_fp.mxcsr};
    constexpr auto point_address=marker_address+0x70u,location_address=point_address+12u;
    NativeCampaignScriptScratch scratch(memory,0x70u+12u+8u);
    NativeCampaignScriptBank bank(scratch,{},source_fp);
    const auto tag_data=[&](std::uint32_t datum,TagGroup group,std::size_t extent) {
        if(datum==null_datum || (datum&0xffffu)>=bank.u32(bank.u32(0x556d90u)+24u))
            throw FormatError("Script sound location escapes its World tag directory");
        const auto row=bank.u32(0x4f0414u)+(datum&0xffffu)*16u;
        if(bank.u32(row)!=group.value || bank.u32(row+4u)!=datum || bank.u32(row+12u)<extent)
            throw FormatError("Script sound location has a foreign tag owner");
        return bank.u32(row+8u);
    };
    SoundObjectRequestServices services;
    services.memory={bank.u32(0x4ecbd0u),bank.u32(0x52be5cu),bank.u32(0x4f2c50u),bank.u32(0x4ecc18u),
        [&](auto address,auto count){return memory.view(address,count);}};
    services.associations.sound_definition=[&](auto datum) {
        std::array<std::byte,20> result;
        std::ranges::copy(memory.view(tag_data(datum,TagGroup{"snd!"},result.size()),result.size()),result.begin());
        return result;
    };
    services.associations.sound_class=[&](std::int8_t index) {
        const auto globals=bank.u32(0x4ecc1cu);
        const auto root=tag_data(bank.u32(bank.u32(globals+0xc4u)+4u),TagGroup{"sncl"},8u);
        if(index<0 || unsigned(index)>=bank.u32(root))throw FormatError("Script sound class escapes its World owner");
        std::array<std::byte,92> result;
        std::ranges::copy(memory.view(bank.u32(root+4u)+unsigned(index)*92u,result.size()),result.begin());
        return result;
    };
    services.associations.local_player=[&](auto view){
        return bank.u32(bank.u32(0x4f54f0u)+0xcu+view*4u);
    };
    services.associations.player_current_unit=[&](auto player){
        return bank.u32(bank.u32(bank.u32(0x4f54f4u)+0x44u)+(player&0xffffu)*0x21cu+0x2cu);
    };
    services.associations.camera_mode=[&](auto view){
        return std::int32_t(native_tu15_render_view_category(memory,view,fp));
    };
    services.point_location=[&](Vec3 point){
        scratch.write(point_address,std::as_bytes(std::span(&point,1)));
        native_tu15_constraint_effect_location(scratch,point_address,location_address,fp);
        std::array<std::byte,8> result;
        scratch.read(location_address,result);
        return result;
    };
    return visit(bank,scratch.bytes().first<0x70>(),tag_data,source_fp.x87_control_word,services);
}
}

std::optional<SourceAttachedSoundLocationTu15> source_scripted_sound_location_tu15(
    PhysicsLiveWorldTu15 &world,std::uint32_t sound,std::uint32_t object,float control,
    const SoundObjectRequestConstants &constants) {
    return with_script_sound_world(world,[&](auto &bank,auto marker,const auto &tag_data,auto fpcw,const auto &services) {
        const auto sound_root=tag_data(sound,TagGroup{"snd!"},20u);
        const auto gestalt=bank.u32(0x52d664u);
        const auto playback=bank.u16(sound_root+6u);
        if(playback>=bank.u32(gestalt))throw FormatError("Script sound playback index escapes its World owner");
        const auto playback_flags=bank.u8(bank.u32(gestalt+4u)+playback*56u+0x28u);
        resolve_marker(bank,object);
        return source_attached_sound_location_tu15(object,sound,marker,control,playback_flags,constants,fpcw,services);
    });
}

bool source_update_scripted_sound_location_tu15(PhysicsLiveWorldTu15 &world,
    std::uint32_t sound,std::uint32_t object,std::span<const std::byte,40> marker,
    std::span<std::byte,68> location,const SoundObjectRequestConstants &constants) {
    return with_script_sound_world(world,[&](auto &,auto,const auto &,auto fpcw,const auto &services) {
        return source_sound_object_request(object,sound,marker,location.first<48>(),constants,fpcw,services);
    });
}
}
