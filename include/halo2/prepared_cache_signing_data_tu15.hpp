#pragma once

#include "halo2/source_runtime_memory.hpp"
#include <algorithm>
#include <array>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace halo2 {

// A private prepared-cache snapshot containing only authenticated operands
// used by 21B7B0, 21B830 and 21B8E0. No mutable signer or CRT state is here.
class PreparedCacheSigningDataTu15 {
public:
    static constexpr std::string_view relative_path = "native-operands/tu15-cache-signing.bin";
    static constexpr std::size_t archive_size = 4399;
    static constexpr std::string_view archive_sha256 =
        "3abe186145cb64ffc9564b5f4480f10c5e91806ef0832940838778765f5e5598";
    struct Region {
        std::uint32_t address;
        std::size_t size;
    };
    static constexpr std::array regions{
        Region{0x453c28u,0xe38}, Region{0x47c730u,0x3c}, Region{0x45f0f0u,49},
        Region{0x462954u,49}, Region{0x462988u,47}, Region{0x4629b8u,53}, Region{0x4629f0u,47},
        Region{0x462a20u,43}, Region{0x462a4cu,51}, Region{0x462a80u,47}, Region{0x462ab0u,51},
        Region{0x462ae4u,41}, Region{0x462b10u,41}, Region{0x462b3cu,45}, Region{0x462b6cu,45},
        Region{0x462b9cu,49}, Region{0x462bd0u,41},
    };

    void mount(SourceRuntimeMemory &memory) const {
        std::array<bool,regions.size()> mount_region{};
        std::size_t offset{};
        for (std::size_t index = 0; index < regions.size(); ++index) {
            const auto [address,size] = regions[index];
            const auto data = std::span(bytes_).subspan(offset,size);
            offset += size;
            if (const auto existing = memory.try_read_view(address,size)) {
                if (!memory.is_read_only(address,size) || !std::ranges::equal(*existing,data))
                    throw std::invalid_argument("Prepared TU1.5 signing data conflicts with existing backing");
            } else {
                if (memory.find_unowned_range(address,std::uint64_t(address)+size,size,1) != address)
                    throw std::invalid_argument("Prepared TU1.5 signing data overlaps existing backing");
                mount_region[index] = true;
            }
        }

        offset = 0;
        std::size_t index{};
        try {
            for (; index < regions.size(); ++index) {
                const auto [address,size] = regions[index];
                if (mount_region[index])
                    memory.mount(address,std::span(bytes_).subspan(offset,size),
                        SourceRuntimeMemory::Access::ReadOnly,"authenticated prepared TU1.5 cache signing data");
                offset += size;
            }
        } catch (...) {
            while (index != 0) {
                --index;
                if (mount_region[index]) memory.release(regions[index].address);
            }
            throw;
        }
    }

private:
    explicit PreparedCacheSigningDataTu15(std::span<const std::byte> bytes) {
        std::ranges::copy(bytes,bytes_.begin());
    }
    std::array<std::byte,archive_size> bytes_{};
    friend std::shared_ptr<const PreparedCacheSigningDataTu15> admit_prepared_cache_signing_data_tu15(
        std::span<const std::byte>);
};

static_assert([] {
    std::size_t size{};
    for (const auto region : PreparedCacheSigningDataTu15::regions) size += region.size;
    return size == PreparedCacheSigningDataTu15::archive_size;
}());

std::shared_ptr<const PreparedCacheSigningDataTu15> admit_prepared_cache_signing_data_tu15(
    std::span<const std::byte>);

} // namespace halo2
