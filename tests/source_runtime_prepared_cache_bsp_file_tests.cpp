#include "halo2/native_campaign_prepared_cache_queue_tu15.hpp"
#include "halo2/native_tu15_arena_data.hpp"
#include "halo2/source_runtime_prepared_cache_tag_file.hpp"
#include "campaign/native_campaign_bsp_cache_load_tu15.hpp"
#include "campaign/native_campaign_cache_blocking_read_tu15.hpp"
#include "campaign/native_campaign_cache_read_submission_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

#include <fstream>
#include <iostream>

namespace {
using namespace halo2;
using physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;

constexpr Word stack = 0x0100f000u, descriptor = 0x01005000u, registry = 0x566ad8u, selected = 0x569af0u;
constexpr Word slot = 3u, handle = 0xf6800001u, registry_record = registry + slot * 0x804u;
constexpr Word startup_queue = 0x4ecc24u, return_site = 0x11ea19u;
constexpr SourcePhysicsFactoryFloatingPoint fp{0x27fu, 0x1f80u};
constexpr std::byte untouched{0xa5};

void check(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

template<class Action>
void rejects(Action action) {
    try { action(); }
    catch (const FormatError &) { return; }
    throw std::runtime_error("Invalid prepared BSP file operation was accepted");
}

void store(std::span<std::byte> bytes, std::size_t at, Word value) {
    for (unsigned i = 0; i < 4; ++i) bytes[at + i] = std::byte(value >> (i * 8));
}

Word load(const SourceRuntimeMemory &bank, Word address, unsigned width = 4) {
    return physics_step_detail::r(bank, address, width);
}

void put(SourceRuntimeMemory &bank, Word address, Word value) {
    physics_step_detail::w(bank, {}, 0, address, 4, value);
}

std::vector<std::byte> file_bytes(std::ifstream &input, std::streamoff offset, std::size_t size) {
    std::vector<std::byte> bytes(size);
    input.seekg(offset);
    input.read(reinterpret_cast<char *>(bytes.data()), bytes.size());
    check(input.good(), "Cannot read the authored stock BSP fixture");
    return bytes;
}

struct Fixture {
    SourceRuntimeCacheBspImage image;
    SourceRuntimePreparedCacheTagFile::Header retained;
};

Fixture load_stock(const char *path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto actual_size = input.tellg();
    const auto header_bytes = file_bytes(input, 0, 0x800);
    const Bytes header(header_bytes);
    check(header.u32(0) == 0x68656164u && header.u32(4) == 8u && header.u32(8) == actual_size &&
          header.u32(0x7fc) == 0x666f6f74u, "Fixture needs an original Xbox v8 cache");
    const auto index_offset = header.u32(0x10), index_size = header.u32(0x14), metadata_size = header.u32(0x18);
    const auto file_tags = file_bytes(input, index_offset, std::uint64_t(index_size) + metadata_size);
    const Bytes tags(file_tags);
    const auto resident_base = tags.u32(0) - 32u;
    const auto table = tags.u32(8) - resident_base;
    const auto resident_metadata = tags.u32(table + 8u);
    const auto scenario_rank = tags.u32(12) & 0xffffu;
    const auto scenario = table + scenario_rank * 16u;
    check(tags.u32(scenario) == 0x73636e72u, "Stock tag table has no declared scenario");
    const auto metadata_offset = [&](Word address) { return index_size + (address - resident_metadata); };
    const auto scenario_root = metadata_offset(tags.u32(scenario + 8u));
    check(tags.u32(scenario_root + 0x210u) == 1u, "Stock introduction map BSP count differs");
    const auto mapping_address = tags.u32(scenario_root + 0x214u);
    const auto mapping = tags.slice(metadata_offset(mapping_address), 0x44);
    const Bytes fields(mapping);
    Fixture result;
    result.image.mapping = mapping_address;
    result.image.index = 0;
    result.image.file_offset = fields.u32(0);
    result.image.bsp = fields.u32(0x14);
    result.image.lightmap = fields.u32(0x1c);
    std::ranges::copy(mapping, result.image.mapping_bytes.begin());
    result.image.region = {fields.u32(8), file_bytes(input, result.image.file_offset, fields.u32(4))};
    check(result.image.file_offset == 0x381a000u && result.image.region.address == 0x80091000u &&
          result.image.region.bytes.size() == 0x297000u && result.image.bsp == 0xec4d0ad5u &&
          result.image.lightmap == 0xec4b0ad3u, "Stock introduction mapping identity differs");

    SourceRuntimeCacheTagImage tag_image;
    tag_image.index = resident_base;
    tag_image.reservation_bytes = header.u32(0x1c);
    tag_image.regions = {{resident_base, {file_tags.begin(), file_tags.begin() + index_size}},
                         {resident_metadata, {file_tags.begin() + index_size, file_tags.end()}}};
    result.retained = SourceRuntimePreparedCacheTagStream(tag_image).registry_header(
        "d:\\maps\\00a_introduction.map", "00a_introduction", "scenarios\\solo\\00a_introduction\\00a_introduction", 0);
    return result;
}

Word transfer_size(const Fixture &fixture) {
    return (Word(fixture.image.region.bytes.size()) + 511u) & ~511u;
}

void verify_file(const Fixture &fixture) {
    SourceRuntimePreparedCacheTagFile file(fixture.image, fixture.retained);
    const auto offset = fixture.image.file_offset;
    const auto logical = Word(fixture.image.region.bytes.size());
    const auto rounded = transfer_size(fixture);
    auto expected_header = fixture.retained;
    store(expected_header, 8, offset + rounded);
    check(file.header() == expected_header && file.file_size() == offset + rounded,
          "Prepared BSP header changed outside its exact file size");
    SourceRuntimeMemory bank;
    constexpr Word destination = 0x04000000u;
    bank.mount(destination, std::vector<std::byte>(rounded + 1u, untouched), SourceRuntimeMemory::Access::ReadWrite,
               "prepared BSP file comparison destination");
    check(file.read_at(bank, 0, destination, expected_header.size()) == expected_header.size() &&
          std::ranges::equal(bank.view(destination, expected_header.size()), expected_header) && !file.position(),
          "Prepared BSP registry header read differs");
    const auto before = std::vector(bank.view(destination, 8).begin(), bank.view(destination, 8).end());
    if (offset > expected_header.size()) {
        check(file.seek(offset - 1u), "Prepared BSP gap seek failed");
        rejects([&] { file.read(bank, destination, 2); });
        rejects([&] { file.read_at(bank, expected_header.size() - 1u, destination, 2); });
        check(file.position() == offset - 1u && std::ranges::equal(bank.view(destination, 8), before),
              "Rejected sparse read changed destination or position");
    } else {
        check(file.read_at(bank, offset - 1u, destination, 2) == 2 &&
              bank.view(destination, 2)[0] == expected_header.back() &&
              bank.view(destination, 2)[1] == fixture.image.region.bytes.front(),
              "Adjacent prepared BSP read cannot cross its registry header");
    }
    check(file.seek(offset) && file.read(bank, destination, rounded + 1u) == rounded &&
          std::ranges::equal(bank.view(destination, logical), fixture.image.region.bytes) &&
          std::ranges::all_of(bank.view(destination + logical, rounded - logical), [](auto b) { return b == std::byte{}; }) &&
          bank.view(destination + rounded, 1)[0] == untouched && file.position() == file.file_size(),
          "Prepared BSP read differs from its bytes, zero tail, or EOF");
    check(file.read(bank, destination + rounded, 1) == 0 && bank.view(destination + rounded, 1)[0] == untouched,
          "EOF modified the destination");
    check(rounded == logical || (file.read_at(bank, offset + logical, destination, 1) == 1 &&
          bank.view(destination, 1)[0] == std::byte{}), "BSP tail cannot be read independently");
}

struct AfterRead {};

unsigned verify_worker(const Fixture &fixture, bool short_read) {
    SourceRuntimePreparedCacheTagFile file(fixture.image, fixture.retained);
    const auto &image = fixture.image;
    const auto logical = Word(image.region.bytes.size());
    const auto transfer = transfer_size(fixture);
    const auto requested = transfer + (short_read ? 512u : 0u);
    const auto destination = image.region.address;

    SourceRuntimeMemory bank;
    mount_native_tu15_arena_data(bank);
    bank.mount(0x48c920u, std::array<std::byte, 4>{}, SourceRuntimeMemory::Access::ReadWrite, "worker TLS index");
    bank.mount(0x01000000u, std::vector<std::byte>(0x10000u), SourceRuntimeMemory::Access::ReadWrite, "BSP caller stack");
    bank.mount(registry, std::vector<std::byte>(6u * 0x804u + 4u), SourceRuntimeMemory::Access::ReadWrite,
               "BSP cache registry");
    bank.mount(destination, std::vector<std::byte>(requested + 1u, untouched), SourceRuntimeMemory::Access::ReadWrite,
               "BSP sector backing");
    bank.mount(0x47c72cu, std::array<std::byte, 4>{}, SourceRuntimeMemory::Access::ReadWrite, "unsigned BSP policy");
    auto mapping = image.mapping_bytes;
    if (short_read) store(mapping, 4, requested);
    bank.write(descriptor, mapping);
    put(bank, startup_queue, 0xf5000001u);
    put(bank, 0x4ecc30u, 0xf3000003u);
    put(bank, 0x4ef1b8u, 0x4ecc38u);
    put(bank, registry_record, handle);
    bank.write(registry_record + 4u, file.header());
    put(bank, selected, slot);

    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp[4] = stack;
    abi.eflags = 2u;
    abi.floating_point = fp;
    put(bank, stack, return_site);
    unsigned waits = 0u;
    bool reached_signature = false;
    Word read_stack = 0u;
    NativeCampaignPreparedCacheQueueTu15 queue(bank, file, handle, slot, abi, fp);
    SourcePhysicsWorldRuntimeServices services;
    SourcePhysicsContactRecordObserver observer;

    auto read_services = [&](WorldState &state, Word target, Word site) {
        if (target == 0x1a3b70u && site == 0x125888u) {
            auto submit = [&](auto &child, Word owner, Word call) {
                check(owner == 0x1aab20u && call == 0x1a3bf1u && child.gp[6] == handle &&
                      child.gp[1] == image.file_offset, "BSP request lost its effective selected file");
                auto request = child.save();
                queue.submit(request);
                child.load(request);
            };
            return native_campaign_cache_read_submission_tu15::submit_read(state, submit);
        }
        check(target == 0x2dbf74u && site == 0x1258a0u, "BSP reader lost its worker yield");
        auto pending = state.save();
        ++waits;
        queue.wait_for_pass(pending);
        state.load(pending);
    };
    auto dispatch = [&](WorldState &state, Word target, Word site) {
        if (target == 0x125870u && site == 0x1255e7u) {
            read_stack = state.gp[4];
            check(load(bank, read_stack) == 0x1255ecu && load(bank, read_stack + 4u) == 0xffffffffu &&
                  load(bank, read_stack + 8u) == image.file_offset && state.gp[2] == destination &&
                  state.gp[6] == requested, "BSP caller changed its original request frame");
            native_campaign_cache_blocking_read_tu15::read_blocking(state, read_services);
            check(state.gp[4] == read_stack + 12u && (state.gp[0] & 0xffu) == (short_read ? 0u : 1u) &&
                  load(bank, read_stack - 4u) == transfer && load(bank, read_stack + 8u, 1) == 1u,
                  "BSP blocking result or original count/completion differs");
            return;
        }
        check(target == 0x21b630u && site == 0x125664u && !short_read &&
              load(bank, state.gp[4]) == 0x125669u, "BSP reader lost its signature decision boundary");
        throw AfterRead{};
    };
    physics_step_detail::FpScope stable_fp(fp);
    WorldState caller{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    abi.gp[4] = stack;
    abi.gp[0] = descriptor;
    put(bank, stack, return_site);
    caller.load(abi);
    try {
        native_campaign_bsp_cache_load_tu15::BspCacheLoad(caller, dispatch).run();
    } catch (AfterRead) {
        reached_signature = true;
    }
    // The worker can finish more than one retried chunk before the caller
    // reacquires the queue gate. Each caller wait must see worker progress.
    check(reached_signature != short_read && read_stack && waits && waits <= (requested + 0x3ffffu) / 0x40000u,
          "Worker did not reach the expected BSP completion and continuation");
    if (short_read)
        check((caller.gp[0] & 0xffu) == 0 && caller.gp[4] == stack + 4u, "Failed BSP read did not return failure");
    queue.finish(1);
    check(file.position() == file.file_size() && load(bank, 0x4ef1c0u) == 1u &&
          std::ranges::equal(bank.view(destination, logical), image.region.bytes) &&
          std::ranges::all_of(bank.view(destination + logical, transfer - logical), [](auto b) { return b == std::byte{}; }) &&
          std::ranges::all_of(bank.view(destination + transfer, requested - transfer + 1u),
                            [](auto b) { return b == untouched; }), "BSP worker transfer or ownership differs");
    return waits;
}

void invalid_extents(Fixture fixture) {
    auto &image = fixture.image;
    const auto original_offset = image.file_offset;
    for (const auto offset : {0x7ffu, 0x3fffff00u, 0x40000000u, 0x80000000u, 0xc0000000u}) {
        image.file_offset = offset;
        store(image.mapping_bytes, 0, offset);
        rejects([&] { SourceRuntimePreparedCacheTagFile unused(image, fixture.retained); });
    }
    image.file_offset = original_offset;
    rejects([&] { SourceRuntimePreparedCacheTagFile unused(image, fixture.retained); });
    store(image.mapping_bytes, 0, original_offset);
    for (const auto at : {0u, 4u, 8u, 0x10u, 0x7fcu}) {
        auto bad = fixture.retained;
        bad[at] ^= std::byte{1};
        rejects([&] { SourceRuntimePreparedCacheTagFile unused(image, bad); });
    }
    store(image.region.bytes, 0xcu, 0u);
    rejects([&] { SourceRuntimePreparedCacheTagFile unused(image, fixture.retained); });
}
}

int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    const auto stock = load_stock(argv[1]);
    verify_file(stock);
    invalid_extents(stock);
    const auto stock_waits = verify_worker(stock, false);

    auto prepared = stock;
    prepared.image.region.bytes.resize(stock.image.region.bytes.size() - 13u);
    const auto logical = Word(prepared.image.region.bytes.size());
    store(prepared.image.region.bytes, 0, logical);
    store(prepared.image.mapping_bytes, 4, logical);
    verify_file(prepared);
    const auto padded_waits = verify_worker(prepared, false);
    const auto failed_waits = verify_worker(prepared, true);

    auto adjacent = prepared;
    adjacent.image.file_offset = 0x800u;
    store(adjacent.image.mapping_bytes, 0, adjacent.image.file_offset);
    verify_file(adjacent);
    std::cout << "Three prepared BSP file layouts and three original-call-frame worker reads, "
              << stock_waits + padded_waits + failed_waits << " blocking wait cycles\n";
} catch (const std::exception &failure) {
    std::cerr << failure.what() << '\n';
    return 1;
}
