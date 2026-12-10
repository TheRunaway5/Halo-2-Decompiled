#include "halo2/native_campaign_ai_save_timer_tu15.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>

namespace {
using namespace halo2;
using Json = nlohmann::json;

void expect(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

std::vector<std::byte> decode(const std::string &hex) {
    std::vector<std::byte> values;
    for (std::size_t n = 0; n < hex.size(); n += 2)
        values.push_back(std::byte(std::stoul(hex.substr(n, 2), nullptr, 16)));
    return values;
}

std::string encode(std::span<const std::byte> values) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string encoded;
    for (const auto byte : values) {
        const auto value = std::to_integer<unsigned>(byte);
        encoded.push_back(digits[value >> 4u]);
        encoded.push_back(digits[value & 15u]);
    }
    return encoded;
}

constexpr std::uint32_t duration_address = 0x46a110u;
const std::set<std::uint32_t> store_sites{0x22cb90u, 0x22cb93u, 0x22cb9du, 0x22cc98u, 0x22cca0u};

struct Prefix {};

struct Memory final : SourcePhysicsContactMemory {
    std::map<std::uint32_t, std::vector<std::byte>> banks;
    Json reads = Json::array();
    Json writes = Json::array();
    std::uint32_t pc{};
    Json boundary;
    std::string phase;
    std::size_t ordinal{};

    std::span<std::byte> view(std::uint32_t address, std::size_t width) {
        auto row = banks.upper_bound(address);
        expect(row != banks.begin(), "Missing retained timer bank");
        --row;
        const auto offset = address - row->first;
        expect(std::uint64_t(offset) + width <= row->second.size(), "Timer bank extent differs");
        return std::span(row->second).subspan(offset, width);
    }

    void read(std::uint32_t address, std::span<std::byte> values) const override {
        auto &self = const_cast<Memory &>(*this);
        const auto source = self.view(address, values.size());
        if (!store_sites.contains(pc) && address != duration_address) {
            if (phase == "before_read" && reads.size() == ordinal) {
                self.boundary = {{"phase", phase}, {"instruction", pc}, {"address", address}, {"bytes", values.size()}};
                throw Prefix{};
            }
            self.reads.push_back({{"instruction", pc}, {"address", address}, {"bytes", values.size()},
                {"stores_before", writes.size()}, {"value", encode(source)}});
        }
        std::ranges::copy(source, values.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> values) override {
        if (phase == "before_write" && writes.size() == ordinal) {
            boundary = {{"phase", phase}, {"instruction", pc}, {"address", address}, {"bytes", values.size()}};
            throw Prefix{};
        }
        std::ranges::copy(values, view(address, values.size()).begin());
    }

    void observed(const SourcePhysicsContactRecordStore &store) {
        writes.push_back({{"instruction", store.instruction}, {"address", store.address},
            {"before", encode(store.before)}, {"written", encode(store.written)}});
        if (phase == "after_write" && writes.size() - 1 == ordinal) {
            boundary = {{"phase", phase}, {"instruction", pc}, {"address", store.address}};
            throw Prefix{};
        }
    }
};
} // namespace

int main(int argc, char **argv) try {
    expect(argc == 2, "Supply unchanged physical timer observations");
    std::ifstream input(argv[1]);
    const auto fixture = Json::parse(input);
    std::size_t comparisons = 0;
    for (const auto &row : fixture.at("cases")) {
        const auto name = row.at("name").get<std::string>();
        const auto require = [&](bool condition, std::string_view property) {
            expect(condition, name + " differs in " + std::string(property));
        };

        require(row.at("physical_verified") == true && row.at("live_x87_unchanged") == true, "physical authority");
        Memory memory;
        memory.banks.emplace(duration_address, decode(fixture.at("timer_seconds_bytes")));
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), decode(bank.at("before")));
        const auto fault = row.value("fault", Json::object());
        memory.phase = fault.value("phase", std::string{});
        memory.ordinal = fault.value("ordinal", std::size_t{});

        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp = row.at("gp");
        abi.eflags = row.at("eflags");
        for (unsigned lane = 0; lane < 8; ++lane)
            for (unsigned word = 0; word < 4; ++word)
                abi.xmm[lane][word] = 0x6b000000u + row.at("id").get<unsigned>() * 37u + lane * 4u + word;
        const auto &before_fp = row.at("before_fp");
        const SourcePhysicsFactoryFloatingPoint controls{before_fp[0], before_fp[2]};
        abi.floating_point = controls;
        abi.x87_status = before_fp[1];
        for (const auto &live : row.at("live_x87")) {
            auto &target = abi.x87.at(abi.x87_depth++);
            const auto value = decode(live);
            std::memcpy(&target, value.data(), value.size());
        }

