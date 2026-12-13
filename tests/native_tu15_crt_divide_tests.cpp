#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_crt_double_category.hpp"
#include "physics/runtime/native_tu15_crt_divide.hpp"
#include "physics/runtime/native_tu15_crt_multiply.hpp"
#include "physics/runtime/native_tu15_crt_signed_divide.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
using namespace halo2::native_object_tick_detail::boundary;
using Json = nlohmann::json;
using Word = std::uint32_t;

struct Prefix {};

std::vector<std::byte> decode(const std::string &text) {
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < text.size(); i += 2)
        bytes.push_back(std::byte(std::stoul(text.substr(i, 2), nullptr, 16)));
    return bytes;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    for (auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        result += digits[value >> 4];
        result += digits[value & 15];
    }
    return result;
}

void check(bool condition, const char *error) {
    if (!condition) throw std::runtime_error(error);
}

template<bool Literal, SourcePhysicsContactImage Image>
Json run(const Json &row) {
    frame_misc_harness::Memory memory;
    const auto &initial = row.at("entry_abi");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{initial.at("x87_control_word"), initial.at("mxcsr")};
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = unsigned(initial.at("x87_values").size());
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane]);
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < abi.xmm.size(); ++lane) {
        auto bytes = decode(initial.at("xmm")[lane]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[lane].data(), bytes.data(), bytes.size());
    }
    for (const auto &bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<Word>();
        for (auto byte : decode(bank.at("hex"))) memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    const auto stop = row.at("exit_entry").get<Word>();
    const auto action = row.value("action", "normal");
    Json sites = Json::array(), writes = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    const SourcePhysicsContactRecordObserver observer = [&](const auto &event) {
        writes.push_back({{"instruction", event.instruction}, {"address", event.address},
                          {"before", encode(event.before)}, {"written", encode(event.written)}});
    };
    const physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{memory, observer, services, Image};
    state.load(abi);
    services.instruction = [&](Word pc) {
        if (pc == stop && action != "fault") throw Prefix{};
        sites.push_back(pc);
        if (pc == stop && row.contains("fault_edx")) state.gp[edx] = row.at("fault_edx");
        if (row.contains("read_frame_mutation")) {
            const auto &mutation = row.at("read_frame_mutation");
            if (pc == mutation.at("site")) state.gp[ebp] = mutation.at("ebp");
            if (pc == mutation.at("restore_site")) state.gp[ebp] = mutation.at("restore_ebp");
        }
    };
    bool stopped = false, trapped = false;
    const bool quotient_only = row.at("entry") == native_crt_image::Addresses<Image>::crt(0x32ae00u);
    const bool signed_quotient = row.at("entry") == native_crt_image::Addresses<Image>::crt(0x32ae70u);
    const bool category = row.at("entry") == native_crt_image::Addresses<Image>::crt(0x32ebc3u);
    const bool multiply = row.at("entry") == native_crt_image::Addresses<Image>::crt(0x32acd0u);
    try {
        if (category) halo2::native_tu15_crt_double_category::classify<Literal, Image>(state);
        else if (multiply) halo2::native_tu15_crt_integer::multiply_low_64<Literal, Image>(state);
        else if (signed_quotient) halo2::native_tu15_crt_integer::quotient_signed_64<Literal, Image>(state);
        else if (quotient_only) halo2::native_tu15_crt_integer::quotient_unsigned_64<Literal, Image>(state);
        else halo2::native_tu15_crt_integer::divide_unsigned_64<Literal, Image>(state);
    } catch (const Prefix &) {
        stopped = true;
    } catch (const std::runtime_error &error) {
        if (std::string_view(error.what()) != "Required original world integer division-fault owner unavailable") throw;
        trapped = true;
    }
    check(trapped == (action == "fault") && stopped == (action == "prefix"), "Unexpected CRT divide disposition");
    const auto after = state.save();
    if (action == "normal" && category) {
        check(after.gp[esp] == abi.gp[esp] + 4u && after.gp[ebp] == abi.gp[ebp], "Wrong category return frame");
        check(after.gp[eax] == row.at("category"), "Wrong binary64 category");
    } else if (action == "normal" && multiply) {
        const auto left = row.at("numerator").get<std::uint64_t>();
        const auto right = row.at("divisor").get<std::uint64_t>();
        check(after.gp[esp] == abi.gp[esp] + 20u && after.gp[ebx] == abi.gp[ebx], "Wrong multiply return frame");
        check((std::uint64_t(after.gp[edx]) << 32u | after.gp[eax]) == left * right,
              "Wrong low 64 bits of product");
    } else if (action == "normal") {
        const auto numerator = row.at("numerator").get<std::uint64_t>();
        const auto divisor = row.at("divisor").get<std::uint64_t>();
        check(after.gp[esp] == abi.gp[esp] + 20u && after.gp[esi] == abi.gp[esi], "Wrong divide return frame");
        const auto negative = [](std::uint64_t bits) { return (bits >> 63u) != 0; };
        const auto magnitude = [&](std::uint64_t bits) { return negative(bits) ? 0u - bits : bits; };
        auto quotient = signed_quotient ? magnitude(numerator) / magnitude(divisor) : numerator / divisor;
        if (signed_quotient && negative(numerator) != negative(divisor)) quotient = 0u - quotient;
        check((std::uint64_t(after.gp[edx]) << 32u | after.gp[eax]) == quotient, "Wrong native quotient");
        if (quotient_only || signed_quotient)
            check(after.gp[ebx] == abi.gp[ebx], "Quotient-only helper modified EBX");
        else check((std::uint64_t(after.gp[ebx]) << 32u | after.gp[ecx]) == numerator % divisor,
                   "Wrong native remainder");
    }
    Json banks = Json::array(), x87 = Json::array(), xmm = Json::array();
    for (const auto &bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<Word>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string &>().size() / 2u);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    for (unsigned i = 0; i < after.x87_depth; ++i)
        x87.push_back(encode(std::as_bytes(std::span(&after.x87[i], 1)).first(10)));
    for (const auto &lane : after.xmm) {
        std::array<std::byte, 16> bytes{};
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    return {{"gp", after.gp}, {"eflags", after.eflags}, {"mxcsr", after.floating_point->mxcsr},
            {"x87_control_word", after.floating_point->x87_control_word}, {"x87_status", after.x87_status},
            {"x87_tag", (1u << ((8u-after.x87_depth)*2u))-1u}, {"x87_values", x87}, {"xmm", xmm},
            {"trapped", trapped}, {"instructions", sites}, {"writes", writes}, {"final_banks", banks}};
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
