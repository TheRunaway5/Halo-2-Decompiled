#include "checkpoint_signed_payload_comparison_memory.hpp"

#include "halo2/native_campaign_checkpoint_signed_file_tu15.hpp"
#include "halo2/native_campaign_checkpoint_signed_signature_tu15.hpp"

#include <cstdio>
#include <filesystem>
#include <memory>

namespace {
using physics_step_detail::r;
using physics_step_detail::w;
using Word = std::uint32_t;

void expect(bool value, const char *message) {
    if (!value) throw std::runtime_error(message);
}

SourcePhysicsWorldRuntimeAbi load(const json &before) {
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = before.at("gp").get<decltype(abi.gp)>();
    abi.eflags = before.at("flags");
    abi.fs_base = before.at("fs_base");
    abi.x87_status = before.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{before.at("fp")[0], before.at("fp")[2]};
    const auto xmm = unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    return abi;
}

void compare_stores(const json &stores, const json &expected) {
    if (stores == expected) return;
    std::size_t index = 0;
    while (index < stores.size() && index < expected.size() && stores[index] == expected[index]) ++index;
    throw std::runtime_error("ordered worker store " + std::to_string(index) + " native " +
        (index < stores.size() ? stores[index].dump() : "end") + " original " +
        (index < expected.size() ? expected[index].dump() : "end"));
}

void compare(const json &fixture) {
    const auto request_at = fixture.at("request_at").get<Word>();
    const auto state = fixture.at("output_state").get<Word>();
    const auto slot = fixture.at("heap_slot").get<Word>();
    Memory memory;
    for (const auto &bank : fixture.at("initial")) {
        auto contents = bank.at(1).is_null() ? std::vector<std::byte>(bank.at(2).get<unsigned>(), std::byte{0x89}) :
            unhex(bank.at(1));
        memory.banks.emplace(bank.at(0), std::move(contents));
    }
    using File = std::unique_ptr<std::FILE, decltype(&std::fclose)>;
    File file(nullptr, &std::fclose);
    const std::filesystem::path path(fixture.at("profile_path").get<std::string>());
    auto operations = json::array();
    auto signature_calls = json::array();
    auto stores = json::array();
    bool active_context = false;
    unsigned allocations = 0, releases = 0;
    const SourcePhysicsContactRecordObserver observe = [&](const auto &event) {
        if (event.instruction < 0x2b74d0u || event.instruction >= 0x2b777fu) return;
        const bool handle = event.instruction == 0x2b7730u || event.instruction == 0x2b7744u ||
            event.instruction == 0x2b7669u || event.instruction == 0x2b756cu || event.instruction == 0x2b75c2u;
        if (handle) expect(r(memory, event.address, 4u) == slot && active_context, "signed context is absent from its real allocation");
        stores.push_back(json::array({event.instruction, event.address, handle ? "signed-context" : hex(event.written)}));
    };
    SourcePhysicsWorldRuntimeServices heap;
    heap.required_owner = [&](auto &bank, const auto &call, auto &abi, const auto &) {
        const auto stack = abi.gp[4];
        expect(&bank == &memory && !call.tail && r(bank, stack + 8, 4) == 0u &&
            r(bank, stack, 4) == call.instruction + 5u && r(bank, stack + 4, 4) == r(bank, 0x56ee28u, 4),
            "invalid signed file test heap frame");
        if (call.target == 0x2de70eu && call.instruction == 0x2db434u) {
            expect(!active_context && r(bank, stack + 12u, 4) == 0x7cu, "duplicate or invalid signed context allocation");
            active_context = true;
            ++allocations;
            abi.gp[0] = slot;
        } else if (call.target == 0x2dee89u && call.instruction == 0x2db448u) {
            expect(active_context && r(bank, stack + 12u, 4) == slot, "wrong signed context release");
            active_context = false;
            ++releases;
            abi.gp[0] = 1u;
        } else {
            throw std::runtime_error("unexpected signed heap operation");
        }
        abi.gp[4] += 16u;
    };

    constexpr Word handle = 0x70u;
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = [&](auto &bank, const auto &call, auto &abi, const auto &note) {
        const auto sp = abi.gp[4];
        const auto arg = [&](unsigned index) { return r(bank, sp + index * 4u, 4u); };
        expect(&bank == &memory && !call.tail && arg(0) == call.instruction + 5u, "invalid profile call frame");
        if (native_campaign_checkpoint_signed_signature_tu15(bank, call, abi, *abi.floating_point, heap, note)) {
            signature_calls.push_back(json::array({call.target, call.instruction + 5u}));
            return;
        }
        if (call.target == 0x2dc640u && call.instruction == 0x2b76e3u) {
            const auto source = unhex(fixture.at("source_name"));
            std::vector<std::byte> actual(source.size() + 1);
            memory.read(arg(1), actual);
            expect(!file && std::ranges::equal(source, std::span(actual).first(source.size())) && actual.back() == std::byte{0} &&
                arg(2) == 0x80000000u && !arg(3) && !arg(4) && arg(5) == 4u && !arg(6) && !arg(7), "invalid signed file open");
            file.reset(std::fopen(path.c_str(), "rb"));
            expect(bool(file), "native signed fixture could not open");
            operations.push_back(json::array({"open", 0, true}));
            abi.gp[0] = handle;
            abi.gp[4] += 32u;
        } else if (call.target == 0x2dc131u) {
            const auto count = arg(3);
            expect(file && arg(1) == handle && !arg(5), "invalid signed file read");
            std::vector<std::byte> bytes(count);
            const auto size = count ? std::fread(bytes.data(), 1u, count, file.get()) : 0u;
            expect(!std::ferror(file.get()), "native signed fixture read error");
            if (size) memory.write(arg(2), std::span(bytes).first(size));
            w(memory, {}, 0x2dc1ebu, arg(4), 4u, Word(size));
            operations.push_back(json::array({"read", count, size}));
            abi.gp[0] = 1u;
            abi.gp[4] += 24u;
        } else if (call.target == 0x2dc378u) {
            const auto position = arg(2);
            expect(file && arg(1) == handle && !arg(3) && !arg(4), "invalid signed file seek");
            expect(std::fseek(file.get(), long(position), SEEK_SET) == 0 && std::ftell(file.get()) == long(position),
                "native signed fixture seek error");
            operations.push_back(json::array({"seek", position}));
            abi.gp[0] = position;
            abi.gp[4] += 20u;
        } else if (call.target == 0x2dbe2au && call.instruction == 0x2b75b3u) {
            expect(file && arg(1) == handle, "invalid signed file close");
            expect(std::fclose(file.release()) == 0, "native signed fixture close error");
            operations.push_back(json::array({"close"}));
            abi.gp[0] = 1u;
            abi.gp[4] += 8u;
        } else {
            throw std::runtime_error("unexpected signed worker file service");
        }
    };

    for (const auto &row : fixture.at("phases")) {
        auto abi = load(row.at("before"));
        // A new original worker caller supplies the packet after each yield.
        // The native payload and signing state remain live across all passes.
        memory.write(abi.gp[4], unhex(row.at("call_args")));
        expect(r(memory, request_at + 0x21u, 1u) == row.at("phase_before"), "different live signed phase");
        stores.clear();
        native_campaign_checkpoint_signed_file_start_tu15(memory, abi, *abi.floating_point, services, observe);
        compare_stores(stores, row.at("stores"));
        const auto after = row.at("after").at("gp").get<std::array<Word, 8>>();
        for (auto index : {0u, 3u, 4u, 5u, 6u, 7u})
            expect(abi.gp[index] == after[index], "native durable worker return state differs");
        expect((abi.eflags & 0xed5u) == (row.at("after").at("flags").get<Word>() & 0xed5u), "different worker return flags");
        expect(abi.x87_status == row.at("after").at("fp")[1] && abi.floating_point->mxcsr == row.at("after").at("fp")[2] &&
            hex(std::as_bytes(std::span(abi.xmm))) == row.at("after").at("xmm").get<std::string>(), "different signed worker FP state");
        expect(r(memory, request_at + 0x21u, 1u) == row.at("phase_after") &&
            r(memory, request_at + 0x14u, 4u) == row.at("transferred") &&
            r(memory, state + 0x108u, 4u) == row.at("progress"), "different signed progress");
    }
    expect(!file && !active_context && allocations == 1u && releases == 1u, "signed worker leaked owned storage");
    expect(operations == fixture.at("file_calls") && signature_calls == fixture.at("signature_calls"), "profile operations differ");
    expect(r(memory, state + 2u, 1u) == unsigned(fixture.at("accepted").get<bool>()), "different signed admission bit");
    expect((r(memory, request_at + 0x18u, 4u) == UINT32_MAX) == (signature_calls.back().at(1) == 0x2b7572u),
        "different signed handle retirement");
    std::vector<std::byte> request(0x22), output(0x10c), header(0x1288), shared(16);
    memory.read(request_at, request);
    std::fill_n(request.begin() + 0x18, 4, std::byte{0});
    memory.read(state, output);
    memory.read(0x1000280u, header);
    memory.read(0x50eba0u, shared);
    expect(hex(request) == fixture.at("request").get<std::string>() && hex(output) == fixture.at("result_state").get<std::string>() &&
        hex(header) == fixture.at("header").get<std::string>() && hex(shared) == fixture.at("shared_descriptor").get<std::string>(),
        "retained signed state differs");
    const auto payload_at = fixture.at("buffer_at").get<Word>();
    const auto payload_bytes = fixture.at("buffer_bytes").get<unsigned>();
    std::vector<std::byte> expected(payload_bytes);
    std::ifstream source(fixture.at("buffer_expected").get<std::string>(), std::ios::binary);
    source.read(reinterpret_cast<char *>(expected.data()), std::streamsize(expected.size()));
    expect(source.gcount() == std::streamsize(expected.size()) && memory.banks.at(payload_at) == expected,
        "durable payload bytes differ");
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream data(argv[1]);
    const auto rows = json::parse(data);
    std::size_t passes = 0;
    for (const auto &row : rows) try {
        compare(row);
        passes += row.at("phases").size();
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " real signed files, " << passes << " native signed passes\n";
}
