#include "rendering/models/native_tu15_prt_cache_build.hpp"
#include "rendering/models/native_tu15_live_prt.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace halo2;
#include HALO2_PRT_CACHE_CHILD_REFERENCE
namespace {
constexpr std::array bases{0x449000u,0x46a000u,0x475000u,0x494000u,0x4c5000u,0x4ec000u,0x4f0000u,0x4f2000u,0x515000u,0x61000000u,0x62000000u};
constexpr std::array sizes{4096u,4096u,4096u,0x28000u,4096u,4096u,4096u,8192u,4096u,65536u,16384u};
class Memory final : public SourcePhysicsContactMemory {
public:
    std::array<std::vector<std::byte>, bases.size()> banks;
    Memory() { for (unsigned i = 0; i < banks.size(); ++i) banks[i].resize(sizes[i]); }
    std::span<std::byte> view(std::uint32_t address, std::size_t count) {
        for (unsigned i = 0; i < banks.size(); ++i)
            if (address >= bases[i] && address - bases[i] <= sizes[i] &&
                count <= sizes[i] - (address - bases[i]))
                return std::span(banks[i]).subspan(address - bases[i], count);
        throw std::out_of_range("PRT helper escaped declared original banks");
    }
    void read(std::uint32_t address, std::span<std::byte> bytes) const override {
        std::ranges::copy(const_cast<Memory*>(this)->view(address, bytes.size()), bytes.begin());
    }
    void write(std::uint32_t address, std::span<const std::byte> bytes) override {
        std::ranges::copy(bytes, view(address, bytes.size()).begin());
    }
};
std::uint32_t word() {
    std::array<unsigned char, 4> bytes{};
    std::cin.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    if (!std::cin) throw std::runtime_error("Truncated native PRT request");
    return bytes[0] | (std::uint32_t(bytes[1]) << 8) |
        (std::uint32_t(bytes[2]) << 16) | (std::uint32_t(bytes[3]) << 24);
}
void emit(std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) std::cout.put(char(value >> (8 * i)));
}
void emit(const std::vector<std::byte>& bytes) {
    std::cout.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}
void compare_abi(const SourcePhysicsWorldRuntimeAbi &a,const SourcePhysicsWorldRuntimeAbi &b) {
    if(a.gp!=b.gp || a.xmm!=b.xmm || a.eflags!=b.eflags || a.fs_base!=b.fs_base ||
       a.x87_depth!=b.x87_depth || a.x87_status!=b.x87_status ||
       !a.floating_point || !b.floating_point || a.floating_point->mxcsr!=b.floating_point->mxcsr ||
       a.floating_point->x87_control_word!=b.floating_point->x87_control_word)
        throw std::runtime_error("Live PRT call state differs from observed cache builder");
}
}
int main() try {
    while (std::cin.peek() != std::char_traits<char>::eof()) {
        const auto entry = word();
        SourcePhysicsWorldRuntimeAbi abi{};
        for (auto& value : abi.gp) value = word();
        abi.eflags = word();
        const auto control = word();
        abi.floating_point = SourcePhysicsFactoryFloatingPoint{std::uint16_t(word()), control};
        for (auto& lane : abi.xmm) for (auto& value : lane) value = word();
        Memory memory;
        SourceRuntimeMemory live;
        for (auto& bytes : memory.banks) {
            std::cin.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
            if (!std::cin) throw std::runtime_error("Truncated native PRT bank");
        }
        for(unsigned i=0;i<bases.size();++i)
            live.mount(bases[i],memory.banks[i],SourceRuntimeMemory::Access::ReadWrite,"live PRT test bank");
        std::vector<SourcePhysicsContactRecordStore> stores;
        std::vector<SourcePhysicsWorldRuntimeAbi> resource_calls;
        SourcePhysicsContactRecordObserver observer = [&](const auto& event) { stores.push_back(event); };
        unsigned instructions{}, parent_instructions{}; bool child_active{};
        SourcePhysicsWorldRuntimeServices services;
        services.instruction = [&](auto) { ++instructions; if(!child_active)++parent_instructions; };
        services.required_owner = [&](auto& m, const auto& call, auto& child_abi, const auto& o) {
            if(call.target != 0x130980u) throw std::runtime_error("Unexpected PRT cache child");
            resource_calls.push_back(child_abi);
            physics_world_runtime_detail::WorldState child{m, o, services, SourcePhysicsContactImage::TitleUpdate15};
            child.load(child_abi); child_active = true; cache_reference::run_130980(child);
            child_active = false; child_abi = child.save();
        };
        physics_world_runtime_detail::WorldState state{memory, observer, services,
            SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        if (entry != 0x23670u) throw std::runtime_error("Unexpected PRT sample entry");
        prt_cache_build_detail::bridge(state);
        if (parent_instructions) throw std::runtime_error("Native PRT executed translated instructions");
        const auto result = state.save();
        // Run the actual model caller against identical poisoned stack and
        // arena bytes. Its unobserved path must publish the same complete
        // banks, logical store count and resource continuations.
        auto actual=abi;
        SourceRuntimeWriteSerial serial(live,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        const auto expected_calls=resource_calls.size();
        native_live_prt::build(live,actual,*abi.floating_point,services,serial,nullptr);
        compare_abi(result,actual);
        if(serial.load()!=stores.size() || resource_calls.size()!=2*expected_calls || parent_instructions)
            throw std::runtime_error("Live PRT store count or resource dispatch differs");
        for(std::size_t i=0;i<expected_calls;++i)
            compare_abi(resource_calls[i],resource_calls[i+expected_calls]);
        resource_calls.resize(expected_calls);
        for(unsigned i=0;i<bases.size();++i)
            if(!std::ranges::equal(memory.banks[i],live.view(bases[i],sizes[i])))
                throw std::runtime_error("Live PRT bank bytes differ");
        for (auto value : result.gp) emit(value);
        emit(result.eflags);
        emit(result.floating_point->mxcsr);
        emit(result.x87_status);
        emit(result.floating_point->x87_control_word);
        for (const auto& lane : result.xmm) for (auto value : lane) emit(value);
        for (const auto& bytes : memory.banks) emit(bytes);
        emit(stores.size());
        for (const auto& event : stores) {
            emit(event.instruction); emit(event.address); emit(event.written.size());
            for (unsigned i = 0; i < 4; ++i)
                std::cout.put(i < event.before.size() ? char(event.before[i]) : '\0');
            for (unsigned i = 0; i < 4; ++i)
                std::cout.put(i < event.written.size() ? char(event.written[i]) : '\0');
        }
        emit(resource_calls.size());
        for (const auto& call : resource_calls) {
            emit(0x130980u);
            for (auto value : call.gp) emit(value);
            emit(call.eflags); emit(call.floating_point->mxcsr);
            emit(call.x87_status); emit(call.floating_point->x87_control_word);
            for (const auto& lane : call.xmm) for (auto value : lane) emit(value);
        }
    }
    if (!std::cout) throw std::runtime_error("Cannot publish native PRT results");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n'; return 1;
}
