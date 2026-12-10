#include "campaign/native_campaign_bsp_trigger_tu15.hpp"
#include "campaign/native_campaign_map_retirement_tu15.hpp"
#include "halo2/native_campaign_script_builtins_tu15.hpp"
#include "halo2/source_campaign_activation_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json=nlohmann::json;
using physics_world_runtime_detail::WorldState;

std::vector<std::byte> parse_hex(const std::string &text) {
    std::vector<std::byte> bytes;
    bytes.reserve(text.size()/2);
    for(std::size_t n=0;n<text.size();n+=2)
        bytes.push_back(std::byte(std::stoul(text.substr(n,2),nullptr,16)));
    return bytes;
}

std::string hex(std::span<const std::byte> bytes) {
    std::string text;
    constexpr char digits[]="0123456789abcdef";
    text.reserve(bytes.size()*2);
    for(auto byte:bytes) {
        const auto value=std::to_integer<unsigned>(byte);
        text+=digits[value>>4u];
        text+=digits[value&0xfu];
    }
    return text;
}

struct Memory final:SourcePhysicsContactMemory {
    struct Region { std::uint32_t address;std::vector<std::byte> bytes; };
    std::vector<Region> banks;

    std::pair<std::size_t,std::size_t> locate(std::uint32_t address,std::size_t width)const {
        for(std::size_t i=0;i<banks.size();++i) {
            const auto &bank=banks[i];
            if(address>=bank.address && std::uint64_t(address-bank.address)+width<=bank.bytes.size())
                return {i,address-bank.address};
        }
        throw std::runtime_error("BSP request escaped declared bank at "+std::to_string(address));
    }

    void read(std::uint32_t address,std::span<std::byte> out)const override {
        const auto [bank,offset]=locate(address,out.size());
        std::ranges::copy(std::span(banks[bank].bytes).subspan(offset,out.size()),out.begin());
    }
    void write(std::uint32_t address,std::span<const std::byte> bytes)override {
        const auto [bank,offset]=locate(address,bytes.size());
        std::ranges::copy(bytes,banks[bank].bytes.begin()+offset);
    }
};

void require(bool condition,const std::string &message) {
    if(!condition)throw std::runtime_error(message);
}

