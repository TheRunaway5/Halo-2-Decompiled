#include "halo2/source_objective_presentation_tu15.hpp"
#include <bit>
#include <iostream>
#include <map>
#include <stdexcept>

using namespace halo2;

namespace {
constexpr std::uint32_t no_unit=0xffffffffu;
constexpr std::uint32_t king_state=0x80002000u;
constexpr std::uint32_t player_rows=0x80005000u;
constexpr std::uint32_t object_body=0x80008000u;
constexpr std::uint32_t parent_body=0x80009000u;
constexpr std::uint32_t player=0x12340000u;
constexpr std::uint32_t unit=0xaabb0001u;
constexpr std::array<std::uint32_t,3> red{0x3f41c1c6u,0x3e78f8e8u,0x3e78f8e8u};
constexpr std::array<std::uint32_t,3> gray{0x3f000000u,0x3f000000u,0x3f000000u};
constexpr std::array<std::uint32_t,3> alternate{0x3f4ececfu,0x3f0f8f90u,0x3f5ededfu};
constexpr std::array<std::uint32_t,3> default_view{0x3eeaeaebu,0x3f3ababbu,0x3f800000u};

void check(bool result,const char* message) {
    if(!result)throw std::runtime_error(message);
}

class Memory final : public SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::byte> bytes_;
public:
    void put(std::uint32_t address,std::uint32_t value,unsigned width=4) {
        for(unsigned i=0;i<width;++i)bytes_[address+i]=std::byte(value>>(8u*i));
    }
    void real(std::uint32_t address,float value) {put(address,std::bit_cast<std::uint32_t>(value));}
    void read(std::uint32_t address,std::span<std::byte> output)const override {
        for(auto& byte:output) {
            const auto found=bytes_.find(address++);
            check(found!=bytes_.end(),"King waypoint read outside its admitted source owners");
            byte=found->second;
        }
    }
    void write(std::uint32_t,std::span<const std::byte>)override {
        throw std::runtime_error("King waypoint wrote to the retained world");
    }
};

Memory king_memory(int count) {
    Memory memory;
    const auto globals=0x80000000u,engine=0x80001000u,vtable=0x468d88u;
    memory.put(0x4f63b8u,globals);
    memory.put(globals+0xc14u,4);
    memory.put(0x56dfb0u,engine);
    memory.put(engine,vtable);
    memory.put(vtable+14u*4u,0x2c7630u);
    memory.put(0x52d8a0u,king_state);
    memory.put(king_state+0x60u,std::uint32_t(count));
    return memory;
}

void publish_players(Memory& memory,bool teams,std::uint32_t local_unit,std::uint32_t other_unit) {
    const auto options=0x80003000u,players=0x80004000u,bitmap=0x80006000u;
    memory.put(0x4f3218u,options);
    memory.put(options+0x184u,teams?1:0,1);
    memory.put(0x4f54f4u,players);
    memory.put(players+0x20u,16);
    memory.put(players+0x24u,0x21cu);
    memory.put(players+0x38u,2);
    memory.put(players+0x44u,player_rows);
    memory.put(players+0x48u,bitmap);
    memory.put(bitmap,3);
    memory.put(player_rows+0x2cu,local_unit);
    memory.put(player_rows+0x88u,3,1);
    memory.put(player_rows+0xc0u,0,1);
    const auto other=player_rows+0x21cu;
    memory.put(other+2,2,1); // The linked iterator still counts this player.
    memory.put(other+0x2cu,other_unit);
    memory.put(other+0x88u,0,1);
    memory.put(other+0xc0u,1,1);
}

void publish_hill(Memory& memory,unsigned occupants) {
    memory.real(king_state+0x164u,100);
    memory.real(king_state+0x168u,200);
    memory.real(king_state+0x16cu,300);
    memory.real(king_state+0x170u,20);
    memory.put(king_state+0x1a8u,occupants,2);
}

void publish_palette(Memory& memory) {
    const auto globals=0x8000a000u,tags=0x8000b000u,mulg=0x8000c000u,
        universal=0x8000d000u,palette=0x8000e000u;
    memory.put(0x4ecc1cu,globals);
    memory.put(globals+0x16cu,0x43210002u);
    memory.put(0x4f0414u,tags);
    memory.put(tags+2*16u+8u,mulg);
    memory.put(mulg+4,universal);
    memory.put(universal+0x10u,9);
    memory.put(universal+0x14u,palette);
    // Raw words from the retained original Lockout mulg team color table.
    for(unsigned i=0;i<red.size();++i)memory.put(palette+i*4u,red[i]);
}

