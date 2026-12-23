#pragma once
#include "halo2/detail/source_render_node_program.hpp"
#include "halo2/detail/source_render_node_extent.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

namespace halo2 {
class SourceRuntimeMemory;
class SourceRuntimeNativeWriteWindow;
namespace native_frame_nodes {struct NodeOutput;}
namespace detail {
// A frame owns the values of its WORLD nodes, placement and partition
// fields. Retained readers can still use their original field addresses.
// The display executor has exclusive access from construction to retirement.
// No native field pointer or mutable view may straddle either boundary.
class SourceRuntimeRenderFields final {
public:
    struct Stats {
        std::size_t pages{},private_bytes{},render_writes{},retained_writes{},pinned_writes{},output_bytes{};
        std::size_t reserved_pages{},unused_pages{};
        std::size_t watched_chains{},early_accesses{},delayed_chains{},unused_chains{};
        std::size_t delayed_matrices{},unused_matrices{};
    };
    // A callback-free command walk can retain checked reads until another
    // private page is mapped. Cross-page transfers may grow this set even
    // after placement. The count is meaningful only within one field scope.
    static std::size_t private_page_count(const SourceRuntimeMemory&) noexcept;
    // An isolated body sample may suppress rollback only for its own
    // idempotent receipt invalidator. A null permitted owner admits none.
    static bool supported(const SourceRuntimeMemory&,
                          std::optional<const void*> permitted_word_owner=std::nullopt);
    // The physical owner calls this before dropping write access to the
    // original pages. Existing output survives without exposing any pose.
    static void before_read_only(SourceRuntimeMemory&,std::uint32_t,std::size_t);
    explicit SourceRuntimeRenderFields(SourceRuntimeMemory&);
    // Initial claims execute in the supplied order before the first
    // private address is lent. Keep the presentation owner's body and
    // range together so it needs only one set of validated input rows.
    struct NodeClaim {
        enum class Mode : std::uint8_t { ordinary,reserve,watch };
        std::uint32_t body,nodes,bytes;
        Mode mode=Mode::ordinary;
    };
    SourceRuntimeRenderFields(SourceRuntimeMemory&,std::span<const NodeClaim>,
                              std::span<const std::uint16_t> order);
    ~SourceRuntimeRenderFields();
    SourceRuntimeRenderFields(const SourceRuntimeRenderFields&)=delete;
    SourceRuntimeRenderFields& operator=(const SourceRuntimeRenderFields&)=delete;
    // Admit a checked, writable field before its first change. The scope
    // never writes this field back, even if a later draw updates it.
    void claim(std::uint32_t,std::size_t);
    // Before lending any pointers to a draw, reserve private ownership of
    // a checked node extent. Whole ordinary pages can stay empty until a
    // checked access. The direct indices must never expose the input.
    void reserve_nodes(std::uint32_t,std::size_t);
    // After construction only a fresh ordinary page can be delayed.
    // Any overlapping view, read or write during placement
    // permanently removes eligibility. End this phase before drawing.
    void claim_node_output(std::uint32_t,std::size_t);
    void end_node_claims() noexcept;
    // Use the checked hidden destination only as an alias boundary for a
    // synchronous render span. Actual reads still realize the placement.
    static SourceRenderNodeExtent pending_node_extent(const SourceRuntimeMemory&,
        SourceRuntimeNativeWriteRange) noexcept;
    static void with_node_input(SourceRuntimeMemory&,SourceRuntimeNativeWriteRange,
        const SourceRuntimeNativeWriteLease&,const std::function<void()>&);
    // This tests frame ownership only. Direct writers still have to
    // acquire permissions and check all observers on the actual output.
    static bool owns(const SourceRuntimeMemory&,std::uint32_t,std::size_t) noexcept;
    // A live placement rebuild needs its entire destination before it can
    // attempt a direct write lease. Does not authorize the store itself.
    static bool prepare_owned(SourceRuntimeMemory&,std::uint32_t,std::size_t) noexcept;
    static void record_direct(SourceRuntimeMemory&,std::size_t stores) noexcept;
    Stats finish() noexcept;
private:
    void admit_node_output(std::uint32_t,std::size_t,bool initial);
    friend class halo2::SourceRuntimeMemory;
    friend class SourceRuntimeExcludedWrites;
    friend struct halo2::native_frame_nodes::NodeOutput;
    // The placement owner has established private field coverage, proved
    // the inputs disjoint and obtained an exclusive nested window. Recheck
    // the exact output identity before lending these bytes to its kernel.
    template<class Emit>
    static bool write_node_output(SourceRuntimeNativeWriteWindow& writes,std::uint32_t at,
            std::span<const std::byte> matrices,Emit emit) noexcept {
        if(!writes || writes.writes_ || writes.blocks_[1].bytes)return false;
        const auto& output=writes.blocks_[0];
        if(output.base!=at || output.bytes!=matrices.data() ||
           std::size_t(output.last)+1u!=matrices.size())return false;
        writes.writes_=emit(std::span(output.bytes,matrices.size()));
        return true;
    }
    static unsigned open_node_output(SourceRuntimeMemory&,std::uint32_t,std::size_t) noexcept;
    static bool submit_node_output(SourceRuntimeMemory&,unsigned,SourceRuntimeNativeWriteWindow&,
        SourceRenderNodeProgram::Compose,const SourceRenderNodeProgram::Root&,
        std::span<const SourceRenderNodeProgram::Child>) noexcept;
    static bool active_on(const SourceRuntimeMemory&,const SourceRuntimeRenderFields*) noexcept;
    // Only the original write dispatcher with the current policy pinned
    // may bypass notification for an already installed output page.
    bool claim_retained(std::uint32_t,const std::byte*,std::size_t) noexcept;
    bool claim_nodes(std::span<const SourceRuntimeNativeWriteRange>,std::span<const std::byte>) noexcept;
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
}
