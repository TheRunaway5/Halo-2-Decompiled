#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/native_tu15_d3d_live_submission.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>

namespace {
using namespace halo2;
namespace submission = native_d3d_submission_wait_detail;
using Json = nlohmann::json;

void check(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

std::vector<std::byte> unhex(const std::string &text) {
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < text.size(); i += 2)
        bytes.push_back(std::byte(std::stoul(text.substr(i, 2), nullptr, 16)));
    return bytes;
}

std::string hex(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    for (auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        result += digits[value >> 4];
        result += digits[value & 15u];
    }
    return result;
}

std::vector<std::byte> read_bank(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    check(bool(file), "Missing D3D submission fixture bank");
    std::vector<std::byte> bytes;
    for (char byte : std::string(std::istreambuf_iterator<char>(file), {}))
        bytes.push_back(std::byte(std::uint8_t(byte)));
    return bytes;
}

struct DeclaredFault {};
struct InaccessibleMmio {};

struct UnmappedD3d : SourceD3dSubmissionOwner {
    unsigned fences{}, reads{};

    void fence_write_combining_stores() override {
        _mm_sfence();
        ++fences;
    }

    std::uint32_t read_register(SourceD3dSubmissionRegister reg, std::uint32_t address) override {
        check(reg == SourceD3dSubmissionRegister::write_combining_cache && address == 0xfd100410u,
              "First live submission register differs");
        check(fences == 1 && reads++ == 0, "Unexpected live submission transaction order");
        throw InaccessibleMmio{};
    }

    void write_register(SourceD3dSubmissionRegister, std::uint32_t, std::uint32_t) override {
        throw std::runtime_error("An inaccessible submission device cannot accept writes");
    }
};

struct Memory : SourcePhysicsContactMemory {
    Memory(std::uint32_t &pc, const Json &test, bool record_reads)
        : pc(pc), test(test), record_reads(record_reads) {}

    std::uint32_t &pc;
    const Json &test;
    const bool record_reads;
    std::map<std::uint32_t, std::vector<std::byte>> banks;
    mutable Json reads = Json::array();
    unsigned mutations{};

    void check_fault(std::uint32_t address, std::size_t size, bool writing) const {
        if (test.at("declared_fault").get<bool>() && test.at("last_instruction") == pc) {
            const auto &fault = test.at("fault");
            if (fault.at("address") == address && fault.at("bytes") == size &&
                fault.at("write") == writing)
                throw DeclaredFault{};
        }
    }

    auto bank(std::uint32_t address, std::size_t size) const {
        auto it = banks.upper_bound(address);
        check(it != banks.begin(), "Unbacked D3D operand address");
        --it;
        check(std::uint64_t(address - it->first) + size <= it->second.size(),
              "Unbacked D3D operand extent");
        return it;
    }

    void read(std::uint32_t address, std::span<std::byte> output) const override {
        check_fault(address, output.size(), false);
        const auto it = bank(address, output.size());
        std::copy_n(it->second.begin() + (address - it->first), output.size(), output.begin());
        if (record_reads)
            reads.push_back({{"instruction", pc}, {"address", address}, {"bytes", output.size()}});
    }

    void store(std::uint32_t address, std::span<const std::byte> input) {
        const auto start = bank(address, input.size())->first;
        std::copy(input.begin(), input.end(), banks.at(start).begin() + (address - start));
    }

