#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_crt_random_frame.hpp"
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

template<bool Literal, SourcePhysicsContactImage Image>
Json run(const Json& row) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_tu15_crt_thread;
    constexpr auto pc = Address::crt;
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
    const auto feedback = row.value("feedback", Json::object());
    Json instructions = Json::array(), writes = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    WorldState* current{};
    services.instruction = [&](std::uint32_t instruction) {
        if (instruction == stop) throw Interrupted{};
        if (instruction == feedback.value("instruction", 0u))
            current->gp.at(feedback.at("register").get<unsigned>()) = feedback.at("value");
        instructions.push_back(instruction);
    };
    const SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
        writes.push_back({{"instruction", store.instruction}, {"address", store.address},
                          {"before", encode(store.before)}, {"written", encode(store.written)}});
    };
    const physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{memory, observe, services, Image};
    current = &state;
    state.load(abi);
    const auto no_allocation = [](auto&) { throw std::runtime_error("CRT allocator entered on an initialized fixture"); };
    const auto no_service = [](auto&, auto, auto) { throw std::runtime_error("Unexpected CRT context service"); };
    unsigned thread_entries = 0;
    bool stopped = false;
    try {
        native_crt_random_frame::run<Literal, Image>(state, [&](auto& thread) {
            ++thread_entries;
            thread_context<Literal, Image>(thread, no_allocation, thread_token<Literal, Image, WorldState>, no_service);
        });
    } catch (const Interrupted&) { stopped = true; }
    if (stopped == (stop == row.at("return_address")) || thread_entries != unsigned(stop != pc(0x32c075u)))
        throw std::runtime_error("Wrong random or thread-context boundary");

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
    return {{"gp", returned.gp}, {"eflags", returned.eflags}, {"fs_base", returned.fs_base},
            {"mxcsr", returned.floating_point->mxcsr}, {"x87_control_word", returned.floating_point->x87_control_word},
            {"x87_status", returned.x87_status}, {"x87_values", live}, {"xmm", xmm},
            {"instructions", instructions}, {"writes", writes}, {"final_banks", banks}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) throw std::runtime_error("Supply image and random frame fixture");
    std::ifstream input(argv[2]);
    const auto rows = Json::parse(input);
    const std::string_view image = argv[1];
    Json result = Json::array();
    for (const auto& row : rows) {
        if (image == "mappack11")
            result.push_back({run<false, SourcePhysicsContactImage::MapPack11>(row),
                              run<true, SourcePhysicsContactImage::MapPack11>(row)});
        else if (image == "tu15")
            result.push_back({run<false, SourcePhysicsContactImage::TitleUpdate15>(row),
                              run<true, SourcePhysicsContactImage::TitleUpdate15>(row)});
        else throw std::runtime_error("Unknown CRT image");
    }
    std::cout << result.dump() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
