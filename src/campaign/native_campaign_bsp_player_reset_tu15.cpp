#include "halo2/native_campaign_bsp_player_reset_tu15.hpp"
#include "halo2/native_campaign_bsp_request_tu15.hpp"
#include "halo2/native_campaign_object_world_point_tu15.hpp"
#include "halo2/native_tu15_data_array_iteration.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <stdexcept>
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include <xmmintrin.h>
#endif

namespace halo2 {
namespace {
constexpr auto none=0xffffffffu;
constexpr auto player_context=0x4f54f0u,player_pool=0x4f54f4u;
constexpr auto visit_active=0x4eabc8u,visit_generation=0x4eabccu,visit_marks=0x4eabd0u;
constexpr auto bsp_request_active=0x556e03u,bsp_request_target=0x556e08u;

class Bank {
    SourcePhysicsContactMemory &memory_;
    const SourcePhysicsContactRecordObserver &observe_;
public:
    Bank(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRecordObserver &observe)
        :memory_(memory),observe_(observe) {}
    SourcePhysicsContactMemory &memory() const { return memory_; }
    std::uint32_t read(std::uint32_t address,unsigned width=4) const {
        std::array<std::byte,4> bytes{};
        memory_.read(address,std::span(bytes).first(width));
        std::uint32_t value{};
        for(unsigned n=0;n<width;++n)value|=std::to_integer<std::uint32_t>(bytes[n])<<(8u*n);
        return value;
    }
    void write(std::uint32_t pc,std::uint32_t address,std::uint32_t value,unsigned width) {
        std::array<std::byte,4> bytes{};
        for(unsigned n=0;n<width;++n)bytes[n]=std::byte(value>>(8u*n));
        if(observe_) {
            SourcePhysicsContactRecordStore event{pc,address,
                std::vector<std::byte>(width),{bytes.begin(),bytes.begin()+width}};
            memory_.read(address,event.before);
            memory_.write(address,std::span(bytes).first(width));
            observe_(event);
        } else memory_.write(address,std::span(bytes).first(width));
    }
};

enum class TranslationOperation { subtract, add };

std::uint32_t coordinate(std::uint32_t left,std::uint32_t right,TranslationOperation operation,
                         NativeTu15PhysicsFrameFp &fp) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto saved=_mm_getcsr();
    auto value=std::bit_cast<float>(left);
    const auto other=std::bit_cast<float>(right);
    if(operation==TranslationOperation::subtract) {
        asm volatile("ldmxcsr %3\n\tsubss %2,%0\n\tstmxcsr %1\n\tldmxcsr %4"
            :"+x"(value),"=m"(fp.mxcsr):"x"(other),"m"(fp.mxcsr),"m"(saved):"memory");
    } else {
        asm volatile("ldmxcsr %3\n\taddss %2,%0\n\tstmxcsr %1\n\tldmxcsr %4"
            :"+x"(value),"=m"(fp.mxcsr):"x"(other),"m"(fp.mxcsr),"m"(saved):"memory");
    }
    return std::bit_cast<std::uint32_t>(value);
#else
    (void)left;(void)right;(void)operation;(void)fp;
    throw std::runtime_error("Exact native BSP displacement arithmetic backend unavailable");
#endif
}

std::int32_t authored_index(std::uint32_t word) {
    return std::bit_cast<std::int16_t>(std::uint16_t(word));
}

// 142F40's UTF-8 decoder advances one byte after an invalid sequence and
// stores the low UTF-16 word for a successfully decoded code point.
std::array<char16_t,256> decode_notice(Bank &bank,std::uint32_t source) {
    std::array<char16_t,256> output{};
    std::size_t used=0;
    for(auto byte=bank.read(source,1);byte;byte=bank.read(source,1)) {
        unsigned width=1;
        if(byte>=0x80u) {
            if((byte&0xe0u)==0xc0u) {width=2;byte&=0x1fu;}
            else if((byte&0xf0u)==0xe0u) {width=3;byte&=0xfu;}
            else if((byte&0xf8u)==0xf0u) {width=4;byte&=7u;}
            else {++source;continue;}
        }
        unsigned offset=1;
        for(;offset<width;++offset) {
            const auto next=bank.read(source+offset,1);
            if((next&0xc0u)!=0x80u)break;
            byte=(byte<<6u)|(next&0x3fu);
        }
        if(offset==width) {
            if(used+1u<output.size())output[used++]=char16_t(byte);
            source+=width;
        } else ++source;
    }
    return output;
}

// 1A9D90 and 1A9EE0. Read the resident multilingual tag's range and the
// cache's actual language table. The native campaign language provider uses
// map language 0 (English) when filling the original cache on first use.
std::array<char16_t,256> bsp_notice_text(Bank &bank,std::uint32_t id) {
    const auto hud=bank.read(0x51df94u);
    if(!hud)return {};
    const auto list=bank.read(hud+0x3fcu);
    if(list==none)return {};
    auto language=bank.read(0x48c750u);
    if(language==none) {
        language=0;
        bank.write(0x1a9dacu,0x48c750u,language,4);
    }
    const auto tags=bank.read(0x4f0414u);
    const auto definition=bank.read(tags+(list&0xffffu)*16u+8u);
    const auto first=authored_index(bank.read(definition+language*4u+0x10u,2));
    const auto length=authored_index(bank.read(definition+language*4u+0x12u,2));
    const auto entry=bank.read(0x4ecc1cu)+(language+0xeu)*0x1cu;
    if(!bank.read(entry+0x18u,1))return {};
    const auto count=std::bit_cast<std::int32_t>(bank.read(entry+8u));
    for(auto index=std::max(0,first);index<std::min(first+length,count);++index) {
        const auto row=bank.read(entry)+std::uint32_t(index)*8u;
        if(bank.read(row)!=id)continue;
        const auto offset=bank.read(row+4u);
        return decode_notice(bank,bank.read(entry+4u)+offset);
    }
    return {};
}

// 25AAF1 with the ordinary, unkeyed BSP notice. Retain the real queue
// sequence, short UTF-16 payload and per-view message timestamp.
void submit_bsp_notice(Bank &bank,std::uint32_t slot,const std::array<char16_t,256> &text) {
    if(slot==none || !text[0])return;
    const auto view=bank.read(0x50eeccu)+slot*0x4e0u;
    auto message=view;
    auto oldest=std::int32_t{0x7fffffff};
    for(unsigned row=0;row<4;++row) {
        const auto candidate=view+row*0x88u;
        if(!bank.read(candidate+0x82u,1)) {message=candidate;break;}
        const auto tick=std::bit_cast<std::int32_t>(bank.read(candidate));
        if(tick<oldest) {message=candidate;oldest=tick;}
        if(row==3)bank.write(0x25ac6cu,message+0x82u,0,1);
    }

    unsigned copied=0;
    while(copied<62u) {
        const auto value=text[copied];
        bank.write(0x32a904u,message+4u+copied*2u,value,2);
        ++copied;
        if(!value)break;
    }
    for(;copied+1u<62u;copied+=2u)bank.write(0x32a91eu,message+4u+copied*2u,0,4);
    if(copied<62u)bank.write(0x32a922u,message+4u+copied*2u,0,2);
    bank.write(0x1425aeu,message+0x80u,0,2);
    bank.write(0x25ab3au,message,bank.read(bank.read(0x51df54u)+8u),4);
    const auto sequence=bank.read(0x50eeccu)+0x1385u;
    bank.write(0x25ab41u,message+0x82u,1,1);
    bank.write(0x25ab48u,message+0x84u,0,1);
    bank.write(0x25ab4fu,message+0x85u,0,1);
    bank.write(0x25ab5du,message+0x83u,bank.read(sequence,1),1);
    bank.write(0x25ab63u,sequence,bank.read(sequence,1)+1u,1);
    bank.write(0x25ab6au,view+0x44eu,0,1);
}

void publish_bsp_notice(Bank &bank,std::uint32_t id) {
    const auto views=bank.read(0x50eeccu);
    // 25ACB2 clears all four local message queues before looking up the
    // new notice and the first active local user.
    for(unsigned view=0;view<4;++view)
        for(unsigned row=0;row<4;++row)
            bank.write(0x25acc5u,views+view*0x4e0u+row*0x88u+0x82u,0,1);
    const auto locals=bank.read(player_context)+0xcu;
    auto recipient=none;
    for(unsigned slot=0;slot<4;++slot)
        if(bank.read(locals+slot*4u)!=none) {recipient=slot;break;}
    submit_bsp_notice(bank,recipient,bsp_notice_text(bank,id));
}

// 14E235: displace each player's top-level object by the difference between
// the destination and the authored source point (or volume corner).
std::uint32_t displace_player_objects(Bank &bank,std::uint32_t pool,
    std::uint32_t scenario,std::uint32_t row,std::uint32_t destination,
    const NativeCampaignBspPlayerRelocationTu15 &relocation) {
    auto &fp=relocation.floating_point;
    if((fp.mxcsr&0x1f80u)!=0x1f80u || (fp.mxcsr&0xffff0000u))
        throw std::runtime_error("Native BSP displacement requires its SIMD trap owner");
    const auto markers=bank.read(scenario+0x1e4u);
    const auto target=markers+std::uint32_t(authored_index(destination))*0x38u+0x24u;
    const auto source_marker=bank.read(row+6u,2);
    std::uint32_t origin;
    if(source_marker!=0xffffu) {
        origin=markers+std::uint32_t(authored_index(source_marker))*0x38u+0x24u;
    } else {
        const auto trigger=authored_index(bank.read(row,2));
        origin=bank.read(scenario+0x10cu)+std::uint32_t(trigger)*0x44u+0x24u;
    }

    std::array<std::uint32_t,3> displacement{};
    for(unsigned axis=0;axis<displacement.size();++axis) {
        const auto to=bank.read(target+4u*axis);
        const auto from=bank.read(origin+4u*axis);
        displacement[axis]=coordinate(to,from,TranslationOperation::subtract,fp);
    }
    const auto generation=bank.read(visit_generation)+1u;
    bank.write(0x14e2a0u,visit_generation,generation,4);
    bank.write(0x14e2a5u,visit_active,1u,1);

    auto reset_pool=pool;
    for(auto index=native_tu15_data_array_next(bank.memory(),pool,0);index!=none;
        index=native_tu15_data_array_next(bank.memory(),pool,std::bit_cast<std::int32_t>(index+1u))) {
        const auto stride=bank.read(pool+0x24u);
        const auto player=bank.read(pool+0x44u)+index*stride;
        if(!player)break;
        auto root=bank.read(player+0x2cu);
        if(root==none)continue;
        const auto object_pool=bank.read(0x4ecbd0u);
        const auto headers=bank.read(object_pool+0x44u);
        for(;;) {
            const auto body=bank.read(headers+(root&0xffffu)*12u+8u);
            const auto parent=bank.read(body+0x14u);
            if(parent==none)break;
            root=parent;
        }
        const auto mark=visit_marks+(root&0xffffu)*4u;
        const auto current_generation=bank.read(visit_generation);
        if(bank.read(mark)!=current_generation) {
            bank.write(0x14e342u,mark,current_generation,4);
            auto point=native_campaign_object_world_point_value_tu15(bank.memory(),root,fp);
            for(unsigned axis=0;axis<point.size();++axis)
                point[axis]=coordinate(point[axis],displacement[axis],TranslationOperation::add,fp);
            relocation.place_object(root,point);
        }
        reset_pool=bank.read(player_pool);
    }
    bank.write(0x14e3abu,visit_active,0u,1);
    return reset_pool;
}

// Both source loops re-read the high-water mark and bit vector after
// processing a selected row; a hole never reads its player payload.
template<class Visit>
void visit_players(Bank &bank,std::uint32_t pool,const Visit &visit) {
    std::uint32_t index=0;
    for(;;) {
        if(std::bit_cast<std::int32_t>(index)<0)return;
        const auto end=std::bit_cast<std::int32_t>(bank.read(pool+0x38u));
        if(std::bit_cast<std::int32_t>(index)>=end)return;
        const auto bitmap=bank.read(pool+0x48u);
        while(!(bank.read(bitmap+(index>>5)*4u)&(1u<<(index&31)))) {
            ++index;
            if(std::bit_cast<std::int32_t>(index)>=end)return;
        }
        const auto stride=bank.read(pool+0x24u);
        const auto player=bank.read(pool+0x44u)+index*stride;
        if(!player)return;
        visit(player);
        ++index;
    }
}
}

