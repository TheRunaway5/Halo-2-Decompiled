#include "halo2/cache.hpp"
#include "halo2/content.hpp"
#include "halo2/material_effects.hpp"
#include "halo2/mcc_runtime_delivery.hpp"
#include "halo2/sound_variation.hpp"
#include <algorithm>
#include <iostream>

using namespace halo2;
namespace {
void require(bool ok,const char *why){if(!ok)throw FormatError(why);}
void sound(const Cache &cache,std::uint32_t at,std::string_view name,unsigned permutations,
           std::vector<std::uint32_t> &references) {
    const Bytes reference(cache.read_tag_bytes(at,8));
    const auto *tag=cache.query_tag({.handle=TagHandle{reference.u32(4)},.group=tag_groups::sound,
        .require_address=true,.minimum_size=28});
    require(reference.u32(0)==tag_groups::sound.value && tag && tag->name==name &&
        !(Bytes(cache.tag_payload(tag->handle())).u16(0)&0x800u),"Missing resident Classic sound dependency");
    const auto variation=cache.load_sound_variation(tag->datum);
    require(variation.permutations.size()==permutations,"Selected sound changed permutation coverage");
    for(unsigned i=0;i<permutations;++i)
        require(!cache.load_sound(tag->datum,0,i).data.empty(),"Classic sound lost its encoded payload");
    references.push_back(at);
}
}
int main(int argc,char **argv)try {
    require(argc==2,"Supply prepared MCC map directory");
    unsigned maps{},phantom{},sentinel{},impact{};
    for(const auto &entry:std::filesystem::directory_iterator(argv[1])) {
        const auto &path=entry.path();
        if(path.extension()!=".map" || path.filename()=="shared.map" ||
           path.filename()=="single_player_shared.map")continue;
        Cache cache(path,argv[1]);++maps;
        std::vector<std::uint32_t> references;
        const auto find=[&](TagGroup group,std::string_view name) {
            return cache.query_tag({.group=group,.name=name,.require_address=true,.minimum_size=8});
        };
        if(const auto *tag=find(tag_groups::projectile,"objects\\vehicles\\c_turret_ap\\weapon\\plasma_turret_bolt")) {
            sound(cache,tag->address+0x138,"sound\\vehicles\\phantom\\phantom_turr_flyby",6,references);
            ++phantom;
        }
        if(const auto *tag=find(tag_groups::projectile,
                "objects\\characters\\sentinel_aggressor\\weapons\\needler\\sentinel_aggressor_needler_needle")) {
            sound(cache,tag->address+0x138,"sound\\weapons\\needler\\needler_flyby",16,references);
            ++sentinel;
        }
        if(const auto *tag=find(TagGroup{"foot"},"effects\\materials\\objects\\weapons\\sentinel_enforcer_needler")) {
            const Bytes root(cache.tag_payload(tag->handle()));
            const auto row=[&](unsigned action){
                return Bytes(cache.read_tag_bytes(root.u32(4)+action*24+8,8));
            };
            const auto a=row(16),b=row(18);
            require(a.u32(0)==1 && b.u32(0)==1 && a.u32(4)==b.u32(4),"Sentinel actions lost shared Xbox sound selection");
            require(row(15).u32(4)!=a.u32(4) && Bytes(cache.read_tag_bytes(row(15).u32(4),8)).u32(4)==0xffffffffu,
                "Sentinel sound repair changed a shared silent action");
            const Bytes material(cache.read_tag_bytes(a.u32(4),24));
            require(material.u32(0x14)==0x20000 && material.u32(12)==0xffffffffu,"Sentinel material selector changed");
            sound(cache,a.u32(4),"sound\\weapons\\needler\\needler_granite",4,references);
            for(auto action:{15u,16u,18u})for(auto contact:{0,144,53,26,27}) {
                const auto selected=source_material_sound_effects(cache,tag->datum,-1,contact,action,0);
                require(selected[0]==(action==15?0xffffffffu:material.u32(4)) &&
                    selected[1]==0xffffffffu && selected[2]==0xffffffffu,
                    "Unexpected sound from the real Sentinel material selector");
            }
            ++impact;
        }
        if(!references.empty()) {
            const auto delivery=MccRuntimeCacheDelivery::plan(cache,0x90000000u,0x60000000u);
            const auto image=delivery.tag_image();
            const auto &metadata=image.regions.at(1);
            for(auto at:references) {
                const auto runtime=delivery.runtime_address(at,8);
                require(std::ranges::equal(Bytes(metadata.bytes).slice(runtime-metadata.address,8),
                    cache.read_tag_bytes(at,8)),"Relocation changed the Classic sound identity");
            }
        }
    }
    std::cout<<"MCC maps="<<maps<<" Phantom="<<phantom<<" Sentinel flyby="<<sentinel<<" impact="<<impact<<'\n';
    require(phantom>=32 && sentinel==2 && impact==2,"Missing reviewed campaign or multiplayer maps");
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
