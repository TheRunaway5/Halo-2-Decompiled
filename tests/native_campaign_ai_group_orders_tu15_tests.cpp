#include "halo2/native_campaign_ai_group_orders_tu15.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string_view>

namespace {
using namespace halo2;
using Json = nlohmann::json;
constexpr std::uint32_t bank = 0x2000000u, size = 0x10000u, stack = 0x203f000u;

void check(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

std::uint32_t decode(std::span<const std::byte> bytes) {
    std::uint32_t word{};
    for (unsigned i = 0; i < bytes.size(); ++i)
        word |= std::to_integer<std::uint32_t>(bytes[i]) << (8u * i);
    return word;
}

class Memory final : public SourcePhysicsContactMemory {
public:
    std::vector<std::byte> retained = std::vector<std::byte>(size);
    std::map<std::uint32_t, std::byte> outside;
    mutable Json events = Json::array();

    static bool source(std::uint32_t address) {
        return (address >= bank && address < bank + size) || address < bank;
    }

    void seed(std::uint32_t address, unsigned width, std::uint32_t value) {
        for (unsigned i = 0; i < width; ++i) {
            const auto p = address + i;
            if (p >= bank && p < bank + size) retained[p - bank] = std::byte(value >> (i * 8u));
            else outside[p] = std::byte(value >> (i * 8u));
        }
    }

    void read(std::uint32_t address, std::span<std::byte> bytes) const override {
        for (unsigned i = 0; i < bytes.size(); ++i) {
            const auto p = address + i;
            if (p >= bank && p < bank + size) bytes[i] = retained[p - bank];
            else bytes[i] = outside.at(p);
        }
        if (source(address)) events.push_back(Json::array({"r", address, bytes.size(), decode(bytes)}));
    }

    void write(std::uint32_t address, std::span<const std::byte> bytes) override {
        const auto value = decode(bytes);
        seed(address, unsigned(bytes.size()), value);
        if (source(address)) events.push_back(Json::array({"w", address, bytes.size(), value}));
    }

    std::uint32_t word(std::uint32_t address) const {
        std::array<std::byte,4> bytes{};
        read(address, bytes);
        return decode(bytes);
    }
};

struct OriginalChildReached {};

Memory saved(const Json &row) {
    Memory memory;
    for (const auto &seed : row.at("writes")) memory.seed(seed[0], seed[1], seed[2]);
    return memory;
}

void replay(const Json &row, bool observing_stores) {
    auto memory = saved(row);
    auto expected = saved(row);
    for (const auto &store : row.at("stores")) expected.seed(store[1], store[2], store[4]);
    const std::string name = row.at("name");
    const auto &child = row.at("child");
    const auto reference = row.at("reference").get<std::uint32_t>();
    const auto order = row.at("order").get<std::int16_t>();
    Json stores = Json::array();
    SourcePhysicsContactRecordObserver observer;
    if (observing_stores) observer = [&](const auto &store) {
        if (Memory::source(store.address)) stores.push_back(Json::array({store.instruction,
            store.address, store.written.size(), decode(store.before), decode(store.written)}));
    };

    const NativeCampaignAiGroupOrderServicesTu15 services{
        [&](std::uint32_t squad, std::int16_t selected, std::uint8_t force) {
            check(!child.is_null() && child.at("entry") == 0x20b150u &&
                child.at("squad") == squad && child.at("order") == selected && child.at("force") == force,
                name + ": squad transition differs from the original frame");
            throw OriginalChildReached{};
        },
        [&](const NativeCampaignAiOrderScriptTu15 &call) {
            check(!child.is_null() && child.at("entry") == 0x211690u &&
                child.at("expression") == call.expression && child.at("script_rows") == call.script_rows &&
                child.at("script_index_times_five") == call.script_index_times_five,
                name + ": group HS expression differs from the original frame");
            throw OriginalChildReached{};
        }
    };
    bool reached_child = false;
    try {
        switch (row.at("entry").get<std::uint32_t>()) {
        case 0x27f9c0u:
            native_campaign_ai_set_orders_tu15(memory, reference, order, services, observer);
            break;
        case 0x20b3e0u:
            native_campaign_ai_group_order_tu15(memory, reference, order, row.at("force"), services, observer);
            break;
        case 0x29b450u: {
            SourcePhysicsWorldRuntimeAbi abi{};
            abi.gp[0] = std::uint16_t(order);
            abi.gp[4] = stack;
            memory.seed(stack, 4, 0x20b28au);
            if (!child.is_null()) memory.seed(stack + 4u, 4, reference);
            for (unsigned i = 1; i <= 3; ++i) memory.seed(stack - i * 4u, 4, 0xfeedfaceu);
            const auto scheduler = [&](const auto &owner, const auto &call, auto &frame, const auto &) {
                check(!child.is_null() && &owner == &memory && !call.tail && call.instruction == 0x29b489u &&
                    call.target == child.at("entry") && frame.gp[4] == stack - 12u &&
                    memory.word(frame.gp[4]) == child.at("continuation") &&
                    memory.word(frame.gp[4] + 4u) == child.at("expression") &&
                    memory.word(frame.gp[4] + 8u) == child.at("flag") &&
                    frame.gp[0] == child.at("script_index_times_five") && frame.gp[1] == child.at("script_rows") &&
                    frame.gp[2] == child.at("expression"), name + ": squad HS frame differs");
                throw OriginalChildReached{};
            };
            native_campaign_ai_squad_order_script_call_tu15(memory, abi, scheduler, observer);
            check(abi.gp[4] == stack + 8u, name + ": squad order script retired the wrong caller frame");
            break;
        }
        default: throw std::runtime_error("Unknown original order entry");
        }
    } catch (const OriginalChildReached &) {
        reached_child = true;
    }
    check(reached_child == !child.is_null(), name + ": a required call boundary differs");
    if (observing_stores) check(stores == row.at("stores"), name + ": observed store sites differ: " + stores.dump());
    else check(memory.events == row.at("events"), name + ": ordered source events differ: " + memory.events.dump());
    check(memory.retained == expected.retained, name + ": unexpected retained group or squad bytes");
    for (const auto &[address, value] : expected.outside)
        check(memory.outside.at(address) == value, name + ": unexpected source global or script context");
}

void missing_child(const Json &row) {
    auto memory = saved(row);
    bool refused = false;
    try {
        native_campaign_ai_set_orders_tu15(memory, row.at("reference"), row.at("order"), {});
    } catch (const std::runtime_error &error) {
        const auto &child = row.at("child");
        refused = child.at("entry") == 0x20b150u ?
            std::string_view(error.what()).ends_with("20B150") : std::string_view(error.what()).ends_with("211690");
    }
    check(refused && memory.events == row.at("events"), "Absent child concealed or reordered the original work");
}

void inspect_sibling_after_return(const Json &row) {
    auto memory = saved(row);
    constexpr auto johnson = bank + 0x3000u;
    constexpr auto next = johnson + 3u * 0x98u;
    memory.seed(next + 2u, 1, 4u);
    memory.seed(next + 0x2au, 2, 0xffffu);
    memory.seed(next + 0x74u, 2, 0xffffu);
    std::vector<std::uint32_t> visits;
    const NativeCampaignAiGroupOrderServicesTu15 services{
        [&](std::uint32_t squad, std::int16_t, std::uint8_t force) {
            check(!force, "Group propagated force into a squad");
            visits.push_back(squad);
            if (squad == 0u) memory.seed(johnson + 0x74u, 2, 3u);
        }, {}};
    native_campaign_ai_set_orders_tu15(memory, row.at("reference"), row.at("order"), services);
    check(visits == std::vector<std::uint32_t>{0u, 3u}, "Group cached a squad link across mutation by its owner");
}
}

int main(int argc, char **argv) {
    try {
        check(argc == 2, "Supply the original group-order fixture");
        Json fixture;
        std::ifstream(argv[1]) >> fixture;
        check(fixture.at("original_xbe_sha256") == "21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd" &&
            fixture.at("cairo_map_sha256") == "5f79832ce3ae8035e547c5c673008802a4971fbf60551755fcc0553482843ae0",
            "Group-order fixture lost its original executable or map identity");
        check(fixture.at("instruction_patches").empty() && fixture.at("supplied_dependency_returns").empty() &&
            fixture.at("original_backend") == "physical-i386-retained-bank-and-unicorn-source-accesses",
            "Group-order fixture lost its original CPU authority");
        unsigned native_boundaries = 0;
        for (const auto &row : fixture.at("cases")) {
            replay(row, false);
            replay(row, true);
            if (row.at("name") == "cairo-johnson-squad") inspect_sibling_after_return(row);
            if (!row.at("child").is_null() && row.at("entry") != 0x29b450u) {
                missing_child(row);
                ++native_boundaries;
            }
        }
        check(native_boundaries == 3, "Group and direct squad/HS call edges lost coverage");
        std::cout << "Matched " << fixture.at("cases").size() << " original group-order cases, ordered stores, and actual child frames\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
