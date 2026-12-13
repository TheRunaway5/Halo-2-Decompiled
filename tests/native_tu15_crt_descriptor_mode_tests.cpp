#include "native_tu15_frame_misc_harness.hpp"
#include "halo2/detail/native_crt_allocation.hpp"
#include "halo2/detail/native_world_heap_allocation.hpp"
#include "physics/runtime/native_tu15_crt_character_conversion.hpp"
#include "physics/runtime/native_tu15_crt_descriptor_mode.hpp"
#include "physics/runtime/native_tu15_crt_stream_buffer.hpp"
#include "physics/runtime/native_tu15_crt_thread.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;

std::vector<std::byte> decode(const std::string& text) {
    std::vector<std::byte> bytes;
    for (std::size_t index = 0; index < text.size(); index += 2)
        bytes.push_back(std::byte(std::stoul(text.substr(index, 2), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    for (const auto raw : bytes) {
        const auto value = std::to_integer<unsigned>(raw);
        result.push_back(digits[value >> 4u]);
        result.push_back(digits[value & 15u]);
    }
    return result;
}

struct Interrupted {};

enum class Mode { descriptor, character, stream_buffer };

template<SourcePhysicsContactImage Image>
void allocate_test_heap(WorldState& state) {
    namespace crt = native_crt_allocation;
    namespace startup = native_process_startup;
    namespace heap = native_world_heap_allocation;
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto crt_offset = Address::legacy ? 0u : crt::crt_observation_offset;
    constexpr auto heap_offset = Address::legacy ? 0u : heap::title_update_observation_offset;
    constexpr auto resolve = [](std::uint32_t canonical) {
        switch (canonical) {
        case 0x4883f8u: return Address::data(0x48d6f8u, canonical);
        case 0x4881fcu: return Address::data(0x48d4fcu, canonical);
        case 0x56b800u: return Address::data(0x573720u, canonical);
        case 0x566f08u: return Address::data(0x56ee28u, canonical);
        case 0x326b74u: case 0x326bafu: case 0x326bc8u:
            return canonical + crt_offset;
        case 0x4181a0u: return Address::data(0x41bc40u, canonical);
        default: return canonical + (canonical >= 0x329353u ? crt_offset : heap_offset);
        }
    };
    const auto dispatch_heap = [](WorldState& child, std::uint32_t target, std::uint32_t) {
        constexpr auto selected = decltype(resolve){};
        if (target == selected(0x326b74u))
            startup::enter_exception_frame<crt_offset>(child, selected);
        else if (target == selected(0x326bafu))
            startup::leave_exception_frame<crt_offset>(child);
        else if (target == selected(0x2db3c6u))
            heap::leave_allocation_lock<heap_offset>(child, selected,
                [](auto&, auto, auto) { throw std::runtime_error("Unexpected heap unlock service"); });
        else
            throw std::runtime_error("Unexpected heap service or segment growth");
    };
    const auto try_allocate = [&](WorldState& child) {
        crt::attempt<crt_offset>(child, resolve,
            [&](auto& current) { crt::process_heap<heap_offset>(current, resolve); },
            [&](auto& current) { heap::allocate<heap_offset>(current, resolve, dispatch_heap); });
    };
    const auto retry = [&](WorldState& child) {
        crt::retry<crt_offset>(child, resolve(0x4881fcu), resolve(0x3293c7u),
            [](auto&, auto, auto) { throw std::runtime_error("Unexpected CRT retry callback"); });
    };
    crt::allocate<crt_offset>(state, resolve, [&](auto& child) {
        crt::allocate_with_retry<crt_offset>(child, resolve, try_allocate, retry);
    });
}

template<bool Literal, SourcePhysicsContactImage Image>
Json run(const Json& row, Mode mode) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_tu15_crt_thread;
    constexpr auto pc = Address::crt;
    constexpr std::uint32_t return_sentinel = 0x63000000u;
    frame_misc_harness::Memory memory;
    for (const auto& bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<std::uint32_t>();
        for (const auto byte : decode(bank.at("hex")))
            memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    const auto& initial = row.at("entry_abi");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{
        initial.at("x87_control_word").get<std::uint16_t>(), initial.at("mxcsr").get<std::uint32_t>()};
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = initial.at("x87_values").size();
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane]);
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned index = 0; index < abi.xmm.size(); ++index) {
        auto bytes = decode(initial.at("xmm")[index]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[index].data(), bytes.data(), bytes.size());
    }
    const auto stop = row.at("exit_entry").get<std::uint32_t>();
    Json instructions = Json::array(), writes = Json::array(), children = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](std::uint32_t instruction) {
        if (instruction == stop) throw Interrupted{};
        instructions.push_back(instruction);
    };
    const SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
        writes.push_back({{"instruction", store.instruction}, {"address", store.address},
                          {"before", encode(store.before)}, {"written", encode(store.written)}});
    };
    const physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{memory, observe, services, Image};
    state.load(abi);
    const auto route = [&](auto& owner, std::uint32_t target, std::uint32_t call) {
        const auto expected_target = pc(mode == Mode::stream_buffer ? 0x32cf16u : 0x32f1e5u);
        const auto expected_call = pc(mode == Mode::stream_buffer ? 0x3305efu :
            mode == Mode::character ? 0x3305cfu : 0x333e03u);
        if (target != expected_target || call != expected_call)
            throw std::runtime_error("Unexpected CRT call");
        children.push_back(target);
        if (mode == Mode::stream_buffer) {
            if (physics_step_detail::r(owner.memory, owner.gp[4] + 4u) != 0x1000u)
                throw std::runtime_error("Unexpected stream buffer extent");
            allocate_test_heap<Image>(owner);
            return;
        }
        errno_address<Literal, Image>(owner, [](auto& local) {
            thread_context<Literal, Image>(local,
                [](auto&) { throw std::runtime_error("Fixture context must already be initialized"); },
                thread_token<Literal, Image, WorldState>,
                [](auto&, auto, auto) { throw std::runtime_error("Unexpected context service"); });
        });
    };
    bool stopped = false;
    try {
        if (mode == Mode::character)
            native_tu15_crt_character_conversion::to_byte<Literal, Image>(state, route);
        else if (mode == Mode::stream_buffer)
            native_tu15_crt_stdio::allocate_stream_buffer<Literal, Image>(state, route);
        else
            native_tu15_crt_descriptor::set_descriptor_mode<Literal, Image>(state, route);
    } catch (const Interrupted&) { stopped = true; }
    if (stopped == (stop == return_sentinel))
        throw std::runtime_error("Wrong CRT observation boundary");

    const auto returned = state.save();
    Json live = Json::array(), xmm = Json::array(), banks = Json::array();
    for (unsigned lane = 0; lane < returned.x87_depth; ++lane) {
        const auto data = reinterpret_cast<const std::byte*>(&returned.x87[lane]);
        live.push_back(encode(std::span(data, 10)));
    }
    for (const auto& lane : returned.xmm) {
        std::array<std::byte, 16> data{};
        std::memcpy(data.data(), lane.data(), data.size());
        std::reverse(data.begin(), data.end());
        xmm.push_back(encode(data));
    }
    for (const auto& bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<std::uint32_t>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string&>().size() / 2);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    return {{"gp", returned.gp}, {"eflags", returned.eflags}, {"fs_base",returned.fs_base},
            {"mxcsr", returned.floating_point->mxcsr}, {"x87_control_word", returned.floating_point->x87_control_word},
            {"x87_status", returned.x87_status}, {"x87_values", live}, {"xmm", xmm},
            {"instructions", instructions}, {"writes", writes}, {"final_banks", banks}, {"children", children}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 4) throw std::runtime_error("Supply image, CRT mode and fixture");
    std::ifstream input(argv[2]);
    const auto rows = Json::parse(input);
    const auto name = std::string_view(argv[3]);
    if (name != "character" && name != "descriptor" && name != "stream-buffer")
        throw std::runtime_error("Unknown CRT routine");
    const auto mode = name == "character" ? Mode::character :
        name == "stream-buffer" ? Mode::stream_buffer : Mode::descriptor;
    Json result = Json::array();
    for (const auto& row : rows) {
        if (std::string_view(argv[1]) == "mappack11")
            result.push_back({run<false, SourcePhysicsContactImage::MapPack11>(row, mode),
                              run<true, SourcePhysicsContactImage::MapPack11>(row, mode)});
        else if (std::string_view(argv[1]) == "tu15")
            result.push_back({run<false, SourcePhysicsContactImage::TitleUpdate15>(row, mode),
                              run<true, SourcePhysicsContactImage::TitleUpdate15>(row, mode)});
        else throw std::runtime_error("Unknown CRT image");
    }
    std::cout << result.dump() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
