#include "rendering/models/native_tu15_prt_helpers.hpp"
#include "rendering/models/native_tu15_prt_projection.hpp"
#include "rendering/models/native_tu15_prt_projection_reuse.hpp"
#include "rendering/models/native_tu15_prt_matrix_inverse.hpp"
#include "rendering/models/native_tu15_prt_matrix_vector.hpp"
#include "rendering/models/native_tu15_prt_basis.hpp"
#include "rendering/models/native_tu15_prt_scaled_basis.hpp"
#include "rendering/models/native_tu15_prt_interpolation.hpp"
#include "rendering/models/native_tu15_prt_rotation_bridge.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace halo2;
namespace {
constexpr std::array bases{0x46a000u, 0x61000000u, 0x62000000u, 0x449000u};
constexpr std::array sizes{4096u, 20480u, 4096u, 4096u};
class Memory final : public SourcePhysicsContactMemory {
    SourceDirectPageIndex pages;
public:
    using Read = std::pair<std::uint32_t, std::size_t>;
    std::vector<Read>* reads{};
    std::array<std::vector<std::byte>, bases.size()> banks;
    Memory() { for (unsigned i = 0; i < banks.size(); ++i) banks[i].resize(sizes[i]); }
    void publish_pages() {
        for (unsigned i = 0; i < banks.size(); ++i) {
            for (unsigned offset = 0; offset < sizes[i]; offset += 4096u) {
                const auto address = bases[i] + offset;
                auto& block = pages.blocks[address >> 22];
                if (!block) block = std::make_unique<SourceDirectPageIndex::Block>();
                (*block)[(address >> 12) & 1023u] = {banks[i].data() + offset, false};
            }
        }
        direct_pages_ = &pages;
    }
    std::span<std::byte> view(std::uint32_t address, std::size_t count) {
        for (unsigned i = 0; i < banks.size(); ++i)
            if (address >= bases[i] && address - bases[i] <= sizes[i] &&
                count <= sizes[i] - (address - bases[i]))
                return std::span(banks[i]).subspan(address - bases[i], count);
        throw std::out_of_range("PRT helper escaped declared original banks");
    }
    void read(std::uint32_t address, std::span<std::byte> bytes) const override {
        if (reads) reads->emplace_back(address, bytes.size());
        std::ranges::copy(const_cast<Memory*>(this)->view(address, bytes.size()), bytes.begin());
    }
    void write(std::uint32_t address, std::span<const std::byte> bytes) override {
        std::ranges::copy(bytes, view(address, bytes.size()).begin());
    }
    std::optional<std::span<const std::byte>> try_read_view(std::uint32_t at,std::size_t n)const noexcept override {
        for(unsigned i=0;i<banks.size();++i)if(at>=bases[i] && at-bases[i]<sizes[i] && n<=sizes[i]-(at-bases[i]))
            return std::span(banks[i]).subspan(at-bases[i],n);
        return std::nullopt;
    }
    std::optional<std::span<const std::byte>> try_write_extent(std::uint32_t at,std::size_t n)const noexcept override {
        return try_read_view(at,n);
    }
};
void check_projection_reuse() {
    using namespace prt_projection_detail;
    Memory control,live;
    control.publish_pages();live.publish_pages();
    auto cache=std::make_unique<ProjectionCache>();
    auto caller=Caller{0x46a084u,0x61000f81u,0x62000810u,7,6,5,4};
    constexpr std::array<std::uint16_t,3> shape{3,10,4};
    live.write(caller.descriptor,std::as_bytes(std::span(shape)));
    constexpr std::array<std::uint32_t,4> args{0x62000900u,0x62000940u,0x62000980u,0x449010u};
    live.write(caller.stack+4,std::as_bytes(std::span(args)));
    unsigned seed=34719;
    const auto fill=[&](std::uint32_t at,unsigned count) {
        for(unsigned i=0;i<count;++i) {
            seed=1664525u*seed+1013904223u;
            store(live,at+4*i,(seed&0x807fffffu)|0x3f000000u,4,0,{});
        }
    };
    fill(caller.source,1350);
    for(unsigned i=0;i<3;++i)fill(args[i],9);
    fill(args[3],160); // The fourth lane of each main row is retained.
    fill(caller.stack-0x54,21);
    struct Window {
        Memory& memory;
        std::vector<std::pair<std::uint32_t,std::uint32_t>> events;
        bool available=true;
        bool covers(std::uint32_t,std::size_t) const {return available;}
        void put(std::uint32_t at,std::uint32_t value) {
            events.emplace_back(at,value);
            store(memory,at,value,4,0,{});
        }
    } window{live,{}};
    const auto saved=_mm_getcsr();
    _mm_setcsr(0x1f80);
    const auto compare=[&](bool hit) {
        for(unsigned i=0;i<live.banks.size();++i)std::ranges::copy(live.banks[i],control.banks[i].begin());
        const auto before=_mm_getcsr();
        decltype(window.events) expected;
        const auto reference=project(control,caller,[&](const auto& event){
            std::uint32_t value;
            std::memcpy(&value,event.written.data(),4);
            expected.emplace_back(event.address,value);
        });
        const auto after=_mm_getcsr();
        _mm_setcsr(before);
        window.events.clear();
        const auto hits=cache->hits;
        Projection result;
        if(!cache->try_project(live,caller,window,result) || _mm_getcsr()!=after ||
            cache->hits!=hits+hit || control.banks!=live.banks || expected!=window.events ||
            reference.last_scalar!=result.last_scalar || reference.last_rows!=result.last_rows ||
            reference.last_source!=result.last_source || !result.projected ||
            std::memcmp(&reference.last_dot,&result.last_dot,sizeof(Dot9)))
            throw std::runtime_error("Retained PRT projection differs from native 23C80");
    };
    compare(false);
    caller.saved_di^=0x80000001u;
    fill(args[3],160);
    compare(true);
    live.view(caller.source+5399,1)[0]^=std::byte{1};
    compare(false);
    for(unsigned i=0;i<3;++i) {
        live.view(args[i]+35,1)[0]^=std::byte{1};
        compare(false);
    }
    compare(true);
    _mm_setcsr(0x1f80u); // Cannot attribute an inherited precision flag.
    compare(false);
    _mm_setcsr(0x1f80u);
    compare(true);
    if(!cache->flag_replays)throw std::runtime_error("PRT did not replay proven arithmetic flags");
    // The same section and first channel can serve alternating transforms.
    live.view(args[1]+24,1)[0]^=std::byte{1};
    compare(false);
    live.view(args[1]+24,1)[0]^=std::byte{1};
    compare(true);
    _mm_setcsr(0x3fbfu);
    compare(false);
    compare(true);
    const auto reject=[&]{
        const auto before=live.banks;
        window.events.clear();
        Projection ignored;
        if(cache->try_project(live,caller,window,ignored) || live.banks!=before || !window.events.empty())
            throw std::runtime_error("PRT cache failed to decline before first write");
    };
    window.available=false;reject();window.available=true;
    _mm_setcsr(0x1f00u);reject();_mm_setcsr(0x1f80u);
    for(auto output:{caller.source,caller.descriptor,args[0],caller.stack-4u,0x449fffu}) {
        store(live,caller.stack+16,output,4,0,{});
        reject();
    }
    store(live,caller.stack+16,args[3],4,0,{});
    store(live,caller.descriptor,2,2,0,{});
    reject();
    _mm_setcsr(saved);
}
void check_projection_reads() {
    Memory memory;
    constexpr auto left = 0x61000003u, right = 0x62000fdcu, split = 0x61000fe0u;
    constexpr std::array<float, 9> a{1,-2,3,-4,5,-6,7,-8,9}, b{-9,8,-7,6,-5,4,-3,2,-1};
    for (const auto at : {left, split}) memory.write(at, std::as_bytes(std::span(a)));
    memory.write(right, std::as_bytes(std::span(b)));
    const auto expected = prt_projection_detail::dot9(memory, left, right);
    if (prt_projection_detail::bits(expected.sum) != std::bit_cast<std::uint32_t>(-165.f))
        throw std::runtime_error("Incorrect ordered PRT projection");
    memory.publish_pages();
    std::vector<Memory::Read> reads;
    memory.reads = &reads;
    const auto direct = prt_projection_detail::dot9(memory, left, right);
    if (std::memcmp(&direct, &expected, sizeof(expected)) ||
        prt_helpers_detail::read(memory, left + 3u, 1) != 0x3fu ||
        prt_helpers_detail::read(memory, left + 2u, 2) != 0x3f80u ||
        prt_helpers_detail::read(memory, left + 4u) != 0xc0000000u || !reads.empty())
        throw std::runtime_error("Direct PRT loads changed SIMD lanes or used the virtual reader");

    // Only the ninth coefficient crosses the page. Keep the complete load order.
    const auto fallback = prt_projection_detail::dot9(memory, split, right);
    if (std::memcmp(&fallback, &expected, sizeof(expected)) ||
        reads != std::vector<Memory::Read>{{split,8},{right,8},{split+16,8},{right+16,8},
            {split+8,8},{right+8,8},{split+24,8},{right+24,8},{split+32,4},{right+32,4}})
        throw std::runtime_error("Split PRT input lost its ordered reads");
    reads.clear();
    if (prt_helpers_detail::read(memory, split + 30u) != 0xc100u ||
        reads != std::vector<Memory::Read>{{split+30,4}})
        throw std::runtime_error("Split PRT scalar lost its virtual reader");
    reads.clear();
    constexpr auto short_input = right + 28u;
    try {
        (void)prt_projection_detail::dot9(memory, left, short_input);
        throw std::runtime_error("PRT projection accepted a missing coefficient");
    } catch (const std::out_of_range&) {
        if (reads != std::vector<Memory::Read>{{left,8},{short_input,8},{left+16,8},{short_input+16,8}})
            throw std::runtime_error("PRT projection changed the first fault");
    }
}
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
}
int main() try {
    check_projection_reads();
    check_projection_reuse();
    while (std::cin.peek() != std::char_traits<char>::eof()) {
        const auto entry = word();
        SourcePhysicsWorldRuntimeAbi abi{};
        for (auto& value : abi.gp) value = word();
        abi.eflags = word();
        const auto control = word();
        abi.floating_point = SourcePhysicsFactoryFloatingPoint{std::uint16_t(word()), control};
        abi.x87_status = std::uint16_t(word());
        for (auto& lane : abi.xmm) for (auto& value : lane) value = word();
        Memory memory;
        for (auto& bytes : memory.banks) {
            std::cin.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
            if (!std::cin) throw std::runtime_error("Truncated native PRT bank");
        }
        memory.publish_pages();
        std::vector<SourcePhysicsContactRecordStore> stores;
        SourcePhysicsContactRecordObserver observer = [&](const auto& event) { stores.push_back(event); };
        unsigned instructions{};
        SourcePhysicsWorldRuntimeServices services;
        services.instruction = [&](auto) { ++instructions; };
        physics_world_runtime_detail::WorldState state{memory, observer, services,
            SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        if (entry == 0x23c80u) prt_projection_detail::bridge(state);
        else if (entry == 0x1456f0u) prt_matrix_inverse_detail::bridge(state);
        else if (entry == 0x145d50u) prt_matrix_vector_detail::bridge(state);
        else if (entry == 0x145e60u) prt_basis_detail::bridge(state);
        else if (entry == 0x148b20u) prt_scaled_basis_detail::bridge(state);
        else if (entry == 0x22c10u || entry == 0x22730u) prt_interpolation_detail::bridge(state, entry);
        else if (entry == 0x146100u) prt_rotation_detail::bridge(state);
        else prt_helpers_detail::bridge(state, entry);
        if (instructions) throw std::runtime_error("Native PRT executed translated instructions");
        const auto result = state.save();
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
    }
    if (!std::cout) throw std::runtime_error("Cannot publish native PRT results");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n'; return 1;
}
