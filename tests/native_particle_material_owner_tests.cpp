#include "halo2/particle_material.hpp"
#include "../src/rendering/effects/particle_material_owner.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <exception>
#include <filesystem>
#include <iostream>
#include <latch>
#include <thread>

using namespace halo2;
namespace {
using Owner=std::shared_ptr<const ParticleMaterial>;
void check(bool pass,const char* message){if(!pass)throw FormatError(message);}
void same(const ParticleMaterial& a,const ParticleMaterial& b) {
    const auto& x=a.vertex;
    const auto& y=b.vertex;
    check(x.program==y.program && x.vertex_datum==y.vertex_datum && x.template_datum==y.template_datum &&
          x.pass_datum==y.pass_datum && x.classification==y.classification,"Particle vertex ownership changed");
    const auto& p=a.pass;
    const auto& q=b.pass;
    const auto remaps=[](const auto& u,const auto& v){
        return std::ranges::equal(u,v,[](const ShaderRemap& l,const ShaderRemap& r){
            return l.destination==r.destination && l.component==r.component && l.source==r.source;
        });
    };
    check(p.name==q.name && p.template_pass==q.template_pass && p.implementation==q.implementation &&
          p.vertex_shader==q.vertex_shader && p.vertex_code==q.vertex_code &&
          p.program.words==q.program.words && p.program.fragment_offsets==q.program.fragment_offsets &&
          p.definition.words==q.definition.words && p.definition.fragment_offsets==q.definition.fragment_offsets &&
          !std::memcmp(&p.constants,&q.constants,sizeof(p.constants)) &&
          remaps(p.bitmap_remaps,q.bitmap_remaps) && remaps(p.pixel_remaps,q.pixel_remaps) &&
          remaps(p.vertex_remaps,q.vertex_remaps) && remaps(p.state_externs,q.state_externs) &&
          remaps(p.pixel_externs,q.pixel_externs) && remaps(p.vertex_externs,q.vertex_externs) &&
          p.fragments.empty() && q.fragments.empty() && p.permutations.empty() && q.permutations.empty() &&
          p.combiners.empty() && q.combiners.empty() && !p.vertex_declaration && !q.vertex_declaration &&
          p.texture_states==q.texture_states && a.sampler_writes==b.sampler_writes &&
          std::ranges::equal(p.states,q.states,[](const auto& l,const auto& r){
              return l.index==r.index && l.value==r.value;}) &&
          std::ranges::equal(p.textures,q.textures,[](const auto& l,const auto& r){
              return l.parameter==r.parameter && l.external==r.external && l.stage==r.stage && l.flags==r.flags;}),
          "Particle program, constants, sampler state or remaps changed");
    for(unsigned i=0;i<a.textures.size();++i){
        check(bool(a.bitmaps[i])==bool(b.bitmaps[i]) && bool(a.textures[i])==bool(b.textures[i]),
            "Particle texture slots changed");
        if(a.bitmaps[i]){
            const auto& l=*a.bitmaps[i];
            const auto& r=*b.bitmaps[i];
            check(l.datum==r.datum && l.index==r.index &&
                std::bit_cast<unsigned>(l.log_dimension)==std::bit_cast<unsigned>(r.log_dimension),
                "Particle bitmap identity changed");
        }
        if(a.textures[i]){
            const auto& l=*a.textures[i];
            const auto& r=*b.textures[i];
            check(l.width==r.width && l.height==r.height && l.format==r.format && l.layers==r.layers &&
                l.depth==r.depth && l.pixels==r.pixels && std::ranges::equal(l.mips,r.mips,[](const auto& s,const auto& t){
                    return s.width==t.width && s.height==t.height && s.offset==t.offset && s.size==t.size && s.depth==t.depth;
                }),"Particle texture content changed");
        }
    }
}
}
int main(int argc,char** argv) try {
    const bool reference=argc==3 && std::string_view(argv[2])=="--reference";
    check(argc==2 || reference,"Supply a prepared particle inventory map");
    if(!*argv[1] || !std::filesystem::is_regular_file(argv[1]))return 77;
    const std::filesystem::path map=argv[1];
    Cache cache(map,map.parent_path());
    std::size_t sprites{},models{},rejected{};
    std::uint32_t sample=0xffffffffu;
    for(const auto& tag:cache.tags()) {
        if(!tag.address || (tag.group!="prt3" && tag.group!="PRTM"))continue;
        const unsigned implementation=tag.group=="PRTM";
        const auto load=[&]{return particle_material_owner(cache,tag.datum,15,0,implementation);};
        std::optional<ParticleMaterial> value;
        try {value=cache.load_particle_material(tag.datum,15,0,implementation);}
        catch(const FormatError& failure) {
            for(unsigned attempt=0;attempt<2;++attempt) {
                try {(void)load();}
                catch(const FormatError& error){
                    check(std::string_view(error.what())==failure.what(),"Particle resource failure changed");
                    continue;
                }
                throw FormatError("Rejected particle resource was admitted");
            }
            ++rejected;
            continue;
        }
        auto first=load(),again=load();
        same(*first,*value);same(*again,*value);
        check((first!=again)==reference,"Material identity mismatch for resident catalog entry");
        if(implementation)++models;
        else {++sprites;sample=tag.datum;}
    }
    check(sprites,"Particle fixture requires actual sprites");
    const auto load=[&]{return particle_material_owner(cache,sample,15,0,0);};
    auto first=load();
    for(const std::array<unsigned,4>& key:std::array<std::array<unsigned,4>,6>{{
         {sample,15,0,1},{sample,15,1,0},{sample,16,0,0},{sample^0x10000u,15,0,0},
         {0xffffffffu,15,0,0},{0,15,0,0}}}) {
        const auto [datum,layer,pass,implementation]=key;
        std::optional<ParticleMaterial> expected;
        std::string failure;
        try {expected=cache.load_particle_material(datum,layer,pass,implementation);}
        catch(const FormatError& error){failure=error.what();}
        for(unsigned attempt=0;attempt<2;++attempt){
            Owner variant;
            try {variant=particle_material_owner(cache,datum,layer,pass,implementation);}
            catch(const FormatError& error){
                check(!expected && error.what()==failure,"Particle variant failure changed");continue;
            }
            check(expected && variant!=first,"A material variant reused another owner");
            same(*variant,*expected);
        }
    }
    auto edited=cache.load_particle_material(sample,15,0,0);
    edited.pass.name+=" edited";
    if(edited.textures[0] && !edited.textures[0]->pixels.empty())edited.textures[0]->pixels[0]^=std::byte{1};
    same(*first,cache.load_particle_material(sample,15,0,0));
    {
        Cache independent(map,map.parent_path());
        auto other=particle_material_owner(independent,sample,15,0,0);
        check(first!=other,"Material owner crossed cache instances");same(*first,*other);
    }
    const std::weak_ptr<const ParticleMaterial> retired=first;
    first.reset();
    check(retired.expired(),"Weak material index retained a retired resource");
    std::array<Owner,8> owners;
    std::array<std::exception_ptr,8> errors{};
    std::latch ready(owners.size());
    {
        std::vector<std::jthread> threads;
        for(unsigned i=0;i<owners.size();++i)threads.emplace_back([&,i]{
            ready.arrive_and_wait();
            try {owners[i]=load();}catch(...){errors[i]=std::current_exception();}
        });
    }
    for(const auto& error:errors)if(error)std::rethrow_exception(error);
    for(unsigned i=1;i<owners.size();++i){
        check((owners[i]!=owners[0])==reference,"Concurrent first acquisition diverged");
        same(*owners[0],*owners[i]);
    }
    std::cout<<"PASS particle material owners, sprites="<<sprites<<" models="<<models
        <<" rejected="<<rejected<<" threads="<<owners.size()<<" reference="<<reference<<'\n';
    return 0;
} catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
