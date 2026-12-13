#include "halo2/cache.hpp"
#include "halo2/physics_live_world_tu15.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json = nlohmann::json;

constexpr std::uint32_t ready = 0x56e225u;
constexpr std::uint32_t table = 0x56e258u;
constexpr std::uint32_t checksum = 0x4f295cu;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

std::vector<std::byte> decode(std::string_view hex) {
    check(hex.size() % 2u == 0u, "Invalid original capture length");
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < hex.size(); i += 2u) {
        unsigned value{};
        const auto end = hex.data() + i + 2u;
        const auto [last, error] = std::from_chars(hex.data() + i, end, value, 16);
        check(last == end && error == std::errc{}, "Invalid byte in original capture");
        bytes.push_back(std::byte(value));
    }
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    static constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    for (const auto byte : bytes) {
        const auto n = std::to_integer<unsigned>(byte);
        result.push_back(digits[n >> 4u]);
        result.push_back(digits[n & 15u]);
    }
    return result;
}

std::uint32_t word(std::span<const std::byte> bytes) {
    return Bytes(bytes).u32(0);
}

struct Stop {};

struct Trace {
    Json stores = Json::array(), cursors = Json::array();
    unsigned child_words = 0;
    bool active = true;
};

Json compare(PhysicsLiveWorldTu15& world, const Json& input, const Json& expected) {
    auto& memory = world.memory();
    auto abi = world.prepare_source_call({});
    const auto& initial = input.at("entry_abi");
    const auto old_sp = initial.at("gp").at(4).get<std::uint32_t>();
    const auto sp = abi.gp[4];
    const auto original_stack = input.at("initial_banks").at(0).at("address").get<std::uint32_t>();
    const auto stack_bytes = decode(input.at("initial_banks").at(0).at("hex").get<std::string>());
    const auto stack_end = original_stack + static_cast<std::uint32_t>(stack_bytes.size());
    check(old_sp >= original_stack && old_sp + 4u == stack_end, "Unexpected original stack window");
    const auto to_guest = [=](std::uint32_t address) {
        return address >= original_stack && address < stack_end ? sp + (address - old_sp) : address;
    };
    const auto from_guest = [=](std::uint32_t address) {
        return address >= to_guest(original_stack) && address < sp + 4u ? old_sp + (address - sp) : address;
    };
    const auto synthetic_return = word(memory.view(sp, 4u));
    const auto original_return = input.at("return_address").get<std::uint32_t>();

    // Seed only the test's explicitly authored World call input. The World
    // continues to own its CRC data bank, ABI frame and required-owner route.
    abi.gp = initial.at("gp");
    abi.gp[4] = sp;
    abi.eflags = initial.at("eflags");
    check(abi.floating_point->x87_control_word == initial.at("x87_control_word") &&
          abi.floating_point->mxcsr == initial.at("mxcsr"), "Original fixture requires the World's default FP controls");
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = initial.at("x87_values").size();
    for (unsigned n = 0; n < abi.x87_depth; ++n) {
        const auto bytes = decode(initial.at("x87_values").at(n).get<std::string>());
        std::memcpy(&abi.x87[n], bytes.data(), bytes.size());
    }
    for (unsigned n = 0; n < abi.xmm.size(); ++n) {
        auto bytes = decode(initial.at("xmm").at(n).get<std::string>());
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[n].data(), bytes.data(), bytes.size());
    }
    std::vector<std::pair<std::uint32_t, std::vector<std::byte>>> saved;
    for (const auto& region : input.at("initial_banks")) {
        const auto address = region.at("address").get<std::uint32_t>();
        auto bytes = decode(region.at("hex").get<std::string>());
        if (address == original_stack) bytes.resize(bytes.size() - 4u);
        const auto guest = to_guest(address);
        std::vector<std::byte> preimage(bytes.size());
        memory.read(guest, preimage);
        saved.emplace_back(guest, std::move(preimage));
        world.write_source_call_input(guest, bytes);
    }

    const auto stop_after = input.value("observer_stop_after", 0u);
    const auto trace = std::make_shared<Trace>();
    world.observe_physics_stores_read_only([trace, from_guest, stop_after](std::uint32_t cursor, const auto& store) {
        if (!trace->active) return;
        auto written = encode(store.written);
        // The initializer's entry PUSH ESI saves the CRC input pointer. The
        // original outer constructor put its four input bytes on this stack.
        if (store.instruction == 0x166ae0u) {
            const auto input = from_guest(word(store.written));
            written = encode(std::as_bytes(std::span(&input, 1u)));
        }
        trace->stores.push_back({{"instruction", store.instruction}, {"address", from_guest(store.address)},
                                 {"before", encode(store.before)}, {"written", std::move(written)}});
        trace->cursors.push_back(cursor);
        if (store.instruction == 0x166b09u) {
            check(cursor == 0x166b09u && store.address == table + trace->child_words * 4u,
                  "MapWorldSupport table write lost its actual shared cursor or order");
            ++trace->child_words;
        }
        if (store.instruction == 0x166a96u) {
            check(cursor == 0x166a96u && word(store.written) == 0x166a9bu,
                  "Required World call lost its actual parent continuation or cursor");
        }
        if (store.instruction == 0x166a9bu) {
            check(cursor == 0x166a9bu && trace->child_words == 256u,
                  "CRC ready flag precedes its complete child or lost the resumed cursor");
        }
        if (trace->stores.size() == stop_after) throw Stop{};
    });
    bool interrupted = false;
    try {
        world.run_actual(input.at("entry").get<std::uint32_t>(), abi);
    } catch (const Stop&) {
        interrupted = true;
    }
    trace->active = false;
    check(interrupted == (stop_after != 0u), "Wrong World return boundary");
    const auto& original_stores = expected.at("writes");
    if (trace->stores != original_stores) {
        const auto [native, original] = std::mismatch(trace->stores.begin(), trace->stores.end(),
                                                      original_stores.begin(), original_stores.end());
        const auto describe = [](const auto& entry, const auto& end) {
            return entry == end ? std::string("end of stores") : entry->dump();
        };
        throw std::runtime_error("World CRC ordered store " + std::to_string(native - trace->stores.begin()) +
            " differs. Native " + describe(native, trace->stores.end()) + " Original " +
            describe(original, original_stores.end()));
    }
    check(trace->child_words == input.at("expected_child_words"), "Wrong number of real initializer table stores");

    {
        // EAX/ECX/EDX may carry guest addresses and receive the same stack
        // relocation as ESP. Folded and actual flags compare as returned.
        auto registers = abi.gp;
        for (auto& value : registers) {
            if (value == sp + 4u) value = old_sp + 4u;
            else value = from_guest(value);
        }
        const auto& exit = expected.at("exit");
        if (Json(registers) != exit.at("gp") || abi.eflags != exit.at("eflags"))
            throw std::runtime_error("World CRC ABI differs. Native " + Json(registers).dump() +
                " flags " + std::to_string(abi.eflags) + " Original " + exit.at("gp").dump() +
                " flags " + exit.at("eflags").dump());
        check(abi.floating_point->mxcsr == exit.at("mxcsr") && abi.x87_status == exit.at("x87_status") &&
              abi.floating_point->x87_control_word == exit.at("x87_control_word"), "World CRC modified the FP controls");
        check(abi.x87_depth == exit.at("x87_values").size(), "World CRC modified x87 depth");
        for (unsigned n = 0; n < abi.x87_depth; ++n) {
            const auto* bytes = reinterpret_cast<const std::byte*>(&abi.x87[n]);
            check(encode({bytes, 10}) == exit.at("x87_values").at(n).get_ref<const std::string&>(),
                  "World CRC modified an x87 register");
        }
        for (unsigned n = 0; n < abi.xmm.size(); ++n) {
            std::array<std::byte, 16> bytes{};
            std::memcpy(bytes.data(), abi.xmm[n].data(), bytes.size());
            std::reverse(bytes.begin(), bytes.end());
            check(encode(bytes) == exit.at("xmm").at(n).get_ref<const std::string&>(),
                  "World CRC modified an SSE register");
        }
    }

    for (const auto& region : expected.at("final_banks")) {
        const auto address = region.at("address").get<std::uint32_t>();
        auto bytes = decode(region.at("hex").get<std::string>());
        std::vector<std::byte> readback(bytes.size());
        memory.read(to_guest(address), readback);
        if (address == original_stack) {
            const auto actual = std::span(readback).last(4);
            check(word(actual) == synthetic_return, "World CRC changed its outer return slot");
            const auto* token = reinterpret_cast<const std::byte*>(&original_return);
            std::copy_n(token, 4, actual.begin());
            if (trace->child_words) {
                // The child preserves this same caller pointer on its own
                // stack. Compare its address relative to the original ESP.
                const auto child_esi = std::span(readback).subspan(old_sp - original_stack - 36u, 4u);
                const auto input = from_guest(word(child_esi));
                const auto logical = std::as_bytes(std::span(&input, 1u));
                std::copy(logical.begin(), logical.end(), child_esi.begin());
            }
        }
        check(readback == bytes, "World CRC changed final memory relative to the original");
    }
    const Json result{{"caller", input.at("entry")}, {"child_table_words", trace->child_words},
        {"stores", trace->stores.size()}, {"cursor_trace", std::move(trace->cursors)}, {"interrupted", interrupted},
        {"ready", std::to_integer<unsigned>(memory.view(ready, 1u)[0])},
        {"checksum", word(memory.view(checksum, 4u))}};
    world.observe_physics_stores_read_only({});
    for (const auto& [guest, preimage] : saved) world.write_source_call_input(guest, preimage);
    return result;
}
} // namespace