    void write(std::uint32_t address, std::span<const std::byte> input) override {
        check_fault(address, input.size(), true);
        store(address, input);
        if (test.contains("mutations")) for (const auto &mutation : test.at("mutations")) {
            if (mutation.at("instruction") != pc) continue;
            store(mutation.at("address"), unhex(mutation.at("written")));
            ++mutations;
        }
    }
};

struct Coverage {
    unsigned parked_returns{}, live_boundaries{}, fault_prefixes{}, ordered_reads{}, ordered_stores{}, mutations{};
    unsigned inaccessible_pfb_boundaries{};
};

void compare(const Json &test, const std::filesystem::path &fixture, bool record_reads,
             Coverage &coverage) {
    const auto name = test.at("name").get<std::string>();
    std::uint32_t pc{};
    Memory memory(pc, test, record_reads);
    for (const auto &bank : test.at("banks"))
        memory.banks.emplace(bank.at("address"), read_bank(fixture / bank.at("before_file").get<std::string>()));

    Json stores = Json::array();
    SourcePhysicsContactRecordObserver observer;
    if (!record_reads) observer = [&](const auto &event) {
        stores.push_back({{"instruction", event.instruction}, {"address", event.address},
                          {"before", hex(event.before)}, {"written", hex(event.written)}});
    };
    std::set<std::uint32_t> observed_sites;
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](std::uint32_t address) {
        pc = address;
        observed_sites.insert(address);
    };
    physics_world_runtime_detail::WorldState state{
        memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    SourcePhysicsWorldRuntimeAbi abi{};
    const auto &before = test.at("before_abi");
    abi.gp = before.at("gp").get<std::array<std::uint32_t, 8>>();
    abi.eflags = before.at("eflags");
    abi.x87_status = before.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{before.at("fp")[0], before.at("fp")[2]};
    const auto xmm = unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    state.load(abi);

    constexpr auto load_device = 0x149a0eu;
    constexpr auto call = 0x149a14u;
    constexpr auto return_site = 0x149a19u;
    bool renderer_boundary{}, fault{};
    UnmappedD3d live_device;
    const auto mmio_boundary = test.value("first_mmio_boundary", 0u);
    try {
        state.instruction_literal(load_device);
        state.gp[2] = physics_step_detail::r(state.memory, 0x411568u);
        state.instruction_literal(call);
        state.push(call, return_site);
        submission::run(state, [&](auto &active_state) {
            if (mmio_boundary) submission::continue_with_live_device(active_state, live_device);
            else renderer_boundary = true;
        });
        if (!renderer_boundary) state.instruction_literal(return_site);
    } catch (const DeclaredFault &) {
        fault = true;
    } catch (const InaccessibleMmio &) {
        renderer_boundary = true;
    }

    const auto after = state.save();
    const auto &expected = test.at("after_abi");
    check(fault == test.at("declared_fault"), name + " precise fault differs");
    check(pc == test.at("last_instruction"), name + " final instruction differs");
    check(renderer_boundary == (test.at("required_entry") == (mmio_boundary ? mmio_boundary : submission::flush_call)),
          name + " original live renderer boundary differs");
    if (mmio_boundary) check(live_device.fences == 1 && live_device.reads == 1,
                             name + " actual store fence or first unavailable MMIO transaction differs");
    // The observer records faulting sites but stops before the two external
    // boundaries. TEST and AND leave AF undefined until the next SUB.
    if (!fault) observed_sites.erase(pc);
    const auto defined_flags = ((pc >= 0x404d15u && pc <= 0x404d84u) || pc == 0x404eceu) ? 0xcc5u : 0xcd5u;
    check(Json(observed_sites) == test.at("executed_sites"), name + " instruction sites differ");
    check(Json(after.gp) == expected.at("gp"), name + " general registers differ");
    check((after.eflags & defined_flags) == (expected.at("eflags").get<unsigned>() & defined_flags),
          name + " defined flags differ");
    check(hex(std::as_bytes(std::span(after.xmm))) == expected.at("xmm").get<std::string>(),
          name + " XMM registers differ");
    check(Json::array({after.floating_point->x87_control_word, after.x87_status,
                      after.floating_point->mxcsr}) == expected.at("fp"), name + " FP environment differs");
    check(memory.mutations == test.at("mutations_applied"), name + " memory changes at stores differ");
    for (const auto &bank : test.at("banks"))
        check(memory.banks.at(bank.at("address")) == read_bank(fixture / bank.at("after_file").get<std::string>()),
              name + " full bank differs");

    if (record_reads) {
        check(memory.reads == test.at("reads"), name + " ordered reads differ");
        coverage.ordered_reads += unsigned(memory.reads.size());
    } else {
        check(stores == test.at("writes"), name + " ordered writes differ");
        coverage.ordered_stores += unsigned(stores.size());
        coverage.parked_returns += !fault && !renderer_boundary;
        coverage.live_boundaries += renderer_boundary;
        coverage.inaccessible_pfb_boundaries += renderer_boundary && mmio_boundary != 0;
        coverage.fault_prefixes += fault;
        coverage.mutations += memory.mutations;
    }
}
} // namespace

int main(int argc, char **argv) try {
    check(argc == 2, "Supply the original D3D submission wait fixture");
    const std::filesystem::path path = argv[1];
    std::ifstream input(path);
    const auto fixture = Json::parse(input);
    check(fixture.at("image_sha256") == "21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd",
          "Original D3D submission image pin differs");
    Coverage coverage;
    for (const auto &test : fixture.at("cases")) {
        compare(test, path.parent_path(), true, coverage);
        compare(test, path.parent_path(), false, coverage);
    }
    std::cout << Json{{"parked_returns", coverage.parked_returns},
                      {"live_flush_boundaries", coverage.live_boundaries},
                      {"inaccessible_pfb_boundaries", coverage.inaccessible_pfb_boundaries},
                      {"fault_prefixes", coverage.fault_prefixes},
                      {"ordered_reads", coverage.ordered_reads},
                      {"ordered_stores", coverage.ordered_stores},
                      {"memory_changes_at_stores", coverage.mutations}}.dump() << '\n';
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
