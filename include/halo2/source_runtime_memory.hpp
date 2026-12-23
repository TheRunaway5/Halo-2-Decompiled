#pragma once
#include "halo2/physics_contact_record.hpp"
#include "halo2/native_runtime_address.hpp"
#include "halo2/source_runtime_snapshot_bytes.hpp"
#include "halo2/native_tu15_retained_counter_update.hpp"
#include <array>
#include <map>
#include <string>
#include <string_view>
#include <atomic>
#include <memory>
#include <vector>
#include <functional>
#include <span>
#include <optional>

namespace halo2 {
namespace detail {class SourceRuntimeRenderFields;}
class SourceRuntimeMemory;
// One retained host allocation. The producer supplies its real lifetime and
// complete span; one memory region may publish it at a time. Platform owners
// may retain the same lease to protect/release the actual source pages.
class SourceRuntimeMemoryBacking final {
public:
  using WriteGuard = std::function<void(std::uint32_t,std::size_t)>;
  SourceRuntimeMemoryBacking(std::shared_ptr<void> lifetime,
      std::span<std::byte> bytes, WriteGuard = {});
  std::span<std::byte> bytes() const noexcept { return bytes_; }
private:
  friend class SourceRuntimeMemory;
  friend class detail::SourceRuntimeRenderFields;
  std::shared_ptr<void> lifetime_;
  std::span<std::byte> bytes_;
  WriteGuard write_guard_;
  std::atomic<bool> mounted_{false};
};
// Host backing for retained original32-bit banks. Addresses are data tokens,
// never host pointers. The allocation/constructor owners choose every region
// and its initial bytes; mounting does not construct an object, initialize a
// pool, admit physics or produce an animation pose.
class SourceRuntimeMemory final : public SourcePhysicsContactMemory, public NativeTu15RetainedCounterStorage {
public:
  enum class Access { ReadOnly, ReadWrite };
  struct CheckpointRegion;
  SourceRuntimeMemory() = default;
  SourceRuntimeMemory(const SourceRuntimeMemory &) = delete;
  SourceRuntimeMemory &operator=(const SourceRuntimeMemory &) = delete;
  SourceRuntimeMemory(SourceRuntimeMemory &&);
  SourceRuntimeMemory &operator=(SourceRuntimeMemory &&);
  // Publish prevalidated backing without moving this owner's identity or its
  // registered resource guards. Both banks/users must be quiescent; the world
  // transaction commits staged resource owners immediately afterward. Every
  // borrowed view/native address must then be rebound.
  void swap_backing(SourceRuntimeMemory &);