int main(int argc, char** argv) try {
    const auto* scratch = std::getenv("HALO2_TEST_SCRATCH");
    check(argc == 3 && scratch, "Supply a prepared MCC cache and original CRC cases through tools/run_test.py");
    Cache cache(argv[1]);
    check(cache.is_mcc(), "Expected a prepared MCC cache fixture");
    std::ifstream input(argv[2]);
    const auto cases = Json::parse(input);
    const auto saves = std::filesystem::path(scratch) / "crc-world-saves";
    std::filesystem::create_directories(saves);
    Json result = Json::array();
    // A throw following a committed store intentionally faults a World
    // continuation. Run each case in a new actual World to preserve that rule.
    for (const auto& row : cases) {
        PhysicsLiveWorldTu15 world(cache, saves);
        const auto guest = 0x61b00000u;
        const auto extent = 4096u;
        check(world.memory().find_unowned_range(guest, guest + extent, extent, extent) == guest,
              "CRC fixture DATA overlaps mounted World banks");
        world.memory().mount(guest, std::vector<std::byte>(extent), SourceRuntimeMemory::Access::ReadWrite,
                             "Owned CRC updater call fixture DATA");
        result.push_back(compare(world, row.at("input"), row.at("physical")));
    }
    std::cout << result.dump() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
