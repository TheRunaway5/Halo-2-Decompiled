#pragma once
#include <atomic>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <functional>
#include <memory>
#include <thread>
#include <span>
namespace halo2 {
namespace native_receiver_transfers {class Scope;}
namespace native_frame_resource_query {struct Binding;}
namespace native_model_sections {struct Binding;}
namespace private_cpu_bitmap {class Backing;}
namespace native_frame_body_snapshot {template<class World> class Scope;}
namespace native_frame_swarm_inputs {template<class World> class Scope;}
namespace native_frame_channel_position {struct Packet;template<class World> class Scope;}
namespace detail {class SourceRuntimeDirtyPages;class SourceRuntimeRenderFields;class SourceRuntimeExcludedWrites;}
namespace model_writes {class Scope;}
class SourceRuntimeMemory;
class SourceRuntimePolicyChange;
class SourceRuntimeWriteSerial;
struct SourceRuntimeNativeWriteRange {std::uint32_t address;std::size_t bytes;};
enum class SourceRuntimeNativeWriteRefusal : std::uint8_t {
    None,Range,ReferenceDispatch,Recursion,PolicyHold,PolicyChange,Observer,Guard,Unavailable,Count
};
// Commit consecutive little-endian words in one ordinary extent and count
// each logical store. All serial subscribers must opt into call-boundary
// visibility. The caller owns execution and backing topology, and any listed
// observer must be inert over the extent. False leaves bytes, callbacks and
// the write serial untouched for scalar fallback.
bool source_runtime_try_write_words(SourceRuntimeMemory &,std::uint32_t,
    std::span<const std::uint32_t>,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert_observers={}) noexcept;
// The policy lease establishes permissions only. Its checked range can
// cover the whole low address space. Ordinary stores report their own writes.
// Only the two raw memory adapters below may dirty a range without dispatch.
// Permission-policy admission for an ordinary native memory block. Unknown
// observers and guards affecting a requested write refuse ordinary admission;
// no callback is executed by the check. The explicit observer allowlist is
// reserved for owners whose effects depend only on the final write set and
// permit consolidation of dead source stack stores. Serial counters continue
// to count actual native writes. Policy changes stay excluded until release.
// As with PolicyHold, the caller separately owns bank lifetime/executor and
// topology exclusion. Recording/replay policy admissions retain the literal.
// Policy publishers must also stay on that executor: foreign publishers throw
// while the lease is held, rather than waiting for its native writes to finish.
class SourceRuntimeNativeWriteLease final {
public:
    SourceRuntimeNativeWriteLease(const SourceRuntimeMemory &,
        std::span<const SourceRuntimeNativeWriteRange>,std::span<const void *const> allowed_observers={}) noexcept;
    // For native owners that elide private scratch stores while continuing
    // to issue ordinary observed writes elsewhere. Requires call-boundary
    // serial visibility and acquires no raw or physical memory access.
    static SourceRuntimeNativeWriteLease for_call_boundary(const SourceRuntimeMemory &memory,
        std::span<const SourceRuntimeNativeWriteRange> ranges,const SourceRuntimeWriteSerial &serial,
        std::span<const void *const> inert_observers={}) noexcept {
        return SourceRuntimeNativeWriteLease(memory,ranges,inert_observers,&serial);
    }
    // A render consumer can use immutable input instead of temporarily
    // replacing physical bytes. It still performs both access checks and
    // every output store through the bank. This lease neither grants a raw
    // write nor pins permissions. Unknown guards are never admitted.
    static SourceRuntimeNativeWriteLease for_guarded_stores(const SourceRuntimeMemory &memory,
        std::span<const SourceRuntimeNativeWriteRange> ranges,const SourceRuntimeWriteSerial &serial,
        std::span<const void *const> inert_observers={}) noexcept {
        return SourceRuntimeNativeWriteLease(memory,ranges,inert_observers,&serial,Physical::Checked);
    }
    // Two ordinary descending stack writes under the same current dispatch
    // policy. Require one unguarded extent, the exact serial and optional
    // enclosing placement lease. A refusal leaves both words and PC intact.
    struct CallWord { std::uint32_t instruction,value; };
    static bool try_push_call_pair(SourceRuntimeMemory &,std::uint32_t top,std::uint32_t &cursor,
        CallWord argument,CallWord return_address,const SourceRuntimeWriteSerial &,
        const SourceRuntimeNativeWriteLease *parent=nullptr) noexcept;
    // Four descending stores in PUSH order. C0756 saves three arguments
    // and a return word. 323B69 saves two arguments, the return word and
    // the callee's EBP. Prove the three retained caller words above top in
    // the same extent. Only the four descending stores become dirty.
    static bool try_push_call_four(SourceRuntimeMemory &,std::uint32_t top,std::uint32_t &cursor,
        std::array<CallWord,4>,const SourceRuntimeWriteSerial &,
        const SourceRuntimeNativeWriteLease *parent=nullptr) noexcept;
    ~SourceRuntimeNativeWriteLease();
    explicit operator bool()const noexcept{return memory_!=nullptr;}
    SourceRuntimeNativeWriteRefusal refusal()const noexcept{return refusal_;}
    SourceRuntimeNativeWriteLease(const SourceRuntimeNativeWriteLease&)=delete;
    SourceRuntimeNativeWriteLease(SourceRuntimeNativeWriteLease&&)=delete;
private:
    friend class SourceRuntimeNativeWriteWindow;
    template<std::size_t N>
    static bool try_push_call_words(SourceRuntimeMemory &,std::uint32_t top,std::uint32_t &cursor,
        const std::array<CallWord,N> &,const SourceRuntimeWriteSerial &,
        const SourceRuntimeNativeWriteLease *parent) noexcept;
    friend bool source_runtime_try_write_words(SourceRuntimeMemory &,std::uint32_t,
        std::span<const std::uint32_t>,const SourceRuntimeWriteSerial &,std::span<const void *const>) noexcept;
    // Registration cannot change while this lease holds the policy.
    detail::SourceRuntimeDirtyPages* dirty_{};
    void admit_direct(std::uint32_t address,std::size_t bytes) const noexcept;
    enum class Physical { Reject,Pin,Checked,TextureClock };
    SourceRuntimeNativeWriteLease(const SourceRuntimeMemory &,
        std::span<const SourceRuntimeNativeWriteRange>,std::span<const void *const>,
        const SourceRuntimeWriteSerial *serial,Physical physical=Physical::Reject) noexcept;
    SourceRuntimeNativeWriteLease(const SourceRuntimeMemory &,
        std::span<const SourceRuntimeNativeWriteRange>,std::span<const void *const>,
        const SourceRuntimeWriteSerial *,Physical,const SourceRuntimeNativeWriteLease *parent,
        const detail::SourceRuntimeExcludedWrites **deferred=nullptr) noexcept;
    const SourceRuntimeMemory *memory_{};
    const std::thread::id executor_=std::this_thread::get_id();
    SourceRuntimeNativeWriteRefusal refusal_=SourceRuntimeNativeWriteRefusal::None;
    bool in_texture_clock_{};
};
// Policy exclusion only; neither class grants native execution authority or
// retains the borrowed bank. The enclosing owner must keep that bank alive.
// Acquire the hold after installing ordinary write/topology guards and before
// timing/device locks. Downgrade to a change before unregistering those guards.
class SourceRuntimePolicyHold final {
public:
    explicit SourceRuntimePolicyHold(const SourceRuntimeMemory &);
    // Atomically replace the sole active admission, without opening a gap for
    // another publisher during installation or rollback of ordinary guards.
    explicit SourceRuntimePolicyHold(SourceRuntimePolicyChange &);
    ~SourceRuntimePolicyHold();
    SourceRuntimePolicyHold(const SourceRuntimePolicyHold &)=delete;
    SourceRuntimePolicyHold(SourceRuntimePolicyHold &&)=delete;
private:
    const SourceRuntimeMemory *const memory_;
    const std::thread::id executor_=std::this_thread::get_id();
    bool active_=true;
    friend class SourceRuntimePolicyChange;
};
// Keeps admission live through all side effects and outgoing capture retirement.
// Execution-input bindings retain it for their entire lifetime, including on
// other threads. A publication cannot start between admission and mutation.
class SourceRuntimePolicyChange final {
public:
    explicit SourceRuntimePolicyChange(const SourceRuntimeMemory &);
    // Atomic, allocation-free downgrade of this creator's active hold. Keep
    // the returned admission alive through guard removal and capture release.
    explicit SourceRuntimePolicyChange(SourceRuntimePolicyHold &);
    ~SourceRuntimePolicyChange();
    SourceRuntimePolicyChange(const SourceRuntimePolicyChange &)=delete;
    SourceRuntimePolicyChange(SourceRuntimePolicyChange &&)=delete;
private:
    const SourceRuntimeMemory *const memory_;
    const std::thread::id executor_=std::this_thread::get_id();
    bool active_=true;
    friend class SourceRuntimePolicyHold;
};
// Native resource owners can add access constraints without replacing or
// splitting retained banks. They must unregister before the bank dies. Mutable
// borrowed spans must not be retained across a protection transition.
using SourceRuntimeWriteGuard=std::function<void(std::uint32_t,std::size_t)>;
void source_runtime_register_write_guard(const SourceRuntimeMemory &,const void *owner,
    SourceRuntimeWriteGuard);
// For a guard with no effect on writes ending at or below inert_through,
// dispatch skips those writes instead of calling it.
void source_runtime_register_write_guard(const SourceRuntimeMemory &,const void *owner,
    SourceRuntimeWriteGuard,std::uint64_t inert_through);
void source_runtime_unregister_write_guard(const SourceRuntimeMemory &,const void *owner);
void source_runtime_validate_write(const SourceRuntimeMemory &,std::uint32_t,std::size_t);
// Mutation auditing is separate from resource permission. Validation-only
// admission still runs every access policy without claiming a mutable borrow.
void source_runtime_register_write_observer(const SourceRuntimeMemory &,const void *owner,SourceRuntimeWriteGuard);
void source_runtime_unregister_write_observer(const SourceRuntimeMemory &,const void *owner);
void source_runtime_validate_write(const SourceRuntimeMemory &,std::uint32_t,std::size_t,bool observe);
// Equivalent to a write observer that only increments its own counter: counts
// every observed write admitted by all write guards since construction. One
// per-bank counter serves every subscriber, without a callback per store.
class SourceRuntimeWriteSerial final {
public:
    // CallBoundary subscribers read at owned execution boundaries. A group
    // can advance their shared counter once by its exact number of stores.
    enum class Visibility { EveryStore,CallBoundary };
    explicit SourceRuntimeWriteSerial(const SourceRuntimeMemory &);
    SourceRuntimeWriteSerial(const SourceRuntimeMemory &,Visibility);
    ~SourceRuntimeWriteSerial();
    SourceRuntimeWriteSerial(const SourceRuntimeWriteSerial &)=delete;
    SourceRuntimeWriteSerial &operator=(const SourceRuntimeWriteSerial &)=delete;
    std::uint64_t load() const noexcept;
    struct Counters;
private:
    friend class SourceRuntimeNativeWriteWindow;
    friend bool source_runtime_try_write_words(SourceRuntimeMemory &,std::uint32_t,
        std::span<const std::uint32_t>,const SourceRuntimeWriteSerial &,std::span<const void *const>) noexcept;
    friend class SourceRuntimeNativeWriteLease;
    const SourceRuntimeMemory *memory_;
    std::shared_ptr<Counters> counters_;
    std::uint64_t base_{};
    const Visibility visibility_;
};
// A synchronous native kernel may touch its scratch and output in arbitrary
// order. Borrow up to three extents under one permission check and
// publish the exact store count on exit, including exception unwinding.
// As with the lease, the caller owns the executor and stable bank topology.
// End the borrow before a service call or an ordinary, possibly observed write.
class SourceRuntimeNativeWriteWindow final {
public:
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,std::span<const SourceRuntimeNativeWriteRange>,
        const SourceRuntimeWriteSerial &,std::span<const void *const> inert_observers={}) noexcept;
    // Only for bounded, synchronous kernels with no callbacks. This mode
    // additionally pins the physical owners through the last store. Never
    // call a page protection or resource service with a live window.
    struct PinPhysicalPages {};
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,std::span<const SourceRuntimeNativeWriteRange>,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,PinPhysicalPages) noexcept;
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,SourceRuntimeNativeWriteRange,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,PinPhysicalPages) noexcept;
    // A placement caller may already own policy exclusion for its stack.
    // Recheck the actual output, including observers and physical pages,
    // without releasing the outer lease or admitting another executor.
    struct WithinCall { const SourceRuntimeNativeWriteLease &parent; };
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,SourceRuntimeNativeWriteRange,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,WithinCall) noexcept;
    // A channel reset overwrites the track bitmap and state, a sampled
    // rotation three separate 16-byte fields. All fields must already
    // belong to this journal. Never claim a gap between them.
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,const std::array<SourceRuntimeNativeWriteRange,2> &,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,WithinCall,const void *journal) noexcept;
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,const std::array<SourceRuntimeNativeWriteRange,3> &,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,WithinCall,const void *journal) noexcept;
    // As WithinCall, for a block that overwrites all of the range in a
    // private frame page. The registered journal must accept that exact
    // range, with its backing still bound, before any stores can escape.
    struct WithinRenderFields { const SourceRuntimeNativeWriteLease &parent; const void *journal; };
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,SourceRuntimeNativeWriteRange,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,WithinRenderFields) noexcept;
    ~SourceRuntimeNativeWriteWindow();
    explicit operator bool() const noexcept {return blocks_[0].bytes!=nullptr;}
    bool store(std::uint32_t address,std::span<const std::byte> input) noexcept {
        for(const auto& block:blocks_) {
            const auto offset=address-block.base;
            if(block.bytes && offset<=block.last && !input.empty() && input.size()-1<=block.last-offset) {
                if(input.size()==4)std::memmove(block.bytes+offset,input.data(),4);
                else std::memmove(block.bytes+offset,input.data(),input.size());
                ++writes_;
                return true;
            }
        }
        return false;
    }
    // A contiguous set of distinct 32-bit outputs is one copy. Keep
    // the same serial as the original per-word stores at the boundary.
    bool store_words(std::uint32_t address,std::span<const std::uint32_t> words) noexcept {
        if(words.empty() || !store(address,std::as_bytes(words)))return false;
        writes_+=words.size()-1;
        return true;
    }
    std::uint64_t writes() const noexcept {return writes_;}
