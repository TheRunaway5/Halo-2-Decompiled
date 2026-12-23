// Run by tools/validate_native_frame_player_sphere_tu15.py against the genuine
// player, Combat and Shadow entries. The caller starts at 150829 in the player
// phase. It must return to 15082F or stop with the original partial state.
#include "physics/runtime/native_tu15_frame_player_sphere_kernel.hpp"
#include "halo2/source_multiplayer_engines_tu15.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace player = native_frame_player_sphere;
namespace flood = native_frame_sphere_flood;
using Image=SourcePhysicsContactImage;
using Call=SourcePhysicsContactRuntimeCall;
using Bank=SourcePhysicsContactMemory;
using FP=SourcePhysicsFactoryFloatingPoint;
constexpr Word page=0x600ef000u,entry=page+0xe00u;
Word sign_extend(Word x,unsigned n) {
    return Word(std::int32_t(x<<(32u-n*8u))>>(32u-n*8u));
}
#include "sphere_list.inc"

struct Result {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> records;
    std::vector<Word> pages;
    std::string error;
    std::uint64_t writes{},calls{},claims{},returns{},faults{},shadows{},nested_faults{};
    Word pc{},mxcsr{},combat{},shadow{};
    std::uint16_t control{},status{};
};

struct Fixture {
    const Json &row;
    SourceRuntimeMemory bank;
    Services live;
    Observer observer;
    Word pc=0x150829u;
    bool trace{};
    const Serial *serial{};
    Result result;
    Word get(Word at)const{return physics_step_detail::r(bank,at,4);}
    struct Required {
        Fixture *owner;
        static bool matches(const Services::RequiredOwner &fn,const void *world) noexcept {
            const auto *bound=fn.target<Required>();
            return bound && bound->owner==world;
        }
        void operator()(Bank &m,const Call &c,Abi &abi,const Observer &o) const {
            owner->route(m,c,abi,o);
        }
    };
    void packet(const Abi &abi,const Json &packet) {
        require(Json(abi.gp)==packet.at("gp") && Json(abi.xmm)==packet.at("xmm") &&
                abi.eflags==packet.at("eflags"),"Child register mismatch");
        Word address=abi.gp[4];
        for(const auto &arg:packet.at("arguments")) {
            address+=4u;
            require(arg==get(address),"Child arguments changed");
        }
    }
    void route(Bank &m,const Call &c,Abi &abi,const Observer &o) {
        require(&m==&bank && !c.tail && get(abi.gp[4])==c.instruction+5u,"Foreign player call");
        const auto fp=*result.abi.floating_point;
        const auto image=Image::TitleUpdate15;
        if(c.target==0xbd080u && c.instruction==0x1533d4u) {
            require(abi.gp[4]==entry,"Wrong Combat frame");
            packet(abi,row.at("combat"));
            ++result.combat;
#include "sphere_world.inc"
            source_run_combat_action_tu15(m,c.target,abi,fp,services(),o);
            return;
        }
        if(c.target==0xba970u && c.instruction==0xbd1a9u) {
            WorldState s{m,o,live,image};
            s.load(abi);
            try {run_ba970(s);} catch(...) {abi=s.save();throw;}
            abi=s.save();
            return;
        }
        require(c.instruction==0xbd114u && c.target==0x14d0e0u &&
                abi.gp[4]==entry-0x448u,"Wrong Shadow frame");
        packet(abi,row.at("shadow"));
        ++result.shadow;
        source_run_shadow_frame_tu15(m,c.target,abi,fp,services(),o);
    }
    static bool valid_frame_transfer(const void *context,const player::Owner &owner,const Services &s) noexcept {
        const auto &f=*static_cast<const Fixture *>(context);
        return &owner.bank==&f.bank && owner.receipts==context && &s==&f.live &&
               Required::matches(s.required_owner,context);
    }
    const Services &services() const {return live;}
    player::Owner effect_frame_owner() {
        return {bank,*serial,this,pc,page,page+4096u,[](const void *,Word,std::size_t) noexcept{return true;}};
    }
    void mount(Word address,std::span<const std::byte> bytes) {
        const auto add=[&](Word addr,std::span<const std::byte> buf){
            if(!buf.empty())bank.mount(addr,std::vector<std::byte>(buf.begin(),buf.end()),Access::ReadWrite,"player test");
        };
        if(row.contains("skip")) {
            const Word at=row["skip"][0], n=row["skip"][1];
            if(at>=address && at-address<bytes.size()) {
                add(address,bytes.first(at-address));
                add(at+n,bytes.subspan(at+n-address));
                return;
            }
        }
        add(address,bytes);
    }
    Fixture(const Json &sample,bool observe):row(sample) {
        auto &abi=result.abi;
        abi.gp=row.at("gp");abi.eflags=row.at("eflags");abi.xmm=row.at("xmm");abi.fs_base=0x60200000u;
        floating(abi,row.at("before_fp"));
        for(const auto &block:row.at("banks"))mount(block.at("address"),decode(block.at("before")));
        live.instruction=[this](Word site){pc=site;};
        live.instruction_cursor={&pc,&trace,nullptr,literal_sites,std::this_thread::get_id(),
                                 &live.instruction.target_type(),true,true};
        live.required_owner=Required{this};
        live.required_owner_policy={&live.required_owner.target_type(),std::this_thread::get_id(),this,&Required::matches};
        PhysicsLiveWorldTu15::seal(live);
        if(observe)observer=[this](const Store &r){result.records.push_back(r);};
    }

