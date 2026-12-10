#include "checkpoint_signed_writer_comparison_memory.hpp"

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "campaign/native_campaign_cache_queue_startup_tu15.hpp"
#include "halo2/native_campaign_checkpoint_profile_file_tu15.hpp"
#include "halo2/native_campaign_checkpoint_signed_signature_tu15.hpp"
#include "halo2/native_campaign_checkpoint_signed_write_prefix_tu15.hpp"
#include "halo2/native_synchronization.hpp"
#include "halo2/native_tu15_arena_data.hpp"
#include "halo2/source_runtime_memory.hpp"

#include <cerrno>
#include <sys/resource.h>

namespace {
using namespace halo2::native_campaign_ai_behavior_score_detail;

void require(bool valid, const char *reason) {
    if (!valid) throw std::runtime_error(reason);
}

void boot_scratch(SourceRuntimeMemory &memory) {
    SourceRuntimeMemory cold;
    mount_native_tu15_arena_data(cold);
    cold.mount(0x100a000u, std::vector<std::byte>(0x1000u), SourceRuntimeMemory::Access::ReadWrite,
        "owned queue startup frame");
    const SourcePhysicsWorldRuntimeServices no_lower;
    const SourcePhysicsContactRecordObserver quiet;
    Frame frame(cold, quiet, no_lower, SourcePhysicsContactImage::TitleUpdate15);
    frame.gp[4] = 0x100a800u;
    NativeSynchronization resources({0x31u, 0x34u});
    const auto operations = resources.services();
    struct CreateThreadBoundary {};
    auto dispatch = [&](Frame &state, Word target, Word site) {
        const auto sp = state.gp[4];
        require(r(cold, sp, 4u) == site + 5u, "scratch startup lost its original call frame");
        if (target == 0x2dc0b6u && site == 0x1234fdu) throw CreateThreadBoundary{};
        if (target == 0x2e02eau && (site == 0x12349eu || site == 0x1234aeu)) {
            const auto created = operations.create_mutex(false);
            require(!created.error, "could not create native mutex for scratch startup");
            state.gp[0] = created.handle;
            state.gp[4] += 16u;
        } else if (target == 0x2e0269u && site == 0x1234c3u) {
            const auto created = operations.create_semaphore(0, 150);
            require(!created.error, "could not create native semaphore for scratch startup");
            state.gp[0] = created.handle;
            state.gp[4] += 20u;
        } else throw std::runtime_error("unexpected native scratch startup resource");
    };
    bool reached = false;
    try { native_campaign_cache_queue_startup_tu15::start_queue(frame, dispatch); }
    catch (const CreateThreadBoundary &) { reached = true; }
    require(reached && r(cold, 0x50eba0u, 4u) == 0u && r(cold, 0x50eba4u, 4u) == 0x506ba0u &&
        r(cold, 0x50eba8u, 4u) == 0x8000u, "real native queue startup did not publish the original scratch extent");
    memory.mount(0x50eba0u, cold.view(0x50eba0u, 12u), SourceRuntimeMemory::Access::ReadWrite,
        "published native queue scratch descriptor");
    memory.mount(0x506ba0u, cold.view(0x506ba0u, 0x8000u), SourceRuntimeMemory::Access::ReadWrite,
        "live native queue scratch storage");
}

struct FileLimit {
    struct rlimit before{};
    bool active;
    explicit FileLimit(std::size_t bytes) : active(bytes != 0) {
        if (active) {
            require(getrlimit(RLIMIT_FSIZE, &before) == 0, "cannot read native file limit");
            auto limit = before;
            limit.rlim_cur = bytes;
            require(setrlimit(RLIMIT_FSIZE, &limit) == 0, "cannot set owned short-write control");
        }
    }
    ~FileLimit() { if (active) (void)setrlimit(RLIMIT_FSIZE, &before); }
};

void compare(const json &row) {
    SourceRuntimeMemory memory;
    boot_scratch(memory);
    for (const auto &entry : row.at("banks"))
        memory.mount(entry.at(0), unhex(entry.at(1)), SourceRuntimeMemory::Access::ReadWrite, "original writer input");
    const auto scratch = unhex(row.at("dirty_scratch"));
    memory.write(0x506ba0u, scratch);
    const bool unsigned_request = row.value("unsigned", false);
    if (!unsigned_request) {
        std::ifstream payload(row.at("payload_path").get<std::string>(), std::ios::binary);
        std::vector<std::byte> bytes(row.at("payload_size").get<std::size_t>());
        require(bool(payload.read(reinterpret_cast<char *>(bytes.data()), bytes.size())), "cannot read owned writer fixture inputs");
        memory.mount(row.at("payload_at"), bytes, SourceRuntimeMemory::Access::ReadOnly, "owned authored save buffer");
    }
    const auto slot = row.at("context_address").get<Word>();
    const auto fs = row.at("fs").get<Word>();
    const std::filesystem::path directory(row.at("host_directory").get<std::string>());
    NativeCampaignCheckpointProfileFileTu15 profile(memory, row.at("source_directory").get<std::string>(), directory);

    bool allocated = false;
    unsigned allocations = 0, releases = 0;
    SourcePhysicsWorldRuntimeServices heap;
    heap.required_owner = [&](auto &bank, const auto &call, auto &abi, const auto &) {
        const auto sp = abi.gp[4];
        require(&bank == &memory && !call.tail && r(bank, sp, 4u) == call.instruction + 5u &&
            r(bank, sp + 4u, 4u) == r(bank, 0x56ee28u, 4u) && !r(bank, sp + 8u, 4u),
            "writer signature heap frame differs");
        if (call.instruction == 0x2db434u && call.target == 0x2de70eu) {
            require(!allocated && slot && r(bank, sp + 12u, 4u) == 0x7cu, "invalid writer signature allocation");
            memory.mount(slot, std::vector<std::byte>(0x7cu), SourceRuntimeMemory::Access::ReadWrite,
                "test-owned writer signature allocation");
            allocated = true;
            ++allocations;
            abi.gp[0] = slot;
        } else if (call.instruction == 0x2db448u && call.target == 0x2dee89u) {
            require(allocated && r(bank, sp + 12u, 4u) == slot, "writer signature retired a different allocation");
            memory.release(slot);
            allocated = false;
            ++releases;
            abi.gp[0] = 1u;
        } else throw std::runtime_error("unexpected writer signature heap operation");
        abi.gp[4] += 16u;
    };

    auto calls = json::array();
    auto stores = json::array();
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = [&](auto &bank, const auto &call, auto &child, const auto &observe) {
        const auto sp = child.gp[4];
        auto entry = json::array({call.instruction, call.target});
        if (call.target == 0x2dc378u) entry.push_back(r(bank, sp + 8u, 4u));
        if (call.target == 0x2dc21eu) entry.push_back(r(bank, sp + 12u, 4u));
        calls.push_back(entry);
        if (profile.try_call(bank, call, child, observe)) return;
        if (!unsigned_request && native_campaign_checkpoint_signed_signature_tu15(bank, call, child, *child.floating_point, heap, observe)) return;
        throw std::runtime_error("writer escaped its actual file or signature providers");
    };
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        if (store.instruction >= 0x2b7820u && store.instruction < 0x2b7bbcu)
            stores.push_back(json::array({store.instruction, store.address, hex(store.written)}));
    };

