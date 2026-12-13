#include "halo2/native_tu15_world_memory.hpp"
#include "helpers/native_campaign_perception_default_ownership.hpp"
#include "halo2/cache.hpp"
#include "halo2/source_network_session_startup_tu15.hpp"
#include "halo2/native_tu15_multiplayer_data.hpp"
#include "halo2/original_data.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace halo2;
namespace {
void check(bool value,const char* message) {
    if(!value)throw std::runtime_error(message);
}
const SourceRuntimeMemory::CheckpointRegion& region(
    const SourceRuntimeMemory::Checkpoint& checkpoint,std::uint32_t address) {
    const auto found=std::ranges::find(checkpoint.regions,address,
        &SourceRuntimeMemory::CheckpointRegion::address);
    if(found==checkpoint.regions.end())throw std::runtime_error("Cold data lost its exact declared owner");
    return *found;
}
template<class Call>void rejects(Call call,const char* message) {
    bool rejected=false;
    try{call();}catch(const std::out_of_range&){rejected=true;}
    check(rejected,message);
}
void cache_signature_storage(const SourceRuntimeMemory& cold) {
    const auto initial=cold.checkpoint();
    constexpr std::array banks{
        std::pair{0x47c610u,0x11cu},std::pair{0x47c72cu,3u},
        std::pair{0x52beb0u,0x15e5u},std::pair{0x48d508u,4u},
        std::pair{0x556590u,0x800u},std::pair{0x566ad8u,6u*0x804u}};
    for(const auto [address,bytes]:banks) {
        const auto& bank=region(initial,address);
        check(bank.bytes.size()==bytes && bank.access==SourceRuntimeMemory::Access::ReadWrite &&
            !bank.page_bytes && bank.committed.empty(),
            "Cold cache signature storage lost its mutable extent");
    }
    auto expected=std::array<std::byte,0x11c>{};
    std::fill(expected.end()-4,expected.end(),std::byte{0xff});
    check(std::ranges::equal(cold.view(0x47c610u,expected.size()),expected),
        "Cold cache signature handle or zeroed digest and name differ");
    for(const auto [address,bytes]:std::span(banks).subspan(1))
        check(std::ranges::all_of(cold.view(address,bytes),[](auto byte){return byte==std::byte{};}),
            "Cold cache signature policy, registration or locale differ");
    constexpr std::array certificate{std::byte{0x84},std::byte{1},std::byte{1},std::byte{0}};
    constexpr std::array title{std::byte{0x64},std::byte{0},std::byte{0x53},std::byte{0x4d}};
    check(cold.is_read_only(0x10118u,4) && cold.is_read_only(0x1018cu,4) &&
        std::ranges::equal(cold.view(0x10118u,4),certificate) &&
        std::ranges::equal(cold.view(0x1018cu,4),title),
        "Cold signature opener lost the original public title identity");

    SourceRuntimeMemory live;
    live.restore(initial);
    constexpr std::array live_addresses{0x47c728u,0x47c72cu,0x52d494u,0x48d508u,0x5565acu,0x569aecu};
    constexpr std::array published{std::byte{1}};
    for(const auto address:live_addresses)
        live.write(address,published);
    SourceRuntimeMemory restored;
    restored.restore(live.checkpoint());
    for(const auto address:live_addresses)
        check(std::ranges::equal(restored.view(address,published.size()),published),
            "Checkpoint restore lost the live cache signature state");
    check(cold.checkpoint()==initial,"Cache signature writes changed the cold template");
    std::cout<<"PASS cache signature storage: original cold defaults, mutable owners and checkpoint state\n";
}
void campaign_save_diagnostic(const SourceRuntimeMemory& cold) {
    constexpr std::uint32_t address=0x47c914u;
    constexpr std::array initial{std::byte{0xff},std::byte{0xff},std::byte{0xff},std::byte{0xff}};
    constexpr std::array veto{std::byte{0x03},std::byte{0x00},std::byte{0xdb},std::byte{0xe5}};
    const auto checkpoint=cold.checkpoint();
    const auto& bank=region(checkpoint,address);
    check(bank.owner=="native TU1.5 campaign save diagnostic datum" && bank.bytes.size()==initial.size() &&
        bank.access==SourceRuntimeMemory::Access::ReadWrite && !bank.page_bytes && bank.committed.empty() &&
        std::ranges::equal(bank.bytes,initial),"Cold campaign save diagnostic lost its authored writable DWORD");
    for(const auto [start, size]:std::array{std::pair{0x47c908u,10u},std::pair{0x556e00u,1u}}) {
        const auto& state=region(checkpoint,start);
        check(state.access==SourceRuntimeMemory::Access::ReadWrite && state.bytes.size()==size &&
            std::ranges::all_of(state.bytes,[](std::byte value){return value==std::byte{};}),
            "Cold campaign save scheduler lost its original writable zeroed state");
    }
    rejects([&]{(void)cold.view(address-1u,1);},"Campaign save diagnostic borrowed preceding data");
    rejects([&]{(void)cold.view(address+4u,1);},"Campaign save diagnostic borrowed the next original word");
    const auto& glyphs=region(checkpoint,0x47c91cu);
    SourceRuntimeMemory live;
    live.restore(checkpoint);
    const auto backing=live.native_address(address,initial.size());
    live.write(address,veto);
    check(live.native_address(address,initial.size())==backing &&
        std::ranges::equal(live.view(glyphs.address,glyphs.bytes.size()),glyphs.bytes),
        "Campaign save diagnostic write displaced its owner or the neighboring glyph table");
    SourceRuntimeMemory restored;
    restored.restore(live.checkpoint());
    const auto restored_backing=restored.native_address(address,veto.size());
    native_tu15_bind_campaign_save_diagnostic(restored);
    check(std::ranges::equal(restored.view(address,veto.size()),veto) &&
        restored.native_address(address,veto.size())==restored_backing &&
        region(restored.checkpoint(),address).owner==bank.owner &&
        std::ranges::equal(cold.view(address,initial.size()),initial),
        "Campaign save diagnostic checkpoint lost the live veto or changed the cold template");

    auto legacy=checkpoint;
    std::erase_if(legacy.regions,[&](const auto& old) { return old.address==address; });
    restored.restore(legacy);
    rejects([&]{(void)restored.view(address,initial.size());},"Legacy fixture already has a save diagnostic");
    native_tu15_bind_campaign_save_diagnostic(restored);
    check(restored.checkpoint()==checkpoint,"Legacy save diagnostic did not match the original cold topology");

    const auto reject_conflict=[](SourceRuntimeMemory& conflict) {
        const auto before=conflict.checkpoint();
        bool rejected{};
        try { native_tu15_bind_campaign_save_diagnostic(conflict); }
        catch(const FormatError&) { rejected=true; }
        check(rejected && conflict.checkpoint()==before,"Save diagnostic rebound conflicting checkpoint storage");
    };
    auto foreign=[&](auto start, auto data, auto access, const auto& owner) {
        SourceRuntimeMemory conflict;
        conflict.mount(start,data,access,owner);
        reject_conflict(conflict);
    };
    using Access=SourceRuntimeMemory::Access;
    foreign(address,veto,Access::ReadWrite,"foreign diagnostic");
    foreign(address,veto,Access::ReadOnly,bank.owner);
    foreign(address+2u,std::span(veto).first(2),Access::ReadWrite,bank.owner);
    foreign(address-1u,std::span(veto).first(2),Access::ReadWrite,bank.owner);
    foreign(address-4u,std::array<std::byte,8>{},Access::ReadWrite,bank.owner);
    SourceRuntimeMemory reserved;
    reserved.reserve(address & ~0xfffu,0x1000u,0x1000u,bank.owner);
    reject_conflict(reserved);

    std::cout<<"PASS campaign save diagnostic: original default, live checkpoint reuse, legacy restore and conflict rejection\n";
}
void submitted_view_storage(const SourceRuntimeMemory& cold) {
    // Original2B480's complete startup destination already contains the
    // submitted-view serial, current viewport and four cluster/leaf pairs.
    // These fields must share its backing rather than mount new subregions.
    constexpr std::uint32_t base=0x4c6854u;
    constexpr std::size_t bytes=0x40u;
    const auto checkpoint=cold.checkpoint();const auto& bank=region(checkpoint,base);
    check(bank.bytes.size()==bytes && bank.access==SourceRuntimeMemory::Access::ReadWrite &&
        bank.owner=="source startup33..44 loader-zeroed constructor destination" &&
        !bank.page_bytes && bank.committed.empty() &&
        std::ranges::all_of(bank.bytes,[](auto byte){return byte==std::byte{};}),
        "Submitted-view fields lost their complete original startup owner");
    const auto native=cold.native_address(base,bytes);
    for(const auto [address,length]:std::array{std::pair{0x4c6858u,4u},
            std::pair{0x4c6870u,0x24u}}) {
        cold.validate_mutable_view(address,length);
        check(cold.native_address(address,length).value==native.value+address-base,
            "Submitted-view field detached from original startup backing");
    }
    SourceRuntimeMemory live;live.restore(checkpoint);
    std::array<std::byte,bytes> values{};
    for(unsigned i=0;i<values.size();++i)values[i]=std::byte((i*37u+11u)&255u);
    live.write(base,values);
    SourceRuntimeMemory restored;restored.restore(live.checkpoint());
    check(std::ranges::equal(restored.view(base,bytes),values) &&
        region(restored.checkpoint(),base).owner==bank.owner,
        "Submitted-view live fields or original owner were lost on checkpoint restore");
    std::cout<<"PASS submitted-view storage: complete cold64B RW startup owner, shared serial/viewport "
        "backing and live checkpoint contents\n";
}
void session_timer_fields(const SourceRuntimeMemory& cold) {
    const auto saved=cold.checkpoint();
    SourceRuntimeMemory live;live.restore(saved);
    const auto& flags=region(saved,0x51d01cu);
    check(flags.bytes.size()==2 && flags.access==SourceRuntimeMemory::Access::ReadWrite &&
        flags.owner=="native TU1.5 cold session timer parent policy fields" &&
        std::ranges::all_of(flags.bytes,[](auto byte){return byte==std::byte{};}),
        "Cold session timer parent lost its two loader-zeroed policy fields");
    constexpr std::array policies{std::byte{0x5b},std::byte{0xe7}};
    live.write(0x51d01cu,policies);
    for(unsigned group=0;group<5;++group)for(unsigned slot=0;slot<16;++slot) {
        const auto address=0x515f70u+group*0x99cu+slot*0x98u;
        const auto& bank=region(saved,address);
        check(bank.bytes.size()==8 && bank.access==SourceRuntimeMemory::Access::ReadWrite &&
            bank.owner=="native TU1.5 cold session timer state and timestamp fields" &&
            !bank.page_bytes && bank.committed.empty() &&
            std::ranges::all_of(bank.bytes,[](auto byte){return byte==std::byte{};}),
            "Cold session timer lost an exact loader-zeroed state/timestamp pair");
        rejects([&]{(void)cold.view(address-1u,1);},"Timer pair borrowed a preceding payload field");
        rejects([&]{(void)cold.view(address+8u,1);},"Timer pair borrowed a following payload field");
        const auto backing=live.native_address(address,8);
        check(backing.value>0xffffffffu && live.native_address(address+4u,4).value==backing.value+4u,
            "Timer state and timestamp detached from their shared native backing");
        std::array<std::byte,8> changed{};
        for(unsigned n=0;n<8;++n)changed[n]=std::byte((group*61u+slot*13u+n*7u+3u)&255u);
        live.write(address,changed);
        check(live.native_address(address,8)==backing &&
            std::ranges::equal(live.view(address,8),changed),"Timer publication replaced native backing");
    }
    const auto published=live.checkpoint();SourceRuntimeMemory restored;restored.restore(published);
    const auto restored_state=restored.checkpoint();
    check(std::ranges::equal(restored.view(0x51d01cu,2),policies) &&
        region(restored_state,0x51d01cu).owner==flags.owner &&
        !restored.is_read_only(0x51d01cu,2),"Restored timer parent lost live policy fields");
    for(unsigned group=0;group<5;++group)for(unsigned slot=0;slot<16;++slot) {
        const auto address=0x515f70u+group*0x99cu+slot*0x98u;
        const auto& bank=region(published,address);
        check(!restored.is_read_only(address,8) &&
            region(restored_state,address).owner==bank.owner &&
            std::ranges::equal(restored.view(address,8),bank.bytes),
            "Restored session timer reset live state or lost its mutable owner");
        rejects([&]{(void)restored.view(address+8u,1);},"Restored timer borrowed adjacent payload");
        check(std::ranges::all_of(cold.view(address,8),[](auto byte){return byte==std::byte{};}),
            "Cold timer factory shared a live mutation or ran an initializer");
    }
    std::cout<<"PASS session timers: two parent policy bytes and 80 exact cold8B RW pairs, native backing and live checkpoint state; payload gaps absent\n";
}
void area_choice_operand(SourceRuntimeMemory &memory) {
    constexpr std::uint32_t address=0x46a328u;
    constexpr std::array expected{std::byte{0x9a},std::byte{0x99},std::byte{0x99},std::byte{0x99},
        std::byte{0x99},std::byte{0x99},std::byte{0xb9},std::byte{0x3f}};
    const auto saved=memory.checkpoint();const auto& bank=region(saved,address);
    check(bank.bytes.size()==8 && bank.access==SourceRuntimeMemory::Access::ReadOnly &&
        bank.owner=="native TU1.5 authored area-choice distance penalty operand" &&
        std::ranges::equal(memory.view(address,8),expected),
        "Cold area-choice distance penalty lost its exact original immutable QWORD");
    rejects([&]{(void)memory.view(address,9);},"Area-choice penalty borrowed adjacent source data");
    bool rejected{};
    try{memory.write(address,std::array<std::byte,8>{});}catch(const std::runtime_error &){rejected=true;}
    check(rejected && std::ranges::equal(memory.view(address,8),expected),
        "Original area-choice penalty admitted a write or changed on rejection");
    SourceRuntimeMemory restored;restored.restore(saved);
    check(restored.is_read_only(address,8) && region(restored.checkpoint(),address).owner==bank.owner &&
        std::ranges::equal(restored.view(address,8),expected),
        "Restored area-choice penalty lost original bytes or ownership");
    std::cout<<"PASS area-choice penalty: exact8B authored immutable operand, rejected writes and checkpoint ownership\n";
}
void view_angle_scalar(SourceRuntimeMemory& memory) {
    constexpr std::array expected{std::byte{0xc3},std::byte{0xf5},std::byte{0x48},std::byte{0x3f}};
    const auto checkpoint=memory.checkpoint();const auto& bank=region(checkpoint,0x45c55cu);
    check(bank.bytes.size()==4 && bank.access==SourceRuntimeMemory::Access::ReadOnly &&
        bank.owner=="source2F7E0 authored view-angle scalar" &&
        std::ranges::equal(memory.view(0x45c55cu,4),expected),
        "Cold world lost the exact original immutable view-angle scalar");
    bool rejected=false;
    try { memory.write(0x45c55cu,std::array<std::byte,4>{}); }
    catch(const std::exception&) { rejected=true; }
    check(rejected,"Original immutable view-angle scalar admitted a write");
    SourceRuntimeMemory restored;restored.restore(checkpoint);
    check(restored.is_read_only(0x45c55cu,4) &&
        std::ranges::equal(restored.view(0x45c55cu,4),expected),
        "Cold checkpoint restore lost the original view-angle scalar");
}
void camera_projection_operands(SourceRuntimeMemory& memory) {
    const auto saved=memory.checkpoint();
    for(const auto [address,bits]:std::array<std::pair<std::uint32_t,std::uint32_t>,2>{{
        {0x46a260u,0x3b088889u},{0x46a670u,0x3f100000u}}}) {
        std::array<std::byte,4> expected{};
        for(unsigned i=0;i<4;++i)expected[i]=std::byte(bits>>(i*8u));
        const auto& bank=region(saved,address);
        check(bank.bytes.size()==4 && bank.access==SourceRuntimeMemory::Access::ReadOnly &&
            bank.owner=="native TU1.5 authored camera projection operand" &&
            std::ranges::equal(memory.view(address,4),expected),
            "Cold world lost an exact original camera projection literal");
        rejects([&]{(void)memory.view(address,5);},"Camera projection literal borrowed adjacent data");
        bool write_rejected=false;
        try {memory.write(address,std::array<std::byte,4>{});}
        catch(const std::runtime_error& error) {
            write_rejected=std::string_view(error.what())==
                "Original runtime write to read-only owner native TU1.5 authored camera projection operand";
        }
        check(write_rejected && std::ranges::equal(memory.view(address,4),expected),
            "Original camera projection literal admitted a write or changed on rejection");
        SourceRuntimeMemory restored;restored.restore(saved);
        check(restored.is_read_only(address,4) &&
            std::ranges::equal(restored.view(address,4),expected),
            "Checkpoint restore changed original camera projection ownership");
    }
}
void default_camera_fov(const SourceRuntimeMemory& cold) {
    constexpr std::uint32_t address=0x5320acu;
    const auto saved=cold.checkpoint();const auto& bank=region(saved,address);
    check(bank.bytes.size()==4 && bank.access==SourceRuntimeMemory::Access::ReadWrite &&
        bank.owner=="native TU1.5 cold default camera FOV destination" &&
        !bank.page_bytes && bank.committed.empty() &&
        std::ranges::all_of(cold.view(address,4),[](auto value){return value==std::byte{};}),
        "Cold default camera FOV lost its exact loader-zeroed DWORD owner");
    cold.validate_mutable_view(address,4);
    rejects([&]{(void)cold.view(address,5);},"Default camera FOV borrowed an adjacent field");
    SourceRuntimeMemory live;live.restore(saved);const auto backing=live.native_address(address,4);
    check(backing.value>0xffffffffu && live.native_address(address+3u,1).value==backing.value+3u,
        "Default camera FOV lost its actual wide contiguous native backing");
    constexpr std::array changed{std::byte{0xd3},std::byte{0x6a},std::byte{0x91},std::byte{0xc7}};
    live.write(address,changed);
    check(live.native_address(address,4)==backing && std::ranges::equal(live.view(address,4),changed),
        "Live default camera FOV publication detached or reset its native backing");
    SourceRuntimeMemory restored;restored.restore(live.checkpoint());
    check(!restored.is_read_only(address,4) && region(restored.checkpoint(),address).owner==bank.owner &&
        region(restored.checkpoint(),address).bytes.size()==4 &&
        std::ranges::equal(restored.view(address,4),changed),
        "Checkpoint restore reset or detached actual default camera FOV state");
    rejects([&]{(void)restored.view(address,5);},"Restored default camera FOV borrowed adjacent storage");
    check(std::ranges::all_of(cold.view(address,4),[](auto value){return value==std::byte{};}),
        "Default camera FOV cold factory ran an initializer or shared a live mutation");
    std::cout<<"PASS default camera FOV: exact4B cold zero/RW/native backing and live checkpoint state; initializer unexecuted\n";
}
void arena_view_flag(const SourceRuntimeMemory& memory) {
    const auto checkpoint=memory.checkpoint();const auto& bank=region(checkpoint,0x4f2968u);
    check(bank.bytes.size()==1 && bank.access==SourceRuntimeMemory::Access::ReadWrite &&
        bank.owner=="native TU1.5 cold arena state-change view flag" &&
        memory.view(0x4f2968u,1)[0]==std::byte{},
        "Cold world lost the complete original loader-zeroed arena/view flag");
    SourceRuntimeMemory live;live.restore(checkpoint);
    const auto backing=live.native_address(0x4f2968u,1);
    live.write(0x4f2968u,std::array{std::byte{0xa5}});
    check(live.native_address(0x4f2968u,1).value==backing.value &&
        live.view(0x4f2968u,1)[0]==std::byte{0xa5},
        "Live arena/view flag lost its mutable native backing");
    SourceRuntimeMemory restored;restored.restore(live.checkpoint());
    check(!restored.is_read_only(0x4f2968u,1) &&
        restored.view(0x4f2968u,1)[0]==std::byte{0xa5} &&
        region(restored.checkpoint(),0x4f2968u).owner==bank.owner,
        "Checkpoint restore reset or detached the live arena/view flag");
}
void checkpoint_writer_storage(const SourceRuntimeMemory& memory) {
    constexpr std::array banks{
        std::pair{0x4f0432u,6u},std::pair{0x4f0438u,2u*0x1288u},
        std::pair{0x4f2948u,6u},std::pair{0x4f2c68u,8u},std::pair{0x50ebbcu,16u}};
    constexpr std::array callbacks{0x1cc0e0u,0x69480u,0x171e50u,0x1eeda0u,0x1cc130u};
    const Bytes table(memory.view(0x47a8e0u,callbacks.size()*4u));
    check(memory.is_read_only(0x47a8e0u,callbacks.size()*4u),
        "Checkpoint callback table must retain its authored targets");
    for(std::size_t n=0;n<callbacks.size();++n)
        check(table.u32(n*4)==callbacks[n],"Original checkpoint callback order differs");
    check(memory.is_read_only(0x47b14cu,4) && Bytes(memory.view(0x47b14cu,4)).u32(0)==0x40000u,
        "Original checkpoint write chunk limit differs");

    const auto initial=memory.checkpoint();
    SourceRuntimeMemory live;
    live.restore(initial);
    constexpr std::array marker{std::byte{0xa5}};
    for(const auto [address,size]:banks) {
        const auto& bank=region(initial,address);
        check(bank.access==SourceRuntimeMemory::Access::ReadWrite && bank.bytes.size()==size &&
            !bank.page_bytes && bank.committed.empty() &&
            std::ranges::all_of(bank.bytes,[](auto byte){return byte==std::byte{};}),
            "Original checkpoint writer storage lost its loader-zeroed writable extent");
        live.write(address+size-1,marker);
    }
    SourceRuntimeMemory restored;
    restored.restore(live.checkpoint());
    for(const auto [address,size]:banks)
        check(restored.view(address+size-1,1).front()==marker[0] && memory.view(address+size-1,1).front()==std::byte{},
            "Checkpoint writer state did not preserve the live bytes independently of the cold world");
}
void widescreen_flag(const SourceRuntimeMemory& memory) {
    constexpr std::uint32_t address=0x4922e2u;
    const auto checkpoint=memory.checkpoint();const auto& bank=region(checkpoint,address);
    check(bank.bytes.size()==1 && bank.access==SourceRuntimeMemory::Access::ReadWrite &&
        bank.owner=="source123E8 cold widescreen flag" && memory.view(address,1)[0]==std::byte{},
        "Cold world lost the independent original loader-zeroed widescreen flag");
    check(region(checkpoint,0x4922e0u).bytes.size()==2 && region(checkpoint,0x4922e8u).bytes.size()==20,
        "Widescreen field changed its separately owned display neighbors");
    rejects([&]{(void)memory.view(address,2);},"Widescreen flag borrowed adjacent display state");
    SourceRuntimeMemory live;live.restore(checkpoint);
    const auto backing=live.native_address(address,1);
    live.write(address,std::array{std::byte{0xa5}});
    check(live.native_address(address,1)==backing && live.view(address,1)[0]==std::byte{0xa5},
        "Live widescreen flag lost its actual mutable backing");
    SourceRuntimeMemory restored;restored.restore(live.checkpoint());
    check(!restored.is_read_only(address,1) && restored.view(address,1)[0]==std::byte{0xa5} &&
        region(restored.checkpoint(),address).owner==bank.owner,
        "Checkpoint restore reset or detached the live widescreen flag");
}
void submitted_target_selector(const SourceRuntimeMemory& memory) {
    constexpr std::uint32_t address=0x4920d8u;
    const auto checkpoint=memory.checkpoint();const auto& bank=region(checkpoint,address);
    check(bank.bytes.size()==4 && bank.access==SourceRuntimeMemory::Access::ReadWrite &&
        bank.owner=="native TU1.5 cold submitted render-target selector" &&
        std::ranges::all_of(memory.view(address,4),[](auto v){return v==std::byte{};}),
        "Cold world lost the independent original render-target selector");
    rejects([&]{(void)memory.view(address,5);},"Target selector borrowed adjacent submitted state");
    SourceRuntimeMemory live;live.restore(checkpoint);const auto backing=live.native_address(address,4);
    constexpr std::array value{std::byte{0x12},std::byte{},std::byte{},std::byte{}};
    live.write(address,value);
    check(live.native_address(address,4)==backing,"Target selector detached from native backing");
    SourceRuntimeMemory restored;restored.restore(live.checkpoint());
    check(!restored.is_read_only(address,4) && std::ranges::equal(restored.view(address,4),value) &&
        region(restored.checkpoint(),address).owner==bank.owner,
        "Checkpoint restore reset or detached the submitted target selector");
}
void authored_render_scale(const SourceRuntimeMemory& memory) {
    constexpr std::uint32_t address=0x473628u;
    const auto checkpoint=memory.checkpoint();const auto& bank=region(checkpoint,address);
    constexpr std::array authored{std::byte{},std::byte{},std::byte{0x80},std::byte{0x3f}};
    check(bank.bytes.size()==4 && bank.access==SourceRuntimeMemory::Access::ReadWrite &&
        bank.owner=="native TU1.5 authored mutable main view render scale" &&
        std::ranges::equal(memory.view(address,4),authored),
        "Cold world lost the exact original writable render-scale initializer");
    rejects([&]{(void)memory.view(address,5);},"Render scale borrowed adjacent debug state");
    SourceRuntimeMemory live;live.restore(checkpoint);const auto backing=live.native_address(address,4);
    constexpr std::array changed{std::byte{},std::byte{},std::byte{},std::byte{0x3f}};
    live.write(address,changed);check(live.native_address(address,4)==backing,
        "Mutable render scale detached from its actual native backing");
    SourceRuntimeMemory restored;restored.restore(live.checkpoint());
    check(!restored.is_read_only(address,4) && std::ranges::equal(restored.view(address,4),changed) &&
        region(restored.checkpoint(),address).owner==bank.owner,
        "Checkpoint restore reset the actual mutable render scale");
}
void animation_mask_scratch(const SourceRuntimeMemory &cold) {
    const auto saved=cold.checkpoint();const auto &bank=region(saved,0x56e060u);
    check(bank.bytes.size()==32 && bank.access==SourceRuntimeMemory::Access::ReadWrite &&
        bank.owner=="native TU1.5 animation node-mask intersection scratch" &&
        !bank.page_bytes && bank.committed.empty() &&
        std::ranges::all_of(bank.bytes,[](auto byte){return byte==std::byte{};}),
        "Native animation mask scratch lost its authentic cold extent, access or owner");
    cold.validate_mutable_view(0x56e060u,32);
    rejects([&]{(void)cold.view(0x56e060u,33);},"Animation mask scratch borrowed its adjacent owner");
    SourceRuntimeMemory live;live.restore(saved);const auto native=live.native_address(0x56e060u,32);
    std::array<std::byte,32> mask{};
    for(unsigned i=0;i<mask.size();++i)mask[i]=std::byte((i*37u+11u)&255u);
    live.write(0x56e060u,mask);
    check(live.native_address(0x56e060u,32)==native && live.source_address(native,32)==0x56e060u,
        "Native mask scratch write replaced its actual source/native backing");
    const auto written=live.checkpoint();
    native_tu15_validate_type_runtime_restore(cold,written);
    SourceRuntimeMemory restored;restored.restore(written);
    check(restored.checkpoint()==written && std::ranges::equal(restored.view(0x56e060u,32),mask),
        "Native mask scratch contents or ownership were lost during checkpoint recovery");
    native_tu15_validate_type_runtime_restore(cold,saved);
    const auto rejects_topology=[&](auto corrupt) {
        auto incoming=written;corrupt(incoming);
        bool rejected=false;
        try{native_tu15_validate_type_runtime_restore(cold,incoming);}
        catch(const FormatError&){rejected=true;}
        check(rejected && cold.checkpoint()==saved,
            "Native restore admitted or applied missing/foreign animation mask workspace");
    };
    rejects_topology([](auto& incoming){std::erase_if(incoming.regions,
        [](const auto& bank){return bank.address==0x56e060u;});});
    const auto alter_bank=[&](auto alter) {
        rejects_topology([&](auto& incoming){alter(*std::ranges::find(incoming.regions,0x56e060u,
            &SourceRuntimeMemory::CheckpointRegion::address));});
    };
    alter_bank([](auto& bank){bank.owner="foreign animation workspace";});
    alter_bank([](auto& bank){bank.bytes.pop_back();});
    alter_bank([](auto& bank){bank.bytes.push_back(std::byte{});});
    alter_bank([](auto& bank){bank.access=SourceRuntimeMemory::Access::ReadOnly;});
    alter_bank([](auto& bank){++bank.address;});
    std::cout<<"PASS native animation mask workspace: exact cold32B RW owner, live native writes and "
        "checkpoint recovery, missing/foreign/extent/access/address restore rejection\n";
}
void name_mapping_operands(const SourceRuntimeMemory& cold) {
    constexpr auto owner="native TU1.5 original name token and private glyph operands";
    // Full raw-byte fingerprints from the independently authenticated export,
    // including original pointers, high halfwords and unused glyph DWORDs.
    // Cryptographic source provenance is retained in the exporter receipt.
    const auto fingerprint=[](std::span<const std::byte> bytes){
        std::uint64_t value=14695981039346656037ull;
        for(auto byte:bytes)value=(value^std::to_integer<unsigned>(byte))*1099511628211ull;
        return value;
    };
    struct Expected {std::uint32_t address;std::size_t bytes;std::uint64_t fingerprint;bool read_only;};
    constexpr std::array expected{
        Expected{0x455e48u,144,0x9da7c5881483ccb0ull,true},
        Expected{0x47c91cu,1572,0xb5505c436ed79d23ull,false},
        Expected{0x4639d0u,22,0xc303fee9d894a315ull,true},
        Expected{0x4639e8u,22,0xf9d0b3e202bd1531ull,true},
        Expected{0x463a00u,22,0x6742ab12c671a299ull,true},
        Expected{0x463a18u,22,0x1f944de8665500edull,true},
        Expected{0x463a30u,22,0x5c740e0466598725ull,true},
        Expected{0x463a48u,22,0x0b9e4da40bcf9adcull,true}};
    const auto saved=cold.checkpoint();
    for(const auto& row:expected){const auto& bank=region(saved,row.address);
        check(bank.owner==owner&&bank.bytes.size()==row.bytes&&!bank.page_bytes&&bank.committed.empty()&&
            (bank.access==SourceRuntimeMemory::Access::ReadOnly)==row.read_only&&
            fingerprint(bank.bytes)==row.fingerprint,
            "Name operand cold owner lost exact raw bytes, extent or original access");
        check(cold.source_address(cold.native_address(row.address,row.bytes),row.bytes)==row.address,
            "Name operand lost exact canonical/native address ownership");
    }
    const auto read=[&](std::uint32_t address,unsigned bytes){std::array<std::byte,4> raw{};
        cold.read(address,std::span(raw).first(bytes));std::uint32_t value{};
        for(unsigned i=0;i<bytes;++i)value|=std::to_integer<std::uint32_t>(raw[i])<<(8*i);return value;};
    const auto image=OriginalData::native_tu15();
    check(image&&image->full_scoreboard_name_mappings.has_value(),"Compiled native name operands absent");
    const auto& mapping=*image->full_scoreboard_name_mappings;
    check(mapping.tokens.size()==18&&mapping.glyphs.size()==131,"Compiled source name mapping extent differs");
    for(unsigned i=0;i<18;++i){const auto pointer=read(0x455e48u+i*8u,4);const auto& token=mapping.tokens[i];
        check(read(0x455e4cu+i*8u,2)==token.glyph,"Raw token glyph differs from independent compiled operands");
        for(unsigned j=0;j<token.text.size();++j)
            check(read(pointer+j*2u,2)==token.text[j],"Canonical token pointer lost its actual UTF16 bytes");
        check(read(pointer+std::uint32_t(token.text.size()*2u),2)==0,"Canonical token lost its original UTF16 terminator");
    }
    for(unsigned i=0;i<131;++i)check(read(0x47c91cu+i*12u,4)==mapping.glyphs[i].glyph&&
        read(0x47c920u+i*12u,4)==mapping.glyphs[i].original_handler,
        "Raw private glyph callback/key differs from independent compiled operands");
    SourceRuntimeMemory restored;restored.restore(saved);
    for(const auto& row:expected)if(row.read_only){bool refused=false;
        try{restored.write(row.address,std::array{std::byte{0xff}});}catch(const std::runtime_error&){refused=true;}
        check(refused&&restored.checkpoint()==saved,"Name token/string admitted a write or partially changed storage");
    }
    // Original glyph dispatch records live in writable .data. Preserve that
    // policy without inventing a callback result or a warm profile owner.
    const auto backing=restored.native_address(0x47c91cu,1572);
    restored.write(0x47c924u,std::array{std::byte{0xa7}});
    check(restored.native_address(0x47c91cu,1572)==backing,
        "Name glyph write replaced its live native backing");
    const auto live=restored.checkpoint();restored.restore(live);
    check(restored.checkpoint()==live&&restored.view(0x47c924u,1)[0]==std::byte{0xa7},
        "Name glyph writable state did not survive exact checkpoint restore");
    SourceRuntimeMemory foreign;foreign.mount(0x455e48u,std::array<std::byte,4>{},
        SourceRuntimeMemory::Access::ReadOnly,"foreign truncated name owner");
    const auto before=foreign.checkpoint();bool refused=false;
    try{mount_native_tu15_multiplayer_data(foreign);}catch(const std::invalid_argument&){refused=true;}
    check(refused&&foreign.checkpoint()==before,"Name operand conflict partially published unrelated provider banks");
}
void saved_session_storage(const SourceRuntimeMemory& cold) {
    constexpr std::uint32_t base=0x4d6098u;
    constexpr std::size_t bytes=0x144u;
    constexpr auto owner="network saved session startup state";
    const auto checkpoint=cold.checkpoint();
    const auto& saved=region(checkpoint,base);
    check(saved.owner==owner && saved.access==SourceRuntimeMemory::Access::ReadWrite &&
        saved.bytes.size()==bytes && !saved.page_bytes && saved.committed.empty() &&
        std::ranges::all_of(saved.bytes,[](auto byte){return byte==std::byte{};}),
        "Cold saved-session destination lost its complete bytes, owner or mutable policy");
    cold.validate_mutable_view(base,bytes);
    rejects([&]{(void)cold.view(base,bytes+1);},
        "Saved-session owner admitted a view beyond its declared extent");

    SourceRuntimeMemory live;
    mount_native_tu15_network_saved_session_storage(live);
    const auto native=live.native_address(base,bytes);
    check(live.source_address(native,bytes)==base,
        "Saved-session bank lost its complete source/native backing");
    // Test arbitrary live values across the whole destination, including the
    // initialized byte. This does not supply a real startup result or run53240.
    std::array<std::byte,bytes> values{};
    for(std::size_t i=0;i<values.size();++i)values[i]=std::byte((i*37u+11u)&255u);
    values[0x140]=std::byte{0xa7};
    live.write(base,values);
    const auto before=live.checkpoint();
    mount_native_tu15_network_saved_session_storage(live);
    check(live.checkpoint()==before && live.native_address(base,bytes)==native,
        "Repeated saved-session admission reset live values or replaced native backing");
    mount_native_tu15_network_session_data(live);
    const auto full=live.checkpoint();
    check(region(full,base)==region(before,base) &&
        std::ranges::equal(live.view(base,bytes),values) &&
        live.native_address(base,bytes)==native,
        "Full network provider replaced the existing saved-session owner or live state");
    SourceRuntimeMemory restored;
    restored.restore(full);
    const auto restored_native=restored.native_address(base,bytes);
    mount_native_tu15_network_saved_session_storage(restored);
    check(restored.checkpoint()==full && restored.native_address(base,bytes)==restored_native,
        "Restored saved-session owner failed exact non-destructive reuse");

    const auto rejects_owner=[&](auto mount) {
        SourceRuntimeMemory foreign;
        mount(foreign);
        const auto prior=foreign.checkpoint();
        bool rejected=false;
        try{mount_native_tu15_network_saved_session_storage(foreign);}
        catch(const std::invalid_argument&){rejected=true;}
        check(rejected && foreign.checkpoint()==prior,
            "Saved-session admission accepted or changed a foreign/partial owner");
    };
    for(const auto access:{SourceRuntimeMemory::Access::ReadOnly,SourceRuntimeMemory::Access::ReadWrite}) {
        rejects_owner([&](auto& memory){memory.mount(base,values,access,"foreign saved-session owner");});
    }
    rejects_owner([&](auto& memory){memory.mount(base,values,SourceRuntimeMemory::Access::ReadOnly,owner);});
    rejects_owner([&](auto& memory){memory.mount(base,std::span(values).first(bytes-1),
        SourceRuntimeMemory::Access::ReadWrite,owner);});
    rejects_owner([&](auto& memory){memory.mount(base+1,std::span(values).subspan(1),
        SourceRuntimeMemory::Access::ReadWrite,owner);});
    rejects_owner([&](auto& memory){
        memory.mount(base,std::span(values).first(0x140),SourceRuntimeMemory::Access::ReadWrite,owner);
        memory.mount(base+0x140,std::span(values).subspan(0x140),SourceRuntimeMemory::Access::ReadWrite,owner);
    });
    std::cout<<"PASS cold saved-session owner: complete mutable destination, whole-provider and checkpoint reuse, "
        "stable live native backing, foreign/access/partial/split owner rejection; startup unexecuted\n";
}
}

