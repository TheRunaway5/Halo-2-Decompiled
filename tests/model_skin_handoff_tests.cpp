#include "halo2/model_skin_submission.hpp"
#include "halo2/model_skin_gpu_admission.hpp"
#include "halo2/source_live_model_geometry_tu15.hpp"
#include "halo2/source_dynamic_model_shaders.hpp"
#include "halo2/object_lighting.hpp"
#include "rendering/models/model_skin_vertices.hpp"
#include "rendering/models/model_frame_pose_cache.hpp"
#include "rendering/models/retained_model_draws.hpp"
#include <algorithm>
#include <bit>
#include <cerrno>
#include <cfenv>
#include <cstring>
#include <iostream>
#include <iomanip>
#include <numeric>
#include <optional>
#include <set>

using namespace halo2;
namespace {
void need(bool value,const char *message) {if(!value)throw FormatError(message);}
void same_vertices(std::span<const Vertex> a,std::span<const Vertex> b,const char *message) {
    need(a.size()==b.size() && (a.empty() || !std::memcmp(a.data(),b.data(),a.size_bytes())),message);
}
struct Environment {
    const char *name;std::optional<std::string> previous;
    explicit Environment(const char *n):name(n) {if(const auto *p=std::getenv(n))previous=p;set(false);}
    void set(bool enabled) {if(enabled)setenv(name,"1",1);else unsetenv(name);}
    ~Environment(){if(previous)setenv(name,previous->c_str(),1);else unsetenv(name);}
};
struct Fp {
    std::fenv_t env{};unsigned mxcsr{};std::uint16_t control{},status{};int error{};
    static Fp get() {
        Fp out;out.error=errno;std::fegetenv(&out.env);out.mxcsr=_mm_getcsr();
        asm volatile("fnstcw %0\n\tfnstsw %1":"=m"(out.control),"=m"(out.status)::"memory");return out;
    }
    void restore()const {std::fesetenv(&env);_mm_setcsr(mxcsr);errno=error;}
    bool same(const Fp &other)const {
        return mxcsr==other.mxcsr && control==other.control && status==other.status && error==other.error;
    }
};
struct RestoreFp {Fp original=Fp::get();~RestoreFp(){original.restore();}};
RenderModel fixture(unsigned special=0) {
    RenderModel m;m.bones.resize(2);
    for(auto &bone:m.bones)bone.inverse={1,0,0,0,1,0,0,0,1,.125f,-.25f,.5f};
    m.bones[1].inverse_scale=.75f;
    m.compound_nodes.push_back({{0,1,255,255},{.25f,.75f,0}});
    for(unsigned n=0;n<25;++n) {
        Vertex v{};v.position={.1f+float(n)*.03125f,.2f,.3f};v.normal={.33f,.66f,.99f};
        v.tangent={.25f,.75f,.125f};v.binormal={.375f,.625f,.875f};
        v.color={std::bit_cast<float>(0x7fc12345u),-.4f,.2f};v.uv={.3f,.6f};v.lightmap_uv={.1f,.9f};
        v.material=n%5;v.source_section=n%3;v.source_part=n;v.lightmap=n%7;v.bsp_cluster=-1;
        v.incident={.3f,.2f,.7f};v.source_local_position=v.position;v.source_stipple_level=n%17;
        if(special==1)v.position.x=std::bit_cast<float>(0x7f800001u);
        if(special==2)v.position.x=std::bit_cast<float>(1u);
        if(special==3)v.position.x=std::bit_cast<float>(0x4a800000u);
        if(special==4) {
            // Multiple NaNs can reach the same DP3/DPH result. Preserve the
            // payload selected by the original in-place SSE implementation.
            v.position={std::bit_cast<float>(0x7fc84f77u),std::bit_cast<float>(0xffe61cb4u),.2f};
            v.tangent={.5f,v.position.x,v.position.y};
        }
        if(special==5) {
            v.color.x=std::bit_cast<float>(0x7f800001u);
            v.incident.x=std::bit_cast<float>(0xff800002u);
        }
        if(n%7==0)v.normal={-0.f,0.f,-0.f};
        m.mesh.vertices.push_back(v);SkinBinding b;b.bones={2,0,1,2};b.weights.fill(0);
        for(unsigned j=0;j<n%5;++j)b.weights[j]=.125f*float(j+1);
        if(n%5>=3)b.weights[1]=-0.f; // This interior lane must retain its bone lookup.
        m.skin.push_back(b);
    }
    return m;
}
std::array<Transform,2> world_nodes() {
    std::array<Transform,2> out;out[0].scale=1.1f;out[0].position={.13f,.27f,.41f};
    out[1].scale=.9f;out[1].position={-.3f,.7f,.2f};
    out[1].basis={Vec3{0,1,0},Vec3{-1,0,0},Vec3{0,0,1}};return out;
}
void palette_contract() {
    RestoreFp saved;const auto m=fixture();const auto nodes=world_nodes();
    std::vector<Transform> inverse;
    for(const auto &bone:m.bones) {
        Transform bind;bind.scale=bone.inverse_scale;
        for(unsigned c=0;c<3;++c)bind.basis[c]={bone.inverse[c*3],bone.inverse[c*3+1],bone.inverse[c*3+2]};
        bind.position={bone.inverse[9],bone.inverse[10],bone.inverse[11]};inverse.push_back(bind);
    }
    auto expected=source_model_skin_palette(nodes,inverse);append_source_model_compounds(expected,m.compound_nodes);
    const auto actual=model_skin_world_palette(m,nodes);
    need(actual.size()==3 && actual.size()==expected.size() &&
        !std::memcmp(actual.data(),expected.data(),actual.size()*sizeof(actual.front())),
        "Exported WORLD palette changed original inverse-bind/compound row bytes");
    const auto posed=skin_model_world_nodes(m,nodes);
    for(bool simd:{false,true}) {
        auto result=m.mesh.vertices;skin_model_vertices(result,m.skin,actual,simd);
        same_vertices(posed,result,"Exported palette changed complete original scalar/SSE vertex bytes");
    }
    std::cout<<"PASS original WORLD/inverse-bind/compound palette, complete scalar/SSE metadata bytes\n";
}
void admission_contract() {
    RestoreFp saved;unsigned cases{};
    for(unsigned rounding:{0u,0x2000u,0x4000u,0x6000u})
    for(unsigned denorm:{0u,0x40u,0x8000u,0x8040u})
    for(unsigned exception_masks=0;exception_masks<64;++exception_masks)
    for(bool precision:{false,true}) {
        // No floating operation may run while these individual masks are
        // removed; this directly tests admission, without provoking a trap.
        const auto csr=rounding|denorm|(exception_masks<<7)|(precision?0x20u:0u);
        _mm_setcsr(csr);const bool admitted=model_skin_gpu_host_effects_admitted();const auto after=_mm_getcsr();
        _mm_setcsr(saved.original.mxcsr);
        need(admitted==(rounding==0 && exception_masks==63 && precision),
            "GPU host gate accepted an unmasked exception, changed rounding or absent precision effect");
        need(after==csr,"GPU host admission changed FP flags/control");++cases;
    }
    const auto model=fixture();const auto nodes=world_nodes();const auto palette=model_skin_world_palette(model,nodes);
    for(unsigned field=0;field<3;++field) {
        // The original static rectangle remains admitted. Its lower
        // neighboring normal values also fit this fixture's adaptive lattice;
        // upper/nonfinite violations still reject without FP side effects.
        const std::uint32_t low=field==0?0x33800000u:field==1?0x3a800000u:0x2b800000u;
        const std::uint32_t high=field==1?0x3f800000u:0x49800000u;
        for(const auto bits:{0u,0x80000000u,low,low|0x80000000u,high,high|0x80000000u,
                             low-1,high+1,0x7f800000u,0x7f800001u}) {
            auto vertices=model.mesh.vertices;auto bindings=model.skin;auto rows=palette;
            if(field==0)vertices[1].position.x=std::bit_cast<float>(bits);
            if(field==1)bindings[1].weights[0]=std::bit_cast<float>(bits);
            if(field==2)rows[0][0]=std::bit_cast<float>(bits);
            saved.original.restore();_mm_setcsr((_mm_getcsr()&~0x3fu)|0x1f80u);errno=ERANGE;
            const auto initial=Fp::get();const bool admitted=model_skin_gpu_arithmetic_admitted(vertices,bindings,rows);
            const auto terminal=Fp::get();const auto magnitude=bits&0x7fffffffu;
            need(admitted==(magnitude==0 || (magnitude>=0x00800000u && magnitude<=high)),"GPU numeric gate changed a proved endpoint");
            need(initial.same(terminal),"Integer numeric admission raised FP effects or changed errno");++cases;
        }
    }
    std::cout<<"PASS "<<cases<<" pure host/numeric admission cases, including every exception mask and signed endpoints\n";
}
void factory_effects(Environment &scalar,Environment &verify) {
    RestoreFp saved;unsigned cases{},admitted{},fallbacks{};const auto nodes=world_nodes();
    Environment reference_copy("HALO2_REFERENCE_SKIN_VERTEX_COPY");
    for(unsigned special=0;special<6;++special) {
        const auto model=fixture(special);
        for(int round:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO})
        for(unsigned denorm:{0u,0x40u,0x8000u,0x8040u})
        for(unsigned flags=0;flags<64;++flags) {
            saved.original.restore();need(std::fesetround(round)==0,"Set handoff rounding control");
            std::feclearexcept(FE_ALL_EXCEPT);
            _mm_setcsr((_mm_getcsr()&~0x807fu)|denorm|flags|0x1f80u);errno=EDOM;
            const auto initial=Fp::get();
            reference_copy.set(true);initial.restore();
            const auto expected=skin_model_world_nodes(model,nodes);const auto terminal=Fp::get();
            reference_copy.set(false);initial.restore();
            const auto fused=skin_model_world_nodes(model,nodes);const auto fused_effects=Fp::get();
            need(terminal.same(fused_effects),"Fused CPU skin changed terminal SSE/x87/errno effects");
            same_vertices(expected,fused,"Fused CPU skin changed complete vertex bytes");
            for(bool allow_gpu:{false,true}) {
                initial.restore();const auto actual=model_skin_world_pose(model,nodes,allow_gpu);const auto effects=Fp::get();
                need(terminal.same(effects),"WORLD handoff changed terminal SSE/x87/errno effects");
                initial.restore();const auto borrowed=model_skin_world_pose_borrowed(model,nodes,allow_gpu);
                const auto borrowed_effects=Fp::get();
                need(terminal.same(borrowed_effects) && borrowed.gpu==actual.gpu,
                     "Borrowed WORLD handoff changed admission or terminal SSE/x87/errno effects");
                if(borrowed.gpu)need(borrowed.vertices.empty(),"Borrowed GPU handoff copied local vertices");
                else same_vertices(expected,borrowed.vertices,"Borrowed CPU fallback changed complete vertex bytes");
                if(actual.gpu) {
                    need(allow_gpu && (special==0 || special==5) && round==FE_TONEAREST,"WORLD handoff admitted an unsupported numeric/host case");
                    same_vertices(model.mesh.vertices,actual.vertices,"GPU handoff executed CPU deformation or changed local metadata");
                    // This reconstruction is only an API boundary test. The real GPU
                    // dispatch/readback test separately qualifies the shader kernel.
                    auto reconstructed=actual.vertices;skin_model_vertices(reconstructed,model.skin,actual.palette,true);
                    same_vertices(expected,reconstructed,"GPU handoff rows cannot reconstruct the original complete CPU output");++admitted;
                } else {same_vertices(expected,actual.vertices,"Fallback handoff changed original complete CPU output");++fallbacks;}
                ++cases;
            }
        }
    }
    need(admitted && fallbacks,"WORLD handoff did not exercise both GPU and CPU paths");
    const auto model=fixture();
    for(auto *diagnostic:{&scalar,&verify}) {
        diagnostic->set(true);_mm_setcsr((_mm_getcsr()&~0x6000u)|0x1fa0u);const auto initial=Fp::get();
        const auto expected=skin_model_world_nodes(model,nodes);const auto terminal=Fp::get();
        initial.restore();const auto actual=model_skin_world_pose(model,nodes,true);const auto effects=Fp::get();
        need(!actual.gpu && terminal.same(effects),"Active scalar/VERIFY diagnostic was bypassed or changed its effects");
        same_vertices(expected,actual.vertices,"Active scalar/VERIFY diagnostic changed complete output");diagnostic->set(false);
    }
    std::cout<<"PASS "<<cases<<" factory complete-output/SSE/x87/errno cases, "<<admitted<<" GPU handoffs, "<<fallbacks<<" exact CPU fallbacks; scalar/VERIFY controls\n";
}
void error_contract() {
    RestoreFp saved;const auto nodes=world_nodes();unsigned cases{};
    for(unsigned fault=0;fault<7;++fault) {
        auto model=fixture();auto actual_nodes=std::vector<Transform>(nodes.begin(),nodes.end());
        if(fault==0)actual_nodes.pop_back();
        if(fault==1)model.skin.pop_back();
        if(fault==2){model.skin[1].bones[0]=65535;model.skin[1].weights={1,0,0,0};}
        if(fault==3){model.skin[3].bones[1]=65535;model.skin[3].weights={.25f,0,.75f,0};}
        if(fault==4)model.compound_nodes[0].nodes[0]=254;
        if(fault==5){model.bones.resize(257);actual_nodes.resize(257);}
        if(fault==6){model.bones.resize(256);actual_nodes.resize(256);}
        _mm_setcsr((_mm_getcsr()&~0x6000u)|0x1fa0u);errno=ERANGE;const auto initial=Fp::get();
        std::string expected;try{(void)skin_model_world_nodes(model,actual_nodes);}catch(const FormatError &e){expected=e.what();}
        const auto terminal=Fp::get();need(!expected.empty(),"Original malformed skin did not throw");
        if(fault==5)need(expected=="source model WORLD/inverse palette size differs","Oversized WORLD bank changed its error");
        if(fault==6)need(expected=="compound model palette exceeds source capacity","Compound overflow changed its error");
        for(bool allow_gpu:{false,true}) {
            initial.restore();std::string message;
            try{(void)model_skin_world_pose(model,actual_nodes,allow_gpu);}catch(const FormatError &e){message=e.what();}
            const auto effects=Fp::get();need(message==expected && terminal.same(effects),"WORLD handoff changed the original error or terminal FP/errno effects");++cases;
        }
    }
    std::cout<<"PASS "<<cases<<" original mapping/node/active-zero-bone/compound failures and exact terminal effects\n";
}
std::vector<Vertex> materialize(const RenderModel &model,const ModelSkinWorldPoseView &pose) {
    std::vector<Vertex> out(pose.vertices.begin(),pose.vertices.end());
    if(pose.gpu)skin_model_vertices(out,model.skin,pose.palette,true);return out;
}
void deferred_cache(Environment &scalar,Environment &verify) {
    RestoreFp saved;unsigned cases{},hits{},rebuilds{},gpu{};const auto nodes=world_nodes();
    for(unsigned special=0;special<4;++special) {
        const auto model=fixture(special);
        for(int round:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO})
        for(unsigned denorm:{0u,0x40u,0x8000u,0x8040u})
        for(unsigned flags:{0u,1u,2u,4u,8u,16u,32u,63u}) {
            saved.original.restore();need(std::fesetround(round)==0,"Set deferred-cache rounding control");
            std::feclearexcept(FE_ALL_EXCEPT);
            _mm_setcsr((_mm_getcsr()&~0x807fu)|denorm|flags|0x1f80u);errno=EDOM;
            const auto initial=Fp::get();const auto expected=skin_model_world_nodes(model,nodes);const auto terminal=Fp::get();
            ModelWorldPoseCache cache;
            initial.restore();const auto cold=cache.update_deferred(model,nodes,true);const auto cold_effects=Fp::get();
            need(!cold.reused && terminal.same(cold_effects),"Deferred cache cold fill changed original effects");
            same_vertices(expected,materialize(model,cold.pose),"Deferred cache cold fill changed complete materialized vertices");
            initial.restore();const auto strict=cache.update_deferred(model,nodes,true);const auto strict_effects=Fp::get();
            need(terminal.same(strict_effects),"Deferred cache strict hit/rebuild changed terminal SSE/x87/errno effects");
            same_vertices(expected,materialize(model,strict.pose),"Deferred cache strict hit/rebuild changed complete materialized vertices");
            if(strict.reused)++hits;else ++rebuilds;if(strict.pose.gpu)++gpu;
            terminal.restore();const auto repeated=cache.update_deferred(model,nodes,true);const auto repeated_effects=Fp::get();
            need(terminal.same(repeated_effects),"Deferred cache changed existing exact effects");
            same_vertices(expected,materialize(model,repeated.pose),"Deferred cache changed terminal-input materialized vertices");
            // Incoming PE is a real factory-admission input. A fresh palette
            // may set it, so restoring terminal effects can change the key
            // from the original cold input. Permit that one required fill;
            // the now-identical input must reuse its complete retained result.
            if(!repeated.reused) {
                need((initial.mxcsr^terminal.mxcsr)&0x20u,"Deferred cache missed an unchanged admission key");
                terminal.restore();const auto warm=cache.update_deferred(model,nodes,true);
                need(warm.reused && terminal.same(Fp::get()),"Deferred cache failed stable-key exact-effect reuse");
            }
            ++cases;
        }
    }
    need(hits && rebuilds && gpu,"Deferred cache missed admitted GPU, strict hit or required rebuild coverage");
    const auto model=fixture();ModelWorldPoseCache cache;
    _mm_setcsr((_mm_getcsr()&~0x6000u)|0x1fa0u);
    need(!cache.update(model,nodes).reused,"Normal cache cold fill reused absent storage");
    const auto deferred=cache.update_deferred(model,nodes);need(!deferred.reused && deferred.pose.gpu,"Cache mode change reused posed CPU records as local GPU records");
    const auto normal=cache.update(model,nodes);need(!normal.reused,"Cache mode change reused local GPU records as posed CPU records");
    same_vertices(skin_model_world_nodes(model,nodes),normal.vertices,"Mode change lost original complete CPU output");
    for(auto *diagnostic:{&scalar,&verify}) {
        diagnostic->set(true);const auto initial=Fp::get();const auto expected=skin_model_world_nodes(model,nodes);const auto terminal=Fp::get();
        initial.restore();const auto first=cache.update_deferred(model,nodes);const auto first_effects=Fp::get();
        need(!first.reused && !first.pose.gpu && terminal.same(first_effects),"Deferred diagnostic did not execute the original fresh CPU fill");
        same_vertices(expected,first.pose.vertices,"Deferred diagnostic changed complete original CPU output");
        need(!cache.update_deferred(model,nodes).reused,"Deferred nonstrict hit bypassed active scalar/VERIFY diagnostic");diagnostic->set(false);
    }
    _mm_setcsr((_mm_getcsr()&~0x6000u)|0x1fa0u);cache.update_deferred(model,nodes);
    bool failed{};try{(void)cache.update_deferred(model,std::span<const Transform>{});}catch(const FormatError &e){failed=std::string(e.what())=="posed model world bank count changed";}
    need(failed,"Deferred cache swallowed original failed-fill diagnostic");
    const auto retained=cache.update_deferred(model,nodes);
    need(retained.reused,"Failed deferred fill replaced the preceding complete owner/key");
    ModelFramePoseCache frame;
    for(unsigned view=0;view<4;++view)for(unsigned section=0;section<3;++section) {
        const auto pose=frame.update_deferred(0x10001,2,model,nodes,true);
        same_vertices(skin_model_world_nodes(model,nodes),materialize(model,pose.pose),"Frame deferred cache changed complete original CPU result");
    }
    need(frame.builds()==1 && frame.reuses()==11,"Frame deferred cache lost one full owner across repeated sections/views");
    frame.update_deferred(0x20001,2,model,nodes);frame.update_deferred(0x10001,3,model,nodes);
    auto other=model;frame.update_deferred(0x10001,2,other,nodes);
    auto changed=nodes;changed[0].position.x+=.125f;frame.update_deferred(0x10001,2,other,changed);
    need(frame.builds()==5,"Frame deferred cache reused a changed owner/LOD/model/WORLD bank");
    std::cout<<"PASS "<<cases<<" deferred-cache complete-output/effect cases, "<<hits<<" strict hits, "<<rebuilds
             <<" required rebuilds, "<<gpu<<" GPU banks; mode identity, diagnostics, failed-fill recovery and twelve-view/section reuse\n";
}
void describe_numeric_admission(const RenderModel &model,std::span<const Transform> nodes) {
    RestoreFp saved;
    auto palette=model_skin_world_palette(model,nodes);auto vertices=model.mesh.vertices;
    const auto csr=_mm_getcsr();const bool host=model_skin_gpu_host_effects_admitted();
    const bool numeric=model_skin_gpu_arithmetic_admitted(vertices,model.skin,palette);
    struct Statistics {
        std::uint32_t minimum=0x7fffffffu,maximum{};std::size_t values{},rejected{},printed{};
        void observe(float value,std::uint32_t low,std::uint32_t high,const std::string &identity) {
            const auto literal=std::bit_cast<std::uint32_t>(value),magnitude=literal&0x7fffffffu;
            ++values;if(magnitude){minimum=std::min(minimum,magnitude);maximum=std::max(maximum,magnitude);}
            if(magnitude && (magnitude<low || magnitude>high)) {
                ++rejected;if(printed++<6)std::cout<<"  rejected "<<identity<<" bits=0x"<<std::hex<<literal<<std::dec
                    <<" value="<<std::setprecision(9)<<value<<'\n';
            }
        }
        void print(const char *name)const {
            std::cout<<"  "<<name<<" count="<<values<<" rejected="<<rejected<<" min_nonzero_abs_bits=0x"<<std::hex<<minimum
                <<" max_abs_bits=0x"<<maximum<<std::dec<<" min_nonzero_abs="<<std::setprecision(9)
                <<(minimum==0x7fffffffu?0.f:std::bit_cast<float>(minimum))<<" max_abs="<<std::bit_cast<float>(maximum)<<'\n';
        }
    } attributes,weights,rows;
    std::cout<<"MCC GPU admission "<<model.name<<" host_after_palette="<<host<<" mxcsr_after_palette=0x"<<std::hex<<csr<<std::dec
        <<" numeric="<<numeric<<" vertices="<<vertices.size()<<" bindings="<<model.skin.size()<<" palette="<<palette.size()<<'\n';
    for(std::size_t i=0;i<vertices.size();++i) {
        const std::array<const Vec3*,4> banks{&vertices[i].position,&vertices[i].normal,&vertices[i].tangent,&vertices[i].binormal};
        constexpr std::array names{"position","normal","tangent","binormal"};
        for(unsigned a=0;a<4;++a) {
            const std::array values{banks[a]->x,banks[a]->y,banks[a]->z};
            for(unsigned c=0;c<3;++c)attributes.observe(values[c],0x33800000u,0x49800000u,
                "vertex["+std::to_string(i)+"]."+names[a]+"["+std::to_string(c)+"]");
        }
    }
    std::size_t invalid_bones{};
    for(std::size_t i=0;i<model.skin.size();++i) {
        int last=-1;
        for(unsigned j=0;j<4;++j) {
            weights.observe(model.skin[i].weights[j],0x3a800000u,0x3f800000u,
                "binding["+std::to_string(i)+"].weight["+std::to_string(j)+"]");
            if(std::bit_cast<std::uint32_t>(model.skin[i].weights[j])&0x7fffffffu)last=int(j);
        }
        for(int j=last;j>=0;--j)if(model.skin[i].bones[unsigned(j)]>=palette.size()) {
            if(invalid_bones++<6)std::cout<<"  invalid binding["<<i<<"].bone["<<j<<"]="<<model.skin[i].bones[unsigned(j)]<<'\n';
        }
    }
    for(std::size_t r=0;r<palette.size();++r)for(unsigned c=0;c<12;++c)
        rows.observe(palette[r][c],0x2b800000u,0x49800000u,"palette["+std::to_string(r)+"]["+std::to_string(c)+"]");
    attributes.print("attributes");weights.print("weights");rows.print("palette");
    std::cout<<"  invalid_active_bones="<<invalid_bones<<'\n';
}
void unit_skin_packets(std::uint32_t owner,std::uint32_t definition,std::uint32_t model,
        const std::vector<SourceLiveModelBaseDrawTu15>& draws,const std::array<RenderModel,6>& lods,
        const SourceDynamicModelShaders& shaders,const std::vector<Transform>& nodes,
        const SourceModelShaderView& view) {
    RestoreFp restore;
    auto banks=std::make_shared<const std::array<RenderModel,6>>(lods);
    const auto prime=[&](ModelFramePoseCache& frame) {
        const auto initial=RetainedModelDraws::select(frame,owner,definition,model,draws,*banks,
            shaders,nodes,view);
        need(initial && !initial->vertices.empty(),"Cannot prime a nonempty unit layout");
        frame.begin_cpu_frame();
    };
    auto shifted=nodes;
    for(auto& node:shifted)node.position.y+=1.f;
    const bool enabled=!std::getenv("HALO2_REFERENCE_UNIT_SECTION_PLANS");
    unsigned deferred{};
    for(unsigned kind=0;kind<16;++kind) {
        auto commands=draws;
        auto transforms=shifted;
        auto pin=banks;
        unsigned base{};
        switch(kind) {
        case 4:commands.clear();break;
        case 5:transforms.clear();break;
        case 6:commands.back().object^=1u<<16;break;
        case 7:commands.back().definition^=1u<<16;break;
        case 8:commands.back().override_slot=0;break;
        case 9:commands.back().unit.words[3]=511u<<9;break;
        case 10:commands.back().lod=6;break;
        case 11:commands.back().lighting_class=0;break;
        case 12:commands.back().unit.words[6]^=255u<<16;break;
        case 13:pin=std::make_shared<const std::array<RenderModel,6>>(lods);break;
        case 14:base=123;break;
        case 15:commands.pop_back();break;
        }
        ModelFramePoseCache left,right;
        prime(left);prime(right);
        constexpr std::array modes{FE_TONEAREST,FE_UPWARD,FE_DOWNWARD,FE_TOWARDZERO};
        std::fesetround(modes[kind%4]);
        std::feclearexcept(FE_ALL_EXCEPT);std::feraiseexcept(FE_DIVBYZERO);errno=EDOM;
        const auto start=Fp::get();
        std::shared_ptr<const ModelBaseVertices> expected,actual;
        std::string error,received;
        try {
            expected=RetainedModelDraws::select(left,owner,definition,model,commands,*banks,
                shaders,transforms,view,base);
        }catch(const FormatError& e){error=e.what();}
        const auto effects=Fp::get();
        start.restore();
        try {
            auto packet=RetainedModelDraws::seal(right,owner,definition,model,commands,*banks,
                shaders,transforms,view,base,pin);
            need(packet.pending_skin()==(enabled && kind<4),"Unsafe or missing delayed unit skin");
            if(packet.pending_skin()) {
                ++deferred;
                need(!right.reuses() && !right.builds(),"Unit skin executed ahead of its handoff");
            }
            commands.clear();transforms.clear();
            if(packet)actual=std::move(packet).finish(right);
            need(!packet && !packet.pending_skin(),"Consumed unit skin retained its inputs");
        }catch(const FormatError& e){received=e.what();}
        need(effects.same(Fp::get()),"Delayed skin changed arithmetic or errno effects");
        need(received==error && bool(actual)==bool(expected) &&
            left.builds()==right.builds() && left.reuses()==right.reuses(),
            "Delayed skin changed layout admission, cache counts or first fault");
        if(actual) {
            need(actual->ordinals==expected->ordinals,"Delayed skin changed depth ordinals");
            same_vertices(expected->vertices,actual->vertices,"Delayed skin changed selected unit bytes");
        }
    }
    if(enabled) {
        restore.original.restore();
        ModelFramePoseCache frame;
        prime(frame);
        auto older=RetainedModelDraws::seal(frame,owner,definition,model,draws,*banks,
            shaders,shifted,view,0,banks);
        need(older.pending_skin(),"Out-of-order packet did not pin the model");
        const auto current=RetainedModelDraws::select(frame,owner,definition,model,draws,*banks,
            shaders,nodes,view);
        const auto before=frame.builds()+frame.reuses();
        std::fesetround(FE_DOWNWARD);errno=ERANGE;
        const auto held=std::move(older).finish(frame);
        need(std::fegetround()==FE_DOWNWARD && errno==ERANGE && frame.builds()+frame.reuses()==before,
            "Older skin changed the current slot or caller environment");
        restore.original.restore();
        need(RetainedModelDraws::select(frame,owner,definition,model,draws,*banks,
            shaders,nodes,view)==current,"Older packet replaced current unit geometry");
        frame.begin_cpu_frame();
        auto orphan=RetainedModelDraws::seal(frame,owner,definition,model,draws,*banks,
            shaders,shifted,view,0,banks);
        std::weak_ptr<const std::array<RenderModel,6>> lifetime=banks;
        frame.clear();banks.reset();
        need(orphan.pending_skin() && !lifetime.expired(),"Retired packet lost its exact model owner");
        const auto detached=std::move(orphan).finish(frame);
        need(lifetime.expired() && !frame.builds() && !frame.reuses(),
            "Detached unit skin revived a retired frame or model");
        same_vertices(detached->vertices,held->vertices,"Late display controls or cache retirement changed skin bytes");
    }
    std::cout<<"PASS 16 unit layout, rejection, fault and arithmetic controls, "<<deferred
        <<" deferred CPU skins\n";
}
void prepared_assets(const std::filesystem::path &path) {
    RestoreFp saved;Cache cache(path);need(cache.is_mcc(),"Handoff integration requires an explicit prepared MCC map");
    unsigned models{},gpu_owners{},selected_vertices{},indexed_cases{};
    for(const char *name:{"objects\\characters\\masterchief\\masterchief","objects\\characters\\elite\\elite",
                          "objects\\weapons\\rifle\\smg\\smg"}) {
        const auto *tag=cache.query_tag({.group=tag_groups::render_model,.name=name,.require_address=true});
        need(tag,"Prepared MCC handoff owner is absent");auto model=cache.load_model(tag->datum,true);
        need(!model.mesh.vertices.empty() && model.skin.size()==model.mesh.vertices.size(),"Prepared MCC owner has no complete skin bank");
        for(auto &material:model.mesh.materials)if(!material.lods.empty())
            need(prepare_dynamic_material(cache,material,{},true,0.f),"Prepared MCC ordinary shader needs unresolved source inputs");
        SourceDynamicModelShaders shaders(cache,model,tag->datum,2,0.f);
        Transform root;root.position={3.125f,-.07f,.625f};root.scale=.625f;
        const auto nodes=pose_model_nodes_world(model,root);const auto posed=skin_model_world_nodes(model,nodes);
        const auto palette=model_skin_world_palette(model,nodes);
        for(bool simd:{false,true}) {
            auto result=model.mesh.vertices;skin_model_vertices(result,model.skin,palette,simd);
            same_vertices(posed,result,"Prepared MCC exported palette differs from original complete CPU skin");
        }
        std::set<unsigned> bank;for(const auto &v:model.mesh.vertices)bank.insert(v.source_section);
        std::vector<unsigned> sections(bank.rbegin(),bank.rend());const auto repeated_sections=sections;
        sections.insert(sections.end(),repeated_sections.begin(),repeated_sections.end());
        // Duplicate whole sections deliberately: equal position/material bytes
        // cannot identify which expanded source ordinal supplied a record.
        std::vector<Vertex> expanded;std::vector<std::uint32_t> ordinals;
        for(auto section:sections)for(unsigned i=0;i<model.mesh.vertices.size();++i)
            if(model.mesh.vertices[i].source_section==section){expanded.push_back(model.mesh.vertices[i]);ordinals.push_back(i);}
        for(unsigned players:{1u,4u})for(std::uint8_t coverage:{std::uint8_t(0),std::uint8_t(255)}) {
            SourceModelShaderView view{{{0,0,-1,0},players==1?240.f:120.f},
                source_shader_lod_view(0,players==1?480:240,false,false),1.f,source_shader_lod_player_multiplier(players),false};
            const SourceModelShaderCollector collector{0,coverage};auto expected=expanded;shaders.select(expected,collector,view);
            auto actual=expanded;auto indices=ordinals;shaders.select_indexed(actual,indices,collector,view);
            same_vertices(expected,actual,"Indexed selection changed complete original selected/shaded vertex bytes");
            std::vector<std::uint32_t> expected_indices;bool accepted{};
            for(unsigned i=0;i<expanded.size();++i) {
                // The old selection is the independent identity/material oracle.
                // Cache its one-record result for each literal authored part.
                if(!i || expanded[i].source_section!=expanded[i-1].source_section || expanded[i].source_part!=expanded[i-1].source_part) {
                    std::vector<Vertex> single{expanded[i]};shaders.select(single,collector,view);accepted=!single.empty();
                }
                if(accepted)expected_indices.push_back(ordinals[i]);
            }
            need(indices==expected_indices,"Indexed selection lost expanded source ordinals through repeated sections");
            constexpr unsigned material_base=31;
            std::vector<Vertex> retained{expanded.front()};
            std::vector<std::uint32_t> retained_indices{ordinals.front()};
            shaders.append_selected(retained,expanded,collector,view,material_base,
                SourceDynamicModelShaders::SelectedOrdinals{ordinals,retained_indices});
            std::vector<Vertex> expected_retained{expanded.front()};
            for(auto vertex:expected) {
                vertex.material+=material_base;
                expected_retained.push_back(vertex);
            }
            expected_indices.insert(expected_indices.begin(),ordinals.front());
            same_vertices(expected_retained,retained,"Retained indexed append changed complete vertex bytes, order or material");
            need(retained_indices==expected_indices,"Retained indexed append lost the expanded source ordinals");
            ++indexed_cases;
        }
        std::array<RenderModel,6> lods;lods[5]=model;
        constexpr std::uint32_t owner=0x10001,definition=0x20002;
        std::vector<SourceLiveModelBaseDrawTu15> draws;
        for(auto section:sections) {
            SourceLiveModelBaseDrawTu15 draw;draw.object=owner;draw.definition=definition;draw.lod=5;
            draw.lighting_class=2;draw.override_slot=255;draw.coverage=255;
            draw.unit.words[0]=1;draw.unit.words[1]=tag->datum;draw.unit.words[3]=section<<9;draws.push_back(draw);
        }
        const SourceModelShaderView view{{{0,0,-1,0},240.f},source_shader_lod_view(0,480,false,false),1.f,.85f,false};
        Environment gather("HALO2_REFERENCE_COPY_MODEL_SECTIONS");
        gather.set(true);
        std::vector<std::uint32_t> expected_ids,actual_ids;
        const auto expected=source_live_model_base_vertices_tu15(owner,definition,tag->datum,draws,lods,shaders,nodes,view,
            {},nullptr,{},&expected_ids);
        need(expected && !expected->empty(),"Prepared MCC selected CPU owner is absent");
        gather.set(false);
        const auto cpu=source_live_model_base_vertices_tu15(owner,definition,tag->datum,draws,lods,shaders,nodes,view);
        need(cpu.has_value(),"Direct CPU selection lost prepared owner");
        same_vertices(*expected,*cpu,"Direct section selection changed selected CPU vertex bytes");
        ModelFramePoseCache retained_cpu;
        const auto retain=[&](const auto& commands) {
            return RetainedModelDraws::select(retained_cpu,owner,definition,tag->datum,
                commands,lods,shaders,nodes,view);
        };
        const auto first=retain(draws);
        need(first && first->ordinals==expected_ids,"Retained model base lost original source ordinals");
        same_vertices(*expected,first->vertices,"Retained model base changed shader or pose bytes");
        need(first==retain(draws),"Identical selection did not retain its vertex allocation");
        retained_cpu.begin_cpu_frame();
        const auto next=retain(draws);
        need(next && next->ordinals==expected_ids,"Adjacent frame lost its selected draw");
        if(retained_cpu.reuses())need(next==first,"Adjacent frame rebuilt a matching selection");
        auto alternate=draws;
        alternate.front().unit.words[6]^=255u<<16;
        const auto different=retain(alternate);
        const auto check=source_live_model_base_vertices_tu15(owner,definition,tag->datum,alternate,lods,shaders,nodes,view);
        need(check && different && different!=next,"Changed stipple reused a previous draw");
        same_vertices(*check,different->vertices,"Retained draw ignored new stipple");
        alternate.back().override_slot=1;
        need(!retain(alternate),"Retained model base accepted a late override");
        same_vertices(*expected,first->vertices,"Later submissions changed retained draw storage");
        const auto world_draw=RetainedModelDraws::select(retained_cpu,owner,definition,tag->datum,
            draws,lods,shaders,nodes,view,777);
        need(world_draw && world_draw->material_base==777 && world_draw->ordinals==expected_ids,
            "Loose object material base lost its owner or ordinals");
        auto rebased=*expected;
        for(auto& v:rebased)v.material+=777;
        same_vertices(rebased,world_draw->vertices,"Loose object material base changed selected vertices");
        std::vector<unsigned> slots;
        for(const auto& v:rebased)if(slots.empty() || slots.back()!=v.material)slots.push_back(v.material);
        need(std::ranges::equal(world_draw->material_runs.for_vertices(world_draw->vertices),slots),
            "Loose object material summary omitted the final material base");
        need(world_draw->material_runs.for_vertices(first->vertices).empty(),
            "Loose object material summary admitted another selection");
        // A unit can repeat a section with two different fades. Repose
        // the complete ordered selection while its previous draw is live.
        {
            auto repeated=draws;
            const auto visible=std::ranges::find_if(draws,[&](const auto& command) {
                return ((command.unit.words[3]>>9)&511u)==expected->front().source_section;
            });
            need(visible!=draws.end(),"Accepted unit section lacks a source command");
            repeated.push_back(*visible);
            unit_skin_packets(owner,definition,tag->datum,repeated,lods,shaders,nodes,view);
            repeated.back().unit.words[6]^=0xff0000u;
            repeated.push_back(*visible);
            auto shifted=nodes;
            for(auto& node:shifted)node.position.y+=1.f;
            bool refreshed{};
            ModelFramePoseCache units;
            const auto select_unit=[&](const auto& commands,const auto& pose,const auto& models,
                                       const auto& programs,unsigned base=0u) {
                return RetainedModelDraws::select(units,owner,definition,tag->datum,
                    commands,models,programs,pose,view,base,&refreshed);
            };
            const auto cold=select_unit(repeated,nodes,lods,shaders);
            need(cold && !refreshed && cold->ordinals.size()>expected_ids.size(),"Unit plan missing repeated section");
            const auto held=cold->vertices;
            units.begin_cpu_frame();
            const auto moved=select_unit(repeated,shifted,lods,shaders);
            need(moved && moved!=cold && refreshed==!std::getenv("HALO2_REFERENCE_UNIT_SECTION_PLANS"),
                 "New pose lost its immutable unit plan");
            std::vector<std::uint32_t> check_ids;
            const auto fresh=source_live_model_base_vertices_tu15(owner,definition,tag->datum,
                repeated,lods,shaders,shifted,view,{},nullptr,{},&check_ids);
            need(fresh && check_ids==moved->ordinals && check_ids==cold->ordinals,
                 "Unit pose changed original vertex ordinals");
            same_vertices(*fresh,moved->vertices,"Reposed unit changed selected vertices or per-draw stipple");
            std::vector<detail::FrameGeometryRun> runs,check_runs;
            detail::append_geometry_runs(check_runs,*fresh);
            need(!moved->material_runs.append_geometry(cold->vertices,runs,false) &&
                 moved->material_runs.append_geometry(moved->vertices,runs,false) &&
                 std::ranges::equal(check_runs,runs,[](auto a,auto b){return a.first==b.first && a.count==b.count;}),
                 "Reposed unit has stale geometry boundaries");
            // Keep two packets through a second change of the same pose
            // and retirement of the entire cache. Retire them out of order.
            ModelFramePoseCache pending;
            const auto admit=[&](const auto& transforms) {
                pending.begin_cpu_frame();
                return RetainedModelDraws::seal(pending,owner,definition,tag->datum,
                    repeated,lods,shaders,transforms,view);
            };
            auto initial=admit(nodes);
            need(initial && !initial.deferred(),"Missing cold model admission");
            const auto retained=std::move(initial).finish(pending);
            same_vertices(retained->vertices,cold->vertices,"Cold packet changed model data");
            auto later=admit(shifted);
            need(later && later.deferred()==!std::getenv("HALO2_REFERENCE_UNIT_SECTION_PLANS"),
                 "Pose-only change did not defer model assembly");
            auto last=admit(nodes);
            need(bool(last),"Second unit pose not admitted");
            auto now=std::move(last).finish(pending);
            same_vertices(now->vertices,cold->vertices,"New packet read an older pose");
            const auto newer=std::move(later).finish(pending);
            same_vertices(newer->vertices,*fresh,"Later pose mutated a pending model packet");
            need(newer->ordinals==check_ids && !later && !initial && !last,
                 "Consumed unit packet kept its view or lost its ordinals");
            bool twice=false;
            try{(void)std::move(later).finish(pending);}catch(const FormatError&){twice=true;}
            need(twice,"Model packet admitted twice");
            const auto repeated_now=RetainedModelDraws::select(pending,owner,definition,tag->datum,
                repeated,lods,shaders,nodes,view);
            need(now==repeated_now,"Old model packet replaced a later selection");
            auto detached=admit(shifted);
            pending.clear();
            const auto retired=std::move(detached).finish(pending);
            same_vertices(retired->vertices,*fresh,"Retired cache lost a pinned unit pose");
            need(!pending.builds() && !pending.reuses(),"Finishing a detached model revived the cache");
            std::swap(repeated[repeated.size()-2],repeated.back());
            need(select_unit(repeated,nodes,lods,shaders) && !refreshed,"Reordered stipple reused unit plan");
            need(select_unit(repeated,shifted,lods,shaders,7) && !refreshed,"Rebased unit reused plan");
            const auto other_shaders=shaders;
            need(select_unit(repeated,nodes,lods,other_shaders,7) && !refreshed,"Unit reused a new shader bank");
            const auto other_model=lods;
            need(select_unit(repeated,shifted,other_model,other_shaders,7) && !refreshed,
                 "Unit reused another model's ordinals");
            units.begin_cpu_frame();units.begin_cpu_frame();
            need(select_unit(repeated,nodes,other_model,other_shaders,7) && !refreshed,"Absent unit retained its plan");
            same_vertices(held,cold->vertices,"Reposing a unit modified a pending draw");
        }
        // Vehicle sections retain separate draws and depth index arrays.
        // Request repeated sections in reverse order, then change one
        // view without releasing the previous view's borrowed geometry.
        {
            ModelFramePoseCache vehicle;
            std::vector<Vertex> merged;
            std::vector<std::uint32_t> ids;
            bool reused{},refreshed{};
            auto part=[&](const auto& command,const auto& pose,unsigned material) {
                return RetainedModelDraws::select_section(vehicle,owner,command,lods[5],shaders,pose,
                                                           view,material,reused,&refreshed);
            };
            const auto sample=std::ranges::find_if(draws,[&](const auto& command) {
                return ((command.unit.words[3]>>9)&511u)==rebased.front().source_section;
            });
            need(sample!=draws.end(),"Accepted vehicle section lacks a source command");
            const auto initial=part(*sample,nodes,777);
            need(!reused && !refreshed && !initial->vertices.empty(),"Initial vehicle section lost its cold selection");
            for(const auto& command:draws) {
                auto section=part(command,nodes,777);
                merged.insert(merged.end(),section->vertices.begin(),section->vertices.end());
                ids.insert(ids.end(),section->ordinals.begin(),section->ordinals.end());
            }
            same_vertices(rebased,merged,"Independent vehicle sections changed selected vertex order");
            need(ids==expected_ids,"Independent vehicle sections changed depth ordinals");
            const auto held=initial->vertices;
            need(part(*sample,nodes,777)==initial && reused && !refreshed,
                "Drawing another section evicted an unchanged vehicle section");
            vehicle.begin_cpu_frame();
            const auto repeat=part(*sample,nodes,777);
            if(vehicle.reuses())need(reused && repeat==initial,"Retained vehicle pose rebuilt an identical section");
            auto shifted=nodes;
            for(auto& node:shifted)node.position.x+=1.f;
            need(part(*sample,shifted,981)!=repeat && !reused && !refreshed,"Vehicle ignored a material offset change");
            auto changed=*sample;
            changed.unit.words[6]^=0xff0000u;
            const auto stippled=part(changed,nodes,981);
            need(!reused && !refreshed,"Vehicle ignored changed stipple");
            const auto before=stippled->vertices;
            vehicle.begin_cpu_frame();
            const auto moved=part(changed,shifted,981);
            need(moved!=stippled && !reused && refreshed==!std::getenv("HALO2_REFERENCE_VEHICLE_SECTION_PLANS"),
                "Vehicle pose change selected the wrong publication path");
            ModelFramePoseCache cold;
            const auto fresh=RetainedModelDraws::select_section(cold,owner,changed,lods[5],shaders,shifted,
                                                               view,981,reused,&refreshed);
            need(!reused && !refreshed && fresh->ordinals==moved->ordinals,"Vehicle pose changed depth ordinals");
            same_vertices(fresh->vertices,moved->vertices,"Reposed vehicle differs from a fresh selection");
            same_vertices(before,stippled->vertices,"Reposing a vehicle mutated an earlier publication");
            for(const auto& bank:{stippled,moved}) {
                const auto& other=bank==stippled?moved:stippled;
                std::vector<unsigned> materials;
                for(const auto& v:bank->vertices)
                    if(materials.empty() || materials.back()!=v.material)materials.push_back(v.material);
                need(std::ranges::equal(bank->material_runs.for_vertices(bank->vertices),materials) &&
                     bank->material_runs.for_vertices(other->vertices).empty(),"Vehicle material runs lost their owner");
                std::vector<detail::FrameGeometryRun> expected_runs,actual_runs;
                detail::append_geometry_runs(expected_runs,bank->vertices);
                need(!bank->material_runs.append_geometry(other->vertices,actual_runs,false) &&
                     bank->material_runs.append_geometry(bank->vertices,actual_runs,false) &&
                     std::ranges::equal(expected_runs,actual_runs,[](auto a,auto b){
                         return a.first==b.first && a.count==b.count;
                     }),"Vehicle geometry runs differ from the current vertex bank");
            }
            need(part(changed,shifted,981)==moved && reused && !refreshed,"Reposed vehicle lost its current publication");
            // A failed refresh cannot discard a still-compact publication.
            bool failed=false;
            try{(void)part(changed,std::span<const Transform>{},981);}
            catch(const FormatError& e){failed=std::string(e.what())=="posed model world bank count changed";}
            need(failed && part(changed,shifted,981)==moved && reused,
                "A rejected pose lost the previous vehicle draw");
            {
                RestoreFp controls;
                unsigned sequence{};
                for(int rounding:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO})
                for(unsigned mode:{0u,0x8040u}) {
                    auto pose=nodes;
                    pose.front().position.z+=.125f*float(++sequence);
                    need(!std::fesetround(rounding),"Unable to select vehicle rounding");
                    _mm_setcsr((_mm_getcsr()&~0x8040u&~0x3fu)|mode|0x1f80u);
                    errno=EDOM;
                    // Check the entire ordered sequence, including repeated
                    // sections and a change of material base on the same pose.
                    ModelFramePoseCache reference;
                    for(auto it=draws.rbegin();it!=draws.rend();++it) {
                        bool ignored{};
                        const auto incoming=Fp::get();
                        const auto expected_section=RetainedModelDraws::select_section(
                            reference,owner,*it,lods[5],shaders,pose,view,sequence,ignored);
                        const auto expected_fp=Fp::get();
                        incoming.restore();
                        const auto section=part(*it,pose,sequence);
                        need(expected_fp.same(Fp::get()),"Selecting a vehicle section changed FP state or errno");
                        need(section->ordinals==expected_section->ordinals,"Compact vehicle changed depth ordinals");
                        same_vertices(expected_section->vertices,section->vertices,"Compact vehicle changed section bytes");
                    }
                    if(sequence%2==0) {
                        // No extra arithmetic effects or publication are needed
                        // to serve a full reader after a sparse selection.
                        const auto reference_bank=reference.update(owner,5,lods[5],pose);
                        const auto prior_reuses=vehicle.reuses();
                        const auto incoming=Fp::get();
                        const auto full=vehicle.update(owner,5,lods[5],pose);
                        need(incoming.same(Fp::get()) && vehicle.reuses()==prior_reuses+1,
                             "Completing a compact vehicle repeated the skin");
                        same_vertices(reference_bank,full,"Full reader missed unselected vehicle corners");
                    }
                    vehicle.begin_cpu_frame();
                }
                // Force a non-finite lane after a compact publication. The
                // full fallback owns the NaN bytes and sticky exceptions.
                const auto good=part(*sample,shifted,777);
                auto exceptional=nodes;
                for(auto& node:exceptional)node.position.z=std::bit_cast<float>(0x7f800033u);
                ModelFramePoseCache reference;
                _mm_setcsr((_mm_getcsr()&~0x3fu)|0x1f80u);
                const auto incoming=Fp::get();
                const auto expected_section=RetainedModelDraws::select_section(reference,owner,*sample,
                    lods[5],shaders,exceptional,view,777,reused);
                const auto effects=Fp::get();
                incoming.restore();
                const auto fallback=part(*sample,exceptional,777);
                need(effects.same(Fp::get()) && !reused,"Exceptional section lost fallback arithmetic");
                same_vertices(expected_section->vertices,fallback->vertices,"Exceptional section lost NaN payloads");
                same_vertices(reference.update(owner,5,lods[5],exceptional),
                              vehicle.update(owner,5,lods[5],exceptional),"Exceptional section left stale corners");
                const auto recovered=part(*sample,shifted,777);
                same_vertices(good->vertices,recovered->vertices,"Finite recovery reused an exceptional section");
            }
            // A changed vehicle can request one section before a later
            // full reader. Hidden inputs still control admission and flags.
            for(bool exceptional:{false,true}) {
                RestoreFp controls;
                auto sparse=lods[5];
                const auto visible=sample->unit.words[3]>>9&511u;
                const auto hidden=(visible+1u)&511u;
                Vertex extra{};
                extra.source_section=hidden;
                extra.position={exceptional?std::bit_cast<float>(0x7f800003u):.83f,.52f,-.941f};
                for(unsigned i=0;i<3;++i) {
                    sparse.mesh.vertices.push_back(extra);
                    sparse.skin.push_back({});
                    sparse.vertex_origins.push_back({std::uint16_t(hidden),std::uint16_t(i)});
                }
                ModelFramePoseCache first,last;
                const auto issue=[&](ModelFramePoseCache& target,const auto& current) {
                    bool hit{};
                    return RetainedModelDraws::select_section(
                        target,owner,*sample,sparse,shaders,current,view,777,hit);
                };
                const auto retained=issue(last,nodes);
                const auto copy=retained->vertices;
                last.begin_cpu_frame();
                _mm_setcsr(0x1fa0u);errno=EILSEQ;
                const auto original=Fp::get();
                const auto expected=issue(first,shifted);
                const auto after=Fp::get();
                original.restore();
                const auto selected=issue(last,shifted);
                need(after.same(Fp::get()) && (!exceptional || (after.mxcsr&1u)),
                     "Hidden vehicle row lost floating-point effects");
                need(expected->ordinals==selected->ordinals,"Sparse vehicle changed ordinal order");
                same_vertices(expected->vertices,selected->vertices,"Sparse vehicle changed visible attributes");
                const auto complete=first.update(owner,5,sparse,shifted);
                _mm_setcsr(0x1f84u);errno=ERANGE;
                const auto later=Fp::get();const auto builds=last.builds();
                const auto actual=last.update(owner,5,sparse,shifted);
                need(later.same(Fp::get()) && builds==last.builds(),"Late reader changed flags or rebuilt the pose");
                same_vertices(complete,actual,"Late reader missed hidden vehicle corners");
                same_vertices(copy,retained->vertices,"Later completion changed a held section");
            }
            // A pending unit packet can consume a full pose from the same
            // frame. Keep its pin immutable when a later section changes
            // nodes, and let it finish after the owner was removed.
            const auto base=RetainedModelDraws::select(vehicle,owner,definition,tag->datum,draws,
                lods,shaders,nodes,view);
            need(bool(base),"Missing vehicle pin layout");
            const auto selected=part(*sample,shifted,777);
            auto pending=RetainedModelDraws::seal(vehicle,owner,definition,tag->datum,draws,
                lods,shaders,shifted,view);
            need(pending && pending.deferred()==!std::getenv("HALO2_REFERENCE_UNIT_SECTION_PLANS"),
                "Vehicle section prevented a pending full-pose pin");
            const auto pinned=source_live_model_base_vertices_tu15(owner,definition,tag->datum,
                draws,lods,shaders,shifted,view);
            need(pinned.has_value(),"Missing pinned vehicle comparison");
            need(part(*sample,nodes,777)!=selected,"Changed vehicle pose reused an old pin");
            vehicle.clear();
            const auto finished=std::move(pending).finish(vehicle);
            same_vertices(*pinned,finished->vertices,"A later vehicle draw mutated pinned CPU vertices");
            need(!vehicle.builds() && !vehicle.reuses(),"Detached pin republished a cleared vehicle");
            need(part(*sample,nodes,777)!=selected && !reused && !refreshed,"Cleared vehicle inherited a stale section plan");
            const auto copy=lods[5];
            RetainedModelDraws::select_section(vehicle,owner,changed,copy,shaders,nodes,view,981,reused,&refreshed);
            need(!reused && !refreshed,"Vehicle reused a plan from another immutable model");
            const auto other_shaders=shaders;
            RetainedModelDraws::select_section(vehicle,owner,changed,copy,other_shaders,shifted,view,981,reused,&refreshed);
            need(!reused && !refreshed,"Vehicle reused a plan from another shader bank");
            same_vertices(held,initial->vertices,"Later vehicle selections mutated a pending draw");
        }
        _mm_setcsr((_mm_getcsr()&~0x6000u)|0x1fa0u);
        describe_numeric_admission(model,nodes);
        std::shared_ptr<const ModelSkinGeometry> deferred;
        auto actual=source_live_model_base_vertices_tu15(owner,definition,tag->datum,draws,lods,shaders,nodes,view,
            {},&deferred,{},&actual_ids);
        need(actual.has_value(),"Prepared MCC deferred owner was lost");
        need(actual_ids==expected_ids,"Direct section selection changed source ordinals");
        const bool owner_gpu=bool(deferred);
        if(deferred) {
            need(deferred->source_vertices==expected_ids,"Deferred ordinals diverged from gathered source ordinals");
            need(deferred->owner==owner && deferred->definition==definition && deferred->render_model==tag->datum && deferred->lod==5,
                "Deferred owner/definition/render-model/LOD identity changed");
            same_vertices(*actual,deferred->vertices,"Deferred immutable handoff differs from selected local records");
            need(deferred->vertices.size()==deferred->bindings.size() && deferred->vertices.size()==deferred->source_vertices.size(),
                "Deferred selected bindings/ordinals lost ordered extent");
            for(unsigned i=0;i<deferred->vertices.size();++i) {
                const auto ordinal=deferred->source_vertices[i];need(ordinal<model.skin.size(),"Deferred source ordinal escaped its original owner");
                const auto &binding=deferred->bindings[i];const auto &reference=model.skin[ordinal];
                need(binding.bones==reference.bones && std::bit_cast<std::array<std::uint32_t,4>>(binding.weights)==std::bit_cast<std::array<std::uint32_t,4>>(reference.weights),
                    "Deferred repeated section selected another source skin binding");
            }
            skin_model_vertices(*actual,deferred->bindings,deferred->palette,true);++gpu_owners;
        }
        same_vertices(*expected,*actual,"Deferred selected owner cannot reproduce complete CPU vertices/materials/order");
        auto rejected=draws;rejected.back().override_slot=0;
        need(!source_live_model_base_vertices_tu15(owner,definition,tag->datum,rejected,lods,shaders,nodes,view,{},&deferred) && !deferred,
            "Late unsupported owner override published a partial deferred bank");
        auto malformed=model.mesh.vertices;std::vector<std::uint32_t> short_indices(malformed.size()-1);bool failed{};
        try{shaders.select_indexed(malformed,short_indices,{},view);}catch(const FormatError &e){failed=std::string(e.what())=="dynamic model source ordinals differ from vertex extent";}
        need(failed,"Indexed shader selection accepted a mismatched ordinal extent");
        malformed=model.mesh.vertices;malformed.front().source_part=0xffffffffu;
        std::vector<std::uint32_t> identity(malformed.size());std::iota(identity.begin(),identity.end(),0);failed=false;
        try{shaders.select_indexed(malformed,identity,{},view);}catch(const FormatError &e){failed=std::string(e.what())=="dynamic model vertex lost its authored shader part";}
        need(failed,"Indexed shader selection swallowed original missing-part diagnostic");
        selected_vertices+=unsigned(expected->size());++models;
        std::cout<<"MCC "<<name<<": "<<expected->size()<<" ordered selected records, deferred="<<owner_gpu<<'\n';
    }
    need(models==3 && gpu_owners==3,"Prepared MCC body/held owners did not execute the deferred skin route");
    std::cout<<"PASS "<<models<<" prepared MCC body/held owners, "<<selected_vertices<<" complete selected records, "<<indexed_cases
             <<" per-view indexed cases; atomic owner rejection and original shader diagnostics\n";
}
}
int main(int argc,char **argv)try {
    RestoreFp saved;Environment scalar("HALO2_REFERENCE_SCALAR_SKINNING"),verify("HALO2_VERIFY_SIMD_SKINNING");
    palette_contract();admission_contract();factory_effects(scalar,verify);error_contract();deferred_cache(scalar,verify);
    if(argc==2)prepared_assets(argv[1]);else need(argc==1,"Supply only an explicit prepared MCC map");
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
