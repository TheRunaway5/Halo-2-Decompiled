#include "checkpoint_signed_file_comparison_memory.hpp"

#include "halo2/native_campaign_checkpoint_signed_file_tu15.hpp"

#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <memory>

namespace {
using physics_step_detail::r;
using physics_step_detail::w;
using Word = std::uint32_t;

void verify(bool condition, const char *why) {
    if (!condition) throw std::runtime_error(why);
}

SourcePhysicsWorldRuntimeAbi make_abi(const json &frame) {
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = frame.at("gp").get<decltype(abi.gp)>();
    abi.eflags = frame.at("flags");
    abi.x87_status = frame.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{frame.at("fp")[0], frame.at("fp")[2]};
    const auto xmm = unhex(frame.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    return abi;
}

void verify_stores(const json &actual, const json &expected) {
    if (actual == expected) return;
    std::size_t index = 0;
    while (index < actual.size() && index < expected.size() && actual[index] == expected[index]) ++index;
    throw std::runtime_error("worker store " + std::to_string(index) + " native " +
        (index < actual.size() ? actual[index].dump() : "end") + " original " +
        (index < expected.size() ? expected[index].dump() : "end"));
}

void verify_bytes(const Memory &memory, Word address, const std::string &bytes) {
    const auto expected = unhex(bytes);
    std::vector<std::byte> actual(expected.size());
    memory.read(address, actual);
    const auto mismatch = std::mismatch(actual.begin(), actual.end(), expected.begin());
    if (mismatch.first != actual.end())
        throw std::runtime_error("different worker memory at " + std::to_string(address + (mismatch.first - actual.begin())));
}

struct Boundary { Word target; };

void compare_segment(const json &segment) {
    Memory memory;
    for (const auto &bank : segment.at("banks"))
        memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto abi = make_abi(segment.at("before"));
    const auto controls = *abi.floating_point;
    auto stores = json::array();
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
        verify(!call.tail && ((call.instruction == 0x2b76e3u && call.target == 0x2dc640u) ||
            (call.instruction == 0x2b7703u && call.target == 0x2dc131u) ||
            (call.instruction == 0x2b75b3u && call.target == 0x2dbe2au) ||
            (call.instruction == 0x2b7728u && call.target == 0x2e07e5u)), "different call from the native worker phase");
        throw Boundary{call.target};
    };
    const auto entry = NativeCheckpointSignedFilePhaseTu15(segment.at("phase").get<unsigned>());
    Word target = 0x1ab3d0u;
    try {
        native_campaign_checkpoint_signed_file_start_tu15(memory, abi, controls, services, observe, entry);
    } catch (const Boundary &edge) {
        target = edge.target;
    }
    verify(target == segment.at("target"), "different completed call or continuation");
    verify_stores(stores, segment.at("stores"));
    for (const auto &bank : segment.at("banks"))
        verify_bytes(memory, bank.at(0), bank.at(2));
    check_frame(abi, segment.at("after"), target == 0x2e07e5u ? 0xec5u : 0xed5u);
}

// Use an independent read-only stream on a second test-owned profile. The
// native worker alone decides whether these real file results admit signing.
void compare_owned_file(const json &row) {
    Memory memory;
    for (const auto &bank : row.at("initial"))
        memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    const auto path = std::filesystem::path(row.at("native_path").get<std::string>());
    using File = std::unique_ptr<std::FILE, decltype(&std::fclose)>;
    File file(nullptr, &std::fclose);
    auto abi = make_abi(row.at("phases").at(0).at("before"));
    const auto controls = *abi.floating_point;
    auto operations = json::array();
    auto stores = json::array();
    constexpr Word handle = 0x70u;
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.written)}));
    };
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = [&](auto &bank, const auto &call, auto &child, const auto &) {
        verify(&bank == &memory && !call.tail, "different file memory owner");
        const auto sp = child.gp[4];
        const auto arg = [&](unsigned index) { return r(bank, sp + index * 4u, 4u); };
        verify(arg(0) == call.instruction + 5u, "different file return word");
        if (call.target == 0x2dc640u && call.instruction == 0x2b76e3u) {
            verify(!file && arg(2) == 0x80000000u && !arg(3) && !arg(4) && arg(5) == 4 && !arg(6) && !arg(7),
                "different save open flags");
            verify_bytes(memory, arg(1), row.at("source_name").get<std::string>() + "00");
            const bool existed = std::filesystem::is_regular_file(path);
            file.reset(std::fopen(path.c_str(), "rb"));
            if (!file && errno == ENOENT) {
                File created(std::fopen(path.c_str(), "ab"), &std::fclose);
                if (created) {
                    created.reset();
                    file.reset(std::fopen(path.c_str(), "rb"));
                }
            }
            operations.push_back(json::array({"open", file ? 0u : 0xc000003au, existed}));
            child.gp[0] = file ? handle : UINT32_MAX;
            child.gp[4] += 32u;
        } else if (call.target == 0x2dc131u && call.instruction == 0x2b7703u) {
            const auto count = arg(3);
            verify(file && arg(1) == handle && count <= 0x1288u && !arg(5), "different save header read arguments");
            std::vector<std::byte> result(count);
            const auto transferred = count ? std::fread(result.data(), 1u, count, file.get()) : 0u;
            verify(!std::ferror(file.get()), "owned fixture could not be read");
            if (transferred) bank.write(arg(2), std::span(result).first(transferred));
            w(bank, {}, 0x2dc1ebu, arg(4), 4u, Word(transferred));
            operations.push_back(json::array({"read", count, transferred}));
            child.gp[0] = 1u;
            child.gp[4] += 24u;
        } else if (call.target == 0x2dbe2au && call.instruction == 0x2b75b3u) {
            verify(file && arg(1) == handle, "different save close arguments");
            verify(std::fclose(file.release()) == 0, "owned fixture could not be closed");
            operations.push_back(json::array({"close"}));
            child.gp[0] = 1u;
            child.gp[4] += 8u;
        } else if (call.target == 0x2e07e5u && call.instruction == 0x2b7728u) {
            verify(file && arg(1) == 0, "different signed-file mode");
            throw Boundary{call.target};
        } else {
            throw std::runtime_error("unexpected profile file owner");
        }
    };
    bool signed_handoff = false;
    try {
        native_campaign_checkpoint_signed_file_start_tu15(memory, abi, controls, services, observe);
        verify(abi.gp[0] == 1u, "incomplete negative file request");
    } catch (const Boundary &edge) {
        verify(edge.target == 0x2e07e5u, "missing signature entry");
        signed_handoff = true;
    }
    verify(signed_handoff == row.at("signed") && bool(file) == signed_handoff, "different live file resolution");
    verify(operations == row.at("calls") && std::filesystem::is_regular_file(path) == row.at("created"),
        "different owned profile operations");
    verify_bytes(memory, row.at("output_state"), row.at("state_bytes"));
    verify_bytes(memory, row.at("request"), row.at("request_bytes"));
    verify_bytes(memory, 0x1000280u, row.at("header"));
    auto expected = json::array();
    for (const auto &store : row.at("stores"))
        expected.push_back(json::array({store.at(0), store.at(1), store.at(3)}));
    verify_stores(stores, expected);
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto cases = json::parse(input);
    unsigned phases = 0;
    for (const auto &row : cases) try {
        for (const auto &segment : row.at("phases")) {
            try { compare_segment(segment); }
            catch (const std::exception &error) {
                throw std::runtime_error("phase " + segment.at("phase").dump() + ": " + error.what());
            }
            ++phases;
        }
        compare_owned_file(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << cases.size() << " real profile comparisons, " << phases << " exact worker phases\n";
}