int main()try {
    // The same explicit, retained platform dependency as the full cold-world
    // regression. This is not a live clock, warm world or imported game asset.
    const SourceRuntimeKernelTickCount clock{0x60212000u,
        {std::byte{0x78},std::byte{0x56},std::byte{0x34},std::byte{0x12}},
        "cold-data regression retained clock"};
    for(const auto& invalid:std::array{
        SourceRuntimeKernelTickCount{0x5ffffffcu,clock.bytes,clock.owner},
        SourceRuntimeKernelTickCount{0xfffffffdu,clock.bytes,clock.owner},
        SourceRuntimeKernelTickCount{clock.address,clock.bytes,{}}}) {
        bool rejected=false;
        try{(void)native_tu15_world_memory(invalid);}catch(const std::invalid_argument&){rejected=true;}
        check(rejected,"Cold factory admitted an invalid retained platform dependency");
    }
    auto memory=native_tu15_world_memory(clock);
    constexpr std::array<std::uint32_t,10> invalid_descriptor{
        0xffffffffu,0x00000a80u,0u,0u,0u,0u,0u,0u,0u,0u};
    constexpr std::array<std::uint32_t,8> standard_output{0u,0u,0u,2u,1u,0u,0u,0u};
    constexpr std::array<std::uint32_t,8> standard_error{0u,0u,0u,2u,2u,0u,0u,0u};
    const auto crt_checkpoint=memory.checkpoint();
    const auto check_stream = [&](std::uint32_t address,std::span<const std::byte> expected) {
        const auto& row=region(crt_checkpoint,address);
        check(row.bytes.size()==expected.size() && row.access==SourceRuntimeMemory::Access::ReadWrite &&
            std::ranges::equal(row.bytes,expected),"Cold factory lost an authored CRT descriptor or stream row");
    };
    check_stream(0x46ea60u,std::as_bytes(std::span(invalid_descriptor)));
    check_stream(0x46e680u,std::as_bytes(std::span(standard_output)));
    check_stream(0x46e6a0u,std::as_bytes(std::span(standard_error)));
    constexpr std::array close_import{std::byte{0xbb}, std::byte{0}, std::byte{0}, std::byte{0x80}};
    constexpr std::array read_import{std::byte{0xdb}, std::byte{0}, std::byte{0}, std::byte{0x80}};
    check(std::ranges::equal(memory.view(0x41b624u, close_import.size()), close_import) &&
        memory.is_read_only(0x41b624u, close_import.size()),
        "Native CRT CloseHandle import lacks its immutable cold owner");
    check(std::ranges::equal(memory.view(0x41b6acu, read_import.size()), read_import) &&
        memory.is_read_only(0x41b6acu, read_import.size()),
        "Native CRT ReadFile import lacks its immutable cold owner");
    const auto check_crt_operand=[&](std::uint32_t address,std::span<const std::byte> expected) {
        check(memory.is_read_only(address,expected.size()) &&
            std::ranges::equal(memory.view(address,expected.size()),expected),
            "Cold factory lost an immutable CRT floating-point operand");
    };
    constexpr std::array scan_phases{
        0x332ee9u,0x332f39u,0x332f84u,0x332faeu,0x333007u,0x33307cu,
        0x3330acu,0x3330f6u,0x3330d5u,0x333158u,0x33314au,0x333116u};
    constexpr std::array binary64_layout{0x400u,0xfffffc01u,53u,11u,64u,0x3ffu};
    constexpr std::array binary32_layout{0x80u,0xffffff81u,24u,8u,32u,0x7fu};
    check_crt_operand(0x3332ccu,std::as_bytes(std::span(scan_phases)));
    check_crt_operand(0x46ef2cu,std::as_bytes(std::span(binary64_layout)));
    check_crt_operand(0x46ef44u,std::as_bytes(std::span(binary32_layout)));
    check_crt_operand(0x4202acu,std::as_bytes(std::span("e+000")));
    check_crt_operand(0x4206acu,std::as_bytes(std::span("1#QNAN\0\0" "1#INF\0\0\0" "1#IND\0\0\0" "1#SNAN")));
    check_crt_operand(0x41fa46u,std::array<std::byte,2>{});
    constexpr std::array formatter_null_strings{
        std::byte{0x28},std::byte{0x6e},std::byte{0x75},std::byte{0x6c},
        std::byte{0x6c},std::byte{0x29},std::byte{},std::byte{},
        std::byte{0x28},std::byte{},std::byte{0x6e},std::byte{},
        std::byte{0x75},std::byte{},std::byte{0x6c},std::byte{},
        std::byte{0x6c},std::byte{},std::byte{0x29},std::byte{},std::byte{},std::byte{}};
    check(memory.is_read_only(0x41f824u,formatter_null_strings.size()) &&
        std::ranges::equal(memory.view(0x41f824u,formatter_null_strings.size()),formatter_null_strings) &&
        std::ranges::equal(memory.view(0x41f82cu,14),std::span(formatter_null_strings).subspan(8)),
        "Cold factory lost the original narrow and UTF-16 formatter null strings");
    view_angle_scalar(memory);
    camera_projection_operands(memory);
    default_camera_fov(memory);
    arena_view_flag(memory);
    checkpoint_writer_storage(memory);
    widescreen_flag(memory);
    submitted_target_selector(memory);
    authored_render_scale(memory);
    halo2::test::perception_default_ownership(memory);
    submitted_view_storage(memory);
    animation_mask_scratch(memory);
    name_mapping_operands(memory);
    saved_session_storage(memory);
    cache_signature_storage(memory);
    campaign_save_diagnostic(memory);
    session_timer_fields(memory);
    area_choice_operand(memory);
    const auto checkpoint=memory.checkpoint();
    check(std::ranges::equal(memory.view(clock.address,4),clock.bytes),
        "Cold factory changed the supplied retained clock bytes");
    check(!memory.is_read_only(clock.address,4) &&
        region(checkpoint,clock.address).owner==clock.owner,
        "Cold factory replaced the supplied clock ownership/access");
    constexpr std::array binding{std::byte{0},std::byte{0x20},std::byte{0x21},std::byte{0x60}};
    check(memory.is_read_only(0x41b774u,4) &&
        std::ranges::equal(memory.view(0x41b774u,4),binding),
        "Cold factory tick import lost its exact source identity");

    // Authenticated19-byte29AF5C opcode table. The condition word at29AF6C
    // includes three table bytes and one separate original alignment byte.
    constexpr std::array<std::uint8_t,19> expected{
        0,0,0,0,0,1,0,1,1,1,1,0,0,0,0,0,0,0,0};
    const auto& typed=region(checkpoint,0x29af5cu);
    check(typed.access==SourceRuntimeMemory::Access::ReadOnly &&
        typed.owner=="TU1.5 final startup immutable constructor metadata" &&
        !typed.page_bytes && typed.committed.empty() &&
        std::ranges::equal(typed.bytes,std::as_bytes(std::span(expected))),
        "Cold factory changed the exact authored typed-table bytes/extent/owner");
    const auto& padding=region(checkpoint,0x29af6fu);
    check(padding.access==SourceRuntimeMemory::Access::ReadOnly &&
        padding.owner=="native TU1.5 authored AI condition dispatch data" &&
        !padding.page_bytes && padding.committed.empty() &&
        padding.bytes.size()==1 && padding.bytes[0]==std::byte{0x90},
        "Cold factory joined or relabelled the independently owned padding byte");
    const auto native=memory.native_address(0x29af5cu,expected.size());
    check(native.value>0xffffffffu && memory.source_address(native,expected.size())==0x29af5cu,
        "Typed table lost its complete native/source address ownership");
    rejects([&]{(void)memory.view(0x29af6cu,4);},
        "Contiguous scalar view crossed independent typed-table/padding owners");
    rejects([&]{(void)memory.view(0x29af5cu,expected.size()+1);},
        "Typed-table view borrowed its separately owned padding");
    constexpr std::array word{std::byte{},std::byte{},std::byte{},std::byte{0x90}};
    std::array<std::byte,4> read{};
    memory.read(0x29af6cu,read);
    check(read==word,"Actual source scalar read across owner boundaries differs");
    for(const auto address:{0x29af5cu,0x29af6fu}) {
        bool rejected=false;
        try{(void)memory.mutable_view(address,1);}catch(const std::runtime_error&){rejected=true;}
        check(rejected,"An immutable table or padding owner admitted a mutable borrower");
    }
    bool rejected=false;
    try{memory.write(0x29af6cu,word);}catch(const std::runtime_error&){rejected=true;}
    check(rejected && memory.checkpoint()==checkpoint,
        "Cross-owner write bypassed immutable access or partially changed the cold bank");
    SourceRuntimeMemory restored;
    restored.restore(checkpoint);
    check(restored.checkpoint()==checkpoint &&
        restored.native_address(0x29af5cu,expected.size()).value>0xffffffffu,
        "Cold checkpoint restore changed exact split-owner bytes/access/lifetimes");
    rejects([&]{(void)restored.view(0x29af6cu,4);},
        "Restored cold bank conflated separate scalar/table owners");
    restored.read(0x29af6cu,read);
    check(read==word,"Restored scalar read changed its original complete bits");
    std::cout<<"PASS actual cold-data factory: retained platform input, exact typed table and independent padding, "
        "immutable access, split views/scatter reads and complete checkpoint ownership; gameplay/bootstrap unqualified\n";
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