  // Own a copy of the actual initial backing. Overlap/wrap/empty regions are
  // rejected. Regions stay at their chosen address until explicitly released.
  void mount(std::uint32_t address, std::span<const std::byte> initial, Access,
             std::string owner);
  void mount(std::uint32_t address, std::shared_ptr<SourceRuntimeMemoryBacking>,
             Access, std::string owner);
  // Quiescent staging only. Require identical complete bytes/extent before
  // replacing a copied region with its prepared platform lease. Existing
  // views/native addresses for this region must be rebound afterward.
  void bind_backing(const CheckpointRegion &, std::shared_ptr<SourceRuntimeMemoryBacking>);
  // Quiescent staging: retain an exclusive, page-isolated restored snapshot
  // mapping after checking its complete bytes/metadata. Its native address
  // stays fixed and the supplied platform guard follows the lease. Returns
  // null when this region needs a separate aligned platform allocation.
  std::shared_ptr<SourceRuntimeMemoryBacking> prepare_snapshot_backing(
      const CheckpointRegion &, std::size_t alignment,
      SourceRuntimeMemoryBacking::WriteGuard);
  bool has_backing(std::uint32_t address,
                   const std::shared_ptr<SourceRuntimeMemoryBacking> &) const noexcept;
  // Reserve one stable bank without making any bytes source-accessible.
  // Commit imports actual initial page bytes only for previously uncommitted
  // pages; committing again preserves writes made by the source owners.
  void reserve(std::uint32_t address, std::size_t bytes, std::size_t page_bytes,
               std::string owner);
  void commit(std::uint32_t address, std::span<const std::byte> initial);
  void release(std::uint32_t region_address);
  // First aligned source-token gap in [first, limit). Inspect topology only:
  // reservations occupy their complete extent, including uncommitted pages.
  // No backing bytes, checkpoints, storage IO or mutable policies are touched.
  std::optional<std::uint32_t> find_unowned_range(std::uint32_t first,
      std::uint64_t limit, std::size_t bytes, std::uint32_t alignment) const;
  void read(std::uint32_t, std::span<std::byte>) const override;
  void write(std::uint32_t, std::span<const std::byte>) override;
  bool try_callback_free_write(std::uint32_t, std::span<const std::byte>) noexcept override;
  NativeTu15RetainedCounterUpdate adjust_counter(std::uint32_t, unsigned, std::uint32_t) override;
  NativeTu15RetainedCounterUpdate exchange_word(
      std::uint32_t, std::uint32_t, std::optional<std::uint32_t>) override;
  void read_vector(std::uint32_t,std::span<std::byte,16>) const override;
  std::optional<std::span<const std::byte>> try_read_view(
      std::uint32_t,std::size_t) const noexcept override;
  std::optional<std::span<const std::byte>> try_write_extent(
      std::uint32_t,std::size_t) const noexcept override;
  // Span adapters for original heap, constructors and packed animation
  // owners. Each view must fit a single real region. Views survive mounting
  // other regions. Decommitting their pages, releasing/rebinding the region
  // or replacing the bank invalidates them.
  std::span<const std::byte> view(std::uint32_t, std::size_t) const;
  bool is_read_only(std::uint32_t,std::size_t) const;
  std::span<std::byte> mutable_view(std::uint32_t, std::size_t);
  // Admit a future mutable borrower without handing out a writable span.
  // Includes region/commit/access and platform-resource write guards.
  // Does not hand out a span or notify actual-write observers.
  void validate_mutable_view(std::uint32_t, std::size_t) const;
  // Live engine access uses native addresses. Original tokens are resolved
  // only at this owner boundary; host pointers are never truncated or saved.
  NativeRuntimeAddress native_address(std::uint32_t source,std::size_t) const;
  std::uint32_t source_address(NativeRuntimeAddress,std::size_t) const;
  std::span<const std::byte> view(NativeRuntimeAddress,std::size_t) const;
  std::span<std::byte> mutable_view(NativeRuntimeAddress,std::size_t);
  void read(NativeRuntimeAddress,std::span<std::byte>) const;
  void write(NativeRuntimeAddress,std::span<const std::byte>);
  // Read-only diagnostic export of accessible storage. Uncommitted pages are
  // omitted. Borrowed spans remain valid only during the synchronous callback.
  void visit_committed(const std::function<void(std::uint32_t,
      std::span<const std::byte>)> &) const;
  struct RegionMetadata {
    std::uint32_t address;
    Access access;
    std::string_view owner;
    std::size_t bytes,page_bytes,committed_pages;
  };
  // Validate the complete owned topology without capturing payload bytes.
  // Metadata borrows this bank only during the synchronous callback; callers
  // must hold their ordinary quiescent boundary and cannot mutate topology.
  void visit_region_metadata(const std::function<void(const RegionMetadata&)>&) const;
  // Complete memory-owner checkpoint, including reservation holes and access
  // policy. This is one subowner of a world continuation, not a process or
  // physics-world save. The caller must quiesce execution and rebind all
  // borrowed views after a successful restore. Rejected restores are atomic.
  // Native resource access guards belong to their platform owners and must
  // be restored separately; mutable views cannot span protection changes.
  // Network imports additionally require authenticated image/map bindings and
  // complete runtime-resource validation by the enclosing world owner.
  struct CheckpointRegion {
    std::uint32_t address{};
    Access access{};
    std::string owner;
    std::size_t page_bytes{};
    SourceRuntimeSnapshotBytes bytes;
    std::vector<std::uint8_t> committed;
    bool operator==(const CheckpointRegion &) const = default;
  };
  struct Checkpoint {
    std::uint32_t version=1;
    std::vector<CheckpointRegion> regions;
    bool operator==(const Checkpoint &) const = default;
  };
  Checkpoint checkpoint() const;
  // Allocation-free admission of one complete staged resource region,
  // including its inaccessible reservation pages and immutable owner policy.
  bool matches_checkpoint_region(const CheckpointRegion &) const noexcept;
  // Compare only immutable regions after whole-checkpoint structural admission.
  // Checks complete bytes and every region field in source-address order,
  // without allocating snapshots/lists or changing either memory owner.
  bool matches_read_only_checkpoint(const Checkpoint &) const noexcept;
  // Allocation-free structural admission, also used by staged native resource
  // owners before the enclosing quiescent world transaction publishes bytes.
  static void validate_checkpoint(const Checkpoint &);
  // Allocation-free bound for derived restore indexes and region/control nodes.
  // The codec charges payload bytes and strings separately.
  static std::uint64_t restore_storage_overhead(const Checkpoint &);
  void restore(const Checkpoint &);

private:
  friend class SourceRuntimeHostVirtualMemory;
  friend class detail::SourceRuntimeRenderFields;
  detail::SourceRuntimeRenderFields* render_fields_{};
  void reserve_pages(std::uint32_t address, std::size_t bytes, std::size_t page_bytes,
                     std::string owner, std::span<const std::byte> initial);
  void decommit(std::uint32_t address, std::size_t bytes,
                const std::function<void()> &discard_host_pages);
  struct Region {
    std::vector<std::byte> bytes;
    Access access;
    std::string owner;
    std::size_t page_bytes = 0;
    std::vector<bool> committed;
    std::shared_ptr<SourceRuntimeMemoryBacking> shared;
    Region(std::vector<std::byte> data, Access mode, std::string name,
           std::size_t page_size=0, std::vector<bool> pages={})
        :bytes(std::move(data)),access(mode),owner(std::move(name)),
         page_bytes(page_size),committed(std::move(pages)) {}
    Region(std::shared_ptr<SourceRuntimeMemoryBacking> backing, Access mode,
           std::string name):access(mode),owner(std::move(name)),shared(std::move(backing)) {}
    Region(Region &&) noexcept = default;
    ~Region() { if(shared)shared->mounted_.store(false); }
    std::span<std::byte> storage() noexcept { return shared?shared->bytes():std::span(bytes); }
    std::span<const std::byte> storage() const noexcept { return shared?shared->bytes():std::span(bytes); }
  };
  std::map<std::uint32_t, Region> regions_;
  std::map<std::uint64_t,std::uint32_t> native_regions_;
  using Position = std::map<std::uint32_t, Region>::const_iterator;
  // Direct pages already reference the current frame. Checked transfers
  // and cross-page borrows must name the same field owner.
  std::byte *field_bytes(Position,std::uint32_t,std::size_t) const;
  std::byte *try_field_bytes(Position,std::uint32_t,std::size_t) const noexcept;
  // Full source pages have exactly one region owner. Index only those pages;
  // partial pages and gaps retain the checked interval lookup. Published
  // entries are read-only between topology changes, so concurrent readers do
  // not mutate a cache. Map nodes remain stable across bank moves/swaps.
  using SourcePageBlock = std::array<Position,1024>;
  using SourcePageIndex = std::array<std::unique_ptr<SourcePageBlock>,1024>;
  std::unique_ptr<SourcePageIndex> source_pages_;
  // Regions covering a page only partly (the image's many small owner
  // allocations, region edges) cannot be named by the page table. This index
  // lists them per page, sorted by base. Cache the inclusive last address
  // with the iterator so partial-page lookup stays within the index entries.
  struct SourceSmallEntry {
    std::uint32_t base{},last{};
    Position found{};
    // Only ordinary (fully committed) owners publish these addresses.
    // The backing may be replaced independently of the map node.
    const std::byte *readable{};
    std::byte *writable{};
    bool covers(std::uint32_t p,std::size_t bytes) const noexcept {
      // small_entry has already established base <= p <= last.
      return bytes<=std::uint64_t(last)-p+1;
    }
  };
  struct SourceSmallPage {
    // Dense image globals: resolve a byte to its one-based owner without
    // searching neighbouring entries. Zero denotes an unmapped byte. Four
    // or fewer owners use the inline comparisons. One byte per owner is
    // enough to reach 4096 owners on a source page, so use 16-bit ordinals.
    static constexpr unsigned minimum_entries=5;
    using Owners=std::array<std::uint16_t,4096>;
    std::vector<SourceSmallEntry> entries;
    std::unique_ptr<Owners> owners;
    bool indexed() const noexcept;
    void update_owners(std::uint64_t page_base,bool append=false) noexcept;
  };
  using SourceSmallBlock = std::array<SourceSmallPage,1024>;
  using SourceSmallIndex = std::array<std::unique_ptr<SourceSmallBlock>,1024>;
  std::unique_ptr<SourceSmallIndex> small_pages_;
  const SourceSmallEntry *small_entry(std::uint32_t) const noexcept;
  Position small_lookup(std::uint32_t p) const noexcept {
    const auto *entry=small_entry(p);
    return entry?entry->found:Position{};
  }
  void read_checked(std::uint32_t,std::span<std::byte>) const;
  void write_checked(std::uint32_t,std::span<const std::byte>,std::byte *destination);
  std::optional<std::span<const std::byte>> try_ordinary_view(
      std::uint32_t,std::size_t,bool writable) const noexcept;
  // Published as the base direct-page index for the same full pages. Every
  // source-page change also refreshes commitment, access and backing guards.
  std::unique_ptr<SourceDirectPageIndex> direct_index_;
  void publish_direct_index() noexcept;
  void refresh_direct_region(Position);
  void index_source_region(Position);
  void unindex_source_region(Position) noexcept;
  Position locate(std::uint32_t) const;
  void check_extent(std::uint32_t, std::size_t) const;
  void validate(std::uint32_t, std::size_t, bool writable) const;
  void validate(std::uint32_t, std::size_t, bool writable,bool observe) const;
  template<class Update>
  NativeTu15RetainedCounterUpdate update_retained_word(std::uint32_t, unsigned, Update);
  void index_native_region(std::uint32_t);
  void index_native_span(std::uint32_t,std::span<const std::byte>);
  void rebuild_native_index();
};
} // namespace halo2
