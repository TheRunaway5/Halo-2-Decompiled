#pragma once

#include "halo2/cache.hpp"
#include "halo2/source_runtime_cache_tags.hpp"
#include <algorithm>
#include <optional>
#include <utility>

namespace halo2 {

// The source image owns the bytes and must outlive the file. Each open handle
// owns its cursor and exposes only the prepared extents admitted for it.
class SourceRuntimePreparedCacheTagFile {
public:
    using Header = std::array<std::byte, 0x800>;
    struct ResourceRange {
        std::uint32_t offset{};
        std::span<const std::byte> bytes;
    };

    SourceRuntimePreparedCacheTagFile(const SourceRuntimePreparedCacheTagStream &stream, Header header)
        : header_(std::move(header)), sections_(stream.bytes_), size_(stream.file_size()) {
        const Bytes data(header_);
        const auto &index = stream.sections().front();
        const auto &metadata = stream.sections().back();
        const auto logical_end = std::uint64_t(metadata.offset) + metadata.logical_bytes;
        if (data.u32(0) != 0x68656164u || data.u32(4) != 8u || data.u32(0x7fc) != 0x666f6f74u ||
            data.u32(8) != size_ || data.u32(0x10) != index.offset || data.u32(0x14) != index.logical_bytes ||
            data.u32(0x18) != metadata.logical_bytes || data.u32(0x1c) != stream.logical_reservation() ||
            index.offset != header_.size() || std::uint64_t(index.offset) + index.logical_bytes != metadata.offset ||
            logical_end > size_ || size_ - logical_end > padding_.size())
            throw FormatError("Prepared tag file header differs from its section extents");
    }

    SourceRuntimePreparedCacheTagFile(const SourceRuntimeCacheBspImage &image, Header header)
        : header_(std::move(header)), sections_{image.region.bytes, {}}, first_offset_(image.file_offset) {
        const Bytes retained(header_), mapping(image.mapping_bytes), payload(image.region.bytes);
        const auto metadata_padded = (std::uint64_t(retained.u32(0x18)) + 511u) & ~std::uint64_t{511u};
        const auto retained_size = std::uint64_t(retained.u32(0x10)) + retained.u32(0x14) + metadata_padded;
        if (retained.u32(0) != 0x68656164u || retained.u32(4) != 8u || retained.u32(0x7fc) != 0x666f6f74u ||
            retained.u32(0x10) != header_.size() || !retained.u32(0x14) || !retained.u32(0x18) ||
            retained_size != retained.u32(8))
            throw FormatError("Prepared BSP file does not have its retained tag registry header");

        constexpr std::uint64_t selected_file_limit = 0x40000000u;
        const auto logical = std::uint64_t(image.region.bytes.size());
        if (first_offset_ < header_.size() || first_offset_ >= selected_file_limit ||
            logical < 16u || logical > selected_file_limit ||
            mapping.u32(0) != first_offset_ || mapping.u32(4) != logical || mapping.u32(8) != image.region.address ||
            payload.u32(0) != logical || payload.u32(0xcu) != 0x73627370u)
            throw FormatError("Prepared BSP file differs from its selected-file mapping");
        const auto end = first_offset_ + ((logical + 511u) & ~std::uint64_t{511u});
        if (end > selected_file_limit)
            throw FormatError("Prepared BSP file extent crosses the file selector range");
        size_ = std::uint32_t(end);
        for (unsigned i = 0; i != 4; ++i) header_[8 + i] = std::byte(size_ >> (i * 8));
    }

