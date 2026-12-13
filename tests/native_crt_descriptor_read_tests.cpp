#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_crt_descriptor_read.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
using Word = std::uint32_t;

std::string hex(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    for (auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        result += digits[value >> 4];
        result += digits[value & 15u];
    }
    return result;
}

struct Interrupted {};

template<bool Literal, SourcePhysicsContactImage Image>
Json execute(const Json& row) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_tu15_crt_descriptor;
    frame_misc_harness::Memory memory;
    for (const auto& bank : row.at("banks")) {
        auto address = bank.at("address").get<Word>();
        for (auto value : bank.at("bytes"))
            memory.put(address++, value.get<unsigned>(), 1);
    }
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp = row.at("gp");
    abi.eflags = row.at("flags");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x37f, 0x1f80};
    const auto stop = row.at("stop").get<Word>();
    const auto feedback_pc = row.value("feedback_pc", 0u);
    Json instructions = Json::array(), writes = Json::array(), calls = Json::array();
    SourcePhysicsContactRuntimeServices services;
    const physics_step_detail::FpScope scope{*abi.floating_point};
    const SourcePhysicsContactRecordObserver observer = [&](const auto& event) {
        writes.push_back(Json::array({event.instruction, event.address, hex(event.before), hex(event.written)}));
    };
    WorldState observed{memory, observer, services, Image};
    services.instruction = [&](Word pc) {
        if (pc == stop) throw Interrupted{};
        instructions.push_back(pc);
        if (pc == feedback_pc) observed.gp[7] = row.at("feedback_edi");
    };
    observed.load(abi);
    unsigned next = 0;
    std::function<void(WorldState&, Word, Word)> route;
    route = [&](WorldState& current, Word target, Word site) {
        if (target == Address::xapi(0x2dc131u)) {
            read_file_handle<Literal, Image>(current, route);
            return;
        }
        const auto& reply = row.at("services").at(next++);
        if (target != reply.at("target").get<Word>())
            throw std::runtime_error("Descriptor read selected an unexpected external service");
        calls.push_back(Json::array({site, target, current.gp, current.save().eflags}));
        for (const auto& write : reply.at("writes")) {
            const auto address = write.at(0).get<Word>();
            const auto size = write.at(1).get<unsigned>();
            const auto value = write.at(2).get<Word>();
            memory.put(address, value, size);
        }
        current.gp[0] = reply.at("eax");
        current.gp[4] += 4u + 4u * reply.at("ret_words").get<unsigned>();
    };
    try {
        if (row.at("descriptor").get<bool>())
            read_unlocked_descriptor<Literal, Image>(observed, route);
        else read_file_handle<Literal, Image>(observed, route);
    } catch (const Interrupted&) {
        if (!stop) throw;
    }
    const auto result = observed.save();
    Json banks = Json::array();
    for (const auto& bank : row.at("banks")) {
        std::vector<std::byte> bytes(bank.at("bytes").size());
        memory.read(bank.at("address").get<Word>(), bytes);
        banks.push_back(hex(bytes));
    }
    return {{"gp", result.gp}, {"flags", result.eflags}, {"instructions", instructions},
            {"stores", writes}, {"calls", calls}, {"banks", banks}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) throw std::runtime_error("Supply image and descriptor-read fixture");
    std::ifstream in(argv[2]);
    const auto fixtures = Json::parse(in);
    Json results = Json::array();
    for (const auto& row : fixtures) {
        if (std::string_view(argv[1]) == "mappack11")
            results.push_back({execute<false, SourcePhysicsContactImage::MapPack11>(row),
                               execute<true, SourcePhysicsContactImage::MapPack11>(row)});
        else if (std::string_view(argv[1]) == "tu15")
            results.push_back({execute<false, SourcePhysicsContactImage::TitleUpdate15>(row),
                               execute<true, SourcePhysicsContactImage::TitleUpdate15>(row)});
        else throw std::runtime_error("Unknown descriptor-read image");
    }
    std::cout << results.dump() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
