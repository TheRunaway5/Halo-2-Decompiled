#include "halo2/native_campaign_prepared_cache_queue_tu15.hpp"
#include "halo2/native_tu15_arena_data.hpp"
#include "halo2/source_runtime_prepared_cache_tag_file.hpp"
#include "halo2/source_teleporter_tu15.hpp"
#include "campaign/native_campaign_cache_blocking_read_tu15.hpp"
#include "campaign/native_campaign_cache_read_submission_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <openssl/sha.h>

namespace {
using namespace halo2;
using nlohmann::json;
using physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using File = SourceRuntimePreparedCacheTagFile;

constexpr Word stack = 0x0100f000u, locale = 0x01005000u, registry = 0x566ad8u, selected = 0x569af0u;
constexpr Word first_file_handle = 0xf6800001u, active_handle = 0xf6800010u, record_size = 0x804u;
constexpr Word partition = 0x4f2cf0u, lower = 0x4f2cfcu, upper = 0x4f2d10u, physical_slot = 3u;
constexpr Word physical = 0x055e0000u, ram = 0x855e0000u, room = 0x20000u, none = 0xffffffffu;
constexpr SourcePhysicsFactoryFloatingPoint fp{0x27fu, 0x1f80u};
constexpr std::byte sentinel{0xa6};

void check(bool condition, const char *description) {
    if (!condition) throw std::runtime_error(description);
}

Word word(const SourceRuntimeMemory &bank, Word address, unsigned width = 4) {
    return physics_step_detail::r(bank, address, width);
}

void put(SourceRuntimeMemory &bank, Word address, Word value) {
    physics_step_detail::w(bank, {}, 0, address, 4, value);
}

std::vector<std::byte> read_bytes(const std::filesystem::path &path, Word offset, Word size) {
    if (!size) return {};
    std::ifstream file(path, std::ios::binary);
    std::vector<std::byte> original(size);
    file.seekg(offset);
    file.read(reinterpret_cast<char *>(original.data()), size);
    check(file.good(), "Could not acquire the actual prepared cache bytes");
    return original;
}

std::string digest(std::span<const std::byte> bytes) {
    std::array<unsigned char, SHA256_DIGEST_LENGTH> result{};
    check(SHA256(reinterpret_cast<const unsigned char *>(bytes.data()), bytes.size(), result.data()) != nullptr,
          "Cannot fingerprint prepared locale bytes");
    std::string text;
    for (const auto byte : result) {
        constexpr char digits[] = "0123456789abcdef";
        text += digits[byte >> 4];
        text += digits[byte & 15u];
    }
    return text;
}

File::Header retained_header(const std::filesystem::path &path) {
    // Reuse the real prepared header producer. This fixture's two backing
    // spans supply only its extent fields. Locale bytes come from the reads.
    SourceRuntimeCacheTagImage tags;
    tags.index = 0x90000000u;
    tags.reservation_bytes = 0x2000u;
    tags.regions = {{tags.index, read_bytes(path, 0, 512)}, {tags.index + 0x1000u, read_bytes(path, 512, 512)}};
    const auto name = path.stem().string();
    return SourceRuntimePreparedCacheTagStream(tags).registry_header(
        "d:\\maps\\" + name + ".map", name, "scenarios\\" + name, name == "07b_forerunnership" ? 0 : 1);
}

struct Request {
    Word site, encoded_offset, offset, size, destination, file_slot;
    std::filesystem::path file_path;
    std::vector<std::byte> bytes;
};

std::array<Request, 2> requests(const json &fixture) {
    std::array<Request, 2> result{};
    for (std::size_t i = 0; i != result.size(); ++i) {
        const auto &original = fixture.at("reads").at(i);
        const auto encoded = original.at("offset").get<Word>();
        const Word offset = encoded & 0x3fffffffu;
        const auto size = original.at("requested").get<Word>();
        auto path = std::filesystem::path(original.at("file").get<std::string>());
        auto bytes = read_bytes(path, offset, size);
        check(digest(bytes) == original.at("sha256").get<std::string>(),
              "Borrowed sector bytes differ from the unchanged original worker");
        result[i] = {original.at("site"), encoded, offset, size, original.at("destination"), original.at("file_slot"),
                     std::move(path), std::move(bytes)};
    }
    return result;
}

std::array<File::ResourceRange, 2> ranges(const std::array<Request, 2> &request) {
    return {{{request[0].offset, request[0].bytes}, {request[1].offset, request[1].bytes}}};
}

template<class Action>
void rejects(Action action, const char *why) {
    try { action(); }
    catch (const FormatError &) { return; }
    throw std::runtime_error(why);
}

void verify_file(const json &fixture, const File::Header &header, const std::array<Request, 2> &parts) {
    File file(header, ranges(parts));
    constexpr Word address = 0x04000000u;
    const auto offset = parts[0].offset;
    const auto size = parts[1].offset + parts[1].size - offset;
    const auto actual = read_bytes(parts[0].file_path, offset, size);
    SourceRuntimeMemory bank;
    bank.mount(address, std::vector<std::byte>(size + 1u, sentinel), SourceRuntimeMemory::Access::ReadWrite,
               "read-only prepared extent test destination");
    check(file.file_size() == offset + size && Bytes(file.header()).u32(8) == file.file_size(),
          "Prepared resource view and its actual registry length differ");
    check(file.read_at(bank, offset, address, size + 1u) == size && !file.position() &&
          std::ranges::equal(bank.view(address, size), actual) && bank.view(address + size, 1)[0] == sentinel,
          "Cross-sector read changed authored overlap, EOF, or cursor behavior");
    rejects([&] { file.read_at(bank, offset - 1u, address, 2u); }, "Prepared view admitted an unowned file gap");
    check(std::ranges::equal(bank.view(address, size), actual), "Rejected gap read modified the destination");
    if (fixture.at("overlap") != 0) {
        auto corrupt = parts[1].bytes;
        corrupt[0] ^= std::byte{1};
        auto spans = ranges(parts);
        spans[1].bytes = corrupt;
        rejects([&] { File wrong(header, spans); }, "Prepared view accepted conflicting bytes in an overlap");
    }
}

enum class Fault { none, active, effective };

struct OpenFile {
    Word slot, handle;
    File file;
};

std::vector<OpenFile> open_files(const std::array<Request, 2> &parts) {
    std::vector<OpenFile> files;
    for (const auto &part : parts) {
        if (std::ranges::find(files, part.file_slot, &OpenFile::slot) != files.end()) continue;
        std::array<File::ResourceRange, 2> owned{};
        std::size_t count = 0;
        for (const auto &read : parts) {
            if (read.file_slot != part.file_slot) continue;
            check(read.file_path == part.file_path, "Effective registry slot has inconsistent file paths");
            owned[count++] = {read.offset, read.bytes};
        }
        files.push_back({part.file_slot, first_file_handle + part.file_slot, File(retained_header(part.file_path), owned)});
    }
    return files;
}

unsigned verify_worker(const json &fixture, const std::array<Request, 2> &parts, Fault fault) {
    const Word active_slot = fixture.at("active_slot");
    const auto active_record = registry + active_slot * record_size;
    const auto descriptor = fixture.at("descriptor").get<std::array<Word, 7>>();
    const Word return_site = fixture.at("return_site");
    auto files = open_files(parts);
    std::vector<NativeCampaignPreparedCacheFileTu15> bindings;
    SourceRuntimeMemory bank;
    mount_native_tu15_arena_data(bank);
    bank.mount(0x48c920u, std::array<std::byte, 4>{}, SourceRuntimeMemory::Access::ReadWrite, "locale worker TLS index");
    bank.mount(0x01000000u, std::vector<std::byte>(0x10000u), SourceRuntimeMemory::Access::ReadWrite, "locale caller stack");
    bank.mount(registry, std::vector<std::byte>(6 * record_size + 4u), SourceRuntimeMemory::Access::ReadWrite, "cache registry");
    bank.reserve(ram, room, 4096u, "physical locale bank");
    bank.write(active_record + 4u, retained_header(fixture.at("active_file").get<std::string>()));
    put(bank, active_record, active_handle);
    for (auto &file : files) {
        const auto record = registry + file.slot * record_size;
        bank.write(record + 4u, file.file.header());
        put(bank, record, file.handle);
        bindings.push_back({&file.file, file.handle, file.slot});
    }
    put(bank, selected, active_slot);
    put(bank, partition, physical_slot);
    put(bank, lower + 4u * physical_slot, physical);
    put(bank, upper + 4u * physical_slot, physical + room);
    for (std::size_t i = 0; i != descriptor.size(); ++i) put(bank, locale + 4u * i, descriptor[i]);

    // Retired startup queue backing is deliberately nonzero so restoration
    // must preserve the actual preceding owner and its existing records.
    bank.write(0x4ecc38u, std::vector<std::byte>(0x2580u, sentinel));
    put(bank, 0x4ecc24u, 0xf5000001u);
    put(bank, 0x4ecc28u, 0xf3000001u);
    put(bank, 0x4ecc2cu, 0xf3000002u);
    put(bank, 0x4ecc30u, 0xf3000003u);
    put(bank, 0x4ecc34u, 19u);
    put(bank, 0x4ef1b8u, 0x4ecc78u);
    put(bank, 0x4ef1c0u, 31u);
    put(bank, 0x50eba0u, 0x12u);
    put(bank, 0x51db10u, 0x4eccf8u);
    constexpr std::array preserved{
        std::pair{0x4ecc24u,16u}, std::pair{0x4ecc38u,0x2588u}, std::pair{0x50eba0u,12u},
        std::pair{0x51db10u,4u}, std::pair{registry,6u * record_size + 4u},
    };
    std::array<std::vector<std::byte>, preserved.size()> saved;
    for (std::size_t i = 0; i != preserved.size(); ++i) {
        const auto before = bank.view(preserved[i].first, preserved[i].second);
        saved[i].assign(before.begin(), before.end());
    }
    const auto worker_gap = bank.find_unowned_range(0x60100000u, 0x61000000u, 0x10000u, 4096u);

    SourcePhysicsWorldRuntimeAbi startup{};
    startup.gp[4] = stack;
    startup.eflags = 2u;
    startup.floating_point = fp;
    put(bank, stack, return_site);
    unsigned protections = 0, submitted = 0, waits = 0, completed = 0;
    json ordered = json::array();
    bool damaged_registry = false, rejected = false;
    try {
        NativeCampaignPreparedCacheQueueTu15 queue(bank, bindings, active_slot, startup, fp);
        auto caller = startup;
        caller.gp = {0x91213500u, 0x91213635u, 0x9121376au, 0x9121389fu, stack, 0x91213b09u, 0x91213c3eu, locale};
        put(bank, stack, return_site);
        const auto original = caller;
        SourcePhysicsContactRuntimeServices services;
        const SourcePhysicsContactRecordObserver observer = [&](const auto &event) {
            const auto pc = event.instruction;
            if (pc == 0x1a9e28u || pc == 0x1a9e4cu || pc == 0x1a9e98u || pc == 0x1a9eb9u || pc == 0x1a9ed6u)
                ordered.push_back(pc);
        };
        services.required_owner = [&](auto &memory, const auto &call, auto &abi, const auto &observe) {
            const auto sp = abi.gp[4];
            check(&memory == &bank && !call.tail, "Locale provider escaped its original call or bank");
            if (call.target == 0x2db4cau) {
                const auto frame = fixture.at("protections").at(protections++).get<std::array<Word, 4>>();
                for (std::size_t i = 0; i != frame.size(); ++i)
                    check(word(bank, sp + i * 4u) == frame[i], "Locale protection frame differs from original");
                check(word(bank, upper + 4u * physical_slot) == (frame[1] & 0x7fffffffu),
                      "Locale protection precedes its original upper-bound store");
                if (frame[2]) bank.commit(frame[1], std::vector<std::byte>(frame[2], sentinel));
                abi.gp[4] += 16u;
                return;
            }
            const auto &read = parts.at(completed);
            const auto &effective = *std::ranges::find(files, read.file_slot, &OpenFile::slot);
            const auto effective_record = registry + effective.slot * record_size;
            check(call.target == 0x125870u && call.instruction == read.site && word(bank, sp) == read.site + 5u &&
                  word(bank, sp + 4u) == none && word(bank, sp + 8u) == read.encoded_offset &&
                  abi.gp[2] == read.destination && abi.gp[6] == read.size &&
                  word(bank, locale + 4u * completed) == read.destination && word(bank, selected) == active_slot,
                  "Locale blocking read lost the actual original caller frame");
            WorldState source{bank, observe, services, SourcePhysicsContactImage::TitleUpdate15};
            source.load(abi);
            auto child = [&](WorldState &state, Word owner, Word site) {
                if (owner == 0x1a3b70u && site == 0x125888u) {
                    auto submit = [&](auto &job, Word target, Word at) {
                        const auto args = job.gp[4];
                        check(target == 0x1aab20u && at == 0x1a3bf1u && job.gp[6] == effective.handle &&
                              word(bank, args + 4u) == effective.handle && job.gp[1] == read.offset &&
                              word(bank, args + 12u) == read.offset && word(bank, args + 16u) == 2u &&
                              word(bank, args + 20u) == 6u,
                              "Selector did not submit the effective file handle, 30-bit offset and source priority");
                        auto request = job.save();
                        queue.submit(request);
                        job.load(request);
                        ++submitted;
                    };
                    return native_campaign_cache_read_submission_tu15::submit_read(state, submit);
                }
                check(owner == 0x2dbf74u && site == 0x1258a0u, "Locale reader lost its worker wait");
                if (fault != Fault::none && !damaged_registry) {
                    if (fault == Fault::active) put(bank, selected, active_slot + 1u);
                    else put(bank, effective_record + 12u, effective.file.file_size() + 1u);
                    damaged_registry = true;
                }
                auto waiting = state.save();
                ++waits;
                queue.wait_for_pass(waiting);
                state.load(waiting);
            };
            native_campaign_cache_blocking_read_tu15::read_blocking(source, child);
            abi = source.save();
            check(abi.gp[4] == sp + 12u && (abi.gp[0] & 255u) == 1u && word(bank, sp - 4u) == read.size &&
                  word(bank, sp + 8u, 1) == 1u &&
                  (!read.size || std::ranges::equal(bank.view(read.destination, read.size), read.bytes)),
                  "Native locale worker completion, count, or bytes differ from original");
            check(effective.file.position() == read.offset + read.size, "Actual selected file cursor differs after the read");
            ++completed;
        };
        source_run_teleporter_tu15(bank, 0x1a9df0u, caller, fp, services, observer);
        check(caller.gp[4] == stack + 4u && (caller.gp[0] & 255u) == 1u && caller.gp[3] == original.gp[3] &&
              caller.gp[5] == original.gp[5] && caller.gp[6] == original.gp[6] && caller.gp[7] == locale,
              "Native locale caller return differs");
        queue.finish(2u);
    } catch (const FormatError &) {
        if (fault == Fault::none || !damaged_registry) throw;
        rejected = true;
    }

    const auto failed = fault != Fault::none;
    check(rejected == failed && submitted == (failed ? 1u : 2u) && waits > 0u && completed == (failed ? 0u : 2u),
          "Locale worker accepted the wrong owner or omitted a real read");
    check(word(bank, locale + 0x18u, 1) == (failed ? descriptor[6] & 255u : 1u), "Locale readiness changed at the wrong point");
    if (failed) {
        const auto &file = files.front();
        const auto effective_record = registry + file.slot * record_size;
        const auto unchanged = bank.view(parts[0].destination, parts[0].size);
        check(!file.file.position() && std::ranges::all_of(unchanged, [](auto v) { return v == sentinel; }),
              "Rejected locale worker still read from the prepared file");
        if (fault == Fault::active) {
            check(word(bank, selected) == active_slot + 1u, "Queue rewrote the caller's active registry ordinal");
            put(bank, selected, active_slot);
        } else {
            check(word(bank, effective_record + 12u) == file.file.file_size() + 1u, "Queue rewrote the caller's effective registry header");
            put(bank, effective_record + 12u, file.file.file_size());
        }
    } else {
        check(ordered == fixture.at("original_ordered_stores") && protections == 2u &&
              word(bank, upper + 4u * physical_slot) == (parts[1].destination & 0x7fffffffu),
              "Locale allocation or store order differs from original");
        for (const auto &file : files) {
            const auto &last = parts[1].file_slot == file.slot ? parts[1] : parts[0];
            check(file.file.position() == last.offset + last.size, "A read moved the cursor for a different file handle");
        }
        if (!parts[0].size && !parts[1].size)
            check(!bank.try_read_view(ram + room - 4096, 1), "Zero-length locale reads committed an unused page");
    }
    for (std::size_t i = 0; i != preserved.size(); ++i)
        check(std::ranges::equal(bank.view(preserved[i].first, preserved[i].second), saved[i]),
              "Prepared worker teardown failed to restore prior arena bindings");
    check(word(bank, selected) == active_slot && word(bank, 0x4ecc34u) == 19u + submitted &&
          word(bank, 0x4ef1c0u) == 31u + submitted &&
          bank.find_unowned_range(0x60100000u, 0x61000000u, 0x10000u, 4096u) == worker_gap,
          "Prepared worker teardown lost the active identity, source counters or scratch release");
    return waits;
}
}

int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto fixtures = json::parse(input);
    for (const auto &fixture : fixtures) {
        const auto parts = requests(fixture);
        const auto authored = fixture.at("provenance").get<std::string>() == "authored";
        if (authored) verify_file(fixture, retained_header(parts[0].file_path), parts);
        const auto waits = verify_worker(fixture, parts, Fault::none);
        std::cout << fixture.at("name").get<std::string>() << " worker counts " << parts[0].size << '/' << parts[1].size
                  << ", effective slots " << parts[0].file_slot << '/' << parts[1].file_slot
                  << ", active slot " << fixture.at("active_slot") << ", "
                  << waits << " caller waits\n";
        if (authored && fixture.at("active_slot") != parts[0].file_slot) {
            verify_worker(fixture, parts, Fault::active);
            verify_worker(fixture, parts, Fault::effective);
            std::cout << "shared owner rejected stale active slot and stale effective header\n";
        }
    }
} catch (const std::exception &failure) {
    std::cerr << failure.what() << '\n';
    return 1;
}