    SourceRuntimePreparedCacheTagFile(Header header, std::array<ResourceRange, 2> ranges)
        : header_(std::move(header)), resources_(ranges) {
        const Bytes registry(header_);
        if (registry.u32(0) != 0x68656164u || registry.u32(4) != 8u || registry.u32(0x7fc) != 0x666f6f74u)
            throw FormatError("Prepared resource file requires a native cache registry header");
        auto &owned = *resources_;
        std::ranges::sort(owned, {}, [](const auto &range) { return range.bytes.empty() ? UINT32_MAX : range.offset; });
        size_ = header_.size();
        for (const auto &range : owned) {
            if (range.bytes.empty()) continue;
            if (range.offset < header_.size() || range.offset >= 0x40000000u ||
                range.bytes.size() > 0x40000000u - range.offset)
                throw FormatError("Prepared resource range escapes its selected file");
            size_ = std::max(size_, range.offset + std::uint32_t(range.bytes.size()));
        }
        const auto &[first, second] = owned;
        if (!second.bytes.empty() && second.offset < first.offset + first.bytes.size()) {
            const auto tail = first.bytes.subspan(second.offset - first.offset);
            const auto overlap = std::min(tail.size(), second.bytes.size());
            if (!std::ranges::equal(tail.first(overlap), second.bytes.first(overlap)))
                throw FormatError("Prepared resource ranges disagree on their shared file bytes");
        }
        for (unsigned i = 0; i != 4; ++i) header_[8 + i] = std::byte(size_ >> (i * 8));
    }

    const Header &header() const noexcept { return header_; }
    std::uint64_t position() const noexcept { return position_; }
    std::uint32_t file_size() const noexcept { return size_; }

    bool seek(std::int64_t absolute) noexcept {
        if (absolute < 0) return false;
        position_ = std::uint64_t(absolute);
        return true;
    }

    std::uint32_t read(SourceRuntimeMemory &memory, std::uint32_t destination, std::uint32_t requested) {
        const auto transferred = read_at(memory, position_, destination, requested);
        position_ += transferred;
        return transferred;
    }

    std::uint32_t read_at(SourceRuntimeMemory &memory, std::uint64_t offset,
                          std::uint32_t destination, std::uint32_t requested) const {
        if (!requested || offset >= size_) return 0;
        const auto transferred = std::uint32_t(std::min<std::uint64_t>(requested, size_ - offset));
        if (std::uint64_t(destination) + transferred > 0x100000000ull)
            throw FormatError("Prepared tag file read wraps the destination");
        if (resources_) {
            std::array<std::span<const std::byte>, 3> slices{};
            auto cursor = offset;
            const auto end = offset + transferred;
            const auto take = [&](std::size_t index, std::uint32_t start, std::span<const std::byte> bytes) {
                if (cursor < start || cursor - start >= bytes.size()) return;
                const auto rest = bytes.subspan(cursor - start);
                slices[index] = rest.first(std::min<std::uint64_t>(rest.size(), end - cursor));
                cursor += slices[index].size();
            };
            take(0, 0, header_);
            for (std::size_t i = 0; i != resources_->size(); ++i)
                take(i + 1u, (*resources_)[i].offset, (*resources_)[i].bytes);
            if (cursor != end) throw FormatError("Prepared resource read crosses an unowned file range");
            memory.validate_mutable_view(destination, transferred);
            for (const auto bytes : slices) {
                if (!bytes.empty()) memory.write(destination, bytes);
                destination += bytes.size();
            }
            return transferred;
        }

        std::size_t skip = offset;
        if (first_offset_ != header_.size()) {
            if (offset >= first_offset_) skip -= first_offset_ - header_.size();
            else if (offset + transferred > header_.size())
                throw FormatError("Prepared BSP read crosses an unowned file range");
        }
        memory.validate_mutable_view(destination, transferred);
        std::uint32_t written = 0;
        for (const auto bytes : {std::span<const std::byte>(header_), sections_[0], sections_[1],
                                 std::span<const std::byte>(padding_)}) {
            if (skip >= bytes.size()) {
                skip -= bytes.size();
                continue;
            }
            const auto count = std::uint32_t(std::min<std::size_t>(transferred - written, bytes.size() - skip));
            memory.write(destination + written, bytes.subspan(skip, count));
            written += count;
            if (written == transferred) break;
            skip = 0;
        }
        return transferred;
    }

private:
    static constexpr std::array<std::byte, 511> padding_{};
    Header header_;
    std::array<std::span<const std::byte>, 2> sections_;
    std::optional<std::array<ResourceRange, 2>> resources_;
    std::uint32_t size_{};
    std::uint32_t first_offset_ = 0x800u;
    std::uint64_t position_{};
};

} // namespace halo2
