#pragma once
#include "halo2/mcc_gameplay_reference.hpp"
#include <algorithm>
#include <openssl/evp.h>

namespace halo2 {
// SHA-256 of the complete pre-conversion owner, Remastered snd! and Classic
// snd! roots, concatenated in that order. A custom owner, changed material
// row or alternate dependency must retain its authored data.
inline bool known_mcc_classic_sound_route(const MccGameplayReferenceAccess &access,
        const Tag &owner,const Tag &old,const Tag &replacement) {
    constexpr std::string_view routes[]{
        "32bbcdd653eaba1b3f50306d7d5dc78268e4f2120f5be3e53664e3d55dd5c755", // 03a_oldmombasa.map 1ec
        "c3c68dd45feeccdad0d98e105714b3d075063068f3012edc96698a0f116b8482", // 04a_gasgiant.map 1ec
        "99ee09d165eb33bbdddaca670ef42c42745d2fe1fff2ebcd64d84fca933e3118", // 05a_deltaapproach.map 1ec
        "3647f9855a5950fd1058ca7d93ead94cb258c9e970693834acfeb13776d4ab32", // 05b_deltatowers.map 1ec
        "5fd76e1c6a7c7b21ffc2eba0083105c1aae324dee9601db4705b8eceae0a1f30", // 06a_sentinelwalls.map 1ec
        "d1ce872f30bcc2cf4b6df08b7360dd76b74152a6b30a35301c35f43f933f700f", // 06a_sentinelwalls.map 27c
        "981689c1b1c5dd73ace313f90bb3d5de376cd0105ba2314f556226fa91529cc7", // 06a_sentinelwalls.map 470
        "5d0f4de55db776f0c2aac277ce1da367c771d84747da82cd4fccc47ac6cbdf27", // 06b_floodzone.map 1ec
        "d63b5ed1a0abc3e275799838fd7d05f9d8021082f79fcc9a044b52ea7d2db01e", // 06b_floodzone.map 27c
        "cd26e3c1af30befac6f8ea28f713e3735646b4471f5952150cbab739dda858f0", // 06b_floodzone.map 458
        "e9f316967999e993acbff1696de2454eaac96a2c945af17fa8eacc1dbe94abb7", // 07a_highcharity.map 1ec
        "eb06a18ec759bd3571580a16c1cc563fdc14bb9883e6fc4fa243227eb4523b61", // 08a_deltacliffs.map 1ec
        "794833c8875ab14a89f0da04f2696cedebb672318f8f04291e76af36878ae531", // 08b_deltacontrol.map 1ec
        "6c2f20658afc824597a8aec3c247d4269a2ab1b842f35140568373fb2b7132b1", // shared multiplayer
    };
    if(old.size!=28 || replacement.size!=28 || owner.size>0x470)return false;
    std::vector<std::byte> bytes;
    bytes.reserve(owner.size+56);
    for(auto *tag:{&owner,&old,&replacement}) {
        auto root=access.bytes(tag->address,tag->size);
        bytes.insert(bytes.end(),root.begin(),root.end());
    }
    std::array<unsigned char,32> digest{};
    unsigned size{};
    if(EVP_Digest(bytes.data(),bytes.size(),digest.data(),&size,EVP_sha256(),nullptr)!=1 ||
       size!=digest.size())throw FormatError("Cannot authenticate MCC sound dependency");
    std::string hex;
    hex.reserve(64);
    for(auto byte:digest) {
        hex+="0123456789abcdef"[byte>>4];
        hex+="0123456789abcdef"[byte&15];
    }
    return std::ranges::find(routes,hex)!=std::end(routes);
}

// These retail owners reference Remastered-only sounds even in Classic mode.
// Resolve both ends in the same loaded directory, including the datum salt.
// See docs/TU15_MCC_RETAIL_SOUND_SEARCH.md for the Xbox permutation comparisons.
inline void restore_mcc_classic_sound_references(
    std::span<const Tag> tags,const MccGameplayReferenceAccess &access) {
    const auto lookup=[&](TagGroup group,std::string_view name)->const Tag* {
        const auto match=access.find(group,name);
        if(!match || match->handle.index()>=tags.size())return nullptr;
        const auto &tag=tags[match->handle.index()];
        return tag.handle()==match->handle && tag.type()==group && tag.name==name &&
            tag.address && tag.size ? &tag : nullptr;
    };
    const auto sound=[&](std::string_view name,bool remastered,unsigned sound_class)->const Tag* {
        const auto *tag=lookup(tag_groups::sound,name);
        if(!tag || tag->size<28)return nullptr;
        const Bytes bytes(access.bytes(tag->address,3));
        if(bool(bytes.u16(0)&0x800u)!=remastered ||
            (!remastered && std::to_integer<unsigned>(bytes.slice(2,1)[0])!=sound_class))return nullptr;
        return tag;
    };
    const auto put=[](std::span<std::byte> row,unsigned off,std::uint32_t value) {
        for(unsigned i=0;i<4;++i)row[off+i]=std::byte((value>>(8*i))&255u);
    };
    struct Flyby {
        std::string_view owner,remastered,classic;
        unsigned size;
    };
    constexpr Flyby flybys[]{
        {"objects\\vehicles\\c_turret_ap\\weapon\\plasma_turret_bolt",
         "sound_remastered\\vehicles\\phantom\\phantom_turr_flyby",
         "sound\\vehicles\\phantom\\phantom_turr_flyby",0x1ec},
        {"objects\\characters\\sentinel_aggressor\\weapons\\needler\\sentinel_aggressor_needler_needle",
         "sound_remastered\\characters\\sentinel\\sentinel_enforcer_laser_passby",
         "sound\\weapons\\needler\\needler_flyby",0x27c}
    };
    for(const auto &entry:flybys) {
        const auto *projectile=lookup(tag_groups::projectile,entry.owner);
        if(!projectile || projectile->size!=entry.size)continue;
        const auto *old=sound(entry.remastered,true,0),*replacement=sound(entry.classic,false,2);
        if(!old || !replacement || !known_mcc_classic_sound_route(access,*projectile,*old,*replacement))continue;
        auto ref=access.bytes(projectile->address+0x138,8);
        if(Bytes(ref).u32(0)==tag_groups::sound.value && Bytes(ref).u32(4)==old->datum)
            put(ref,4,replacement->datum);
    }

    const auto *foot=lookup(TagGroup{"foot"},"effects\\materials\\objects\\weapons\\sentinel_enforcer_needler");
    if(!foot || (foot->size!=0x470 && foot->size!=0x458))return;
    const auto *old=sound("sound_remastered\\characters\\sentinel\\sentinel_enforcer_laser_impact",true,0);
    const auto *replacement=sound("sound\\weapons\\needler\\needler_granite",false,0);
    if(!old || !replacement || !known_mcc_classic_sound_route(access,*foot,*old,*replacement))return;
    auto storage=access.bytes(foot->address,foot->size);
    const Bytes bank(storage);
    if(bank.u32(0)!=20 || bank.u32(4)!=foot->address+8)return;
    constexpr auto descriptor=[](unsigned action){return 8+action*24+8;};
    constexpr auto silent=descriptor(15),first=descriptor(16),second=descriptor(18);
    const unsigned at=foot->size==0x470?0x2d8:0x2c0;
    if(bank.u32(silent)!=1 || bank.u32(first)!=1 || bank.u32(second)!=5 ||
       bank.u32(silent+4)!=bank.u32(first+4) || bank.u32(second+4)!=foot->address+at)return;
    const Bytes shared(access.bytes(bank.u32(first+4),24));
    for(unsigned n=0;n<16;n+=4)if(shared.u32(n)!=0xffffffffu)return;
    if(shared.u32(16)!=0 || shared.u32(20)!=0x2ffffu)return;
    constexpr unsigned materials[]{0,144,53,26,27};
    for(unsigned n=0;n<5;++n) {
        const auto row=at+n*24;
        if(bank.u32(row)!=tag_groups::sound.value || bank.u32(row+4)!=old->datum ||
           bank.u32(row+8)!=0xffffffffu || bank.u32(row+12)!=0xffffffffu ||
           bank.u32(row+20)!=(0x20000u|materials[n]))return;
    }
    // Xbox actions 16 and 18 share one default row. Reuse 18's own storage.
    // The null row shared by 15, 16 and other owners must remain silent.
    put(storage,at+4,replacement->datum);
    put(storage,second,1);
    put(storage,first+4,foot->address+at);
}
} // namespace halo2
