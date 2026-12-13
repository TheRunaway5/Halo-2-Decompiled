#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_crt_formatter_flush.hpp"
#include "physics/runtime/native_tu15_crt_stream_buffer.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
using namespace halo2::native_tu15_crt_stdio;
using namespace halo2::native_object_tick_detail::boundary;
using Json = nlohmann::json;
using Word = std::uint32_t;

std::vector<std::byte> decode(const std::string &text) {
    std::vector<std::byte> result;
    for (std::size_t i = 0; i < text.size(); i += 2)
        result.push_back(std::byte(std::stoul(text.substr(i, 2), nullptr, 16)));
    return result;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    for (auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        result += digits[value >> 4u];
        result += digits[value & 15u];
    }
    return result;
}

Json abi_packet(const SourcePhysicsWorldRuntimeAbi &abi) {
    Json xmm = Json::array(), x87 = Json::array();
    for (const auto &lane : abi.xmm) {
        std::array<std::byte, 16> data{};
        std::memcpy(data.data(), lane.data(), data.size());
        std::reverse(data.begin(), data.end());
        xmm.push_back(encode(data));
    }
    for (unsigned i = 0; i < abi.x87_depth; ++i)
        x87.push_back(encode(std::as_bytes(std::span(&abi.x87[i], 1)).first(10)));
    return {{"gp", abi.gp}, {"eflags", abi.eflags}, {"fs_base", abi.fs_base}, {"xmm", xmm},
            {"mxcsr", abi.floating_point->mxcsr}, {"x87_control_word", abi.floating_point->x87_control_word},
            {"x87_status", abi.x87_status}, {"x87_values", x87},
            {"x87_tag", (1u << ((8u - abi.x87_depth) * 2u)) - 1u}};
}

void check(bool valid, const char *detail) {
    if (!valid) throw std::runtime_error(detail);
}

template<bool Literal, SourcePhysicsContactImage Image>
Json run(const Json &row) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    frame_misc_harness::Memory memory;
    for (const auto &bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<Word>();
        for (auto byte : decode(bank.at("hex"))) memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    const auto &initial = row.at("entry_abi");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{initial.at("x87_control_word"), initial.at("mxcsr")};
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = unsigned(initial.at("x87_values").size());
    for (unsigned i = 0; i < abi.x87_depth; ++i) {
        const auto data = decode(initial.at("x87_values")[i]);
        std::memcpy(&abi.x87[i], data.data(), data.size());
    }
    for (unsigned i = 0; i < abi.xmm.size(); ++i) {
        auto bytes = decode(initial.at("xmm")[i]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[i].data(), bytes.data(), bytes.size());
    }
    const auto banks = [&] {
        auto result = Json::array();
        for (const auto &bank : row.at("initial_banks")) {
            const auto address = bank.at("address").get<Word>();
            std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string &>().size() / 2);
            memory.read(address, bytes);
            result.push_back({{"address", address}, {"hex", encode(bytes)}});
        }
        return result;
    };

    Json segments = Json::array(), stores, sites, packets, input_abi, input_banks;
    Word entry = row.at("entry");
    SourcePhysicsWorldRuntimeServices services;
    const SourcePhysicsContactRecordObserver observer = [&](const auto &event) {
        stores.push_back({{"instruction", event.instruction}, {"address", event.address},
                          {"before", encode(event.before)}, {"written", encode(event.written)}});
    };
    const physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{memory, observer, services, Image};
    state.load(abi);
    services.instruction = [&](Word site) {
        sites.push_back(site);
        if (!packets.contains(std::to_string(site))) packets[std::to_string(site)] = abi_packet(state.save());
        if (row.contains("redirect_byte") && site == pc(0x32d18fu)) {
            const auto &replacement = row.at("redirect_byte");
            state.gp[eax] = replacement.at("address");
            state.set(ecx, replacement.at("byte"), 1, 0);
        }
    };
    const auto begin = [&](Word address) {
        entry = address;
        stores = Json::array();
        sites = Json::array();
        packets = Json::object();
        input_abi = abi_packet(state.save());
        input_banks = banks();
    };
    const auto end = [&](Word address) {
        segments.push_back({{"entry", entry}, {"exit_entry", address}, {"entry_abi", input_abi},
            {"initial_banks", input_banks}, {"exit", abi_packet(state.save())}, {"final_banks", banks()},
            {"instructions", sites}, {"writes", stores}, {"prefix_abi", packets}});
    };

    const auto argument = [&](unsigned index) { return memory.get(state.gp[esp] + 4u + index * 4u); };
    const auto substitute = [&](Word target, Word result) {
        end(target);
        state.gp[eax] = result;
        begin(state.pop());
    };
    const auto allocate = [&](WorldState &current) {
        check(argument(0) == row.at("stream"), "Buffer allocation stream differed");
        allocate_stream_buffer<Literal, Image>(current, [&](auto &, Word target, Word site) {
            check(target == pc(0x32cf16u) && site == pc(0x3305efu) && argument(0) == 4096u,
                  "Wrong stream heap allocation call");
            substitute(target, row.at("allocation"));
        });
    };
    const auto write = [&](WorldState &) {
        check(argument(0) == row.at("descriptor"), "Flush write descriptor differed");
        const auto return_pc = memory.get(state.gp[esp]);
        const auto buffered = return_pc == pc(0x32d14eu);
        check(buffered || return_pc == pc(0x32d1a1u), "Wrong flush write return site");
        const auto count = argument(2);
        const auto data = argument(1);
        if (buffered)
            check(data == row.at("buffer") && count == row.at("pending"), "Wrong buffered write frame");
        else
            check(count == 1 && data == state.gp[ebp] + 8u &&
                  memory.get(data) == row.at("character"), "Wrong direct write frame");
        const auto result = row.at("write").get<int>();
        substitute(pc(0x330ac1u), result < 0 ? UINT32_MAX : result == 0 ? count : Word(result));
    };
    const auto seek = [&](WorldState &) {
        check(memory.get(state.gp[esp]) == pc(0x32d186u) && argument(0) == row.at("descriptor") &&
              argument(1) == 0 && argument(2) == 2, "Wrong append seek frame");
        substitute(pc(0x331900u), row.at("seek"));
    };
    begin(entry);
    if (entry == pc(0x332274u)) descriptor_device_flag<Literal, Image>(state);
    else flush_character<Literal, Image>(state, descriptor_device_flag<Literal, Image, WorldState>,
                                         allocate, write, seek);
    end(0x63000000u);
    if (state.gp[eax] != row.at("result") || state.gp[esp] != abi.gp[esp] + 4u) {
        std::cerr << "Fixture " << row.at("id") << " produced " << state.gp[eax]
                  << " instead of " << row.at("result") << '\n';
        throw std::runtime_error("Wrong CRT flush or device result");
    }
    return segments;
}
} // namespace

int main(int argc, char **argv) try {
    check(argc == 3, "Supply CRT image and fixture");
    std::ifstream input(argv[2]);
    Json output = Json::array();
    for (const auto &row : Json::parse(input)) {
        if (std::string_view(argv[1]) == "tu15") {
            output.push_back({run<false, SourcePhysicsContactImage::TitleUpdate15>(row),
                              run<true, SourcePhysicsContactImage::TitleUpdate15>(row)});
        } else if (std::string_view(argv[1]) == "mappack11") {
            output.push_back({run<false, SourcePhysicsContactImage::MapPack11>(row),
                              run<true, SourcePhysicsContactImage::MapPack11>(row)});
        } else throw std::runtime_error("Unknown CRT image");
    }
    std::cout << output.dump() << '\n';
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