void native_campaign_request_bsp_tu15(SourcePhysicsContactMemory &memory,std::int16_t target,
    const SourcePhysicsContactRecordObserver &observe) {
    if(target<0)return;
    Bank bank(memory,observe);
    const auto scenario=bank.read(0x4ecc20u);
    if(target>=std::bit_cast<std::int32_t>(bank.read(scenario+0x210u)))return;
    const bool changing=std::uint16_t(target)!=bank.read(0x474c24u,2);
    if(!changing && !bank.read(bsp_request_active,1))return;
    bank.write(changing?0x12e409u:0x12e39du,bsp_request_target,std::uint16_t(target),2);
    const auto game=bank.read(0x4f3218u);
    bank.write(changing?0x12e414u:0x12e3a8u,bsp_request_active,changing,1);
    if(bank.read(game+8u)==1u)publish_bsp_notice(bank,changing?0x110006a2u:0x0f0006a3u);
}

std::optional<std::int16_t> native_campaign_pending_bsp_tu15(const SourcePhysicsContactMemory &memory) {
    std::array<std::byte,2> bytes{};
    memory.read(bsp_request_active,std::span(bytes).first<1>());
    if(bytes[0]==std::byte{})return {};
    memory.read(bsp_request_target,bytes);
    const auto value=std::uint16_t(std::to_integer<unsigned>(bytes[0])|
        (std::to_integer<unsigned>(bytes[1])<<8u));
    return std::bit_cast<std::int16_t>(value);
}

