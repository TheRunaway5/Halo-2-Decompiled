#pragma once
#include <atomic>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <thread>
#include <span>
namespace halo2 {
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
// Permission-policy admission for an ordinary native memory block. Unknown
// observers and any guard that can affect a requested write refuse admission;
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
    ~SourceRuntimeNativeWriteLease();
    explicit operator bool()const noexcept{return memory_!=nullptr;}
    SourceRuntimeNativeWriteRefusal refusal()const noexcept{return refusal_;}
    SourceRuntimeNativeWriteLease(const SourceRuntimeNativeWriteLease&)=delete;
    SourceRuntimeNativeWriteLease(SourceRuntimeNativeWriteLease&&)=delete;
private:
    friend class SourceRuntimeNativeWriteWindow;
    friend bool source_runtime_try_write_words(SourceRuntimeMemory &,std::uint32_t,
        std::span<const std::uint32_t>,const SourceRuntimeWriteSerial &,std::span<const void *const>) noexcept;
    SourceRuntimeNativeWriteLease(const SourceRuntimeMemory &,
        std::span<const SourceRuntimeNativeWriteRange>,std::span<const void *const>,
        const SourceRuntimeWriteSerial *serial) noexcept;
    const SourceRuntimeMemory *memory_{};
    const std::thread::id executor_=std::this_thread::get_id();
    SourceRuntimeNativeWriteRefusal refusal_=SourceRuntimeNativeWriteRefusal::None;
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
// order. Borrow at most two ordinary extents under one permission check and
// publish the exact store count on exit, including exception unwinding.
// As with the lease, the caller owns the executor and stable bank topology.
// End the borrow before a service call or an ordinary, possibly observed write.
class SourceRuntimeNativeWriteWindow final {
public:
    SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &,std::span<const SourceRuntimeNativeWriteRange>,
        const SourceRuntimeWriteSerial &,std::span<const void *const> inert_observers={}) noexcept;
    ~SourceRuntimeNativeWriteWindow();
    explicit operator bool() const noexcept {return blocks_[0].bytes!=nullptr;}
    bool store(std::uint32_t address,std::span<const std::byte> input) noexcept {
        for(const auto& block:blocks_) {
            const auto offset=address-block.base;
            if(offset<block.size && input.size()<=block.size-offset && !input.empty()) {
                if(input.size()==4)std::memmove(block.bytes+offset,input.data(),4);
                else std::memmove(block.bytes+offset,input.data(),input.size());
                ++writes_;
                return true;
            }
        }
        return false;
    }
    std::uint64_t writes() const noexcept {return writes_;}
private:
    struct Block {std::uint32_t base{};std::size_t size{};std::byte *bytes{};};
    SourceRuntimeNativeWriteLease lease_;
    const SourceRuntimeWriteSerial &serial_;
    std::array<Block,2> blocks_{};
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
