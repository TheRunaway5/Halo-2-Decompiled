#include "halo2/source_runtime_prepared_cache_tag_file.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>

namespace {
using namespace halo2;

constexpr auto destination = 0x4000000u;
constexpr auto untouched = std::byte{0xa5};
constexpr auto worker_chunk = 0x40000u;

void check(bool value, const char *description) {
    if (!value) throw std::runtime_error(description);
}

template<class Exception = FormatError, class Action>
void rejects(Action action) {
    try { action(); }
    catch (const Exception &) { return; }
    throw std::runtime_error("Invalid prepared cache file operation was accepted");
}

SourceRuntimeCacheTagImage stock_sections(const std::filesystem::path &path) {
    std::ifstream stock(path, std::ios::binary | std::ios::ate);
    const auto file_size = stock.tellg();
    SourceRuntimePreparedCacheTagFile::Header header{};
    stock.seekg(0);
    stock.read(reinterpret_cast<char *>(header.data()), header.size());
    const Bytes fields(header);
    check(stock.good() && fields.u32(0) == 0x68656164u && fields.u32(4) == 8u &&
          fields.u32(0x7fc) == 0x666f6f74u && fields.u32(8) == file_size, "Stock Xbox cache header differs");
    const auto offset = fields.u32(0x10);
    const auto index_size = fields.u32(0x14);
    const auto metadata_size = fields.u32(0x18);
    const auto reservation = fields.u32(0x1c);
    check(index_size && metadata_size && (index_size | metadata_size) % 512 == 0 &&
          reservation >= std::uint64_t(index_size) + metadata_size &&
          std::uint64_t(offset) + index_size + metadata_size <= fields.u32(8), "Stock tag extents differ");

    SourceRuntimeCacheTagImage image;
    image.index = 0x90000000u;
    image.reservation_bytes = reservation;
    image.regions = {{image.index, std::vector<std::byte>(index_size)},
                     {image.index + reservation - metadata_size, std::vector<std::byte>(metadata_size)}};
    stock.seekg(offset);
    for (auto &region : image.regions) {
        stock.read(reinterpret_cast<char *>(region.bytes.data()), region.bytes.size());
        check(stock.good(), "Failed to read authored stock tag section");
    }
    return image;
}

SourceRuntimeCacheTagImage unaligned_sections(std::size_t index_size, std::size_t metadata_size) {
    SourceRuntimeCacheTagImage image;
    image.index = 0x90000000u;
    image.reservation_bytes = 0x4000u;
    image.regions = {{image.index, std::vector<std::byte>(index_size)},
                     {image.index + 0x2000u, std::vector<std::byte>(metadata_size)}};
    for (auto &region : image.regions)
        for (std::size_t i = 0; i < region.bytes.size(); ++i) region.bytes[i] = std::byte(i * 19u + region.bytes.size());
    return image;
}

unsigned compare_ranges(const SourceRuntimeCacheTagImage &image, const std::filesystem::path &reference_path) {
    const SourceRuntimePreparedCacheTagStream stream(image);
    const auto header = stream.registry_header("d:\\maps\\00a_introduction.map", "00a_introduction",
                                               "scenarios\\solo\\00a_introduction\\00a_introduction", 0);
    SourceRuntimePreparedCacheTagFile file(stream, header);
    const auto size = file.file_size();
    const auto logical_end = header.size() + image.regions[0].bytes.size() + image.regions[1].bytes.size();
    const auto zero_tail = size - logical_end;
    {
        // Independent serial layout with real OS seeks and reads for comparison.
        std::ofstream output(reference_path, std::ios::binary | std::ios::trunc);
        output.write(reinterpret_cast<const char *>(header.data()), header.size());
        for (const auto &region : image.regions)
            output.write(reinterpret_cast<const char *>(region.bytes.data()), region.bytes.size());
        const std::array<char, 511> zeros{};
        check(zero_tail <= zeros.size(), "Prepared file has more than one final sector of padding");
        output.write(zeros.data(), zero_tail);
        check(output.good(), "Failed to write owned reference file");
    }
    std::ifstream reference(reference_path, std::ios::binary | std::ios::ate);
    check(reference.tellg() == size, "Prepared extent differs from serialized file");
    SourceRuntimeMemory bank;
    const std::vector<std::byte> initial(worker_chunk + 1u, untouched);
    bank.mount(destination, initial, SourceRuntimeMemory::Access::ReadWrite, "prepared tag file comparison destination");
    unsigned checks = 0;
    const auto compare = [&](std::uint32_t offset, std::uint32_t requested, bool positional) {
        bank.write(destination, initial);
        reference.clear();
        reference.seekg(offset);
        std::vector<std::byte> expected(requested);
        reference.read(reinterpret_cast<char *>(expected.data()), requested);
        const auto transferred = std::uint32_t(reference.gcount());
        const auto position = file.position();
        const auto actual = positional ? file.read_at(bank, offset, destination, requested) : file.read(bank, destination, requested);
        check(actual == transferred, "Prepared file transferred count differs");
        check(file.position() == position + (positional ? 0u : transferred), "Prepared file cursor differs");
        check(std::ranges::equal(bank.view(destination, actual), std::span(expected).first(actual)), "Prepared file bytes differ");
        check(std::ranges::all_of(bank.view(destination + actual, requested + 1u - actual),
              [](auto byte) { return byte == untouched; }), "Prepared file modified destination beyond the transfer");
        ++checks;
    };

    const auto index_start = std::uint32_t(header.size());
    const auto metadata_start = stream.sections()[1].offset;
    for (const auto offset : {0u, index_start - 3u, index_start, metadata_start - 2u, metadata_start,
                              std::uint32_t(logical_end - 1u), size - 2u, size, size + 1u}) {
        compare(offset, 7, true);
        check(file.seek(offset), "Valid absolute seek was rejected");
        compare(offset, 7, false);
    }
    check(file.seek(0), "Failed to seek to start of prepared file");
    for (std::uint32_t offset = 0; offset < size; offset += worker_chunk) compare(offset, worker_chunk, false);
    compare(size, 32, false);
    check(file.seek(0xffffffffll) && file.position() == 0xffffffffull && file.read(bank, 0, 1) == 0,
          "Valid seek with ambiguous low word did not retain the file position");
    check(file.seek(std::numeric_limits<std::int64_t>::max()) && file.read(bank, 0, 1) == 0,
          "Far seek wrapped into the prepared file");
    check(!file.seek(-1) && !file.seek(std::numeric_limits<std::int64_t>::min()) &&
          file.position() == std::uint64_t(std::numeric_limits<std::int64_t>::max()), "Failed seek modified the file cursor");
    check(file.read_at(bank, std::numeric_limits<std::uint64_t>::max(), 0, 0xffffffffu) == 0 &&
          file.read_at(bank, 0, 0, 0) == 0, "EOF or zero-length read touched destination backing");

    std::array<std::byte, 4> high{};
    bank.mount(0xfffffffcu, high, SourceRuntimeMemory::Access::ReadWrite, "prepared exact end of source address space");
    check(file.read_at(bank, size - 4u, 0xfffffffcu, 0xffffffffu) == 4u,
          "Short read did not clip destination width at EOF");
    const auto saved = bank.view(0xfffffffcu, 4);
    std::ranges::copy(saved, high.begin());
    check(file.seek(size - 3u), "Failed to seek for overflow fixture");
    rejects([&] { file.read(bank, 0xfffffffeu, 4u); });
    rejects<std::out_of_range>([&] { file.read(bank, destination + worker_chunk, 4u); });
    check(file.position() == size - 3u && std::ranges::equal(bank.view(0xfffffffcu, 4), high),
          "Rejected destination changed the current position or preceding bytes");

    for (auto at : {0u, 4u, 8u, 0x10u, 0x14u, 0x18u, 0x1cu, 0x7fcu}) {
        auto wrong = header;
        wrong[at] ^= std::byte{1};
        rejects([&] { SourceRuntimePreparedCacheTagFile unused(stream, wrong); });
    }
    return checks;
}
} // namespace

int main(int argc, char **argv) try {
    if (argc != 3) return 2;
    const std::filesystem::path original(argv[1]), reference(argv[2]);
    unsigned comparisons = compare_ranges(stock_sections(original), reference);
    comparisons += compare_ranges(unaligned_sections(509, 515), reference);
    comparisons += compare_ranges(unaligned_sections(8, 3), reference);
    auto wrapping = unaligned_sections(509, 515);
    wrapping.regions[0].address = wrapping.index = 0xfffff000u;
    rejects([&] { SourceRuntimePreparedCacheTagStream unused(wrapping); });
    std::cout << comparisons << " prepared tag file reads matched the serialized file\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