void native_campaign_stage_bsp_resources_tu15(SourcePhysicsContactMemory &memory,std::uint16_t target,
    const SourcePhysicsContactRecordObserver &observe) {
    Bank bank(memory,observe);
    constexpr auto selected=0x474c24u;
    const auto previous=bank.read(selected,2);
    if(previous==target)return;
    constexpr std::array pointers{0x4ecc18u,0x4ecc14u,0x4ecc10u,0x4ecc0cu};
    if(previous!=0xffffu) {
        bank.write(0x11e9b6u,selected,0xffffu,2);
        for(unsigned n=0;n<pointers.size();++n)bank.write(0x11e9bdu+n*6u,pointers[n],0,4);
    }
    if(target==0xffffu)return;
    for(unsigned n=0;n<pointers.size();++n)bank.write(0x11e9f5u+n*6u,pointers[n],0,4);
    bank.write(0x11ea0du,selected,target,2);
}

void native_campaign_reject_bsp_resources_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRecordObserver &observe) {
    Bank(memory,observe).write(0x11ea9bu,0x474c24u,0xffffu,2);
}

void native_campaign_publish_bsp_completion_notice_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRecordObserver &observe) {
    Bank bank(memory,observe);
    const auto game=bank.read(0x4f3218u);
    if(bank.read(game+8u)==1u)publish_bsp_notice(bank,0x0f0006a3u);
}

