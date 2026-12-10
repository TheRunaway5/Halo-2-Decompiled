#include "halo2/native_campaign_checkpoint_profile_file_tu15.hpp"
#include "halo2/native_campaign_checkpoint_signed_file_tu15.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/source_runtime_memory.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <string_view>
#include <thread>

namespace {
using namespace halo2;
using physics_step_detail::r;
using physics_step_detail::w;
using Word = std::uint32_t;

constexpr Word bank_base = 0x1000000u;
constexpr Word stack = bank_base + 0xf100u, tls = bank_base + 0x100u, tls_row = bank_base + 0x200u;
constexpr Word request = bank_base + 0x1004u, state = bank_base + 0x2200u, destination = bank_base + 0x20000u;
constexpr Word count = stack + 0x5cu;
constexpr Word invalid = UINT32_MAX;
constexpr char directory[] = "e:\\tdata\\title\\saved\\";
constexpr char original_name[] = "e:\\tdata\\title\\saved\\auxilary.bin";
constexpr Word header_bytes = 0x1288u, payload_bytes = 0x10041u, trailer_bytes = 20u;
constexpr Word extent = header_bytes + payload_bytes + trailer_bytes;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x027fu, 0x1f80u};

void check(bool valid, const char *message) {
    if (!valid) throw std::runtime_error(message);
}

std::byte sample(Word offset) { return std::byte((offset * 29u + 37u) & 255u); }

struct Fixture {
    SourceRuntimeMemory memory;
    NativeCampaignCheckpointProfileFileTu15 files;
    std::vector<SourcePhysicsContactRecordStore> stores;

    explicit Fixture(const std::filesystem::path &host) : files(memory, directory, host) {
        memory.mount(bank_base, std::vector<std::byte>(0x40000u, std::byte{0xa5}),
            SourceRuntimeMemory::Access::ReadWrite, "owned original signed worker inputs");
        memory.mount(0x48c920u, std::array<std::byte, 4>{}, SourceRuntimeMemory::Access::ReadOnly, "TLS index");
        put(tls + 4u, tls + 0x40u);
        put(tls + 0x40u, tls_row);
        put(request - 4u, 0x2b74d0u);
        put(request, destination);
        put(request + 4u, header_bytes);
        put(request + 8u, 0u);
        put(request + 0xcu, payload_bytes);
        put(request + 0x10u, invalid);
        put(request + 0x14u, 0u);
        put(request + 0x18u, invalid);
        put(request + 0x1cu, state);
        put(request + 0x20u, 0u);
        put(state, 0u);
        put(state + 0x108u, 0u);
        memory.write(state + 8u, std::as_bytes(std::span(original_name)));
    }

    void put(Word address, Word value) { w(memory, {}, 0, address, 4u, value); }

    Word word(Word address) { return r(memory, address, 4u); }

    SourcePhysicsWorldRuntimeAbi frame(Word site, std::initializer_list<Word> arguments) {
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp[3] = request;
        abi.gp[4] = stack;
        abi.fs_base = tls;
        abi.eflags = 0x202u;
        abi.floating_point = controls;
        put(stack, site + 5u);
        unsigned index = 0;
        for (const auto value : arguments) put(stack + 4u + index++ * 4u, value);
        return abi;
    }

    SourcePhysicsContactRecordObserver observer() {
        return [this](const auto &store) { stores.push_back(store); };
    }

    Word call(Word site, Word target, SourcePhysicsWorldRuntimeAbi abi, Word bytes) {
        stores.clear();
        check(files.try_call(memory, {site, target, false}, abi, observer()), "source file call was not admitted");
        check(abi.gp[4] == stack + bytes, "source file call did not consume its authenticated frame");
        return abi.gp[0];
    }

    SourcePhysicsWorldRuntimeAbi open_frame() {
        return frame(0x2b76e3u, {state + 8u, 0x80000000u, 0u, 0u, 4u, 0u, 0u});
    }

