#include "physics/runtime/native_tu15_bsp_collision_bounds.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "native_tu15_world_leaves_remap.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
namespace bounds = halo2::native_bsp_collision_bounds_detail;
using namespace halo2;

constexpr std::uint32_t fixture = 0x10000000u;
constexpr std::uint32_t shape = fixture + 0x200u;
constexpr std::uint32_t collision = fixture + 0x300u;
constexpr std::uint32_t stack_base = fixture + 0x1100u;
constexpr std::size_t fixture_words = 55u;
constexpr std::uint32_t arithmetic_flags = 0x8d5u;

class Memory final : public SourcePhysicsContactMemory {
    std::array<std::byte, 0x2000> work_{};
    std::uint32_t seed_ = fixture + 4u;
    std::uint32_t collision_ = collision;
    std::uint32_t half_ = 0x3f000000u;
    std::uint32_t shape_{};

    std::span<const std::byte> at(std::uint32_t address, std::size_t width) const {
        for (const auto &[base, word] : std::array{
                 std::pair{bounds::seed_pointer, &seed_},
                 std::pair{bounds::bsp_collision_pointer, &collision_},
                 std::pair{bounds::half_literal, &half_},
                 std::pair{bounds::published_shape_pointer, &shape_},
             }) {
            if (base == address && width == 4u) return std::as_bytes(std::span{word, 1u});
        }
        if (address < fixture || std::uint64_t(address - fixture) + width > work_.size())
            throw std::out_of_range("BSP bounds fixture memory");
        return std::span{work_}.subspan(address - fixture, width);
    }

public:
    explicit Memory(const std::array<std::uint32_t, fixture_words> &input) {
        std::memcpy(work_.data(), input.data(), sizeof(input));
        std::fill_n(work_.data() + (shape - fixture), 48, std::byte{0xab});
        const auto vertices = fixture + 28u;
        std::memcpy(work_.data() + (collision - fixture) + 0x38u, input.data(), 4u);
        std::memcpy(work_.data() + (collision - fixture) + 0x3cu, &vertices, 4u);
    }

    void read(std::uint32_t address, std::span<std::byte> bytes) const override {
        std::ranges::copy(at(address, bytes.size()), bytes.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> bytes) override {
        if (address == bounds::published_shape_pointer && bytes.size() == 4u) {
            std::memcpy(&shape_, bytes.data(), bytes.size());
            return;
        }
        if (address < fixture) throw std::out_of_range("Unexpected BSP bounds global store");
        const auto destination = at(address, bytes.size());
        std::ranges::copy(bytes, work_.begin() + (destination.data() - work_.data()));
    }
};

struct ObservedWorldState : physics_world_runtime_detail::WorldState {
    using WorldState::WorldState;
    bool selected_observation_pcs = true;
};

template<class T>
void output(const T &value) {
    const auto bytes = std::as_bytes(std::span{&value, 1u});
    std::cout.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const std::string_view route = argv[2];
    if (route != "cursor" && route != "canonical" && route != "remap") return 2;
    const bool live_cursor = route != "canonical";
    leaves_remap::parse(std::string(route));
    std::ifstream stream(argv[1], std::ios::binary);
    if (!stream) return 2;
    for (std::array<std::uint32_t, fixture_words> input{};
         stream.read(reinterpret_cast<char *>(input.data()), sizeof(input));) {
        Memory memory(input);
        SourcePhysicsWorldRuntimeServices services{}, outer{};
        std::uint32_t cursor{};
        constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
        if (live_cursor) {
            services.instruction = [](std::uint32_t) {
                throw std::logic_error("Native BSP bounds should publish through the cursor");
            };
            services.instruction_cursor = {&cursor, nullptr, nullptr, service_sites, std::this_thread::get_id(),
                                           &services.instruction.target_type(), true, true};
        }
        leaves_remap::wrap(services, outer);
        unsigned store_count{};
        std::uint32_t first_store{}, last_store{};
        const SourcePhysicsContactRecordObserver stores = [&](const auto &event) {
            if (!store_count++) first_store = event.instruction;
            last_store = event.instruction;
        };
        ObservedWorldState state{memory, stores, services, SourcePhysicsContactImage::TitleUpdate15};
        state.selected_observation_pcs = route == "cursor";
        state.gp = {shape, 0x12345678u, 0x11223344u, 0x33445566u, stack_base - 4u,
                    0x44556677u, 0x55667788u, 0x66778899u};
        for (auto &reg : state.xmm) reg = _mm_setzero_ps();
        _mm_setcsr(0x1f80u);
        const auto offset = state.selected_observation_pcs ? 0u : bounds::owner.published_offset;
        if (!bounds::bridge(state) || store_count != 22u || first_store != 0x1f7009u - offset ||
            last_store != 0x1f7295u - offset || (live_cursor && cursor != 0x1f729eu)) return 3;
        std::array<std::byte, 48> shape_data{};
        memory.read(shape, shape_data);
        output(shape_data);
        output(state.gp);
        output(state.flags.bits() & arithmetic_flags);
        output(_mm_getcsr());
        std::uint32_t published{};
        memory.read(bounds::published_shape_pointer, std::as_writable_bytes(std::span{&published, 1u}));
        output(published);
        output(state.xmm);
    }
    return stream.eof() && stream.gcount() == 0 && std::cout ? 0 : 2;
}
