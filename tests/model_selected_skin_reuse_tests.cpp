#include "halo2/source_live_model_geometry_tu15.hpp"
#include "rendering/models/model_frame_pose_cache.hpp"
#include "rendering/models/retained_model_draws.hpp"
#include "gameplay/objects/selected_object_section.hpp"
#include <algorithm>
#include <bit>
#include <cerrno>
#include <ctime>
#include <iostream>
#include <optional>
#include <string>

using namespace halo2;
namespace {
void need(bool value,const char *message) {if(!value)throw FormatError(message);}
void equal(std::span<const Vertex> a,std::span<const Vertex> b) {
    need(a.size()==b.size() && (a.empty() || !std::memcmp(a.data(),b.data(),a.size_bytes())),
         "Selected skin changed complete vertex bytes/order");
}
struct Environment {
    const char *name;std::optional<std::string> previous;
    explicit Environment(const char *n):name(n) {if(const auto *p=std::getenv(name))previous=p;set(false);}
    void set(bool on) {
#ifdef _WIN32
        _putenv_s(name,on?"1":"");
#else
        if(on)setenv(name,"1",1);else unsetenv(name);
#endif
    }
    ~Environment() {
#ifdef _WIN32
        _putenv_s(name,previous?previous->c_str():"");
#else
        if(previous)setenv(name,previous->c_str(),1);else unsetenv(name);
#endif
    }
};
struct Fp {
    std::fenv_t env{};unsigned mxcsr{};std::uint16_t control{},status{};int error{};
    static Fp get() {
        Fp out;out.error=errno;std::fegetenv(&out.env);out.mxcsr=_mm_getcsr();
        asm volatile("fnstcw %0\n\tfnstsw %1":"=m"(out.control),"=m"(out.status)::"memory");
        return out;
    }
    void restore()const {std::fesetenv(&env);_mm_setcsr(mxcsr);errno=error;}
    bool same(const Fp &b)const {return mxcsr==b.mxcsr && control==b.control && status==b.status && error==b.error;}
};
struct RestoreFp {Fp original=Fp::get();~RestoreFp(){original.restore();}};
RenderModel model(unsigned count=24,unsigned special=0) {
    RenderModel m;m.bones.resize(1);m.bones[0].inverse={1,0,0,0,1,0,0,0,1,0,0,0};
    for(unsigned n=0;n<count;++n) {
        Vertex v{};v.position={.1f+float(n)*.03125f,.2f,.3f};v.normal={.33f,.66f,.99f};
        v.tangent={.25f,.75f,.125f};v.binormal={.375f,.625f,.875f};
        v.color={.7f,.4f,.2f};v.uv={.3f,.6f};v.lightmap_uv={.1f,.9f};
        v.material=n%5;v.source_section=n%3;v.source_part=n;v.lightmap=n%7;
        v.bsp_cluster=-1;v.incident={.3f,.2f,.7f};v.source_local_position=v.position;
        if(special==1)v.position.x=std::bit_cast<float>(0x7f800001u);
        if(special==2)v.position.x=std::bit_cast<float>(0x00000001u);
        m.mesh.vertices.push_back(v);m.skin.emplace_back();m.skin.back().weights={.37f,0,0,0};
    }
    return m;
}
std::array<Transform,1> nodes() {
    Transform n;n.scale=1.1f;n.position={.13f,.27f,.41f};return {n};
}
void fp_contract() {
    RestoreFp saved;unsigned cases{},hits{},rebuilds{};
    for(unsigned special=0;special<3;++special) {
        const auto m=model(24,special);const auto world=nodes();
        for(int round:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO})
        for(unsigned mode:{0u,0x40u,0x8000u,0x8040u})
        for(unsigned flags:{0u,1u,2u,4u,8u,16u,32u,63u}) {
            saved.original.restore();need(std::fesetround(round)==0,"Set skin rounding control");
            std::feclearexcept(FE_ALL_EXCEPT);_mm_setcsr((_mm_getcsr()&~0x8040u&~0x3fu)|mode|flags|0x1f80u);errno=EDOM;
            const auto initial=Fp::get();ModelWorldPoseCache cache;cache.update(m,world);
            initial.restore();const auto expected=skin_model_world_nodes(m,world);const auto expected_fp=Fp::get();
            initial.restore();const auto actual=cache.update_preserving_effects(m,world);const auto actual_fp=Fp::get();
            equal(expected,actual.vertices);need(expected_fp.same(actual_fp),"Strict skin changed terminal SSE/x87/errno state");
            if(actual.reused)++hits;else ++rebuilds;
            const auto repeated=cache.update_preserving_effects(m,world);const auto repeated_fp=Fp::get();
            need(repeated.reused,"Effects already present did not admit exact skin reuse");
            equal(expected,repeated.vertices);need(actual_fp.same(repeated_fp),"Strict hit changed existing FP effects");
            ++cases;
        }
    }
    need(hits && rebuilds,"FP admission did not exercise both reuse and forced fresh work");
    std::cout<<"PASS "<<cases<<" complete vertex/SSE/x87/errno cases, "<<hits<<" admitted hits, "<<rebuilds<<" forced builds\n";
}
void adjacent_cpu_frames() {
    RestoreFp saved;const auto m=model();auto world=nodes();ModelFramePoseCache frame;
    const auto check=[&](unsigned owner,unsigned lod) {
        const auto before=Fp::get();
        const auto fresh=skin_model_world_nodes(m,world);
        const auto expected=Fp::get();
        before.restore();
        const auto actual=frame.update(owner,lod,m,world);
        need(expected.same(Fp::get()),"First pose in new frame changed arithmetic effects");
        equal(fresh,actual);
    };
    check(0x10001,2);
    frame.begin_cpu_frame();
    check(0x10001,2);
    need(frame.reuses()==1 && !frame.builds(),"Unchanged CPU pose was rebuilt");
    frame.begin_cpu_frame();
    world[0].position.x+=.125f;
    check(0x10001,2);check(0x20001,2);check(0x10001,3);
    need(frame.builds()==3 && !frame.reuses(),"Retained changed WORLD, owner or LOD");
    frame.begin_cpu_frame();
    errno=errno==EDOM?ERANGE:EDOM;
    check(0x10001,2);
    need(frame.builds()==1,"First reuse in new frame ignored errno");
    frame.begin_cpu_frame();
    check(0x20001,2);
    need(frame.builds()==1,"Inactive pose survived a missing frame");
    frame.begin_cpu_frame();frame.clear();
    check(0x20001,2);
    need(frame.builds()==1,"Clearing current frame retained a previous pose");
}
void identities_and_diagnostics(Environment &scalar,Environment &verify) {
    RestoreFp saved;const auto m=model();auto world=nodes();ModelFramePoseCache frame;
    frame.update_preserving_effects(0x10001,2,m,world);
    frame.update_preserving_effects(0x10001,2,m,world);
    need(frame.builds()==1 && frame.reuses()==1,"Identical full skin was not reused");
    frame.update_preserving_effects(0x20001,2,m,world);
    frame.update_preserving_effects(0x10001,3,m,world);
    auto other=m;frame.update_preserving_effects(0x10001,2,other,world);
    world[0].position.x+=.125f;frame.update_preserving_effects(0x10001,2,m,world);
    need(frame.builds()==5,"Changed generation/LOD/model/WORLD bytes reused stale geometry");
    ModelWorldPoseCache cache;cache.update(m,world);
    for(auto *mode:{&scalar,&verify}) {
        mode->set(true);const auto before=Fp::get();
        const auto expected=skin_model_world_nodes(m,world);const auto expected_fp=Fp::get();
        before.restore();const auto actual=cache.update_preserving_effects(m,world);const auto actual_fp=Fp::get();
        need(!actual.reused,"Strict cache bypassed active scalar/verification diagnostics");
        equal(expected,actual.vertices);need(expected_fp.same(actual_fp),"Diagnostic fresh path changed FP/errno effects");
        mode->set(false);
    }
    std::vector<Transform> wrong;
    bool failed{};try{cache.update_preserving_effects(m,wrong);}catch(const FormatError &){failed=true;}
    need(failed,"Changed node count did not preserve the fresh failure");
    need(cache.update_preserving_effects(m,world).vertices.size()==m.mesh.vertices.size(),"Failed fill poisoned the prior complete bank");
    std::cout<<"PASS full owner/LOD/model/pose identities, diagnostic fresh paths and failed-fill recovery\n";
}
void world_bank_validation() {
    auto m=model();m.skin.pop_back();
    const auto rejected=[&](std::span<const Transform> world,const char* expected) {
        for(bool palette_only:{false,true}) {
            bool failed{};
            try {
                if(palette_only)(void)model_skin_world_palette(m,world);
                else (void)skin_model_world_nodes(m,world);
            } catch(const FormatError& e){failed=std::string(e.what())==expected;}
            need(failed,"Direct WORLD palette changed the original validation order");
        }
    };
    rejected({},"posed model world bank count changed");
    rejected(nodes(),"invalid model skin mapping");
    m.skin.emplace_back();m.bones.resize(257);
    rejected(std::vector<Transform>(257),"source model WORLD/inverse palette size differs");
}
void selection(Environment &scalar,Environment &verify) {
    RestoreFp saved;const auto m=model();const auto world=nodes();const std::array sections{2u,0u,2u,1u};
    const auto expected=source_live_model_selected_vertices_tu15(0x10001,2,m,world,sections);
    ModelFramePoseCache frame;unsigned calls{};
    SourceLiveModelPoseProviderTu15 provider=[&](std::uint32_t owner,unsigned lod,const RenderModel &actual,std::span<const Transform> pose) {
        need(owner==0x10001 && lod==2 && &actual==&m,"Selected provider lost its full request identity");
        ++calls;return frame.update_preserving_effects(owner,lod,actual,pose);
    };
    for(unsigned view=0;view<4;++view)for(unsigned section=0;section<3;++section)
        equal(expected,source_live_model_selected_vertices_tu15(0x10001,2,m,world,sections,provider));
    need(calls==12 && frame.builds()==1 && frame.reuses()==11,
         "Selected WORLD geometry still rebuilds the same complete skin");
    // An admitted base supersedes the held geometry. Still touch the complete
    // pose, including on a strict first touch after a CPU frame transition.
    frame.begin_cpu_frame();
    validate_selected_model_pose(0x10001,2,m,world,sections,provider);
    need(calls==13 && frame.reuses()==1 && !frame.builds(),
         "Validation-only selection lost the exact previous CPU pose");
    auto moved=world;moved.front().position.z+=.25f;
    const auto initial=Fp::get();
    const auto moved_expected=source_live_model_selected_vertices_tu15(0x10001,2,m,moved,sections);
    const auto moved_effects=Fp::get();initial.restore();
    frame.begin_cpu_frame();
    validate_selected_model_pose(0x10001,2,m,moved,sections,provider);
    need(moved_effects.same(Fp::get()) && frame.builds()==1 && !frame.reuses(),
         "Discarded held output skipped changed WORLD arithmetic");
    equal(moved_expected,source_live_model_selected_vertices_tu15(0x10001,2,m,moved,sections,provider));
    frame.begin_cpu_frame();frame.begin_cpu_frame();
    validate_selected_model_pose(0x10001,2,m,moved,sections,provider);
    need(frame.builds()==1 && !frame.reuses(),"Absent owner retained a previous preview pose");
    const SourceLiveModelPoseProviderTu15 incomplete=[](auto,auto,const auto&,auto){return std::span<const Vertex>{};};
    bool rejected{};
    try{validate_selected_model_pose(0x10001,2,m,world,sections,incomplete);}
    catch(const FormatError& e){rejected=std::string(e.what())=="Selected WORLD pose provider lost its complete model vertex bank";}
    need(rejected,"Discarded selection accepted an incomplete pose");
    auto dense=model();
    for(unsigned n=0;n<dense.mesh.vertices.size();++n)dense.mesh.vertices[n].source_section=n/6;
    const auto skin=skin_model_world_nodes(dense,world);
    SourceLiveModelPoseProviderTu15 dense_provider=[&](auto,auto,const auto&,auto){return std::span<const Vertex>(skin);};
    for(const auto &ids:std::array<std::vector<unsigned>,5>{{{0,1},{0,1,2,3},{2,1},{0,1,0},{}}}) {
        std::vector<Vertex> scan;
        for(auto id:ids)for(const auto& v:skin)if(v.source_section==id)scan.push_back(v);
        equal(scan,source_live_model_selected_vertices_tu15(0x10001,2,dense,world,ids));
        equal(scan,source_live_model_selected_vertices_tu15(0x10001,2,dense,world,ids,dense_provider));
    }
    for(auto *mode:{&scalar,&verify}) {
        mode->set(true);const auto count=calls;
        equal(source_live_model_selected_vertices_tu15(0x10001,2,m,world,sections),
              source_live_model_selected_vertices_tu15(0x10001,2,m,world,sections,provider));
        validate_selected_model_pose(0x10001,2,m,world,sections,provider);
        need(calls==count,"Selected geometry bypassed a fresh diagnostic skin");mode->set(false);
    }
    const std::array absent{999u};
    for(bool cached:{false,true}) {
        bool failed{};
        try{(void)source_live_model_selected_vertices_tu15(0x10001,2,m,world,absent,cached?provider:SourceLiveModelPoseProviderTu15{});}
        catch(const FormatError &e){failed=std::string(e.what())=="Third-person collector selected an unprepared original section";}
        need(failed,"Selected absent section changed its original error");
    }
    rejected=false;
    try{validate_selected_model_pose(0x10001,2,m,world,std::array{2u,0u,2u,999u},provider);}
    catch(const FormatError& e){rejected=std::string(e.what())=="Third-person collector selected an unprepared original section";}
    need(rejected,"Discarded selection bypassed a late missing section");
    std::cout<<"PASS twelve selected requests, one full build/eleven reuses, complete ordered duplicate sections and diagnostics\n";
}
void retained_object_sections() {
    RestoreFp saved;const auto m=model();auto world=nodes();
    ModelWorldPoseCache pose;SelectedObjectSections cache;
    auto vertices=pose.update(m,world).vertices;
    ObjectSectionPlan plan{{{4,3,27},{0,2,6},{4,1,11}},true,false,7};
    const auto select=[&]{return cache.select(&pose,2,13,vertices,plan);};
    const auto initial=select();
    need(initial->ordinals==std::vector<std::uint32_t>{4,5,6,0,1,4},"Selected runs lost their exact source order");
    need(std::ranges::equal(initial->material_runs.for_vertices(initial->vertices),std::array{27u,6u,11u}),
        "Selected runs lost their ordered material slots");
    const ObjectSectionPlan extra{{{0,1,2},{1,0,9},{2,3,2},{0,1,5},{0,2,2}}};
    const auto compact=extra.gather(vertices);
    need(std::ranges::equal(compact.material_runs.for_vertices(compact.vertices),std::array{2u,5u,2u}),
        "Empty or adjacent section runs changed material selection");
    std::vector<Vertex> expected;
    for(auto n:initial->ordinals)expected.push_back(vertices[n]);
    for(unsigned n=0;n<expected.size();++n) {
        expected[n].material=n<3?27:n<5?6:11;expected[n].source_stipple_level=7;
    }
    equal(initial->vertices,expected);
    cache.begin_frame();
    need(initial==select(),"Identical pose and selections did not share immutable storage");
    plan.stipple=0;
    const auto transparent=select();
    need(transparent!=initial && !transparent->vertices.front().source_stipple_level,"Changed stipple did not refresh");
    plan.runs[0].material=12;
    const auto changed=select();
    need(changed->vertices.front().material==12 && changed!=transparent,"Changed material was reused");
    need(std::ranges::equal(changed->material_runs.for_vertices(changed->vertices),std::array{12u,6u,11u}),
        "Changed section material retained an old slot");
    plan.prt=true;
    need(select()->prt_lighting,"PRT selection did not refresh");
    std::swap(plan.runs[0],plan.runs[1]);
    const auto moved=select();
    need(moved->ordinals.front()==0,"Changed run order was reused");
    world[0].position.x+=2;
    vertices=pose.update(m,world).vertices;
    const auto shifted=select();
    need(shifted!=moved && shifted->vertices[0].position.x==vertices[0].position.x,"Changed pose was reused");
    equal(initial->vertices,expected);
    cache.begin_frame();cache.begin_frame();
    const auto reactivated=select();
    need(reactivated!=shifted,"Unused section survived a missing frame");
    plan.runs[0].first=vertices.size();
    bool rejected=false;try{(void)select();}catch(const FormatError&){rejected=true;}
    need(rejected,"Invalid run escaped a warm selection");
    plan.runs[0].first=0;
    need(reactivated==select(),"Failed selection destroyed its previous publication");
}
void benchmark() {
    const auto m=model(16384);const auto world=nodes();const std::array sections{2u,0u,2u,1u};
    std::vector<double> fresh,cached;std::uint64_t checksum{};
    auto measure=[&](bool reuse) {
        ModelFramePoseCache frame;SourceLiveModelPoseProviderTu15 provider;
        if(reuse)provider=[&](auto owner,auto lod,const auto &model,auto pose){return frame.update_preserving_effects(owner,lod,model,pose);};
        const auto begin=std::clock();
        for(unsigned repeat=0;repeat<24;++repeat) {
            const auto vertices=source_live_model_selected_vertices_tu15(0x10001,2,m,world,sections,provider);
            checksum+=vertices.size()+std::bit_cast<std::uint32_t>(vertices.front().position.x);
        }
        return double(std::clock()-begin)/CLOCKS_PER_SEC;
    };
    for(unsigned pair=0;pair<7;++pair) {
        if(pair%2){cached.push_back(measure(true));fresh.push_back(measure(false));}
        else{fresh.push_back(measure(false));cached.push_back(measure(true));}
    }
    std::sort(fresh.begin(),fresh.end());std::sort(cached.begin(),cached.end());
    const auto speedup=fresh[3]/cached[3];
    std::cout<<"selected_fresh_cpu_seconds="<<fresh[3]<<" selected_cached_cpu_seconds="<<cached[3]
             <<" selected_speedup="<<speedup<<" checksum="<<checksum<<'\n';
    need(checksum && speedup>=1.10,"Selected skin has not met the component 1.10x gate");
}
}
int main(int argc,char **argv)try {
    RestoreFp fp;Environment scalar("HALO2_REFERENCE_SCALAR_SKINNING"),verify("HALO2_VERIFY_SIMD_SKINNING");
    fp_contract();adjacent_cpu_frames();identities_and_diagnostics(scalar,verify);world_bank_validation();selection(scalar,verify);
    retained_object_sections();
    if(argc==2 && std::string(argv[1])=="--require-speedup")benchmark();
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