private:
    friend class model_writes::Scope;
    // BF640 can fill one or two disjoint runs of matrices on a single
    // retained render page. An active observer must be its exact journal.
    struct DeferredNodes {
        bool &claimed;
        const detail::SourceRuntimeExcludedWrites *journal{};
    };
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,std::span<const SourceRuntimeNativeWriteRange>,
        const SourceRuntimeWriteSerial &,const void *receipt,DeferredNodes) noexcept;
    // Only the secondary shadow receiver writes all four of its frame,
    // header, view state and camera under one ordinary policy lease.
    friend class native_receiver_transfers::Scope;
    // A resource scan may clear up to sixteen disjoint fences. Keep the
    // ordinary three-range window small and admit this bounded batch only
    // for its owner. No pointer or policy lease escapes the call.
    friend struct native_frame_resource_query::Binding;
    // A bitmap may reject its retained preimage after pinning the row.
    // Only the single committed +70 word belongs to the display delta.
    friend class private_cpu_bitmap::Backing;
    struct BitmapStamp {};
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,SourceRuntimeNativeWriteRange,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,BitmapStamp) noexcept;
    // The resident section owner checks an entire age pool but writes only
    // individual linked ages. Never expose a raw view or dirty the holes.
    friend struct native_model_sections::Binding;
    struct ModelSections {};
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,std::span<const SourceRuntimeNativeWriteRange>,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,ModelSections) noexcept;
    template<unsigned Index,class T>
    void marked_store(std::uint32_t address,T value) noexcept {
        static_assert(Index<3 && (Index==0 ? sizeof(T)==4 : sizeof(T)==1));
        const auto& block=blocks_[Index];
        const auto offset=address-block.base;
        if(offset>block.last || block.last-offset<sizeof(T)-1)std::terminate();
        lease_.admit_direct(address,sizeof(T));
        std::memcpy(block.bytes+offset,&value,sizeof(T));
        ++writes_;
    }
    struct IndexedWord {std::uint16_t range,offset;std::uint32_t value;};
    static bool store_scan_words(SourceRuntimeMemory &,std::span<const SourceRuntimeNativeWriteRange>,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,std::span<const IndexedWord>) noexcept;
    struct ShadowSetup {};
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,const std::array<SourceRuntimeNativeWriteRange,4> &,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,ShadowSetup) noexcept;
    friend class SourceTextureScheduleTu15;
    friend class detail::SourceRuntimeRenderFields;
    // The stationary 1D7260 path writes three disjoint stack ranges
    // and its nine-word body slot. It never owns either intervening gap.
    template<class World> friend class native_frame_body_snapshot::Scope;
    // The swarm evaluates a variable number of inputs. Bind its frame
    // once and include only completed words in the dirty page hints.
    template<class World> friend class native_frame_swarm_inputs::Scope;
    struct SwarmStack {};
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,SourceRuntimeNativeWriteRange,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,SwarmStack) noexcept;
    // An animation channel writes the caller argument, stack saves and
    // three independent channel fields. Some are conditional on the
    // playback state. Mark only completed writes, even on an early fault.
    template<class World> friend class native_frame_channel_position::Scope;
    friend struct native_frame_channel_position::Packet;
    struct ChannelPosition {};
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,const std::array<SourceRuntimeNativeWriteRange,5> &,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,ChannelPosition) noexcept;
    void store_channel(std::uint32_t address,std::span<const std::byte> input) noexcept {
        if(!store(address,input))std::terminate();
        lease_.admit_direct(address,input.size());
    }
    void store_channel_words(std::uint32_t address,std::span<const std::uint32_t> words) noexcept {
        if(!store_words(address,words))std::terminate();
        lease_.admit_direct(address,words.size_bytes());
    }
    struct StationarySnapshot {};
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,const std::array<SourceRuntimeNativeWriteRange,4> &,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,StationarySnapshot) noexcept;
    // A cache sweep can have separate retry and bias outputs and a completed
    // resource fence. Only the scheduler's adapter can borrow five ranges.
    struct TextureClock {bool bound;};
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,std::span<const SourceRuntimeNativeWriteRange>,
        const SourceRuntimeWriteSerial &,std::span<const void *const>,TextureClock) noexcept;
    // The inclusive offset fits even for a region covering the full Xbox
    // address space. Keep each borrowed view to two native words on x64.
    struct Block {std::uint32_t base{},last{};std::byte *bytes{};};
    SourceRuntimeNativeWriteLease lease_;
    const SourceRuntimeWriteSerial &serial_;
    bool bind_outputs(SourceRuntimeMemory &,std::span<const SourceRuntimeNativeWriteRange>,std::size_t limit) noexcept;
    void admit(SourceRuntimeMemory &,std::span<const SourceRuntimeNativeWriteRange>,std::size_t limit=3) noexcept;
    template<std::size_t N>
    void admit_placement(SourceRuntimeMemory &,const std::array<SourceRuntimeNativeWriteRange,N> &,
                         const void *journal) noexcept;
    std::array<Block,5> blocks_{};
    std::uint64_t writes_{};
};
// Permission is checked for all owners before any topology notification or
// backing change. Observers must not throw and never grant permission.
void source_runtime_register_topology_guard(const SourceRuntimeMemory &,const void *owner,SourceRuntimeWriteGuard);
void source_runtime_unregister_topology_guard(const SourceRuntimeMemory &,const void *owner);
void source_runtime_validate_topology(const SourceRuntimeMemory &,std::uint32_t,std::size_t);
void source_runtime_register_topology_observer(const SourceRuntimeMemory &,const void *owner,SourceRuntimeWriteGuard);
void source_runtime_unregister_topology_observer(const SourceRuntimeMemory &,const void *owner);
void source_runtime_observe_topology(const SourceRuntimeMemory &,std::uint32_t,std::size_t) noexcept;
} // namespace halo2