unsigned verify(const Json &fixture,[[maybe_unused]] bool linked_retirement=false) {
    Memory memory;
    for(const auto &row:fixture.at("banks"))
        memory.banks.push_back({row.at("address").get<std::uint32_t>(),parse_hex(row.at("before"))});
    const auto name=fixture.at("name").get<std::string>();
    const auto stack=fixture.at("stack").get<std::uint32_t>();
    const auto phase=fixture.at("phase").get<std::string>();
    const auto expected=fixture.at("expected_writes");
    auto observed=Json::array();
    auto callback_frames=Json::array();
    WorldState *retiring_world{};
    const SourcePhysicsContactRecordObserver observer=[&](const auto &store) {
        if(phase=="map-retirement" || store.address<stack-0x1000u || store.address>=stack+0x300u)
            observed.push_back(Json::array({store.instruction,store.address,hex(store.before),hex(store.written)}));
        if(retiring_world && store.instruction==0x13a7f8u)
            callback_frames.push_back(Json::array({retiring_world->gp,retiring_world->save().eflags&0x8c5u}));
    };

    if(phase=="trigger") {
        SourcePhysicsContactRuntimeServices services;
        SourcePhysicsFactoryFloatingPoint fp{0x027fu,fixture.at("mxcsr").get<std::uint32_t>()};
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp=fixture.at("initial_registers").get<decltype(abi.gp)>();
        abi.eflags=0x202u;
        abi.floating_point=fp;
        physics_step_detail::FpScope environment(fp);
        WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        unsigned point_tests=0;
        const auto contains=[&](auto &s) {
            ++point_tests;
            const NativeCampaignScriptBank bank(s.memory,{}, {fp.x87_control_word,fp.mxcsr});
            const auto volume=std::bit_cast<std::int16_t>(std::uint16_t(s.gp[0]));
            const bool inside=native_campaign_script_tu15::trigger_volume_test_point(bank,volume,s.gp[7]);
            s.gp[0]=(s.gp[0]&0xffffff00u)|std::uint32_t(inside);
            require(s.pop()==0x1507e3u,name+" contained-point return differs");
        };
        require(native_campaign_bsp_trigger_detail::scan(state,contains),name+" refused original campaign player");
        require(point_tests==fixture.at("point_tests"),name+" contained-point call count differs");
        require(Json(state.gp)==fixture.at("final_registers"),name+" registers differ at 150829");
        const auto flags=state.save().eflags;
        const auto mask=fixture.at("defined_flags").get<std::uint32_t>();
        require((flags&mask)==(fixture.at("final_flags").get<std::uint32_t>()&mask),
                name+" defined flags differ at 150829");
        require(physics_step_detail::r(memory,stack+0x10u,4)==fixture.at("scenario_frame_word"),
                name+" scenario frame word differs at 150829");
    } else if(phase=="map-retirement") {
        SourcePhysicsContactRuntimeServices services;
        const auto clock_values=fixture.value("clocks",std::vector<std::uint32_t>{});
        unsigned clock_index=0;
        if(!clock_values.empty())services.instruction=[&](std::uint32_t site) {
            if(site!=0x33b595u)return;
            require(clock_index<clock_values.size(),name+" requested an extra clock sample");
            physics_step_detail::w(memory,{},site,0x8000009cu,4,clock_values[clock_index++]);
        };
        SourcePhysicsFactoryFloatingPoint fp{0x027fu,fixture.at("mxcsr").get<std::uint32_t>()};
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp=fixture.at("initial_registers").get<decltype(abi.gp)>();
        if(fixture.contains("initial_xmm"))abi.xmm=fixture.at("initial_xmm").get<decltype(abi.xmm)>();
        abi.fs_base=fixture.value("fs_base",0u);
        abi.eflags=0x202u;
        abi.floating_point=fp;
        struct OriginalCallbackBoundary {std::uint32_t address,call_site;};
        OriginalCallbackBoundary boundary{};
#if defined(HALO2_TEST_LINK_MAP_RETIREMENT)
        if(linked_retirement) {
            services.required_owner=[](auto &,const auto &call,auto &,const auto &) {
                require(!call.tail,"Linked map retirement left its scheduled callback");
                throw OriginalCallbackBoundary{call.target,call.instruction};
            };
            try {
                source_run_campaign_activation_tu15(memory,0x13a7e0u,abi,fp,services,observer);
            } catch(const OriginalCallbackBoundary &entry) {boundary=entry;}
        } else
#endif
        {
            physics_step_detail::FpScope environment(fp);
            WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
            state.load(abi);
            retiring_world=&state;
            try {
                native_campaign_map_retirement_tu15::retire_map(state,[](auto &,auto address,auto site) {
                    throw OriginalCallbackBoundary{address,site};
                });
            } catch(const OriginalCallbackBoundary &entry) {boundary=entry;}
            retiring_world=nullptr;
            require(callback_frames==fixture.at("callback_frames"),name+" ordered callback frames differ");
            abi=state.save();
        }
        const auto mask=fixture.at("defined_flags").get<std::uint32_t>();
        require(boundary.address==fixture.at("callback_boundary") &&
            boundary.call_site==fixture.at("callback_boundary_site"),name+" callback boundary differs");
        require(clock_index==clock_values.size(),name+" missed a clock sample");
        require(Json(abi.gp)==fixture.at("final_registers"),name+" return registers differ");
        if(fixture.contains("final_xmm"))
            require(Json(abi.xmm)==fixture.at("final_xmm"),name+" return SIMD registers differ");
        if(!clock_values.empty()) {
            require(abi.floating_point->mxcsr==fixture.at("final_mxcsr"),name+" return MXCSR differs");
            require(abi.x87_status==fixture.at("final_x87_status"),name+" return x87 status differs");
        }
        require((abi.eflags&mask)==(fixture.at("final_flags").get<std::uint32_t>()&mask),
            name+" return flags differ");
    } else if(phase=="queue") {
        native_campaign_request_bsp_tu15(memory,fixture.at("target").get<std::int16_t>(),observer);
    } else if(phase=="stage") {
        native_campaign_stage_bsp_resources_tu15(memory,fixture.at("target").get<std::uint16_t>(),observer);
    } else if(phase=="resource-failure") {
        native_campaign_reject_bsp_resources_tu15(memory,observer);
    } else if(phase=="failed-notice") {
        native_campaign_publish_bsp_completion_notice_tu15(memory,observer);
    } else {
        require(phase=="complete",name+" unknown phase");
        native_campaign_complete_bsp_tu15(memory,observer);
    }

    for(std::size_t n=0;n<memory.banks.size();++n) {
        const auto &bank=fixture.at("banks").at(n);
        if(bank.contains("after"))require(hex(memory.banks[n].bytes)==bank.at("after").get_ref<const std::string &>(),
            name+" retained bytes differ at "+std::to_string(memory.banks[n].address));
    }
    if(observed!=expected) {
        std::size_t first=0;
        while(first<observed.size() && first<expected.size() && observed[first]==expected[first])++first;
        throw std::runtime_error(name+" stores differ at "+std::to_string(first)+" of "+
            std::to_string(expected.size())+" expected, native "+
            (first<observed.size()?observed[first].dump():"end")+" original "+
            (first<expected.size()?expected[first].dump():"end"));
    }
    const auto pending=native_campaign_pending_bsp_tu15(memory);
    require((pending?Json(*pending):Json(nullptr))==fixture.at("pending"),name+" pending target differs");
    return unsigned(expected.size());
}
}

int main(int argc,char **argv) try {
    require(argc==2,"Expected original BSP requests fixture");
    std::ifstream stream(argv[1]);
    unsigned writes=0;
    const auto fixtures=Json::parse(stream);
    for(const auto &fixture:fixtures) {
        writes+=verify(fixture);
#if defined(HALO2_TEST_LINK_MAP_RETIREMENT)
        if(fixture.at("phase")=="map-retirement")
            require(verify(fixture,true)==fixture.at("expected_writes").size(),"Linked retirement store count differs");
#endif
    }
    std::cout<<fixtures.size()<<" original-matched campaign BSP cases, "<<writes<<" ordered stores\n";
    return 0;
} catch(const std::exception &error) {
    std::cerr<<error.what()<<'\n';return 1;
}