    Word open(Word expected_error, bool success) {
        const auto alias = call(0x2b76e3u, 0x2dc640u, open_frame(), 32u);
        check(word(tls_row + 8u) == expected_error && (alias != invalid) == success && files.quiescent() != success,
            "source profile open returned different TLS, alias, or owner state");
        check(stores.size() == 1u && stores[0].instruction == 0x2dbc7bu, "source profile open lost its TLS store");
        put(request + 0x10u, alias);
        return alias;
    }

    void close(Word alias) {
        check(call(0x2b75b3u, 0x2dbe2au, frame(0x2b75b3u, {alias}), 8u) == 1u && files.quiescent(),
            "source close did not retire its real file");
        put(request + 0x10u, invalid);
    }

    void seek(Word site, Word alias, Word position) {
        check(call(site, 0x2dc378u, frame(site, {alias, position, 0u, 0u}), 20u) == position,
            "real source file seek differed");
    }

    void read(Word site, Word alias, Word address, Word bytes, Word expected, Word offset) {
        auto abi = frame(site, {alias, address, bytes, count, 0u});
        abi.gp[5] = address;
        abi.gp[7] = bytes;
        put(count, invalid);
        check(call(site, 0x2dc131u, abi, 24u) == 1u && word(count) == expected,
            "real source file read or short count differed");
        check(stores.size() == 2u && stores[0].instruction == 0x2dc143u &&
            stores[1].instruction == ((bytes && !expected) ? 0x2dc1f6u : 0x2dc1ebu),
            "source read did not first zero the output count or used a different return branch");
        const auto data = memory.view(address, expected);
        for (Word n = 0; n < expected; ++n) check(data[n] == sample(offset + n), "file payload differed after restart");
    }

    void original_header_handoff() {
        struct SignatureBoundary {};
        SourcePhysicsWorldRuntimeServices services;
        unsigned file_calls = 0;
        services.required_owner = [&](auto &bank, const auto &call, auto &abi, const auto &observe) {
            if (files.try_call(bank, call, abi, observe)) { ++file_calls; return; }
            if (call.instruction == 0x2b7728u && call.target == 0x2e07e5u) throw SignatureBoundary{};
            throw std::runtime_error("Signed worker escaped its real profile/signer boundary");
        };
        auto abi = frame(0x1ab3cbu, {request - 4u, request, 0x22u});
        put(stack, 0x1ab3d0u);
        bool reached = false;
        try { native_campaign_checkpoint_signed_file_start_tu15(memory, abi, controls, services); }
        catch (const SignatureBoundary &) { reached = true; }
        check(reached && file_calls == 2u && !files.quiescent(), "native worker did not reach the real signer boundary");
        check(word(tls_row + 8u) == 183u, "worker open did not publish the original OPEN_ALWAYS existing-file result");
        const auto header = memory.view(destination, header_bytes);
        for (Word n = 0; n < header_bytes; ++n) check(header[n] == sample(n), "worker received different persisted header bytes");
        close(word(request + 0x10u));
    }

    void invalid_open_frames() {
        const auto rejected = [&](SourcePhysicsContactMemory &bank, SourcePhysicsContactRuntimeCall call,
                                  SourcePhysicsWorldRuntimeAbi abi) {
            bool refused = false;
            try { (void)files.try_call(bank, call, abi); }
            catch (const std::invalid_argument &) { refused = true; }
            check(refused && files.quiescent(), "invalid profile frame acquired a real file");
        };
        constexpr SourcePhysicsContactRuntimeCall open_call{0x2b76e3u, 0x2dc640u, false};
        SourceRuntimeMemory foreign;
        rejected(foreign, open_call, open_frame());
        rejected(memory, {open_call.instruction, open_call.target, true}, open_frame());
        auto abi = open_frame();
        put(stack, 0x2b76e9u);
        rejected(memory, open_call, abi);
        abi = open_frame();
        put(stack + 8u, 0xc0000000u);
        rejected(memory, open_call, abi);
        abi = open_frame();
        put(state + 8u, 0x65766173u);
        rejected(memory, open_call, abi);
        memory.write(state + 8u, std::as_bytes(std::span(original_name)));
        bool foreign_thread = false;
        std::thread outsider([&] {
            try { (void)files.try_call(memory, open_call, abi); }
            catch (const std::invalid_argument &) { foreign_thread = true; }
        });
        outsider.join();
        check(foreign_thread && files.quiescent(), "foreign executor acquired the profile file");
        check(!files.try_call(memory, {0x124fc5u, 0x2dc640u, false}, abi), "arena open was captured as a profile file call");
    }
};
} // namespace

