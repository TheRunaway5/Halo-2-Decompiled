#include "audio/native_campaign_audio_stop_callback_adapter.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
namespace {
using namespace halo2;using J=nlohmann::json;
void check(bool value,const std::string& reason){if(!value)throw std::runtime_error(reason);}
std::vector<std::byte> decode(const std::string& text){std::vector<std::byte> result;for(std::size_t i=0;i<text.size();i+=2)result.push_back(std::byte(std::stoul(text.substr(i,2),nullptr,16)));return result;}
std::string encode(std::span<const std::byte> bytes){constexpr char digits[]="0123456789abcdef";std::string result;for(auto byte:bytes){auto n=std::to_integer<unsigned>(byte);result+=digits[n>>4];result+=digits[n&15];}return result;}
struct Memory final:SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::vector<std::byte>> banks;
    struct Read {std::uint32_t address;std::vector<std::byte> bytes;unsigned stores_before;};
    mutable std::vector<Read> reads;
    struct Written {std::uint32_t address;std::vector<std::byte> before,written;};
    std::vector<Written> writes;unsigned store_count{};
    auto locate(std::uint32_t address,std::size_t size)const {
        auto found=banks.upper_bound(address);check(found!=banks.begin(),"Stop callback input owner absent");--found;
        check(std::uint64_t(address-found->first)+size<=found->second.size(),"Stop callback input extent absent");return found;
    }
    void read(std::uint32_t address,std::span<std::byte> result)const override {
        const auto bank=locate(address,result.size());std::copy_n(bank->second.begin()+address-bank->first,result.size(),result.begin());
        if(address<0x2000000u)reads.push_back({address,{result.begin(),result.end()},store_count});
    }
    void write(std::uint32_t address,std::span<const std::byte> input)override {
        if(!reads.empty()&&reads.back().address==address&&reads.back().bytes.size()==input.size())reads.pop_back();
        const auto bank=locate(address,input.size());auto& owner=banks.at(bank->first);const auto offset=address-bank->first;
        writes.push_back({address,{owner.begin()+offset,owner.begin()+offset+input.size()},{input.begin(),input.end()}});
        std::copy(input.begin(),input.end(),owner.begin()+offset);
        ++store_count;
    }
};
std::uint16_t control(){std::uint16_t value;asm volatile("fnstcw %0":"=m"(value));return value;}
std::uint16_t status(){std::uint16_t value;asm volatile("fnstsw %0":"=a"(value));return value;}
void run(const char* path) {
    check(native_tu15_sound_manager_owns_entry(0x127aa0u) && !native_tu15_sound_manager_calls_out(0x127aa0u),
        "Sound-class predicate lost its native World owner");
    for(const auto entry:{0x12aa20u,0x12aad0u,0x18f700u,0x223fb0u,0x224400u,0x2244a0u,0x224540u,0x224590u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "Source eligibility entry lost its native World owner or callback contract");
    for(const auto entry:{0x129e30u,0x12d0e0u,0x224a60u,0x2b81c0u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "Source stop entry lost its native World owner or callback contract");
    check(native_tu15_sound_manager_owns_entry(0x389671u) && !native_tu15_sound_manager_calls_out(0x389671u),
        "Retained stream status lost its native World owner");
    for(const auto entry:{0x2b7e80u,0x2b80f0u,0x384db4u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "Stream flush or SDK status entry lost its native World owner or callback contract");
    for(const auto entry:{0x384e7cu,0x385902u,0x384ecdu,0x385907u,0x38a154u,0x389ab0u,0x3895ffu})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "SDK stop entry lost its native World owner or device callback contract");
    for(const auto entry:{0x3914c4u,0x3919e0u,0x391b0bu,0x391d94u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "PCM media release lost its native World owner or platform callback contract");
    for(const auto entry:{0x2b7f50u,0x2b8120u,0x2b81a0u,0x3914dau,0x391d26u,0x391defu,0x391e90u,0x391f11u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "PCM media factory lost its native World owner or decoder callback contract");
    for(const auto entry:{0x3920d7u,0x3921beu,0x392b89u,0x3941a5u,0x39421fu,0x3942d6u,0x3942fau,0x39551fu})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "PCM decoder lost its native World owner or heap callback contract");
    check(native_tu15_sound_manager_owns_entry(0x39220au) && !native_tu15_sound_manager_calls_out(0x39220au),
        "PCM decoder format lost its native World owner");
    for(const auto entry:{0x394f57u,0x39527fu,0x396674u,0x3966b1u,0x396bd0u,0x39a5e7u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "PCM codec initialization lost its native World owner or workspace callback");
    for(const auto entry:{0x3943b3u,0x395166u,0x395635u,0x396efau,0x39bafcu})
        check(native_tu15_sound_manager_owns_entry(entry) && !native_tu15_sound_manager_calls_out(entry),
            "PCM frame sizing, channel initialization or reader lost its native World owner");
    for(const auto entry:{0x391b2bu,0x391aaau,0x3915e3u,0x391f1au,0x392613u,0x392790u,0x39424bu,0x394269u,
            0x394287u,0x3942acu,0x39458fu,0x394935u,0x396b38u,0x393aa3u,0x393eabu,0x392857u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "PCM packet processing lost its native World owner or codec callback contract");
    check(native_tu15_sound_manager_owns_entry(0x396f35u) && !native_tu15_sound_manager_calls_out(0x396f35u),
        "PCM reader reset lost its native World owner");
    check(native_tu15_sound_manager_owns_entry(0x3970dau) && !native_tu15_sound_manager_calls_out(0x3970dau),
        "WMA packet rewind lost its native World owner");
    check(native_tu15_sound_manager_owns_entry(0x396520u) && !native_tu15_sound_manager_calls_out(0x396520u),
        "WMA overlap selection lost its native World owner");
    check(native_tu15_sound_manager_owns_entry(0x3974a3u) && !native_tu15_sound_manager_calls_out(0x3974a3u),
        "WMA channel history lost its native World owner");
    check(native_tu15_sound_manager_owns_entry(0x396637u) && !native_tu15_sound_manager_calls_out(0x396637u),
        "WMA first-frame channel detection lost its native World owner");
    for(const auto entry:{0x394c8cu,0x3961b5u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "WMA coefficients lost their native World owner or codec callback contract");
    for(const auto entry:{0x394bcfu,0x396149u,0x39971fu,0x33c2b5u,0x39a282u})
        check(native_tu15_sound_manager_owns_entry(entry) && !native_tu15_sound_manager_calls_out(entry),
            "WMA subframe state lost its native World owner");
    for(const auto entry:{0x399c72u,0x395edeu,0x39c527u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "WMA subframe header lost its native World owner or reader callback contract");
    check(native_tu15_sound_manager_owns_entry(0x396226u) && !native_tu15_sound_manager_calls_out(0x396226u),
        "WMA band gain lost its native World owner");
    for(const auto entry:{0x396260u,0x39954bu})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "WMA channel unpacking lost its native World owner or reader callback contract");
    for(const auto entry:{0x39b4adu,0x39b2b1u,0x398b65u,0x396aecu})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "WMA transform or sample renderer lost its native World owner or callback contract");
    check(native_tu15_sound_manager_owns_entry(0x395bd0u) && !native_tu15_sound_manager_calls_out(0x395bd0u),
        "WMA scalar channel renderer lost its native World owner");
    check(native_tu15_sound_manager_owns_entry(0x2b7fa0u) && native_tu15_sound_manager_calls_out(0x2b7fa0u),
        "PCM producer lost its native World owner or media callback contract");
    for(const auto entry:{0x2b80e0u,0x2b8100u})
        check(native_tu15_sound_manager_owns_entry(entry) && !native_tu15_sound_manager_calls_out(entry),
            "PCM submission bookkeeping lost its native World owner");
    for(const auto entry:{0x3945c3u,0x39479du,0x396853u,0x396f4eu,0x397139u,0x3971bau,0x39723eu,0x3972adu,0x39731fu,0x3973c5u})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "WMA bit reader lost its native World owner or refill callback contract");
    for(const auto entry:{0x391c21u,0x391dcau,0x392dc0u,0x392d09u,0x392eb1u,0x392f6au,0x393467u,0x393507u,0x39393au})
        check(native_tu15_sound_manager_owns_entry(entry) && native_tu15_sound_manager_calls_out(entry),
            "PCM parser lost its native World owner or media callback contract");
    for(const auto entry:{0x391979u,0x392c5du})
        check(native_tu15_sound_manager_owns_entry(entry) && !native_tu15_sound_manager_calls_out(entry),
            "PCM buffered reads or duration calculation lost their native World owner");
    std::ifstream input(path);check(bool(input),"Physical original stop_callback fixture absent");const auto fixture=J::parse(input);
    check(fixture.at("image_sha256")=="21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd","Stop callback reference image changed");
    check(fixture.at("backend")=="unchanged-tu15-physical-i386-interleaved-inputs-stores-fp","Independent original stop_callback backend absent");
    unsigned cases{},reads{},stores{};
    for(const auto& row:fixture.at("cases")) {
        const auto name=row.at("name").get<std::string>();Memory memory;
        for(const auto& bank:row.at("banks"))memory.banks.emplace(bank.at("address"),decode(bank.at("before")));
        const auto stack=row.at("stack").get<std::uint32_t>();
        memory.banks.emplace(stack-0x1000u,std::vector<std::byte>(0x2000u));auto& data=memory.banks.at(stack-0x1000u);
        const auto stop=row.at("stop").get<std::uint32_t>();for(unsigned i=0;i<4;++i)data[0x1000u+i]=std::byte(stop>>(i*8));
        SourcePhysicsContactRuntimeAbi abi{};abi.gp=row.at("gp").get<decltype(abi.gp)>();abi.xmm=row.at("xmm").get<decltype(abi.xmm)>();
        abi.x87_depth=row.at("before_x87").size();
        for(unsigned index=0;index<abi.x87_depth;++index){const auto value=decode(row.at("before_x87")[index]);std::memcpy(&abi.x87[index],value.data(),10);}
        const auto gp=abi.gp;const auto xmm=abi.xmm;abi.eflags=2;
        const auto before=row.at("before_fp");const SourcePhysicsFactoryFloatingPoint fp{before[0],before[2]};
        abi.floating_point=fp;abi.x87_status=before[1];std::vector<SourcePhysicsContactRecordStore> writes;
        SourcePhysicsContactRecordObserver observer;
        SourcePhysicsContactRuntimeServices services;
        services.required_owner=[](auto&,const auto&,auto&,const auto&){throw std::runtime_error("Stop callback escaped its native dependency closure");};
        native_tu15_sound::CampaignContext context{memory,fp,observer,services};
        const auto host_cw=control(),host_sw=status();const auto host_mxcsr=_mm_getcsr();
        const auto entry=row.at("entry").get<std::uint32_t>();
        const auto arguments=row.at("arguments").get<std::vector<std::uint32_t>>();
        for(unsigned index=0;index<arguments.size();++index)for(unsigned byte=0;byte<4;++byte)data[0x1004u+index*4u+byte]=std::byte(arguments[index]>>(byte*8));
        switch(entry) {
        case 0x18f6b0u:
            check(native_tu15_sound_manager_owns_entry(entry)&&!native_tu15_sound_manager_calls_out(entry),"Actual manager did not own the closed stop callback");
            check(!native_tu15_sound_manager_owns_entry(0xbcdf0u)&&!native_tu15_sound_manager_owns_entry(0xd3300u),"Internal generic helpers were globally overridden");
            native_tu15_sound_manager_run(memory,entry,abi,fp,observer,services);break;
        case 0xbcdf0u:native_tu15_sound::campaign_stop_callback_adapter::object(context,abi);break;
        case 0xd3300u:native_tu15_sound::campaign_stop_callback_adapter::clear(context,abi);break;
        default:throw std::runtime_error("Unknown stop callback owner");
        }
        const auto& actual_writes=memory.writes;
        check(control()==host_cw&&status()==host_sw&&_mm_getcsr()==host_mxcsr,name+": leaked native stop callback FP state");
        check(memory.reads.size()==row.at("reads").size(),name+": ordered stop callback input count differs "+std::to_string(memory.reads.size())+"/"+std::to_string(row.at("reads").size()));
        for(unsigned i=0;i<memory.reads.size();++i) {
            const auto& actual=memory.reads[i];const auto& expected=row.at("reads")[i];
            check(actual.address==expected.at("address")&&actual.stores_before==expected.at("stores_before")&&encode(actual.bytes)==expected.at("value").get<std::string>(),
                name+": ordered stop callback input differs at "+std::to_string(i)+" actual "+std::to_string(actual.address)+"/"+std::to_string(actual.stores_before)+" expected "+expected.dump());
        }
        check(actual_writes.size()==row.at("writes").size(),name+": ordered stop callback store count differs");
        for(unsigned i=0;i<actual_writes.size();++i) {
            const auto& actual=actual_writes[i];const auto& expected=row.at("writes")[i];
            check(actual.address==expected.at("address")&&
                encode(actual.before)==expected.at("before").get<std::string>()&&encode(actual.written)==expected.at("written").get<std::string>(),
                name+": ordered stop callback store differs at "+std::to_string(i));
        }
        for(const auto& bank:row.at("banks"))check(encode(memory.banks.at(bank.at("address")))==bank.at("after").get<std::string>(),name+": retained stop callback bank differs");
        const auto after=row.at("after_fp");const auto got=abi.floating_point.value();
        check(got.x87_control_word==after[0]&&abi.x87_status==after[1]&&got.mxcsr==after[2],name+": physical stop callback FP differs "+J::array({got.x87_control_word,abi.x87_status,got.mxcsr}).dump()+"/"+after.dump());
        for(unsigned reg:{3u,5u,6u,7u})check(abi.gp[reg]==gp[reg],name+": callee-saved stop callback GPR differs");
        check(abi.gp[4]==row.at("after_gp")[4],name+": stop callback return stack differs");
        for(unsigned reg:{3u,5u,6u,7u})check(abi.gp[reg]==row.at("after_gp")[reg],name+": actual original nonvolatile differs");
        check(abi.x87_depth==row.at("after_x87").size(),name+": original occupied x87 depth differs");
        for(unsigned index=0;index<abi.x87_depth;++index)check(encode(std::span(reinterpret_cast<const std::byte*>(&abi.x87[index]),10))==row.at("after_x87")[index].get<std::string>(),name+": original occupied x87 operand differs");
        for(unsigned reg=0;reg<8;++reg)check(abi.xmm[reg]==row.at("after_xmm")[reg].get<std::array<std::uint32_t,4>>(),name+": actual SIMD contract differs");
        if(entry==0xbcdf0u)check(abi.gp[0]==row.at("after_gp")[0],name+": actual salted object lookup result differs");
        ++cases;reads+=memory.reads.size();stores+=actual_writes.size();
    }
    check(cases>0,"Empty physical stop callback corpus");std::cout<<cases<<" complete original campaign stop_callback calls, "<<reads<<" ordered inputs and "<<stores<<" ordered stores with exact physical FP passed\n";
}
}
int main(int argc,char** argv)try{check(argc==2,"Supply original physical stop callback fixture");run(argv[1]);return 0;}
catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