    Result run(bool admit) {
        auto &abi=result.abi;
        physics_step_detail::FpScope host(*abi.floating_point);
        Serial counter(bank,Serial::Visibility::CallBoundary);
        serial=&counter;
        auto *stats=player::metrics();
        auto *nested=flood::metrics();
        const auto before=*stats;
        const auto base=*nested;
        halo2::detail::SourceRuntimeDirtyPages dirty(bank);
        {
            auto &m=bank;
            const auto &o=observer;
            const auto fp=*abi.floating_point;
            const auto image=Image::TitleUpdate15;
            const Call c{admit?0x1503d0u:0u,0x1503d0u,false};
            Abi a{};
            a.gp[4]=abi.gp[4]+0xd8u;
#include "player_world.inc"
            const auto *bound=player::Provider::current;
            try {source_run_multiplayer_engines_tu15(m,c.target,abi,fp,services(),o);}
            catch(const std::exception &e) {result.error=e.what();}
            result.mxcsr=_mm_getcsr();
            asm volatile("fnstcw %0; fnstsw %1":"=m"(result.control),"=m"(result.status)::"memory");
            require(bound==player::Provider::current && !player::Pending::current &&
                    !flood::Provider::current && !flood::Pending::current,"Scope leaked");
        }
        require(!player::Provider::current,"Outer scope leaked");
        result.pc=pc;result.memory=bank.checkpoint();result.writes=counter.load();
        result.calls=stats->direct-before.direct;result.claims=stats->claims-before.claims;
        result.returns=stats->returns-before.returns;result.faults=stats->faults-before.faults;
        result.shadows=nested->calls-base.calls;result.nested_faults=nested->faults-base.faults;
        dirty.drain([&](Word at){result.pages.push_back(at);});
        return std::move(result);
    }
};
Json values(const Abi &a){
    return Json{{"gp",a.gp},{"eflags",a.eflags},{"xmm",a.xmm},
                {"fp",{a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr}},{"x87_depth",a.x87_depth}};
}
void check(const Json &row,Json &report) {
    const auto checked=Fixture(row,false).run(false);
    const auto actual=Fixture(row,false).run(true);
    const auto observed=Fixture(row,true).run(true);
    const Word stop=row.value("fault_pc",0u);
    if(!same(checked.abi,actual.abi) || checked.memory!=actual.memory || checked.writes!=actual.writes ||
       checked.pages!=actual.pages || checked.error!=actual.error || checked.pc!=actual.pc ||
       checked.mxcsr!=actual.mxcsr || checked.control!=actual.control || checked.status!=actual.status) {
        std::cerr<<"PC "<<std::hex<<checked.pc<<"/"<<actual.pc<<std::dec<<" writes "<<checked.writes
                 <<"/"<<actual.writes<<" error "<<checked.error<<"/"<<actual.error<<'\n';
        differences(checked.abi,actual.abi);
        throw std::runtime_error("Direct and ordinary transfers differ");
    }
    if(bool(stop)==actual.error.empty() || (stop && actual.pc!=stop) || checked.error!=observed.error ||
       checked.pc!=observed.pc || observed.memory!=checked.memory || observed.records.size()!=checked.writes ||
       observed.records.size()!=row.at("writes").size()) {
        std::cerr<<"PC "<<std::hex<<checked.pc<<"/"<<observed.pc<<" expected "<<stop<<std::dec
                 <<" writes "<<checked.writes<<"/"<<observed.records.size()<<"/"<<row.at("writes").size()
                 <<" error "<<checked.error<<"/"<<observed.error<<'\n';
        throw std::runtime_error("Original player call, PC or store count changed");
    }
    unsigned i=0;
    for(const auto &record:observed.records) {
        const auto &w=row.at("writes")[i++];
        if(w[0]!=record.instruction || w[1]!=record.address ||
                decode(w[2])!=record.before || decode(w[3])!=record.written) {
            std::cerr<<"Store "<<i<<" at "<<std::hex<<record.instruction<<std::dec<<" expected "<<w<<'\n';
            throw std::runtime_error("Original player store order changed");
        }
    }
    Abi expected{};
    expected.fs_base=0x60200000u;
    expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");
    expected.eflags=row.at("final_eflags");floating(expected,row.at("final_fp"));
    if(stop==0x14cfabu || stop==0x14cfb2u) {
        // 14CFA9 SHL EAX,1 leaves only AF undefined. Record the CPU value
        // and require the port's existing Flags::shift AF on every route.
        report["shift_af"].push_back(Json{{"pc",stop},{"i386",expected.eflags&0x10u},
                                          {"port",actual.abi.eflags&0x10u}});
        expected.eflags&=~0x10u;
    }
    expected.x87_depth=0;
    for(const auto &slot:row.at("x87")) {
        const auto raw=decode(slot);
        require(raw.size()==10 && expected.x87_depth<8,"Invalid original x87 register");
        std::memcpy(&expected.x87[expected.x87_depth++],raw.data(),10);
    }
    const bool direct=row.contains("combat") && !player::reference() && !(row.at("before_fp")[1].get<Word>()&0x3800u);
    const bool nested=row.contains("shadow") && !flood::reference() &&
                      !native_object_sphere_query_detail::reference_mode();
    require(actual.calls+actual.faults==direct && actual.claims==direct && actual.returns==actual.calls &&
            actual.combat+direct==row.count("combat") && actual.shadows==nested &&
            actual.shadow+actual.shadows==row.count("shadow"),"Unexpected player or Shadow admission");
    if(!same(expected,actual.abi) || !same(expected,observed.abi)) {
        std::cerr<<"ABI "<<row.at("name")<<' ';
        differences(expected,actual.abi);
        report["mismatch"].push_back(Json{{"case",row.at("name")},{"original",values(expected)},
              {"actual",values(actual.abi)},{"observed_same",same(actual.abi,observed.abi)}});
        if(!stop)throw std::runtime_error("Original player ABI mismatch");
    }
    Json result={{"pc",actual.pc},{"case",row.at("name")},{"fault",actual.error},
         {"stores",i},{"calls",actual.calls},{"claims",actual.claims},{"returns",actual.returns},
         {"faults",actual.faults},{"shadows",actual.shadows},{"shadow_faults",actual.nested_faults}};
    report["rows"].push_back(result);
}
}
int main(int argc,char **argv) try {
    require(argc==3 && player::metrics() && flood::metrics(),"Missing player test inputs");
    const Json rows=Json::parse(std::ifstream(argv[1]));
    Json report={{"mismatch",Json::array()},{"shift_af",Json::array()},{"rows",Json::array()}};
    for(const auto &row:rows)try {check(row,report);} catch(...) {
        std::cerr<<"row "<<row.at("name")<<'\n';throw;
    }
    std::ofstream(argv[2])<<report.dump(2)<<'\n';
    std::cout<<report["rows"].size()<<" cases, "<<report["mismatch"].size()<<" ABI mismatches\n";
    if(!report["mismatch"].empty())return 2;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
