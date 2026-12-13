#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_vehicle_component_shapes.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
using Word = std::uint32_t;

struct Stop {};

std::vector<std::byte> decode(const std::string &text) {
    std::vector<std::byte> bytes;
    for (std::size_t offset = 0; offset < text.size(); offset += 2)
        bytes.push_back(std::byte(std::stoul(text.substr(offset, 2), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string output;
    for (const auto byte : bytes) {
        const auto bits = std::to_integer<unsigned>(byte);
        output += digits[bits >> 4];
        output += digits[bits & 15];
    }
    return output;
}

SourcePhysicsWorldRuntimeAbi read_abi(const Json &input, Word fs_base) {
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = input.at("gp");
    abi.eflags = input.at("eflags");
    abi.fs_base = fs_base;
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{input.at("x87_control_word"), input.at("mxcsr")};
    abi.x87_status = input.at("x87_status");
    abi.x87_depth = unsigned(input.at("x87_values").size());
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(input.at("x87_values")[lane]);
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < abi.xmm.size(); ++lane) {
        auto bytes = decode(input.at("xmm")[lane]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[lane].data(), bytes.data(), bytes.size());
    }
    return abi;
}

Json write_abi(const SourcePhysicsWorldRuntimeAbi &abi) {
    Json x87 = Json::array(), xmm = Json::array();
    unsigned tag = 0xffffu;
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        x87.push_back(encode(std::as_bytes(std::span(&abi.x87[lane], 1)).first(10)));
        const unsigned physical = ((abi.x87_status >> 11) + lane) & 7u;
        tag &= ~(3u << (physical * 2));
    }
    for (const auto &lane : abi.xmm) {
        std::array<std::byte, 16> bytes{};
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    return {{"gp", abi.gp}, {"eflags", abi.eflags}, {"mxcsr", abi.floating_point->mxcsr},
            {"x87_control_word", abi.floating_point->x87_control_word}, {"x87_status", abi.x87_status},
            {"x87_tag", tag}, {"x87_values", x87}, {"xmm", xmm}};
}

template<bool Literal>
Json run(const Json &request) {
    const auto &initial = request.at("entry_abi");
    const Word fs = initial.at("fs_base");
    const auto abi = read_abi(initial, fs);
    Memory memory;
    for (const auto &bank : request.at("initial_banks")) {
        Word address = bank.at("address");
        for (const auto byte : decode(bank.at("hex"))) memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    Json instructions = Json::array(), writes = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word site) { instructions.push_back(site); };
    const SourcePhysicsContactRecordObserver stores = [&](const auto &event) {
        writes.push_back({{"instruction", event.instruction}, {"address", event.address},
                          {"before", encode(event.before)}, {"written", encode(event.written)}});
    };
    const auto &children = request.at("children");
    std::size_t child_index = 0;
    const auto child_route = [&](WorldState &state, Word target, Word site) {
        const auto &child = children.at(child_index++);
        if (target != child.at("target") || site != child.at("site"))
            throw std::runtime_error("Vehicle refresh entered a different child");
        const auto expected = read_abi(child.at("entry"), fs);
        auto actual = state.save();
        // AF is undefined after a logical instruction.
        actual.eflags = (actual.eflags & ~0x10u) | (expected.eflags & 0x10u);
        if (!same_abi(actual, expected) || actual.floating_point->mxcsr != expected.floating_point->mxcsr) {
            const auto got = write_abi(actual), wanted = write_abi(expected);
            for (const auto &[field, value] : got.items())
                if (value != wanted.at(field))
                    throw std::runtime_error("Vehicle refresh child ABI differs at " + std::to_string(site) +
                        " in " + field + " (got " + value.dump() + ", expected " + wanted.at(field).dump() + ")");
        }
        if (!child.contains("exit")) throw Stop{};
        for (const auto &store : child.at("writes")) {
            const Word address = store.at("address");
            const auto bytes = decode(store.at("written"));
            std::vector<std::byte> before(bytes.size());
            memory.read(address, before);
            if (before != decode(store.at("before")))
                throw std::runtime_error("Vehicle refresh child memory differs at " + std::to_string(address));
            memory.write(address, bytes);
        }
        state.load(read_abi(child.at("exit"), fs));
        if (child.contains("property_array")) {
            const auto &array = child.at("property_array");
            memory.write(array.at("address").get<Word>(), decode(array.at("hex")));
        }
    };
    physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{memory, stores, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    bool stopped = false;
    try {
        native_tu15_vehicle_component_shapes::run<Literal>(state, child_route);
    } catch (const Stop &) {
        stopped = true;
    }
    if (stopped != (request.at("exit_entry") != request.at("return_address")) || child_index != children.size())
        throw std::runtime_error("Vehicle refresh reached a different disposition");
    Json output = write_abi(state.save()), banks = Json::array();
    for (const auto &bank : request.at("initial_banks")) {
        const Word address = bank.at("address");
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string &>().size() / 2u);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    output["instructions"] = instructions;
    output["writes"] = writes;
    output["final_banks"] = banks;
    return output;
}
}

int main(int argc, char **argv) try {
    if (argc != 2) throw std::runtime_error("Supply the vehicle component cases JSON");
    std::ifstream input(argv[1]);
    Json results = Json::array();
    for (const auto &request : Json::parse(input)) {
        try {
            results.push_back({run<false>(request), run<true>(request)});
        } catch (const std::exception &error) {
            throw std::runtime_error("Case " + request.at("id").dump() + ": " + error.what());
        }
    }
    std::cout << results.dump() << '\n';
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
