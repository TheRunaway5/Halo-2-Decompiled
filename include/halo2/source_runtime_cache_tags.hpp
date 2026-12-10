#pragma once
#include "halo2/source_runtime_memory.hpp"
#include <array>
#include <functional>
#include <string_view>

namespace halo2 {
// Native cache I/O delivery. These are the cache's literal address ranges,
// header datums and table pointer, including the Cache owner's balance writes.
// They are not an emulated cache-loader completion or a captured game bank.
struct SourceRuntimeCacheTagImage {
  struct Region {std::uint32_t address;std::vector<std::byte> bytes;};
  std::vector<Region> regions;
  std::uint32_t index{},table{},count{},scenario{},globals{};
  // Required physical cache reservation, supplied by the owning delivery.
  // Xbox v8 delivery retains header+1C; canonical imports compute their own
  // extent. This is never read from an unrelated donor-format header.
  std::uint32_t reservation_bytes{};
};

// File view of the prepared, relocated index and metadata. The two logical
// sections are contiguous in the file. Their destinations can be separated
// by BSP resources. The image must outlive this view and retain its bytes.
class SourceRuntimePreparedCacheTagStream {
public:
  struct Section {
    std::uint32_t offset, address, logical_bytes, transfer_bytes;
  };

  explicit SourceRuntimePreparedCacheTagStream(const SourceRuntimeCacheTagImage &);
  const std::array<Section,2> &sections() const { return sections_; }
  std::uint32_t logical_reservation() const { return logical_reservation_; }
  std::uint32_t file_size() const { return file_size_; }
  // Registry header for this prepared file view and its source map identity.
  std::array<std::byte,0x800> registry_header(std::string_view normalized_path,
      std::string_view map_name, std::string_view scenario_path, std::int16_t kind) const;
  void read(SourceRuntimeMemory &, std::uint32_t offset, std::uint32_t destination,
            std::uint32_t transfer_bytes) const;

private:
  friend class SourceRuntimePreparedCacheTagFile;
  static constexpr std::uint32_t first_offset=0x800;
  std::array<Section,2> sections_{};
  std::array<std::span<const std::byte>,2> bytes_{};
  std::uint32_t logical_reservation_{}, file_size_{};
};
// Synchronous native I/O view of the Cache owner's immutable bytes. The
// Cache must outlive this view and remain immutable during delivery. This is
// not writable runtime backing: the physical source bank keeps its own bytes.
struct SourceRuntimeCacheTagView {
  struct Region {std::uint32_t address;std::span<const std::byte> bytes;};
  std::array<Region,2> regions;
  std::uint32_t index{},table{},count{},scenario{},globals{};
  std::uint32_t reservation_bytes{};
};
struct SourceRuntimeCacheBspImage {
  SourceRuntimeCacheTagImage::Region region;
  std::uint32_t mapping{},index{},file_offset{},bsp{},lightmap{};
  std::array<std::byte,0x44> mapping_bytes;
};
struct SourceRuntimeCacheAnimationImage {
  std::array<std::byte,20> descriptor;
  std::vector<std::byte> bytes;
};
// Explicit native allocation proof for converted metadata that does not fit
// the original physical cache partition. The address retains its memory
// owner and bounds are resolved through the current memory bank. Obtain a
// fresh proof from that bank after restoring a checkpoint.
struct SourceRuntimeNativeCacheRange {
  NativeRuntimeAddress allocation;
  std::uint32_t bytes{};
};

// Delivers actual cache bytes into the existing physical bank and binds the
// native cache owner to TU1.1 consumers. The scenario/globals selection follows
// 124159..124199's literal index/header operands. This native I/O boundary does
// not run the original cache startup, BSP fixups, world creation or tag activation.
// All ranges and outputs are checked before publishing any input bytes.
void source_bind_runtime_cache_tags_1_1(SourceRuntimeMemory &,
                                       const SourceRuntimeCacheTagImage &);
// Real BSP resource bytes for124290's1244B0 I/O boundary. Publication of the
// sbsp/ltmp tag-table addresses remains with complete original124290.
void source_deliver_runtime_cache_bsp_1_1(SourceRuntimeMemory &,
                                        const SourceRuntimeCacheBspImage &);
// Native selected-BSP consumer bindings after124290 has published its actual
// tag addresses; corresponding source operands are11D8AD..11D909.
void source_bind_runtime_cache_bsp_1_1(SourceRuntimeMemory &,
                                     const SourceRuntimeCacheBspImage &);
// TU1.5 native cache I/O bindings, authenticated against actual125437..125474
// and11EA1D..11EA69. Complete1255C0 retains BSP tag-table publication.
void source_bind_runtime_cache_tags_tu15(SourceRuntimeMemory &,
                                        const SourceRuntimeCacheTagImage &);
enum class SourceRuntimePreparedCacheTagPublication { transferred, activated };
using SourceRuntimePreparedCacheTagLoad=std::function<SourceRuntimePreparedCacheTagPublication(
    const SourceRuntimePreparedCacheTagStream &, std::uint32_t admitted_base)>;
void source_bind_runtime_cache_tags_tu15(SourceRuntimeMemory &,
                                        const SourceRuntimeCacheTagImage &,
                                        SourceRuntimeNativeCacheRange);
void source_bind_runtime_cache_tags_tu15(SourceRuntimeMemory &,
                                        const SourceRuntimeCacheTagImage &,
                                        SourceRuntimeNativeCacheRange,
                                        const SourceRuntimePreparedCacheTagLoad &);
// Same admission, two whole-region copies, and five publication stores.
// Borrowed source bytes must be independent of every destination/output span.
void source_bind_runtime_cache_tags_tu15(SourceRuntimeMemory &,
                                        const SourceRuntimeCacheTagView &);
// Native resident sound metadata selected by1281A0..1281DC. Audio-device
// activation and availability remain with their separate source owners.
void source_bind_runtime_cache_sound_gestalt_tu15(SourceRuntimeMemory &);
void source_deliver_runtime_cache_bsp_tu15(SourceRuntimeMemory &,
                                         const SourceRuntimeCacheBspImage &);
void source_deliver_runtime_cache_bsp_tu15(SourceRuntimeMemory &,
                                         const SourceRuntimeCacheBspImage &,
                                         SourceRuntimeNativeCacheRange);
using SourceRuntimePreparedCacheBspRead = std::function<bool()>;
bool source_deliver_runtime_cache_bsp_tu15(SourceRuntimeMemory &,
                                         const SourceRuntimeCacheBspImage &,
                                         SourceRuntimeNativeCacheRange,
                                         const SourceRuntimePreparedCacheBspRead &);
enum class SourceRuntimeCacheBspBinding { initial, staged };
void source_bind_runtime_cache_bsp_tu15(SourceRuntimeMemory &,
    const SourceRuntimeCacheBspImage &,SourceRuntimeCacheBspBinding = SourceRuntimeCacheBspBinding::initial);
} // namespace halo2
