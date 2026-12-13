#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_crt_time_frame.hpp"
#include "physics/runtime/native_tu15_crt_divide.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
using Word = std::uint32_t;

struct Interrupted {};

std::vector<std::byte> decode(const std::string& hex) {
    std::vector<std::byte> bytes;
    for (std::size_t offset = 0; offset < hex.size(); offset += 2)
        bytes.push_back(std::byte(std::stoul(hex.substr(offset, 2), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string hex;
    for (const auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        hex += digits[value >> 4u];
        hex += digits[value & 15u];
    }
    return hex;
}

template<bool Literal, SourcePhysicsContactImage Image>
Json run(const Json& row) {
    using Import = native_crt_time_frame::ClockImport<Image>;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Memory memory;
    for (const auto& bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<Word>();
        for (const auto byte : decode(bank.at("hex"))) memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    const auto& initial = row.at("entry_abi");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{initial.at("x87_control_word"), initial.at("mxcsr")};
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = initial.at("x87_values").size();
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane]);
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < abi.xmm.size(); ++lane) {
        auto bytes = decode(initial.at("xmm")[lane]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[lane].data(), bytes.data(), bytes.size());
    }

    const auto target = row.at("target").get<Word>();
    const auto stop = row.at("exit_entry").get<Word>();
    const auto mutation = row.value("mutation", Json::object());
    Json instructions = Json::array(), writes = Json::array(), imported = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    WorldState* current{};
    services.instruction = [&](Word site) {
        if (site == stop) throw Interrupted{};
        instructions.push_back(site);
        if (site != mutation.value("site", 0u)) return;
        for (const auto& change : mutation.at("gp")) current->gp.at(change.at(0)) = change.at(1);
        for (const auto& change : mutation.at("words")) memory.put(change.at(0), change.at(1));
    };
    const SourcePhysicsContactRecordObserver observer = [&](const auto& store) {
        writes.push_back({{"instruction", store.instruction}, {"address", store.address},
                          {"before", encode(store.before)}, {"written", encode(store.written)}});
    };
    const physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{memory, observer, services, Image};
    current = &state;
    state.load(abi);
    const auto reply = [&](WorldState& child, Word actual_target, Word site, bool tail) {
        const auto sp = child.gp[4];
        const auto output = memory.get(sp + 4u);
        const auto resume = memory.get(sp);
        imported.push_back({{"site", site}, {"target", actual_target}, {"tail", tail},
                            {"gp", child.gp}, {"eflags", child.save().eflags}, {"resume", resume}, {"output", output}});
        if (site != Import::instruction || actual_target != target || !tail || resume != pc(0x32bbbcu) ||
            output != child.gp[5] - 8u)
            throw std::runtime_error("Wrong CRT timestamp import frame");
        if (stop == target) throw Interrupted{};
        const auto ticks = row.at("ticks").get<std::uint64_t>();
        memory.put(output, Word(ticks));
        memory.put(output + 4u, Word(ticks >> 32u));
        child.gp[4] += 8u;
    };
    const auto clock = [&](WorldState& child) { native_crt_time_frame::tail<Literal, Image>(child, reply); };
    bool interrupted = false;
    try {
        native_crt_time_frame::run<Literal, Image>(state, clock,
            native_tu15_crt_integer::quotient_unsigned_64<Literal, Image, WorldState>);
    } catch (const Interrupted&) { interrupted = true; }
    if (interrupted == (stop == row.at("return_address"))) throw std::runtime_error("Wrong timestamp boundary");

    const auto returned = state.save();
    Json live = Json::array(), xmm = Json::array(), banks = Json::array();
    for (unsigned lane = 0; lane < returned.x87_depth; ++lane) {
        const auto* bytes = reinterpret_cast<const std::byte*>(&returned.x87[lane]);
        live.push_back(encode(std::span(bytes, 10)));
    }
    for (const auto& lane : returned.xmm) {
        std::array<std::byte, 16> bytes{};
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    for (const auto& bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<Word>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string&>().size() / 2);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    return {{"gp", returned.gp}, {"eflags", returned.eflags}, {"mxcsr", returned.floating_point->mxcsr},
            {"x87_control_word", returned.floating_point->x87_control_word}, {"x87_status", returned.x87_status},
            {"x87_values", live}, {"xmm", xmm}, {"instructions", instructions}, {"writes", writes},
            {"final_banks", banks}, {"imports", imported}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) throw std::runtime_error("Supply the timestamp image and fixture");
    std::ifstream input(argv[2]);
    const auto rows = Json::parse(input);
    const std::string_view image = argv[1];
    Json result = Json::array();
    for (const auto& row : rows) {
        if (image == "tu15")
            result.push_back({run<false, SourcePhysicsContactImage::TitleUpdate15>(row),
                              run<true, SourcePhysicsContactImage::TitleUpdate15>(row)});
        else if (image == "mappack11")
            result.push_back({run<false, SourcePhysicsContactImage::MapPack11>(row),
                              run<true, SourcePhysicsContactImage::MapPack11>(row)});
        else throw std::runtime_error("Unknown timestamp image");
    }
    std::cout << result.dump() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