        std::set<std::uint32_t> sites;
        SourcePhysicsWorldRuntimeServices services;
        services.instruction = [&](auto pc) { memory.pc = pc; sites.insert(pc); };
        const auto observe = [&](const auto &store) { memory.observed(store); };
        const bool parent = row.at("entry") == 0x22cb90u;
        bool finished = false;
        try {
            if (parent) {
                using Stage = NativeCampaignAiSaveSafetyStageTu15;
                const auto stage = native_campaign_ai_save_safety_timer_stage_tu15(memory, abi, controls, services, observe);
                finished = stage == Stage::timer_veto;
                if (!finished)
                    memory.boundary = {{"phase", "required_owner"}, {"instruction", 0x22cbaau}};
            } else {
                native_campaign_ai_save_timer_tu15(memory, abi, controls, services, observe);
                finished = true;
            }
        } catch (const Prefix &) {
        }

        require(finished == row.at("completed"), "return/continuation disposition");
        require(memory.boundary == row.at("boundary"), "boundary");
        require(abi.gp == row.at("boundary_gp").get<decltype(abi.gp)>(), "general purpose registers");
        // Only the parent TEST/XOR makes AF undefined at the modeled stop.
        // Early prefixes and the timer's completed ADD preserve/define it.
        const auto stop_pc = memory.boundary.is_null() ? 0u : memory.boundary.value("instruction", 0u);
        const bool undefined_af = parent && (finished || stop_pc == 0x22cbaau ||
            stop_pc == 0x22cc65u || stop_pc == 0x22cc66u);
        const auto flags_mask = undefined_af ? ~0x10u : ~0u;
        require((abi.eflags & flags_mask) == (row.at("returned_eflags").get<unsigned>() & flags_mask), "defined flags");
        require(abi.xmm == row.at("returned_xmm").get<decltype(abi.xmm)>(), "SSE register file");
        const auto &after_fp = row.at("after_fp");
        require(abi.floating_point->x87_control_word == after_fp[0] && abi.x87_status == after_fp[1] &&
            abi.floating_point->mxcsr == after_fp[2], "x87/MXCSR state");
        const auto pending = row.at("pending_x87_temporaries").get<unsigned>();
        require(abi.x87_depth == row.at("live_x87").size() + pending, "x87 live count");
        for (std::size_t i = 0; i < row.at("live_x87").size(); ++i)
            require(encode(std::as_bytes(std::span(&abi.x87[i + pending], 1)).first(10)) ==
                row.at("live_x87")[i].get_ref<const std::string &>(), "retained x87 value");
        require(memory.reads == row.at("reads"), "ordered reads");
        require(memory.writes == row.at("writes"), "ordered stores");
        require(sites == row.at("executed_sites").get<decltype(sites)>(), "instruction coverage");
        for (const auto &bank : row.at("banks"))
            require(encode(memory.banks.at(bank.at("address"))) == bank.at("after").get_ref<const std::string &>(),
                "retained bank bytes");
        ++comparisons;
    }
    std::cout << comparisons << " native timer/parent comparisons passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
