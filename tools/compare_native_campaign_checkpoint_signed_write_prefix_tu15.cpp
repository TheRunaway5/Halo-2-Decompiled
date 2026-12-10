#include "checkpoint_signed_write_prefix_comparison_memory.hpp"

#include "halo2/native_campaign_checkpoint_profile_file_tu15.hpp"
#include "halo2/native_campaign_checkpoint_signed_signature_tu15.hpp"
#include "halo2/native_campaign_checkpoint_signed_write_prefix_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"

namespace {
using halo2::physics_step_detail::r;
using Word = std::uint32_t;

void require(bool valid, const char *reason) {
    if (!valid) throw std::runtime_error(reason);
}

void compare(const json &row) {
    SourceRuntimeMemory memory;
    for (const auto &entry : row.at("banks"))
        memory.mount(entry.at(0), unhex(entry.at(1)), SourceRuntimeMemory::Access::ReadWrite, "original scoped write fixture");
    const auto alias = row.at("file_alias").get<Word>();
    const auto slot = row.at("context_address").get<Word>();
    NativeCampaignCheckpointProfileFileTu15 profile(memory, row.at("source_directory").get<std::string>(),
        row.at("host_directory").get<std::string>());
    bool allocated = false;
    SourcePhysicsWorldRuntimeServices heap;
    heap.required_owner = [&](auto &bank, const auto &call, auto &abi, const auto &) {
        const auto sp = abi.gp[4];
        require(&bank == &memory && !allocated && slot && call.instruction == 0x2db434u && call.target == 0x2de70eu &&
                !call.tail && r(bank, sp, 4u) == 0x2db439u && r(bank, sp + 4u, 4u) == r(bank, 0x56ee28u, 4u) &&
                !r(bank, sp + 8u, 4u) && r(bank, sp + 12u, 4u) == 0x7cu,
            "writer signing heap lost its original frame");
        memory.mount(slot, std::vector<std::byte>(0x7cu), SourceRuntimeMemory::Access::ReadWrite,
            "test-owned signature allocation");
        allocated = true;
        abi.gp[0] = slot;
        abi.gp[4] += 16u;
    };
    const auto &before = row.at("before");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = before.at("gp").get<decltype(abi.gp)>();
    abi.eflags = before.at("flags");
    abi.x87_status = before.at("fp")[1];
    abi.fs_base = row.at("fs");
    const SourcePhysicsFactoryFloatingPoint fp{before.at("fp")[0], before.at("fp")[2]};
    abi.floating_point = fp;
    const auto xmm = unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());

    auto calls = json::array();
    auto stores = json::array();
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = [&](auto &bank, const auto &call, auto &child, const auto &observe) {
        calls.push_back(json::array({call.instruction, call.target}));
        if (profile.try_call(bank, call, child, observe)) {
            require(child.gp[0] == alias, "actual write-only profile open returned a different source handle");
            return;
        }
        if (native_campaign_checkpoint_signed_signature_tu15(bank, call, child, fp, heap, observe)) return;
        throw std::runtime_error("unsigned or unavailable writer provider escaped the admitted prefix");
    };
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        if (store.instruction >= 0x2b7820u && store.instruction < 0x2b78c4u)
            stores.push_back(json::array({store.instruction, store.address, hex(store.written)}));
    };
    const auto next = native_campaign_checkpoint_signed_write_prefix_tu15(memory, abi, fp, services, observe);
    require(unsigned(next) == row.at("next").get<unsigned>() && allocated == bool(slot) &&
            profile.quiescent() == (alias == UINT32_MAX), "writer chose a different original continuation");
    require(calls == row.at("calls") && stores == row.at("stores"), "actual writer call or ordered commit differs");
    const auto &after = row.at("after");
    const auto expected_gp = after.at("gp").get<decltype(abi.gp)>();
    // The original Win32 wrapper may clobber volatile ECX/EDX on a real file
    // open. Each subsequent write-prefix instruction owns its actual inputs.
    for (const auto index : {0u, 3u, 4u, 5u, 6u, 7u})
        require(abi.gp[index] == expected_gp[index], "write prefix returned different registers or stack");
    require((abi.eflags & 0x8c5u) == (after.at("flags").get<Word>() & 0x8c5u) &&
        abi.x87_status == after.at("fp")[1].get<unsigned>() &&
        std::ranges::equal(std::as_bytes(std::span(abi.xmm)), unhex(after.at("xmm"))),
        "write prefix returned different defined flags or floating-point state");
    for (const auto &region : row.at("retained")) {
        const auto expected = unhex(region.at(1));
        require(std::ranges::equal(memory.view(region.at(0), expected.size()), expected),
            "write prefix retained different request, result, TLS, or signed context bytes");
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto cases = json::parse(input);
    for (const auto &row : cases) try {
        compare(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << cases.size() << " actual write-open paths and two initialized header-signature contexts\n";
}