void native_campaign_complete_bsp_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRecordObserver &observe) {
    native_campaign_publish_bsp_completion_notice_tu15(memory,observe);
    Bank bank(memory,observe);
    bank.write(0x12e8e8u,bsp_request_active,0u,1);
    bank.write(0x12e8efu,bsp_request_target,0xffffu,2);
}

void native_campaign_bsp_reset_visibility_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRecordObserver &observe) {
    Bank bank(memory,observe);
    const auto game=bank.read(0x4f3218u);
    constexpr std::array offsets{0x1138u,0x1178u,0x11b8u};
    constexpr std::array sites{0x13a835u,0x13a842u,0x13a84fu};
    for(unsigned mask=0;mask<offsets.size();++mask)
        for(unsigned n=0;n<16;++n)bank.write(sites[mask],game+offsets[mask]+4u*n,0,4);
    const auto selected=bank.read(0x474c24u,2);
    bank.write(0x13a857u,game+2u,selected,2);
}

void native_campaign_bsp_reset_players_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRecordObserver &observe,
    const NativeCampaignBspPlayerRelocationTu15 *relocation) {
    Bank bank(memory,observe);
    const auto context=bank.read(player_context);
    const auto pending=bank.read(context+0xa4u,2);
    auto pool=bank.read(player_pool);
    if(pending!=0xffffu) {
        if(!relocation || !relocation->place_object)
            throw std::runtime_error("TU1.5 BSP player transition requires native 14E1F4 relocation");
        if(std::bit_cast<std::int32_t>(bank.read(context))>1)
            throw std::runtime_error("TU1.5 BSP player transition requires native co-op relocation at 14E3C0");
        const auto scenario=bank.read(0x4ecc20u);
        const auto rows=bank.read(scenario+0x134u);
        const auto row=rows+std::uint32_t(authored_index(pending))*0xeu;
        const auto destination=bank.read(row+8u,2);
        if(destination!=0xffffu)
            pool=displace_player_objects(bank,pool,scenario,row,destination,*relocation);
        const auto status=bank.read(player_context);
        if(std::bit_cast<std::int32_t>(bank.read(status))>1)
            throw std::runtime_error("TU1.5 BSP player transition requires native co-op relocation at 14E3C0");
        bank.write(0x14e588u,bank.read(player_context)+0xa4u,0xffffu,2);
    }
    visit_players(bank,pool,[&](auto player){bank.write(0x14e5dbu,player+0x2au,0xffffu,2);});

    // 14E5BC calls 154E70 after the final cluster store.
    const auto status=bank.read(player_context);
    const auto status_pool=bank.read(player_pool);
    bank.write(0x154e80u,status+4u,1,1);
    bank.write(0x154e84u,status+5u,0,1);
    visit_players(bank,status_pool,[&](auto player) {
        if(bank.read(player+0x2cu)!=0xffffffffu)
            bank.write(0x154ed8u,status+4u,0,1);
        else if(bank.read(player+2u,1)&8u)
            bank.write(0x154ee4u,status+4u,0,1);
        else
            bank.write(0x154eeau,status+5u,1,1);
    });
}
}