int main(int argc, char **argv) try {
    check(argc == 3, "Supply a verification operation and owned profile directory");
    const std::string_view operation(argv[1]);
    const std::filesystem::path host(argv[2]);
    if (operation == "write-fixture") {
        std::ofstream file(host / "auxilary.bin", std::ios::binary | std::ios::trunc);
        std::vector<std::byte> bytes(extent);
        for (Word n = 0; n < extent; ++n) bytes[n] = sample(n);
        file.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        file.close();
        check(bool(file), "owned fixture writer could not persist the file");
        std::cout << "wrote " << extent << " key-independent fixture bytes\n";
        return 0;
    }
    Fixture fixture(host);
    if (operation == "create-missing") {
        fixture.invalid_open_frames();
        check(!std::filesystem::exists(host / "auxilary.bin"), "rejected requests created the file");
        const auto alias = fixture.open(0u, true);
        fixture.read(0x2b7703u, alias, destination, header_bytes, 0u, 0u);
        fixture.close(alias);
        std::cout << "created by native OPEN_ALWAYS, EOF read, six rejected frames\n";
    } else if (operation == "hold") {
        (void)fixture.open(183u, true);
        std::cout << "holding real profile file" << std::endl;
        std::string stop;
        check(bool(std::getline(std::cin, stop)), "profile holder did not receive its retirement signal");
        // Leaving an actual open handle tests destructor retirement.
    } else if (operation == "refuse-sharing") {
        (void)fixture.open(32u, false);
        std::cout << "real profile file sharing respected\n";
    } else if (operation == "refuse-leaf") {
        (void)fixture.open(5u, false);
        std::cout << "linked or nonregular leaf rejected\n";
    } else if (operation == "read-after-restart") {
        fixture.original_header_handoff();
        const auto alias = fixture.open(183u, true);
        fixture.read(0x2b7703u, alias, destination, header_bytes, header_bytes, 0u);
        fixture.seek(0x2b7631u, alias, header_bytes);
        fixture.read(0x2b764bu, alias, destination, payload_bytes, payload_bytes, header_bytes);
        fixture.seek(0x2b7539u, alias, header_bytes + payload_bytes);
        fixture.read(0x2b7554u, alias, stack + 0x2cu, trailer_bytes, trailer_bytes, header_bytes + payload_bytes);
        fixture.seek(0x2b7631u, alias, extent - 4u);
        fixture.read(0x2b764bu, alias, destination, 16u, 4u, extent - 4u);
        fixture.read(0x2b764bu, alias, destination, 16u, 0u, extent);
        check(fixture.call(0x2b7631u, 0x2dc378u, fixture.frame(0x2b7631u, {alias, invalid, 0u, 0u}), 20u) == invalid &&
            fixture.word(tls_row + 8u) == 131u, "negative source seek did not report its original error");
        fixture.close(alias);
        const auto reopened = fixture.open(183u, true);
        check(reopened != alias, "reopening reused a retired source handle");
        fixture.close(reopened);
        std::cout << "fresh process reopened full bytes, original worker reached signature entry, actual short read and EOF\n";
    } else check(false, "Unknown profile verification operation");
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
