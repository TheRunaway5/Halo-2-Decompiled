#include "halo2/native_campaign_ai_movement_resume_tu15.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <sstream>
#include <xmmintrin.h>

namespace {
using namespace halo2;using Json=nlohmann::json;using u32=std::uint32_t;
constexpr u32 stack_low=0x2000000u,stack_size=0x40000u,stop=0x3000000u;
struct FrameDirectionCheckpoint {};
struct AuthoredAreaCheckpoint {};
struct ActionGoalCheckpoint {};
struct UnitActionCheckpoint {};
struct PlacementEntryCheckpoint {};
struct BipedPlacementCheckpoint {};
struct BipedFacingCheckpoint {};
struct FlyingOriginCheckpoint {};
void check(bool value,const std::string &why){if(!value)throw std::runtime_error(why);}
std::vector<std::byte> bytes(const std::string &text){std::vector<std::byte> result;for(std::size_t i=0;i<text.size();i+=2)result.push_back(std::byte(std::stoul(text.substr(i,2),nullptr,16)));return result;}
std::string hex(std::span<const std::byte> data){const char digits[]="0123456789abcdef";std::string out;for(auto byte:data){auto n=std::to_integer<unsigned>(byte);out+=digits[n>>4];out+=digits[n&15];}return out;}
std::vector<std::byte> bank_bytes(const Json &bank,bool after=false){std::vector<std::byte> out(bank.at("size").get<std::size_t>());for(const auto &run:bank.at("before_runs")){const auto data=bytes(run[1]);std::ranges::copy(data,out.begin()+run[0].get<std::size_t>());}if(after)for(const auto &run:bank.at("after_runs")){const auto data=bytes(run[1]);std::ranges::copy(data,out.begin()+run[0].get<std::size_t>());}return out;}
struct Memory final:SourcePhysicsContactMemory {
    mutable std::map<u32,std::vector<std::byte>> banks;
    mutable std::vector<std::byte> stack=std::vector<std::byte>(stack_size);
    std::vector<SourcePhysicsContactRecordStore> stores;
    bool recording{},stop_before_frame_lookup{};
    bool stop_before_area_query{};
    mutable unsigned actor_pool_reads{};
    unsigned stop_on_definition_lookup{};
    mutable unsigned definition_lookups{};
    bool stop_before_unit_start{};
    u32 stop_attachment_address{};
    unsigned stop_on_attachment_read{};
    mutable unsigned attachment_reads{};
    u32 stop_physics_mode_address{};
    unsigned stop_on_physics_mode_read{};
    mutable unsigned physics_mode_reads{};
    const SourcePhysicsWorldRuntimeAbi *facing_abi{};
    u32 facing_address{},facing_eax{},facing_esp{};
    const SourcePhysicsWorldRuntimeAbi *flying_abi{};
    u32 flying_subject{},flying_esp{};
    std::pair<std::vector<std::byte>*,u32> locate(u32 at,std::size_t size)const {
        auto it=banks.upper_bound(at);if(it!=banks.begin()){--it;if(std::uint64_t(at-it->first)+size<=it->second.size())return {&it->second,at-it->first};}
        if(at>=stack_low && std::uint64_t(at)+size<=stack_low+stack_size)return {&stack,at-stack_low};
        std::ostringstream why;why<<"missing native command storage "<<std::hex<<at<<" width "<<size;throw std::runtime_error(why.str());
    }
    void read(u32 at,std::span<std::byte> out)const override{
        // Frozen 218880 prefixes end before its first retained frame lookup.
        if(stop_before_frame_lookup && at==0x505e78u && out.size()==4u)throw FrameDirectionCheckpoint{};
        // The frozen 200A40 prefix includes its actor lookup, then stops
        // before the second actor lookup at the 26C2A0 entry.
        if(stop_before_area_query && at==0x5020c8u && out.size()==4u && ++actor_pool_reads==2u)
            throw AuthoredAreaCheckpoint{};
        if(stop_on_definition_lookup && at==0x47d6c0u && out.size()==4u &&
           ++definition_lookups==stop_on_definition_lookup)throw ActionGoalCheckpoint{};
        if(stop_before_unit_start && (at==0x473ddcu || at==0x473de4u) && out.size()==4u)
            throw UnitActionCheckpoint{};
        if(stop_on_attachment_read && at==stop_attachment_address && out.size()==4u &&
           ++attachment_reads==stop_on_attachment_read)throw PlacementEntryCheckpoint{};
        if(stop_on_physics_mode_read && at==stop_physics_mode_address && out.size()==1u &&
           ++physics_mode_reads==stop_on_physics_mode_read)throw BipedPlacementCheckpoint{};
        if(facing_abi && at==facing_address && out.size()==4u && facing_abi->gp[0]==facing_eax &&
           facing_abi->gp[4]==facing_esp)throw BipedFacingCheckpoint{};
        if(flying_abi && at==0x4ecbd0u && out.size()==4u &&
           flying_abi->gp[0]==flying_subject && flying_abi->gp[4]==flying_esp)throw FlyingOriginCheckpoint{};
        const auto [data,offset]=locate(at,out.size());std::copy_n(data->begin()+offset,out.size(),out.begin());
    }
    void write(u32 at,std::span<const std::byte> value)override{const auto [data,offset]=locate(at,value.size());if(recording && data!=&stack)stores.push_back({0,at,{data->begin()+offset,data->begin()+offset+value.size()},{value.begin(),value.end()}});std::copy(value.begin(),value.end(),data->begin()+offset);}
    void word(u32 at,u32 value){std::array<std::byte,4> data{};for(unsigned i=0;i<4;++i)data[i]=std::byte(value>>(i*8));write(at,data);}
    explicit Memory(const Json &row){for(const auto &b:row.at("banks"))banks.emplace(b.at("address"),bank_bytes(b));}
};
}
int main(int argc,char **argv)try {
    check(argc==2,"Supply physical movement-resume fixture");std::ifstream input(argv[1]);const auto fixture=Json::parse(input);
    check(fixture.at("image_sha256")=="21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd" && fixture.at("backend")=="physical-unchanged-i386-offline","Original authority changed");
    check(fixture.at("instruction_patches").empty() && !fixture.at("supplied_original_outcomes").get<bool>(),"Original result supplied");
    std::size_t count{},stores{},tagged{},refused{},producer{},checks{},frame_checkpoints{},area_checkpoints{},action_checkpoints{},animation_attempts{};
    for(const auto &row:fixture.at("cases")) {
        const auto name=row.at("name").get<std::string>();check(row.at("physical_verified"),name+": original incomplete");Memory memory(row);SourcePhysicsWorldRuntimeAbi abi{};
        memory.stop_before_frame_lookup=row.value("stopped_at",stop)==0x218880u;
        memory.stop_before_area_query=row.value("stopped_at",stop)==0x26c2a0u;
        const auto end=row.value("stopped_at",stop);
        if(end==0xf070eu || end==0xf074fu) {
            memory.facing_abi=&abi;
            memory.facing_eax=row.at("boundary_gp")[0].get<u32>();
            memory.facing_address=end==0xf070eu?memory.facing_eax+8u:row.at("boundary_gp")[2].get<u32>();
            memory.facing_esp=row.at("boundary_gp")[4].get<u32>()-4u;
        }
        if(end==0x1d2cf0u && row.at("entry")==0x1fb3c0u) {
            memory.flying_abi=&abi;
            memory.flying_subject=row.at("boundary_gp")[0].get<u32>();
            memory.flying_esp=row.at("boundary_gp")[4].get<u32>();
        }
        memory.stop_before_unit_start=end==0xe8e50u;
        if(end==0xbba80u) {
            memory.stop_attachment_address=row.at("boundary_gp")[7].get<u32>()+0x14u;
            memory.stop_on_attachment_read=1u+unsigned(std::ranges::count_if(row.at("reads"),[&](const auto &load){
                return load.at("address")==memory.stop_attachment_address && load.at("bytes")==4u;
            }));
        }
        if(end==0xe7be0u) {
            memory.stop_physics_mode_address=row.at("boundary_gp")[7].get<u32>()+0x3dcu;
            memory.stop_on_physics_mode_read=1u+unsigned(std::ranges::count_if(row.at("reads"),[&](const auto &load){
                return load.at("address")==memory.stop_physics_mode_address && load.at("bytes")==1u;
            }));
        }
        if(end==0x26c850u || end==0x26c7a0u)
            memory.stop_on_definition_lookup=1u+unsigned(std::ranges::count_if(row.at("reads"),[](const auto &r){
                return r.at("address")==0x47d6c0u && r.at("bytes")==4u;
            }));
        for(unsigned i=0;i<8;++i){abi.gp[i]=row.at("gp")[i];for(unsigned k=0;k<4;++k)abi.xmm[i][k]=row.at("xmm")[i][k];}
        abi.eflags=0x202u;abi.floating_point=SourcePhysicsFactoryFloatingPoint{row.at("before_fp")[0],row.at("before_fp")[2]};abi.x87_status=row.at("before_fp")[1];
        std::vector<u32> words{stop,row.at("matrix"),row.at("source")};for(const auto &a:row.at("stack_arguments"))words.push_back(a);
        for(std::size_t i=0;i<words.size();++i)memory.word(abi.gp[4]+u32(i)*4u,words[i]);
        const auto entry=row.at("entry").get<u32>();const bool is_producer=row.value("producer_region",false);
        if(entry==0x1fb3c0u) {
            const SourcePhysicsContactRuntimeCall waypoint{0x1fbed6u,entry,false};
            check(!native_campaign_ai_waypoint_call_tu15(memory,waypoint,abi),name+": wrong waypoint continuation admitted");
            memory.word(abi.gp[4],0x1fbedbu);
            check(native_campaign_ai_waypoint_call_tu15(memory,waypoint,abi),name+": live waypoint site refused");
            check(!native_campaign_ai_waypoint_call_tu15(memory,{0x1fbed5u,entry,false},abi),
                  name+": unqualified waypoint site admitted");
            check(!native_campaign_ai_waypoint_call_tu15(memory,{0x1fbed6u,entry,true},abi),
                  name+": waypoint tail dispatch admitted");
        }
        if(entry==0x1fbb80u) {
            check(native_campaign_ai_ground_vehicle_waypoint_tu15_admits(memory,abi.gp[0]),
                  name+": outer actor branch refused authentic header");
            memory.word(abi.gp[4],0x1eb871u);
        }
        memory.recording=true;
        unsigned attempts{};
        SourcePhysicsContactRecordObserver observe=[&](const auto &event){
            if(row.value("observe_animation_attempts",false) && (event.instruction==0xf0646u || event.instruction==0xf066du)) {
                const auto child_stack=event.address-0x13u-0x20u;
                const auto load_word=[&](u32 address) {
                    std::array<std::byte,4> data{};memory.read(address,data);
                    u32 value{};for(unsigned i=0;i<data.size();++i)value|=std::to_integer<u32>(data[i])<<(i*8u);
                    return value;
                };
                const auto &call=row.at("calls").at(attempts++);
                check(call.at("entry")==0x111b10u && load_word(child_stack)==(event.instruction==0xf0646u?0xf0644u:0xf066bu),
                      name+": animation attempt continuation differs");
                const auto &arguments=call.at("arguments");
                for(unsigned i=0;i<arguments.size();++i)
                    check(load_word(child_stack+4u+i*4u)==arguments.at(i),name+": animation attempt argument differs");
                const bool accepted=row.value("accepted_animation",false) && attempts==row.at("calls").size();
                check(event.written[0]==std::byte(accepted),name+": animation result differs");
            }
            const auto [data,offset]=memory.locate(event.address,event.written.size());(void)offset;
            if(data==&memory.stack)return;
            check(!memory.stores.empty() && memory.stores.back().address==event.address && memory.stores.back().written==event.written,name+": store observer mismatch");
            memory.stores.back().instruction=event.instruction;
        };
        const auto mxcsr=_mm_getcsr();std::uint16_t cw{},sw{};asm volatile("fnstcw %0\n\tfnstsw %1":"=m"(cw),"=m"(sw));
        u32 refusal{},refusal_site{};bool frame_checkpoint{},area_checkpoint{},action_checkpoint{},unit_checkpoint{},placement_checkpoint{},biped_checkpoint{},facing_checkpoint{};
        bool flying_checkpoint{};
        try{native_campaign_ai_movement_resume_call_tu15(memory,entry,abi,{},observe);}
        catch(const FrameDirectionCheckpoint &){frame_checkpoint=true;}
        catch(const AuthoredAreaCheckpoint &){area_checkpoint=true;}
        catch(const ActionGoalCheckpoint &){action_checkpoint=true;}
        catch(const UnitActionCheckpoint &){unit_checkpoint=true;}
        catch(const PlacementEntryCheckpoint &){placement_checkpoint=true;}
        catch(const BipedPlacementCheckpoint &){biped_checkpoint=true;}
        catch(const BipedFacingCheckpoint &){facing_checkpoint=true;}
        catch(const FlyingOriginCheckpoint &){flying_checkpoint=true;}
        catch(const NativeCampaignAiPerformRequiredOwnerTu15 &error){refusal=error.entry();refusal_site=error.site();}
        catch(const std::exception &error){throw std::runtime_error(name+": "+error.what());}
        memory.facing_abi=nullptr;
        memory.flying_abi=nullptr;
        std::uint16_t after_cw{},after_sw{};asm volatile("fnstcw %0\n\tfnstsw %1":"=m"(after_cw),"=m"(after_sw));check(cw==after_cw && sw==after_sw && mxcsr==_mm_getcsr(),name+": host FP leaked");
        if(row.value("observe_animation_attempts",false)) {
            check(attempts==row.at("calls").size(),name+": animation attempt count differs");
            animation_attempts+=attempts;
        }
        if(is_producer){check(end==0x2b0c4au && !refusal,name+": producer boundary differs");++producer;}
        else if(end==0x218880u){check(frame_checkpoint && !refusal,name+": original frame checkpoint differs");++frame_checkpoints;}
        else if(end==0x26c2a0u){check(area_checkpoint && !refusal,name+": original area checkpoint differs");++area_checkpoints;}
        else if(end==0x26c850u || end==0x26c7a0u){check(action_checkpoint && !refusal,name+": original post-action checkpoint differs");++action_checkpoints;}
        else if(end==0xe8e50u) {
            check(unit_checkpoint && !refusal,name+": original unit action boundary differs");
            for(unsigned reg : {0u,3u,4u,5u,6u,7u})
                check(abi.gp[reg]==row.at("boundary_gp")[reg],name+": unit action caller GP differs");
            if(row.value("mode",0u)==4u) {
                for(unsigned reg:{1u,2u})
                    check(abi.gp[reg]==row.at("boundary_gp")[reg],name+": actor orientation GP differs");
                checks+=2;
            }
            check((abi.eflags&0x8c5u)==(row.at("boundary_eflags").get<u32>()&0x8c5u),name+": unit action flags differ");
            std::array<std::byte,4> return_address{};memory.read(abi.gp[4],return_address);
            check(hex(return_address)=="e80b2000",name+": expected original action continuation");
            ++action_checkpoints;checks+=7;
        }
        else if(end==0xf05f0u) {
            const auto site=row.value("mode",0u)==4u?0xef151u:0xef2e4u;
            check(refusal==end && refusal_site==site,name+": original animation action boundary differs");
            for(unsigned reg=0;reg<8;++reg)
                check(abi.gp[reg]==row.at("boundary_gp")[reg],name+": animation action caller GP differs "+std::to_string(reg));
            check((abi.eflags&0x8d5u)==(row.at("boundary_eflags").get<u32>()&0x8d5u),name+": animation action flags differ");
            std::array<std::byte,20> arguments{};memory.read(abi.gp[4],arguments);
            check(hex(arguments)==row.at("terminal_stack").get<std::string>(),name+": original animation action arguments differ");
            ++refused;checks+=10;
        }
        else if(end==0xbba80u) {
            check(placement_checkpoint && !refusal,name+": original placement boundary differs");
            for(unsigned reg=0;reg<8;++reg)
                check(abi.gp[reg]==row.at("boundary_gp")[reg],name+": placement caller GP differs "+std::to_string(reg));
            check((abi.eflags&0x8c5u)==(row.at("boundary_eflags").get<u32>()&0x8c5u),name+": placement flags differ");
            std::array<std::byte,4> continuation{};memory.read(abi.gp[4],continuation);
            check(hex(continuation)==row.at("terminal_stack").get<std::string>(),name+": placement continuation differs");
            ++action_checkpoints;checks+=10;
        }
        else if(end==0xe7be0u || end==0xb95d0u || end==0xba870u || end==0xcea70u || end==0xbbac0u || end==0x1cc310u) {
            const auto expected_site=row.at("provider_call").get<u32>();
            if(end==0xe7be0u) {
                check(biped_checkpoint && !refusal,name+": original biped placement checkpoint differs");
                ++action_checkpoints;
            } else {
                check(refusal==end && refusal_site==expected_site,name+": placement owner differs");
                ++refused;
            }
            for(unsigned reg=0;reg<8;++reg)
                check(abi.gp[reg]==row.at("boundary_gp")[reg],name+": placement owner GP differs "+std::to_string(reg));
            const auto flags_mask=end==0xe7be0u || end==0x1cc310u?0x8d5u:0x8c5u;
            check((abi.eflags&flags_mask)==(row.at("boundary_eflags").get<u32>()&flags_mask),name+": placement owner flags differ");
            auto arguments=bytes(row.at("terminal_stack").get<std::string>());
            const auto expected=arguments;memory.read(abi.gp[4],arguments);
            check(arguments==expected,name+": placement owner stack differs");
            if(end==0xe7be0u || end==0x1cc310u || expected_site==0xe7c29u) {
                for(unsigned reg=0;reg<4;++reg)
                    for(unsigned lane=0;lane<4;++lane)
                        check(abi.xmm[reg][lane]==row.at("boundary_xmm")[reg][lane],name+": frame result XMM differs");
                checks+=16;
            }
            checks+=10;
        }
        else if(end==0xf070eu) {
            check(facing_checkpoint && !refusal,name+": original post-placement normalization checkpoint differs");
            for(unsigned reg=0;reg<8;++reg)
                check(abi.gp[reg]+(reg==4?4u:0u)==row.at("boundary_gp")[reg],name+": post-placement GP differs "+std::to_string(reg));
            check((abi.eflags&0x8d5u)==(row.at("boundary_eflags").get<u32>()&0x8d5u),name+": post-placement flags differ");
            auto stack=bytes(row.at("terminal_stack").get<std::string>());
            const auto expected=stack;
            memory.read(abi.gp[4]+4u,stack);
            check(stack==expected,name+": post-placement caller stack differs");
            std::array<std::byte,4> continuation{};
            memory.read(abi.gp[4],continuation);
            check(hex(continuation)=="13070f00",name+": normalization continuation differs");
            ++action_checkpoints;checks+=11;
        }
        else if(end==0xf074fu) {
            check(facing_checkpoint && !refusal,name+": original action transform checkpoint differs");
            for(unsigned reg=0;reg<8;++reg)
                check(abi.gp[reg]+(reg==4?4u:0u)==row.at("boundary_gp")[reg],name+": action transform GP differs "+std::to_string(reg));
            check((abi.eflags&0x8d5u)==(row.at("boundary_eflags").get<u32>()&0x8d5u),name+": action transform flags differ");
            auto stack=bytes(row.at("terminal_stack").get<std::string>());
            const auto expected=stack;
            memory.read(abi.gp[4]+4u,stack);
            check(stack==expected,name+": action transform caller stack differs");
            std::array<std::byte,4> continuation{};
            memory.read(abi.gp[4],continuation);
            check(hex(continuation)=="54070f00",name+": action transform continuation differs");
            for(unsigned lane=0;lane<4;++lane)
                check(abi.xmm[7][lane]==row.at("boundary_xmm")[7][lane],name+": action transform zero lane differs");
            ++action_checkpoints;checks+=15;
        }
        else if(end==0x1d2cf0u && entry==0x1fb3c0u) {
            check(flying_checkpoint && !refusal,name+": original flying origin checkpoint differs");
            for(unsigned reg=0;reg<8;++reg)
                check(abi.gp[reg]==row.at("boundary_gp")[reg],name+": flying origin GP differs "+std::to_string(reg));
            check((abi.eflags&0x8d5u)==(row.at("boundary_eflags").get<u32>()&0x8d5u),name+": flying origin flags differ");
            auto stack=bytes(row.at("terminal_stack").get<std::string>());
            const auto expected=stack;
            memory.read(abi.gp[4],stack);
            check(stack==expected,name+": flying origin stack differs");
            ++action_checkpoints;checks+=10;
        }
        else if(end!=stop){check(refusal==end,name+": native refusal differs");++refused;}
        else {
            check(!refusal,name+": unexpected native refusal "+std::to_string(refusal));const auto &gp=row.at("boundary_gp");
            const u32 mask=entry==0x1fb4f0u || entry==0x1fb3c0u?0xffu:0;
            check((abi.gp[0]&mask)==(gp[0].get<u32>()&mask),name+": result differs");if(entry==0x1ebbd0u)check(abi.xmm[0][0]==row.at("boundary_xmm")[0][0],name+": radius differs");
            if(entry==0x1fb3c0u && row.value("waypoint_advanced",false)) {
                for(unsigned lane=0;lane<4;++lane)
                    check(abi.xmm[0][lane]==row.at("boundary_xmm")[0][lane],name+": waypoint delta lane differs");
                checks+=4;
            }
            if(entry==0x1fbb80u) {
                for(unsigned reg:{0u,1u,2u})
                    check(abi.gp[reg]==gp[reg].get<u32>(),name+": composed actor result GP differs");
                check((abi.eflags&0x8d5u)==(row.at("boundary_eflags").get<u32>()&0x8d5u),
                      name+": composed actor result flags differ");
                checks+=4;
            }
            for(unsigned i:{3u,4u,5u,6u,7u})check(abi.gp[i]==gp[i].get<u32>(),name+": saved GP/ESP differs");checks+=6;
        }
        check(abi.floating_point->x87_control_word==row.at("after_fp")[0] && abi.x87_status==row.at("after_fp")[1] && abi.floating_point->mxcsr==row.at("after_fp")[2],name+": FP differs");++checks;
        for(const auto &b:row.at("banks")) {
            const auto expected=bank_bytes(b,true);const auto &actual=memory.banks.at(b.at("address"));
            if(expected!=actual){std::size_t n{};while(n<expected.size() && actual[n]==expected[n])++n;std::ostringstream why;why<<name<<": DATA mismatch "<<std::hex<<b.at("address").get<u32>()+n<<" native="<<std::to_integer<unsigned>(actual[n])<<" original="<<std::to_integer<unsigned>(expected[n]);throw std::runtime_error(why.str());}
        }
        const auto &writes=row.at("writes");
        for(std::size_t n=0;n<std::min(memory.stores.size(),writes.size());++n) {
            const auto &a=memory.stores[n];const auto &b=writes[n];
            const bool pc=a.instruction==0 || a.instruction==b.at("instruction");
            check(pc && a.address==b.at("address") && hex(a.before)==b.at("before").get<std::string>() &&
                  hex(a.written)==b.at("written").get<std::string>(),
                  name+": ordered store "+std::to_string(n)+" differs, native "+
                  Json{{"address",a.address},{"instruction",a.instruction},{"before",hex(a.before)},{"written",hex(a.written)}}.dump()+
                  " original "+b.dump());
            tagged+=a.instruction!=0;
        }
        check(memory.stores.size()==writes.size(),name+": store count differs native="+std::to_string(memory.stores.size())+" original="+std::to_string(writes.size()));
        stores+=writes.size();++count;
    }
    std::cout<<Json{{"passed",true},{"cases",count},{"producer_regions",producer},{"named_refusals",refused},{"frame_checkpoints",frame_checkpoints},{"area_checkpoints",area_checkpoints},{"action_checkpoints",action_checkpoints},{"animation_attempts",animation_attempts},{"ordered_stores",stores},{"tagged_store_pcs",tagged},{"gp_fp_assertions",checks},{"ordered_reads_claimed",false},{"private_child_frames_claimed",false}}.dump()<<'\n';return 0;
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
