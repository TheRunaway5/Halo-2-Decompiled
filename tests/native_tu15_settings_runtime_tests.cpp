#include "halo2/source_tu15_settings.hpp"
#include <algorithm>
#include <iostream>
#include <map>
#include <string>

namespace halo2 {
void source_run_tu15_settings_runtime_reference(
    SourcePhysicsContactMemory &, SourcePhysicsContactRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsContactRuntimeServices &, const SourcePhysicsContactRecordObserver &);
}

namespace {
using namespace halo2;

constexpr std::uint32_t caller_stack = 0x10020u;
constexpr std::uint32_t query_target = 0x80000018u;
constexpr std::uint32_t status_target = 0x8000012du;

using WordBank = std::map<std::uint32_t, std::array<std::byte, 4>>;

struct Memory final : SourcePhysicsContactMemory {
    WordBank words;

    void read(std::uint32_t address, std::span<std::byte> out) const override {
        if (out.size() != 4) throw std::runtime_error("Unexpected settings read width");
        std::ranges::copy(words.at(address), out.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> in) override {
        if (in.size() != 4) throw std::runtime_error("Unexpected settings write width");
        std::ranges::copy(in, words.at(address).begin());
    }

    void put(std::uint32_t address, std::uint32_t value) {
        auto &bytes = words[address];
        for (unsigned i = 0; i < bytes.size(); ++i) {
            bytes[i] = std::byte(value >> (8 * i));
        }
    }
};

bool abi_equal(const SourcePhysicsContactRuntimeAbi &left, const SourcePhysicsContactRuntimeAbi &right) {
    return left.gp == right.gp && left.xmm == right.xmm && left.eflags == right.eflags &&
        left.fs_base == right.fs_base && left.x87 == right.x87 &&
        left.x87_depth == right.x87_depth && left.x87_status == right.x87_status &&
        !left.active_mmx && !right.active_mmx &&
        left.floating_point && right.floating_point &&
        left.floating_point->x87_control_word == right.floating_point->x87_control_word &&
        left.floating_point->mxcsr == right.floating_point->mxcsr;
}

struct Observation {
    SourcePhysicsContactRuntimeAbi abi{};
    WordBank words;
    std::vector<std::uint32_t> steps;
    std::vector<SourcePhysicsContactRecordStore> stores;
    std::vector<SourcePhysicsContactRuntimeAbi> owner_inputs;
    std::vector<std::array<std::uint32_t, 3>> calls;
    std::string stop;
};

using RunSettings = decltype(&source_run_tu15_settings_runtime);

Observation run(RunSettings runtime, bool trace, std::uint32_t status,
                std::uint32_t stop_site = 0, std::uint32_t missing_word = 0) {
    Memory memory;
    for (auto address = caller_stack - 32; address <= caller_stack + 20; address += 4) {
        memory.put(address, address ^ 0x12345678u);
    }
    memory.put(0x41b610u, status_target);
    memory.put(0x41b6f0u, query_target);
    memory.words.erase(missing_word);

    Observation observation;
    auto &abi = observation.abi;
    abi.gp = {0, 1, 2, 3, caller_stack, 5, 6, 7};
    abi.xmm[7][3] = 0x12345678u;
    abi.eflags = 0x246u;
    abi.fs_base = 0x11223344u;
    abi.x87[0] = 1.5L;
    abi.x87_depth = 1;
    abi.x87_status = 0x3800u;

    SourcePhysicsContactRuntimeServices services;
    if (trace) {
        services.instruction = [&](std::uint32_t site) {
            observation.steps.push_back(site);
            if (site == stop_site) throw std::runtime_error("Instruction observer stopped the wrapper");
        };
    }
    services.required_owner = [&](auto &, const auto &call, auto &state, const auto &) {
        observation.calls.push_back({call.instruction, call.target, call.tail});
        observation.owner_inputs.push_back(state);
        if (stop_site == call.target) {
            state.gp[1] = 42;
            throw std::runtime_error("Required owner stopped the wrapper");
        }
        if (call.target == query_target) {
            state.gp[0] = status;
            state.gp[4] += 24;
        } else if (call.target == status_target) {
            state.gp[0] = status ? 23 : 0;
            state.gp[4] += 8;
        } else {
            throw std::runtime_error("Unexpected import target");
        }
    };
    SourcePhysicsContactRecordObserver store;
    if (trace) {
        store = [&](const auto &event) { observation.stores.push_back(event); };
    }
    try {
        runtime(memory, abi, {0x27fu, 0x1f80u}, services, store);
    } catch (const std::exception &error) {
        observation.stop = error.what();
    }
    observation.words = std::move(memory.words);
    return observation;
}

Observation compare(bool trace, std::uint32_t status,
                    std::uint32_t stop_site = 0, std::uint32_t missing_word = 0) {
    const auto reference = run(source_run_tu15_settings_runtime_reference, trace, status, stop_site, missing_word);
    auto native = run(source_run_tu15_settings_runtime, trace, status, stop_site, missing_word);
    if (!abi_equal(native.abi, reference.abi) || native.words != reference.words ||
        native.steps != reference.steps || native.stores != reference.stores ||
        native.calls != reference.calls || native.stop != reference.stop ||
        !std::ranges::equal(native.owner_inputs, reference.owner_inputs, abi_equal)) {
        throw std::runtime_error("Native settings wrapper diverged from its reference");
    }
    return native;
}
} // namespace

int main() {
    try {
        for (bool trace : {false, true}) {
            for (std::uint32_t status : {0u, 0xc000009cu}) {
                const auto complete = compare(trace, status);
                if (!complete.stop.empty() || complete.abi.gp[4] != caller_stack + 24 ||
                    complete.abi.gp[5] != 5 || complete.abi.gp[0] != (status ? 23u : 0u) ||
                    complete.calls != std::vector<std::array<std::uint32_t, 3>>{
                        {0x2e101cu, query_target, 1}, {0x2e0ffau, status_target, 0}}) {
                    throw std::runtime_error("Expected both settings imports and a complete wrapper return");
                }
                for (const auto site : complete.steps) {
                    if (compare(trace, status, site).stop.empty()) {
                        throw std::runtime_error("Instruction observer stop did not propagate");
                    }
                }
            }
            for (const auto target : {query_target, status_target}) {
                const auto stopped = compare(trace, 0, target);
                if (stopped.stop.empty() || stopped.abi.gp[1] != 42) {
                    throw std::runtime_error("Required-owner stop lost its pending ABI");
                }
            }
            for (const auto address : {caller_stack - 4, caller_stack + 20, caller_stack,
                                       0x41b610u, 0x41b6f0u}) {
                if (compare(trace, 0, 0, address).stop.empty()) {
                    throw std::runtime_error("Invalid settings memory did not stop the wrapper");
                }
            }
        }
        std::cout << "PASS native settings success, status failure and interrupted call frames\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
