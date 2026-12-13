#include "rendering/models/native_tu15_prt_helpers.hpp"
#include "rendering/models/native_tu15_prt_projection.hpp"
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
};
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