void publish_object(Memory& memory,std::uint32_t parent,float x,float y,float z) {
    const auto objects=0x80007000u,rows=0x80007400u;
    memory.put(0x4ecbd0u,objects);
    memory.put(objects+0x44u,rows);
    memory.put(rows+12+8,object_body);
    memory.put(object_body+0x14u,parent);
    memory.real(object_body+0x64u,x);
    memory.real(object_body+0x68u,y);
    memory.real(object_body+0x6cu,z);
    if(parent==no_unit)return;
    memory.put(rows+8,parent_body);
    memory.put(object_body+0x18u,0,1);
    memory.put(parent_body+0x116u,0x180u,2);
    const auto matrix=parent_body+0x180u;
    constexpr std::array<float,13> identity_and_origin{1,1,0,0,0,1,0,0,0,1,120,200,300};
    for(unsigned i=0;i<identity_and_origin.size();++i)memory.real(matrix+4*i,identity_and_origin[i]);
    memory.real(0x46a0d0u,1);
}

constexpr SourcePhysicsFactoryFloatingPoint fp{0x27f,0x1f80};

void check_descriptor(const Memory& memory,std::array<std::uint32_t,3> colors,float opacity,
    std::uint32_t recipient=player) {
    const auto marker=source_king_hill_waypoint_tu15(memory,recipient,fp);
    check(bool(marker),"Valid live hill did not produce a marker");
    SourceObjectiveWaypointTu15 expected;
    const auto word=[&](unsigned offset,std::uint32_t value) {
        for(unsigned i=0;i<4;++i)expected.bytes[offset+i]=std::byte(value>>(8u*i));
    };
    expected.bytes[0]=std::byte{1};
    word(4,1);
    word(8,std::bit_cast<std::uint32_t>(100.f));
    word(12,std::bit_cast<std::uint32_t>(200.f));
    word(16,std::bit_cast<std::uint32_t>(300.f));
    word(0x18,0x3dcccccdu);
    word(0x20,no_unit);
    for(const unsigned field:{0x24u,0x30u,0x4cu,0x58u})
        for(unsigned channel=0;channel<3;++channel)word(field+4*channel,colors[channel]);
    word(0x3c,std::bit_cast<std::uint32_t>(opacity));
    word(0x40,0x3f800000u);
    word(0x44,1);
    word(0x48,6);
    word(0x64,0x3f800000u);
    word(0x68,no_unit);
    check(*marker==expected,"Hill descriptor differs at the original 25C4CF handoff");
}
} // namespace

int main() try {
    const Memory empty;
    check(!source_king_hill_waypoint_tu15(empty,no_unit,fp),"Absent view had a waypoint");
    auto slayer=king_memory(4);
    slayer.put(0x80000000u+0xc14u,2);
    check(!source_king_hill_waypoint_tu15(slayer,player,fp),"Non-King engine claimed a King waypoint");
    for(int count:{-1,0,2,5})
        check(!source_king_hill_waypoint_tu15(king_memory(count),player,fp),"Invalid hill count opened the player bank");

    auto team=king_memory(4);
    publish_hill(team,3);
    publish_players(team,true,unit,no_unit);
    publish_object(team,no_unit,130,200,300);
    publish_palette(team);
    check_descriptor(team,red,.5f);

    auto contested=king_memory(4);
    publish_hill(contested,3);
    publish_players(contested,true,unit,unit+1);
    publish_object(contested,no_unit,100,200,300);
    check_descriptor(contested,gray,0); // No palette data is read on this path.

    auto ffa=king_memory(4);
    publish_hill(ffa,2);
    publish_players(ffa,false,no_unit,unit);
    check_descriptor(ffa,alternate,1); // No object position is read while dead.
    publish_object(ffa,no_unit,130,200,300);
    check_descriptor(ffa,default_view,.5f,player+1);

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    publish_object(team,0xabcd0000u,10,0,0);
    check_descriptor(team,red,.5f);
#endif
    std::cout<<"Native King slot 14 hill records preserve authored and contested colors, local view, and object fade\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
