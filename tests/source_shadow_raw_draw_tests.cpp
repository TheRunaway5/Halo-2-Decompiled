#include "halo2/source_shadow_raw_draw.hpp"
#include "halo2/source_shadow_plan.hpp"
#include "halo2/source_shadow_raw_plan.hpp"
#include "halo2/source_effect_light_opaque.hpp"
#include "halo2/source_shadow_bitmap_frames.hpp"
#include "../src/rendering/shadows/source_shadow_draw_packets.hpp"
#include "../src/rendering/shadows/source_shadow_material_completion.hpp"
#include "../src/rendering/shadows/source_shadow_ordered_plan.hpp"
#include "../src/rendering/shadows/source_shadow_root_reads.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <deque>
#include <fstream>
#include <iostream>
#include <limits>
#include <thread>
#include <type_traits>
#include <utility>

using namespace halo2;
namespace {
void require(bool value,const char *message) {if(!value)throw std::runtime_error(message);}
template<class T>T read(std::ifstream &file) {
    T value;require(bool(file.read(reinterpret_cast<char*>(&value),sizeof(value))),"raw shadow fixture truncated");
    return value;
}
unsigned rejected;
template<class F>void rejects(F fn) {
    try{fn();}catch(const FormatError&){++rejected;return;}
    throw std::runtime_error("unsupported raw shadow join was admitted");
}
void root_local_reads() {
    using detail::ShadowRootReads;
    ShadowRootReads reads(850);
    auto& last=reads.unit(849);
    last.object=0u;last.geometry=true;
    last.owner={MenuWorldSourceOwnerKind::dynamic_object,17,0,0};
    last.palette.resize(1);last.palette[0][11]=-0.f;
    for(unsigned ordinal=0;ordinal<849;++ordinal) {
        auto& other=reads.unit(ordinal);
        require(!other.object && !other.geometry && other.palette.empty(),
            "different collected unit borrowed an existing owner");
        other.object=ordinal|0xdead0000u;
    }
    auto& old=reads.unit(849);
    require(old.object==0 && old.geometry && old.owner.generation==0 &&
        old.palette.size()==1 && std::bit_cast<std::uint32_t>(old.palette[0][11])==0x80000000u,
        "revisited unit lost its salted owner or exact c50 words");
    const auto before=reads.interval();
    reads.source_call();
    require(reads.interval()!=before && old.object==0 && old.palette.size()==1,
        "source call released rows still consumed by the current descriptor");
    auto& fresh=reads.unit(849);
    require(!fresh.object && !fresh.geometry && !fresh.owner.generation && fresh.palette.empty() &&
        !reads.unit(123).object,"next descriptor retained a stale live owner after a source call");
    fresh.object=0xbeef0000u;
    require(reads.unit(849).object==0xbeef0000u,"reused ordinal discarded the new object salt");
    ShadowRootReads next_root(850);
    require(!next_root.unit(849).object,"next root inherited a previous live owner");
    ShadowRootReads diagnostic(1,false);
    diagnostic.unit(0).geometry=true;
    require(!diagnostic.unit(0).geometry,"diagnostic walk reused an unchecked unit");
    rejects([&]{(void)reads.unit(850);});
    rejects([&]{(void)ShadowRootReads(851);});
    rejects([&]{(void)ShadowRootReads(0).unit(0);});
}
void ordered_shadow_plans() {
    struct Section {SourceBspRangeGeometry ranges;} section;
    struct Slot {} slot;
    using Plans=detail::ShadowOrderedPlans<Section,Slot>;
    auto& geometry=section.ranges;
    geometry.index_count=6;
    geometry.part_count=1;
    geometry.parts.resize(1);
    geometry.parts[0][8]=std::byte{6};
    geometry.parts[0][10]=std::byte{31};
    geometry.parts[0][12]=std::byte{2};
    geometry.subpart_count=33;
    geometry.subparts.resize(33);
    geometry.subparts[31][2]=std::byte{3};
    geometry.subparts[32][0]=std::byte{3};
    geometry.subparts[32][2]=std::byte{3};
    constexpr auto owner=0xf0010042u,main=0x557074u,secondary=0x559b54u;
    SourceCullDrawUnit unit{{0x41u,0x11110005u,0u,2u<<9,0x31u,main,0u,0u}};
    const Plans::Command command{0x4cbe0u,0x4d0a0u,0xf0020007u,9u<<8,0x800u,0x101u};
    SourceBspRangeArena arena{};
    // Cursor remains zero when an allocation aliases the original base.
    arena.words[0]=0x80000000u;
    arena.words[1]=1u;
    Plans plans;
    auto root=plans.take(owner);
    auto& first=root->phases[0].emplace_back();
    const auto key=Plans::Draw::key(unit,command);
    require(!first.matches(key),"New shadow plan had a bound section");
    first.select(key,section,slot);
    bool hit=false;
    const auto& built=first.resolve(unit,arena,main,hit);
    require(!hit && built.ranges.size()==1 && built.ranges[0].count==6,"Shadow range plan lost list coalescing");
    root->models.emplace_back(Plans::ModelKey{unit.words[1],2u,command});
    plans.publish(std::move(root));

    require(plans.take(owner^0x10000u)->phases[0].empty(),"Recycled object salt retained a shadow plan");
    auto next=plans.take(owner);
    require(next->phases[1].empty() && plans.take(owner)->phases[0].empty(),
        "Overlapping views or opposite phases shared a mutable plan");
    auto& draw=next->phases[0].at(0);
    require(draw.matches(key) && draw.section==&section && draw.slot==&slot,"Shadow plan lost immutable selections");
    for(unsigned n=0;n<command.size();++n) {
        auto changed=command;
        changed[n]^=1u;
        require(next->models[0]!=Plans::ModelKey{unit.words[1],2u,changed},
            "Changed model command passed its authored identity check");
        if(n==2 || n==3 || n==5)
            require(!draw.matches(Plans::Draw::key(unit,changed)),"Changed shadow part, shader or pass reused");
    }
    for(const auto n:{0u,1u,3u,5u}) {
        auto changed=unit;
        if(n==5u)changed.words[n]=0;
        else changed.words[n]^=1u;
        require(!draw.matches(Plans::Draw::key(changed,command)),"Changed shadow unit selection reused");
    }
    unit.words[4]+=4u;
    unit.words[5]=secondary+4u*510u;
    arena.words[510]=arena.words[0];
    arena.words[511]=arena.words[1];
    require(draw.matches(Plans::Draw::key(unit,command)) &&
        draw.resolve(unit,arena,secondary,hit).ranges.size()==1 && hit,
        "Equal masks at a new live context failed to reuse the selected range");
    arena.words[511]=0;
    const auto& changed=draw.resolve(unit,arena,secondary,hit);
    require(!hit && changed.ranges.size()==1 && changed.ranges[0].count==3,
        "Inactive arena tail mutation reused an old shadow range");
    arena.words[510]=0;
    require(draw.resolve(unit,arena,secondary,hit).ranges.empty() && !hit,"Empty filtered shadow range did not invalidate");
    require(draw.resolve(unit,arena,secondary,hit).ranges.empty() && hit,"Empty filtered shadow range did not persist");
    unit.words[5]+=4u;
    rejects([&]{(void)draw.resolve(unit,arena,secondary,hit);});
    unit.words[5]=main;
    unit.words[0]|=0x200u;
    draw.select(Plans::Draw::key(unit,command),section,slot);
    require(draw.resolve(unit,arena,main,hit).ranges.size()==2 && !hit,
        "Shadow triangle strip inherited coalesced triangle list ranges");
    plans.publish(std::move(next));
    for(unsigned n=0;n<32u;++n)plans.publish(plans.take(n));
    require(plans.take(owner)->phases[0].empty(),"Retained shadow plans exceeded the root bank");
}
void phase_constants() {
    MenuWorldSourceConstants base{};
    for(unsigned n=0;n<base.size();++n)base[n]={float(n),-.0f,float(n+1),std::bit_cast<float>(0x7fa12345u)};
    auto other=base;other[170][3]=19;
    SourceShadowUniforms uniforms{};
    for(unsigned n=0;n<uniforms.projection.size();++n)uniforms.projection[n][3]=float(n+100);
    for(unsigned n=0;n<uniforms.constants.size();++n)uniforms.constants[n][0]=float(n+200);
    SourceShadowMaterial first{},second{};
    for(unsigned n=0;n<16;++n) {
        first.material.program_constants[1][n][1]=float(n+300);
        second.material.program_constants[1][n][2]=float(n+400);
    }
    detail::ShadowPhaseConstants phase(uniforms);
    const auto check=[&](const auto& input,const auto& material,unsigned interval) -> MenuWorldSourceConstants& {
        const auto expected=source_shadow_raw_constants(input,material,uniforms);
        auto& current=phase.prepare(input,material,interval);
        require(!std::memcmp(expected.data(),current.data(),sizeof(expected)),
            "reused shadow constants differ from full material, camera, projection or residue bytes");
        return current;
    };
    detail::ShadowRootReads reads(1);
    auto& foreground=check(base,first,reads.interval());
    for(unsigned n=0;n<4;++n)foreground[n].fill(float(500+n));
    check(base,second,reads.interval());
    check(base,first,reads.interval());
    check(other,first,reads.interval());
    reads.source_call();
    other[172][1]=-23;uniforms.projection[5][3]=.875f;uniforms.constants[8][3]=-0.f;
    check(other,second,reads.interval());
    other[37][2]=42;check(other,first,0u);
    other[37][2]=43;check(other,first,0u);
    uniforms.texture_height=64;
    rejects([&]{(void)phase.prepare(other,first,0u);});
}
void resident_opacity() {
    using detail::ResidentShadowMaterial;
    auto resident=std::make_shared<SourceShadowMaterial>();
    auto& material=resident->material;
    material.forward_pass=true;material.forward_pass_index=0;material.passes.resize(1);
    auto& pass=material.passes[0];
    pass.program.words[10]=0x7f008180;
    material.forward_program=pass.program;
    require(ResidentShadowMaterial(resident).complete(.25f)==resident,
        "opacity-independent shadow pass lost its immutable owner");
    pass.pixel_externs.push_back({0,0,17});
    material.forward_program.words[10]=0x7fff8180;
    const auto authored=std::make_shared<const SourceShadowMaterial>(*resident);
    const ResidentShadowMaterial slot(authored);
    const auto partial=slot.complete(.25f);
    require(partial && partial!=authored && partial->material.forward_program.words[10]==0x7f408180,
        "partial opacity changed unowned combiner channels");
    require(slot.complete(.25f)==partial,"repeated completed opacity copied its material");
    const auto changed=slot.complete(.75f);
    require(changed && changed!=partial && changed->material.forward_program.words[10]!=0x7f408180 &&
        slot.complete(.75f)==changed,"changed opacity kept an obsolete completed pass");
    require(slot.complete(1.f)==authored &&
        partial->material.forward_program.words[10]==0x7f408180,
        "another root overwrote the completed opacity");
    rejects([&]{(void)slot.complete(std::numeric_limits<float>::quiet_NaN());});
    require(slot.complete(.75f)==changed,"a rejected opacity changed the last admitted pass");
    for(unsigned pair=0;pair<8;++pair)
        require(slot.complete(.25f)==partial && slot.complete(.75f)==changed,
            "alternating shadow roots rebuilt their immutable completed passes");
    const auto third=slot.complete(.5f);
    require(third && third!=partial && third!=changed && slot.complete(.75f)==changed,
        "third opacity evicted the wrong shadow pass");
    const auto rebuilt=slot.complete(.25f);
    require(rebuilt && rebuilt!=partial &&
        rebuilt->material.forward_program.words==partial->material.forward_program.words &&
        partial->material.forward_program.words[10]==0x7f408180,
        "bounded opacity eviction retained a third entry or mutated an outstanding root");
    material.texture_states[0].color_sign=0x80000000u;
    require(!ResidentShadowMaterial(resident).complete(1.f),"signed texture conversion was skipped");
    material.texture_states[0].color_sign=0;
    material.animated_textures[0].resize(2);
    require(!ResidentShadowMaterial(resident).complete(1.f),"animated pass lost its live bitmap owner");
}
void bitmap_frame_dependencies() {
    // Literal Waterworks banshee_oil_cab frame curve and selector, with two
    // independently supplied object inputs. This exercises the shared sampler,
    // not a fabricated native World or a successful receipt issuer.
    Material material;material.forward_pass=true;material.forward_pass_index=0;
    material.passes.resize(1);material.bitmaps.resize(1);
    auto& pass=material.passes[0];pass.textures.push_back({0,0,0,0});
    pass.bitmap_remaps.push_back({0,0,0});
    auto& animation=material.animation;animation.tables=std::make_shared<ShaderFunctionTables>();
    animation.passes.push_back({512});animation.implementations.push_back({{512},{},{}});
    animation.mappings.push_back({0,0,0});animation.parameters.push_back({512});
    animation.references.push_back({0,0});
    const std::array<std::uint32_t,5> curve{0x00020000u,0u,0x3f800000u,0u,0u};
    const auto bytes=std::as_bytes(std::span(curve));
    animation.overlays.push_back({0x11001e4du,0,1.f,{bytes.begin(),bytes.end()}});
    material.animated_textures[0].resize(2);
    for(unsigned owner=0;owner<2;++owner) {
        std::vector<std::uint32_t> calls;
        const ShaderInput input=[&](auto name) {
            calls.push_back(name);return name==0x11001e4du?float(owner):1.f;
        };
        const auto selected=source_shadow_bitmap_frames(material,input);
        require(selected[0]==owner && material.texture_frames[0]==0,
            "shadow frame selection shared another object's mutable image state");
        require(calls==std::vector<std::uint32_t>{0x11001e4du,0},
            "shadow frame selection changed its actual input/range sample order");
        require(selected==animate_bitmap_frames(bitmap_frame_animations(material),37.,input,material.texture_frames),
            "shadow frame selection differs from the existing original bitmap evaluator");
    }
    rejects([&]{auto bad=material;bad.animation.overlays[0].input=0;
        (void)source_shadow_bitmap_frames(bad,{});});
    rejects([&]{auto bad=material;bad.animation.implementations[0].vertex_constants={512};
        (void)source_shadow_bitmap_frames(bad,{});});
    rejects([&]{auto bad=material;bad.animation.references[0].transform=10;
        (void)source_shadow_bitmap_frames(bad,{});});
    auto unbound=material;unbound.passes[0].textures[0].parameter=1;
    unbound.passes[0].bitmap_remaps[0].destination=1;
    require(source_shadow_bitmap_frames(unbound,[](auto)->float {
        throw FormatError("unbound shadow bitmap property sampled an unrelated input");
    })==unbound.texture_frames,"unbound shadow bitmap property changed a resident frame");
}
void same_packets(std::span<const SourceShadowRawDraw> expected,
    std::span<const SourceShadowRawDraw> delayed) {
    require(delayed.size()==expected.size(),"sealed shadow phase changed its emitted draw count");
    for(std::size_t index=0;index<expected.size();++index) {
        const auto &a=expected[index],&b=delayed[index];
        const auto &x=a.command,&y=b.command;
        require(x.phase==y.phase && x.root_owner==y.root_owner && x.bank==y.bank &&
            x.category==y.category && x.layer==y.layer && x.sorted_ordinal==y.sorted_ordinal &&
            x.unit_ordinal==y.unit_ordinal && x.descriptor==y.descriptor && x.command==y.command &&
            x.unit==y.unit && x.geometry_owner==y.geometry_owner,
            "sealed shadow lost the actual ordered descriptor or salted owner");
        require(a.material_slot==b.material_slot && a.authored==b.authored &&
            a.pass.choice()==b.pass.choice() && a.pass.implementation_record()==b.pass.implementation_record() &&
            a.pass.metadata_reads()==b.pass.metadata_reads() && a.program.words==b.program.words &&
            a.program.fragment_offsets==b.program.fragment_offsets &&
            !std::memcmp(&a.constants,&b.constants,sizeof(a.constants)),
            "sealed shadow changed the selected pass, material or program");
        const auto &p=a.source.draw(),&q=b.source.draw();
        require(p.geometry==q.geometry && p.part==q.part && p.topology==q.topology && p.range==q.range &&
            p.object_rows==q.object_rows && a.source.owner()==b.source.owner() &&
            a.source.declaration()==b.source.declaration() &&
            std::ranges::equal(a.source.program_bytes(),b.source.program_bytes()) &&
            !std::memcmp(a.source.constants().data(),b.source.constants().data(),sizeof(MenuWorldSourceConstants)),
            "sealed shadow changed the range, camera, palette or retained constants");
        require(a.controls.cull==b.controls.cull && a.controls.depth_clamp==b.controls.depth_clamp &&
            a.controls.surface_clip==b.controls.surface_clip && a.raster.regions==b.raster.regions &&
            a.raster.window_exclusive==b.raster.window_exclusive &&
            a.raster.depth_factor_offset==b.raster.depth_factor_offset &&
            a.raster.surface_scale==b.raster.surface_scale && a.raster.stencil.enabled==b.raster.stencil.enabled &&
            a.raster.stencil.values==b.raster.stencil.values && a.raster.source_stencil_mode==b.raster.source_stencil_mode &&
            a.clip_range==b.clip_range && a.fog_parameters==b.fog_parameters && a.surface_size==b.surface_size,
            "sealed shadow borrowed later phase controls");
    }
}
void packet_ranges(std::span<const SourceShadowRawDraw> draws,const SourceShadowUniforms& uniforms) {
    using Range=MenuWorldSourceIndexRange;
    const auto found=std::ranges::find_if(draws,[](const auto& draw) {
        return draw.source.draw().topology==MenuWorldSourceTopology::triangle_strip &&
            draw.source.draw().index_range().count>=6;
    });
    require(found!=draws.end(),"shadow packet controls need a real strip with two nonempty ranges");
    const auto& raw=*found;
    const auto first=raw.source.draw().index_range().first;
    // Explicit CPU controls on the admitted geometry. Include the original
    // zero-count skip and validated short strips before and after real work.
    const auto append=[&](detail::ShadowDrawPackets& packets,
        std::optional<std::span<const Range>> ranges,SourceShadowRawCommandTu15 command) {
        SourceShadowScenePhaseInput input{raw.source.constants(),raw.controls,raw.raster,
            raw.clip_range,raw.fog_parameters,raw.surface_size};
        return packets.append(raw.material_slot,*raw.authored,raw.pass,raw.source,std::move(command),
            input,input.clip_range,raw.bitmap_frame_owner,raw.entry_owner,ranges);
    };
    detail::ShadowDrawPackets packets;
    const std::array empty{Range{~0u,0},Range{first,2}};
    require(!append(packets,empty,raw.command) && packets.empty(),
        "empty shadow descriptor acquired a receiver draw");
    std::array selected{Range{first+3,3},Range{~0u,0},Range{first,3},Range{first,1}};
    require(append(packets,selected,raw.command) && !packets.empty(),
        "sealed shadow filtered the nonempty ranges");
    selected.fill({~0u,1});
    // An independently bound range must not inherit earlier fan-out.
    require(append(packets,{},raw.command),"independent shadow binding disappeared");
    std::vector<SourceShadowRawDraw> emitted;
    std::move(packets).finish(emitted,uniforms);
    require(emitted.size()==3 && emitted[0].source.draw().index_range()==Range{first+3,3} &&
        emitted[1].source.draw().index_range()==Range{first,3} &&
        emitted[2].source.draw().index_range()==raw.source.draw().index_range(),
        "sealed shadow borrowed the arena or reordered filtered ranges");
    rejects([&] {detail::ShadowDrawPackets bad;append(bad,selected,raw.command);});
    rejects([&] {
        detail::ShadowDrawPackets bad;
        auto command=raw.command;command.descriptor[4]^=4;
        append(bad,{},command);
        std::vector<SourceShadowRawDraw> result;
        std::move(bad).finish(result,uniforms);
    });
}
}
int main(int argc,char **argv) {try {
    static_assert(std::is_nothrow_copy_constructible_v<SourceShadowRawPassOwnerTu15>);
    static_assert(std::is_nothrow_move_constructible_v<SourceShadowSealedRoot> &&
        std::is_nothrow_move_assignable_v<SourceShadowSealedRoot> &&
        !std::is_copy_constructible_v<SourceShadowSealedRoot> &&
        !std::is_copy_assignable_v<SourceShadowSealedRoot>);
    static_assert(std::is_nothrow_move_constructible_v<SourceShadowScene::PacketJob> &&
        !std::is_copy_constructible_v<SourceShadowScene::PacketJob> &&
        !std::is_constructible_v<SourceShadowScene::PacketJob,SourceShadowSealedRoot&&>);
    using Draft=SourceShadowScene::PacketJob::Draft;
    static_assert(std::is_nothrow_move_constructible_v<Draft> &&
        !std::is_copy_constructible_v<Draft> && !std::is_default_constructible_v<Draft>);
    root_local_reads();
    ordered_shadow_plans();
    phase_constants();
    bitmap_frame_dependencies();
    resident_opacity();
    const auto root=std::filesystem::path(HALO2_SOURCE_DIR);
    const auto map=argc>1?std::filesystem::path(argv[1]):root/"assets/disc/maps/lockout.map";
    if(!std::filesystem::exists(map))return 77;
    Cache cache(map);
    // Provenance and hashes are retained beside the3188-byte fixture. It
    // contains actual v21 native descriptors/commands/units, mask arena,
    // current model palettes and instance transform. The60 uniform words
    // are independently computed by unchanged OG Xbox TU1.5 instructions.
    std::ifstream file(root/"tests/fixtures/shadow_raw_tu15_native_v21.bin",std::ios::binary);
    require(bool(file),"raw shadow fixture missing");
    const auto header=read<std::array<std::uint32_t,7>>(file);
    require(header[0]==0x53524853 && header[1]==1 && header[2]==18,"raw shadow fixture version changed");
    SourceShadowUniforms uniforms;
    uniforms.projection=read<std::array<ShaderVector,6>>(file);
    uniforms.constants=read<std::array<ShaderVector,9>>(file);
    uniforms.opacity=std::bit_cast<float>(header[6]);
    SourceBspRangeArena arena;require(header[4]<=arena.words.size(),"raw shadow mask arena exceeds capacity");
    arena.used=std::uint16_t(header[4]);
    require(bool(file.read(reinterpret_cast<char*>(arena.words.data()),header[4]*4)),"raw shadow mask arena truncated");
    std::deque<SourceShadowMaterial> completed;
    std::vector<std::shared_ptr<const MenuWorldSourcePass>> passes;
    std::array<detail::ShadowDrawPackets,2> delayed;
    std::array<std::array<detail::ShadowDrawPackets,2>,3> workers;
    std::vector<SourceShadowRawDraw> draws;
    MenuWorldSourceBindingCache bindings(cache);
    unsigned generate=0,apply=0,matrices=0,ranges=0,reused=0;
    for(unsigned record=0;record<header[2];++record) {
        const auto info=read<std::array<std::uint32_t,5>>(file);
        SourceShadowRawCommandTu15 proof;
        proof.phase=info[0]?SourceShadowPhase::Apply:SourceShadowPhase::Generate;
        proof.root_owner=header[5];proof.bank=info[0]?0x4ce280:0x4ce298;
        proof.category=info[0]?1:2;proof.layer=info[0]?11:10;
        proof.sorted_ordinal=info[1];proof.unit_ordinal=info[2];
        proof.descriptor=read<std::array<std::uint32_t,6>>(file);
        proof.command=read<std::array<std::uint32_t,6>>(file);
        proof.unit=read<std::array<std::uint32_t,8>>(file);
        std::vector<std::array<float,12>> palette(info[4]);
        if(!palette.empty())require(bool(file.read(reinterpret_cast<char*>(palette.data()),palette.size()*48)),"raw shadow current palette truncated");
        matrices+=unsigned(palette.size());
        const auto &c=proof.command;const auto &u=proof.unit;
        const bool model=u[1]!=0xffffffffu,instance=!model && (u[0]&0x1000u);
        std::shared_ptr<const MenuWorldSourceSection> geometry;
        SourceBspRangeGeometry range_geometry;
        if(model) {
            geometry=std::make_shared<const MenuWorldSourceSection>(load_menu_world_source_model_section(cache,u[1],u[3]>>9&511u));
            range_geometry=source_model_range_geometry(*geometry);
            proof.geometry_owner={MenuWorldSourceOwnerKind::dynamic_object,u[1],info[3]&65535u,info[3]};
        } else {
            const auto kind=instance?MenuWorldSourceSectionKind::bsp_instance_definition:MenuWorldSourceSectionKind::bsp_cluster;
            const auto section=instance?load_menu_world_source_bsp_owner(cache,0,u[3]>>18&2047u).section:(u[3]>>9&511u);
            geometry=std::make_shared<const MenuWorldSourceSection>(load_menu_world_source_bsp_section(cache,0,kind,section));
            range_geometry=source_bsp_range_geometry(*geometry);
            proof.geometry_owner={instance?MenuWorldSourceOwnerKind::bsp_instance:MenuWorldSourceOwnerKind::bsp_cluster,
                geometry->owner_datum(),instance?(u[3]>>18&2047u):section,{}};
        }
        auto authored=cache.load_material(c[2]);authored.selected_shader_lod=(c[5]>>8)&255u;
        auto materials=prepare_shadow_material(cache,authored,proof.phase,model,false,uniforms.opacity);
        require((c[5]&255u)<materials.size(),"actual native shadow pass is not authored");
        completed.push_back(std::move(materials[c[5]&255u]));
        const auto &material=completed.back();
        if(materials.size()==1) {
            auto preload=prepare_shadow_material(cache,authored,proof.phase,model,false,1.f);
            auto resident=std::make_shared<const SourceShadowMaterial>(std::move(preload.at(0)));
            const detail::ResidentShadowMaterial slot(resident);
            if(auto bound=slot.complete(uniforms.opacity)) {
                require(slot.complete(uniforms.opacity)==bound,"shadow slot copied identical program bytes");
                const auto& actual=bound->material;
                const auto& expected=material.material;
                require(actual.forward_program.words==expected.forward_program.words &&
                    actual.forward_program.fragment_offsets==expected.forward_program.fragment_offsets &&
                    !std::memcmp(&actual.program_constants,&expected.program_constants,sizeof(actual.program_constants)) &&
                    actual.texture_frames==expected.texture_frames && bound->external_targets==material.external_targets,
                    "resident shadow completion differs from full authored preparation");
                ++reused;
            }
        }
        const auto pass=load_menu_world_source_pass(cache,c[2],{(c[5]>>8)&255u,proof.layer,c[5]&255u,info[0]?4u:0u});
        require(pass.implementation_address()==proof.descriptor[4],"actual native/cache implementation namespaces differ");
        const auto retained=[&] {
            const detail::ResidentShadowPass slot(pass);
            auto proof=slot.share();
            require(proof.get()==&slot.selected().pass() && proof==slot.share() && proof.get()!=&pass,
                "shadow pass did not share its own immutable slot");
            return proof;
        }();
        require(&retained->cache_owner()==&cache && retained->choice()==pass.choice() &&
            retained->implementation_address()==proof.descriptor[4] &&
            retained->implementation_record()==pass.implementation_record() &&
            retained->metadata_reads()==pass.metadata_reads(),
            "outstanding shadow command lost its exact pass when the scene slot expired");
        MenuWorldSourceConstants previous;
        for(unsigned i=0;i<previous.size();++i)for(unsigned component=0;component<4;++component)
            previous[i][component]=std::bit_cast<float>(0x3f000000u+i*4+component);
        previous[37]={std::bit_cast<float>(0x7fa12345u),-0.0f,17,19};
        const auto constants=source_shadow_raw_constants(previous,material,uniforms);
        require(!std::memcmp(previous.data(),constants.data(),18*sizeof(ShaderVector)) &&
            !std::memcmp(previous.data()+37,constants.data()+37,3*sizeof(ShaderVector)) &&
            !std::memcmp(previous.data()+49,constants.data()+49,143*sizeof(ShaderVector)),
            "raw shadow changed unowned camera/projection-gap/caller constants");
        const auto selected=source_effect_light_part_ranges(SourceCullDrawUnit{u},range_geometry,c[3]&255u,arena,header[3]);
        // These are explicit CPU admission controls. The captured game bank
        // owns no SDK surface/clip state; this test makes no GPU-caller claim.
        MenuWorldRasterPacket raster{};raster.surface_scale={1,1};
        raster.depth_factor_offset=info[0]?std::array<float,2>{0,0}:std::array<float,2>{2,550};
        raster.regions.fill({0,0,961,541});
        const auto surface=info[0]?std::array<float,2>{960,540}:std::array<float,2>{128,128};
        const auto surface_clip=info[0]?std::array<std::uint32_t,4>{0,0,960,540}:
            std::array<std::uint32_t,4>{0,0,128,128};
        auto whole=model || instance?menu_world_source_draw(geometry,c[3]&255u,selected.topology,palette):
            menu_world_source_cluster_draw(geometry,c[3]&255u,selected.topology);
        const auto prepared=bindings.bind(proof.geometry_owner,std::move(whole),
            pass.vertex_shader(),proof.descriptor[2]&65535u,constants);
        passes.push_back(retained);
        SourceShadowScenePhaseInput input{previous,{0,true,surface_clip},raster,
            {0,16777215,0.01f,1024},{1,1},surface};
        delayed.at(info[0]).append(record,material,*passes.back(),prepared,proof,input,
            input.clip_range,{},{},selected.ranges);
        for(unsigned job=0;job<workers.size();++job) {
            auto checked=proof;
            if(job==1+info[0])checked.descriptor[4]^=4;
            workers[job].at(info[0]).append(record,material,*passes.back(),prepared,std::move(checked),
                input,input.clip_range,{},{},selected.ranges);
        }
        input={};
        for(const auto range:selected.ranges) {
            if(!range.count)continue;
            auto source_draw=model || instance?menu_world_source_draw(geometry,c[3]&255u,selected.topology,palette,range):
                menu_world_source_cluster_draw(geometry,c[3]&255u,selected.topology,range);
            auto binding=menu_world_source_binding_class(cache,proof.geometry_owner,std::move(source_draw),
                pass.vertex_shader(),proof.descriptor[2]&65535u,constants);
            auto ranged=prepared;
            ranged.set_index_range(range);
            require(!prepared.draw().range && ranged.draw().index_range()==binding.draw().index_range() &&
                ranged.draw().object_rows==binding.draw().object_rows && ranged.owner()==binding.owner() &&
                ranged.declaration()==binding.declaration() &&
                std::ranges::equal(ranged.program_bytes(),binding.program_bytes()) &&
                !std::memcmp(ranged.constants().data(),binding.constants().data(),sizeof(MenuWorldSourceConstants)),
                "shadow subrange differs from the independent raw binding");
            const auto raw=source_shadow_raw_draw(record,material,pass,std::move(ranged),proof,uniforms,
                {0,true,surface_clip},raster,{0,16777215,0.01f,1024},{1,1},surface);
            validate_source_shadow_raw_draw(raw,proof.phase,uniforms);
            require(raw.source.draw().object_rows==palette,"raw shadow discarded actual current palette");
            rejects([&]{auto bad=raw;bad.command.descriptor[4]^=4;validate_source_shadow_raw_draw(bad,proof.phase,uniforms);});
            rejects([&]{auto bad=raw;bad.command.descriptor[2]^=1;validate_source_shadow_raw_draw(bad,proof.phase,uniforms);});
            rejects([&]{auto bad=raw;bad.command.command[2]^=1;validate_source_shadow_raw_draw(bad,proof.phase,uniforms);});
            rejects([&]{auto bad=raw;bad.command.geometry_owner.ordinal^=1;validate_source_shadow_raw_draw(bad,proof.phase,uniforms);});
            rejects([&]{auto bad=raw;bad.command.unit[4]^=4;validate_source_shadow_raw_draw(bad,proof.phase,uniforms);});
            rejects([&]{auto bad=raw;bad.controls.depth_clamp=false;validate_source_shadow_raw_draw(bad,proof.phase,uniforms);});
            rejects([&]{auto bad=raw;bad.raster.source_stencil_mode=1;validate_source_shadow_raw_draw(bad,proof.phase,uniforms);});
            rejects([&]{auto bad=raw;bad.surface_size[0]=std::numeric_limits<float>::quiet_NaN();validate_source_shadow_raw_draw(bad,proof.phase,uniforms);});
            rejects([&]{auto bad=uniforms;bad.projection[0][0]+=1;validate_source_shadow_raw_draw(raw,proof.phase,bad);});
            rejects([&]{auto bad=uniforms;bad.projection.back()[3]+=1;validate_source_shadow_raw_draw(raw,proof.phase,bad);});
            rejects([&]{auto bad=uniforms;bad.constants.back()[3]+=1;validate_source_shadow_raw_draw(raw,proof.phase,bad);});
            rejects([&]{auto bad=uniforms;bad.texture_width=64;validate_source_shadow_raw_draw(raw,proof.phase,bad);});
            rejects([&]{validate_source_shadow_raw_draw(raw,info[0]?SourceShadowPhase::Generate:SourceShadowPhase::Apply,uniforms);});
            if(raw.source.declaration().class_index)rejects([&]{
                auto packed=material;packed.material.vertex_declaration=raw.source.declaration();
                packed.material.passes[packed.material.forward_pass_index].vertex_declaration=raw.source.declaration();
                validate_source_shadow_plan_material(packed,proof.phase);
            });
            draws.push_back(raw);++ranges;
        }
        if(info[0])++apply;else ++generate;
    }
    require(file.peek()==std::ifstream::traits_type::eof(),"raw shadow fixture has trailing bytes");
    require(generate==6 && apply==12 && matrices==21 && ranges>=18,"raw shadow fixture scope changed");
    require(reused>0,"raw shadow fixture lost resident completion coverage");
    rejects([&]{validate_source_shadow_raw_material(completed.front(),static_cast<SourceShadowPhase>(2));});
    rejects([&]{validate_source_shadow_raw_draw(draws.front(),static_cast<SourceShadowPhase>(2),uniforms);});
    std::vector<SourceShadowRawDraw> casters,receivers;
    for(const auto &draw:draws)(draw.command.phase==SourceShadowPhase::Generate?casters:receivers).push_back(draw);
    for(const auto *sample:{&casters.front(),&receivers.front()}) {
        for(const auto& [bank,row]:std::array<std::pair<unsigned,unsigned>,6>{{
            {0,0},{0,15},{1,0},{1,12},{1,13},{1,15}}})rejects([&] {
                auto bad=*sample;auto& word=bad.constants[bank][row][3];
                word=std::bit_cast<float>(std::bit_cast<std::uint32_t>(word)^0x80000000u);
                validate_source_shadow_raw_draw(bad,bad.command.phase,uniforms);
            });
        rejects([&]{auto bad=*sample;bad.command.unit[0]|=0x800u;
            validate_source_shadow_raw_draw(bad,bad.command.phase,uniforms);});
        for(unsigned fade=0;fade<256;++fade) {
            auto fading=*sample;fading.command.unit[6]=(fading.command.unit[6]&~0x00ff0000u)|(fade<<16);
            validate_source_shadow_raw_draw(fading,fading.command.phase,uniforms);
            require(!source_shadow_raw_entry_stipple_tu15(fading.command.layer),
                "Native shadow entry alpha enabled the disabled layer stipple state");
        }
        rejects([&]{auto bad=*sample;bad.controls.surface_clip[2]=0;
            validate_source_shadow_raw_draw(bad,bad.command.phase,uniforms);});
        rejects([&]{auto bad=*sample;bad.controls.surface_clip[0]=0xffffffffu;
            validate_source_shadow_raw_draw(bad,bad.command.phase,uniforms);});
    }
    std::vector<SourceShadowRawPlanMaterial> resident;
    for(unsigned n=0;n<completed.size();++n)resident.push_back({n,&completed[n]});
    SourceShadowRawPlanRoot shadow_root;
    shadow_root.root_owner=header[5];shadow_root.uniforms=uniforms;
    shadow_root.command_masks={0x13c0e,0x13c0a}; // Actual v21 bank header[2].
    shadow_root.casters=casters;shadow_root.receivers=receivers;
    SourceShadowRawPlan plan;
    std::copy_n(draws.front().source.constants().begin(),12,plan.camera.begin());
    plan.roots={&shadow_root,1};
    const auto stats=validate_source_shadow_raw_plan(plan,resident);
    require(stats.roots==1 && stats.caster_draws==casters.size() &&
        stats.receiver_draws==receivers.size() && stats.indices>0,
        "raw shadow plan lost actual descriptor/range counts");
    {
        // The live descriptor, palette and phase locals are all gone. Only
        // immutable scene resources and the completed materials remain.
        arena={};
        std::vector<SourceShadowRawDraw> a,b;
        // Each attempt keeps private output. Both failed phases must be
        // replayable and the final one-shot must still see the same input.
        std::array<std::optional<detail::ShadowPacketResult>,3> drafts,retries,results;
        std::array<std::jthread,3> threads;
        for(unsigned job=0;job<workers.size();++job)
            threads[job]=std::jthread([&,job]{
                drafts[job].emplace(std::as_const(workers[job]),uniforms);
                retries[job].emplace(std::as_const(workers[job]),uniforms);
                results[job].emplace(workers[job],uniforms);
            });
        std::move(delayed[0]).finish(a,uniforms);
        std::move(delayed[1]).finish(b,uniforms);
        for(auto& worker:threads)worker.join();
        passes.clear();
        same_packets(casters,a);same_packets(receivers,b);
        std::vector<SourceShadowRawDraw> generated,applied;
        for(auto* attempt:{&drafts,&retries,&results}) {
            std::move(*(*attempt)[0]).publish(generated,applied);
            same_packets(casters,generated);same_packets(receivers,applied);
            for(unsigned failed:{1u,2u}) {
                rejects([&]{std::move(*(*attempt)[failed]).publish(generated,applied);});
                same_packets(casters,generated);same_packets(receivers,applied);
            }
        }
        auto completed_root=shadow_root;completed_root.casters=a;completed_root.receivers=b;
        auto p=plan;p.roots={&completed_root,1};
        require(validate_source_shadow_raw_plan(p,resident).indices==stats.indices,
            "sealed shadow did not pass the independent raw plan validator");
        packet_ranges(draws,uniforms);
    }
    {
        auto shifted=resident;
        auto a=casters,b=receivers;
        const auto first=std::numeric_limits<unsigned>::max()-unsigned(shifted.size()-1);
        for(auto& row:shifted)row.material_slot+=first;
        for(auto* bank:{&a,&b})for(auto& draw:*bank)draw.material_slot+=first;
        auto root=shadow_root;root.casters=a;root.receivers=b;
        auto p=plan;p.roots={&root,1};
        require(validate_source_shadow_raw_plan(p,shifted).indices==stats.indices,
            "nonzero contiguous shadow slot bank lost a submitted range");
        std::reverse(shifted.begin(),shifted.end());
        require(validate_source_shadow_raw_plan(p,shifted).indices==stats.indices,
            "unordered shadow slot lookup differs from contiguous lookup");
        rejects([&]{auto duplicate=shifted;duplicate.push_back(shifted.front());
            validate_source_shadow_raw_plan(p,duplicate);});
        rejects([&]{auto missing=shifted;missing.front().authored=nullptr;
            validate_source_shadow_raw_plan(p,missing);});
    }
    rejects([&]{auto bad=casters.front();auto material=*bad.authored;
        material.material.animated_textures[0].resize(2);bad.authored=&material;
        validate_source_shadow_raw_draw(bad,SourceShadowPhase::Generate,uniforms);});
    rejects([&]{auto bad=casters.front();auto material=*bad.authored;
        material.material.animated_textures[0].resize(2);material.material.texture_frames[0]=2;bad.authored=&material;
        validate_source_shadow_raw_draw(bad,SourceShadowPhase::Generate,uniforms);});
    rejects([&]{auto bad=plan;bad.camera[0][0]+=1;validate_source_shadow_raw_plan(bad,resident);});
    rejects([&]{auto bad=shadow_root;bad.root_owner^=1;auto p=plan;p.roots={&bad,1};validate_source_shadow_raw_plan(p,resident);});
    rejects([&]{auto bad=resident;bad.erase(bad.begin());validate_source_shadow_raw_plan(plan,bad);});
    rejects([&]{auto bad=resident;bad.push_back(bad.front());validate_source_shadow_raw_plan(plan,bad);});
    rejects([&]{auto bad=resident;bad.front().authored=&completed[1];validate_source_shadow_raw_plan(plan,bad);});
    const auto receiver_slot=receivers.front().material_slot;
    const auto receiver_resident=std::find_if(resident.begin(),resident.end(),
        [&](const auto &entry){return entry.material_slot==receiver_slot;});
    require(receiver_resident!=resident.end() && receiver_resident->authored->external_targets[0]==10 &&
        receiver_resident->authored->external_targets[1]==0 &&
        !receiver_resident->authored->material.detail.pixels.empty(),
        "raw shadow image control lacks actual resident receiver stage1");
    const auto receiver_index=std::size_t(receiver_resident-resident.begin());
    {
        auto pair=std::array{receivers.front(),receivers.front()};
        auto root=shadow_root;root.receivers=pair;
        auto p=plan;p.roots={&root,1};
        require(validate_source_shadow_raw_plan(p,resident).receiver_draws==2,
            "repeated ranges lost a draw sharing the same resident material");
        auto changed=*pair[1].authored;++changed.material.detail.width;
        rejects([&]{auto bad=resident;bad[receiver_index].authored=&changed;
            validate_source_shadow_raw_plan(p,bad);});
        pair[1].authored=&changed;
        rejects([&]{validate_source_shadow_raw_plan(p,resident);});
        pair[1].authored=pair[0].authored;
        pair[1].material_slot=std::numeric_limits<unsigned>::max();
        rejects([&]{validate_source_shadow_raw_plan(p,resident);});
        pair[1].material_slot=pair[0].material_slot;
        pair[1].command.descriptor[4]^=4;
        rejects([&]{validate_source_shadow_raw_plan(p,resident);});
    }
    rejects([&]{auto altered=*receiver_resident->authored;++altered.material.detail.width;
        auto bad=resident;bad[receiver_index].authored=&altered;validate_source_shadow_raw_plan(plan,bad);});
    auto external_placeholder=*receiver_resident->authored;++external_placeholder.material.diffuse.width;
    auto external_residency=resident;external_residency[receiver_index].authored=&external_placeholder;
    require(validate_source_shadow_raw_plan(plan,external_residency).indices==stats.indices,
        "raw shadow external target10 incorrectly requires its unused resident placeholder");
    rejects([&]{auto reordered=casters;std::swap(reordered.front(),reordered.back());
        auto bad=shadow_root;bad.casters=reordered;auto p=plan;p.roots={&bad,1};validate_source_shadow_raw_plan(p,resident);});
    rejects([&]{auto repeated=casters;repeated[1].command.sorted_ordinal=repeated[0].command.sorted_ordinal;
        auto bad=shadow_root;bad.casters=repeated;auto p=plan;p.roots={&bad,1};validate_source_shadow_raw_plan(p,resident);});
    rejects([&]{auto bad=shadow_root;bad.command_masks[0]=0;
        auto p=plan;p.roots={&bad,1};validate_source_shadow_raw_plan(p,resident);});
    auto empty=shadow_root;empty.casters={};empty.receivers={};
    auto empty_plan=plan;empty_plan.roots={&empty,1};
    require(validate_source_shadow_raw_plan(empty_plan,resident).roots==1,
        "active source command masks lost original empty clear/filter/application chronology");
    empty.command_masks={};
    require(validate_source_shadow_raw_plan(empty_plan,resident).roots==0,
        "inactive original command masks admitted a shadow phase");
    // Dynamic completed pixel/vertex constants are draw data, not a new
    // immutable residency key. The literal selected pass remains unchanged.
    auto changed_resident=completed.front();
    changed_resident.material.forward_program.words[43]^=1;
    changed_resident.material.program_constants[1][0][0]+=1;
    auto dynamic_residency=resident;dynamic_residency.front().authored=&changed_resident;
    require(validate_source_shadow_raw_plan(plan,dynamic_residency).indices==stats.indices,
        "raw shadow residency conflated dynamic constants with static pass identity");
    std::cout<<generate<<" actual caster / "<<apply<<" receiver descriptors joined to literal metadata; "
        <<matrices<<" captured palette matrices; "<<ranges<<" original ordered ranges; "<<rejected
        <<" rejected controls; raw plan camera/residency/order/empty-phase checks passed. "
        <<"CPU admission only; declared raster/clip/surface controls.\n";
    return 0;
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}}