    FileLimit limit(row.at("short_limit"));
    for (const auto &phase : row.at("phases")) {
        calls.clear();
        stores.clear();
        const auto &before = phase.at("before");
        const auto &after = phase.at("after");
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp = before.at("gp").get<decltype(abi.gp)>();
        abi.eflags = before.at("flags");
        abi.x87_status = before.at("fp")[1];
        abi.fs_base = fs;
        const SourcePhysicsFactoryFloatingPoint fp{before.at("fp")[0], before.at("fp")[2]};
        abi.floating_point = fp;
        const auto xmm = unhex(before.at("xmm"));
        std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
        memory.write(abi.gp[4], unhex(phase.at("initial_args")));
        native_campaign_checkpoint_signed_write_worker_tu15(memory, abi, fp, services, observe);
        require(calls == phase.at("calls"), "native writer used different file or signature operations");
        if (stores != phase.at("stores")) {
            const auto &expected = phase.at("stores");
            std::size_t i = 0;
            while (i < stores.size() && i < expected.size() && stores[i] == expected[i]) ++i;
            throw std::runtime_error("different ordered writer store " + std::to_string(i) + " native " +
                (i < stores.size() ? stores[i].dump() : "end") + " original " +
                (i < expected.size() ? expected[i].dump() : "end"));
        }
        const auto gp = after.at("gp").get<decltype(abi.gp)>();
        for (const auto index : {0u, 3u, 4u, 5u, 6u, 7u})
            require(abi.gp[index] == gp[index], "native writer returned different nonvolatile state or return value");
        require((abi.eflags & 0x8d5u) == (after.at("flags").get<Word>() & 0x8d5u) &&
            abi.x87_status == after.at("fp")[1].get<unsigned>() &&
            std::ranges::equal(std::as_bytes(std::span(abi.xmm)), unhex(after.at("xmm"))),
            "native writer returned different defined flags or FP state");
        for (const auto &region : phase.at("retained")) {
            const auto expected = unhex(region.at(1));
            require(std::ranges::equal(memory.view(region.at(0), expected.size()), expected),
                "native writer retained different request, state, scratch, or signature bytes");
        }
        const auto expected_header = unhex(phase.at("file_header"));
        std::ifstream file(directory / "auxilary.bin", std::ios::binary);
        std::vector<std::byte> header(expected_header.size());
        require(bool(file.read(reinterpret_cast<char *>(header.data()), header.size())) && header == expected_header,
            "on-disk checkpoint header differed at the original callback return");
    }
    const unsigned contexts = unsigned_request ? 0u : 1u;
    require(profile.quiescent() && !allocated && allocations == contexts && releases == contexts,
        "checkpoint write did not close its real file or used unexpected signature contexts");
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto cases = json::parse(input);
    unsigned passes = 0;
    for (const auto &row : cases) try {
        compare(row);
        passes += row.at("phases").size();
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << cases.size() << " real checkpoint writes across " << passes << " matching worker callbacks\n";
}
