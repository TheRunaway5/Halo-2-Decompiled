#pragma once
#include <array>
#include <exception>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace halo2 { class SourcePhysicsContactMemory; }

namespace halo2::execution_accounting {
// The nearest measured parent can have many different required callees.
// Record the actual call (or tail transfer) at the world dispatcher.
void required_call(std::uint32_t site,std::uint32_t target,bool tail) noexcept;

// Observe reads issued to the live memory bank, without probing it or
// changing the instruction cursor. The first 16 words above entry ESP
// are a bounded sample. They can include caller locals as well as inputs.
// A granted view can be read multiple times. Count its grant separately
// from the instrumented field loads that actually use it.
// Raw pointer dereferences without an explicit probe remain unmeasured.
struct RegisterSample;
class Scope;
class RequiredCall {
    friend class Scope;
    const Scope *dispatcher_{};
    const void *bank_;
    const std::uint32_t sp_;
    void *const row_;
    RequiredCall *const previous_;
    const std::uint32_t *const cursor_;
    // The published instruction may describe the active owner or an earlier
    // store. It is an observation, never a request to advance the cursor.
    void operand(std::uint32_t offset, std::size_t size, unsigned kind) const noexcept;
    inline static thread_local RequiredCall *current_{};
    std::uint64_t return_reads_{}, near_reads_{}, return_views_{}, near_views_{};
    std::uint64_t return_scalars_{}, near_scalars_{};
public:
    RequiredCall(std::uint32_t site, std::uint32_t target, bool tail,
                 const void *bank, std::uint32_t sp,
                 const std::uint32_t *cursor = nullptr) noexcept;
    ~RequiredCall() noexcept;
    bool tracks_registers() const noexcept;
    void register_changes(const RegisterSample &,const RegisterSample &,bool) const noexcept;
    RequiredCall(const RequiredCall &) = delete;
    RequiredCall &operator=(const RequiredCall &) = delete;
    // A direct load bypasses the provider. Use the same base address as
    // required_entry_original even for an adapter with multiple bases.
    // Only the consuming operation calls this, never a page lookup.
    template<class Memory>
    static void copied(const Memory &memory, std::uint32_t address, std::size_t bytes) noexcept {
        if constexpr (std::is_convertible_v<const Memory *, const SourcePhysicsContactMemory *>) {
            const SourcePhysicsContactMemory *bank = &memory;
            if (bytes && bytes <= 4) scalar(bank, address, static_cast<unsigned>(bytes));
            else if (bytes) access(bank, address, bytes, false);
        }
    }
    static void scalar(const void *bank, std::uint32_t address, unsigned bytes) noexcept {
        auto *const c = current_;
        if (!c || !c->row_ || !c->sp_ || bank != c->bank_ || address < c->sp_) return;
        const auto offset = address - c->sp_;
        if (offset < 4) ++c->return_scalars_;
        else if (offset < 68) ++c->near_scalars_;
        if (offset < 68) c->operand(offset, bytes, 2);
    }
    static void access(const void *bank, std::uint32_t address, std::size_t bytes, bool view) noexcept {
        auto *const c = current_;
        if (!c || !c->row_ || !bytes || !c->sp_ || bank != c->bank_ || address < c->sp_) return;
        const auto offset = address - c->sp_;
        if (offset < 4) ++(view ? c->return_views_ : c->return_reads_);
        else if (offset < 68) ++(view ? c->near_views_ : c->near_reads_);
        if (offset < 68) c->operand(offset, bytes, view ? 1 : 0);
    }
};

// These counters record changed outputs on return or unwind. An unchanged
// register may still have been an input or a result. Never read the contents
// of an x87 or MMX slot that might be dead, or perform arithmetic on samples.
struct RegisterSample {
    std::array<std::uint32_t,8> gp;
    std::array<std::array<std::uint32_t,4>,8> xmm;
    std::uint32_t eflags, fs_base, depth, status, control, mxcsr;
    bool has_control, mmx;
    template<class Abi> static RegisterSample capture(const Abi &a) noexcept {
        const auto &fp=a.floating_point;
        return {a.gp,a.xmm,a.eflags,a.fs_base,a.x87_depth,a.x87_status,
                fp?std::uint32_t(fp->x87_control_word):0u,fp?fp->mxcsr:0u,bool(fp),bool(a.active_mmx)};
    }
};

template<class Abi> class RequiredRegisters {
    const RequiredCall &call_;
    const Abi &abi_;
    const int exceptions_;
    RegisterSample entry_;
public:
    RequiredRegisters(const RequiredCall &call,const Abi &abi) noexcept :
        call_(call),abi_(abi),exceptions_(call.tracks_registers()?std::uncaught_exceptions():-1) {
        if(exceptions_>=0)entry_=RegisterSample::capture(abi_);
    }
    ~RequiredRegisters() noexcept {
        if(exceptions_>=0)call_.register_changes(entry_,RegisterSample::capture(abi_),
                                                 std::uncaught_exceptions()>exceptions_);
    }
    RequiredRegisters(const RequiredRegisters &)=delete;
    RequiredRegisters &operator=(const RequiredRegisters &)=delete;
};

// Only the disposable accounting build marks these intervals. A nested
// phase temporarily replaces its parent on this executor. Work without
// an explicit owner stays in the ordinary whole-process counters.
struct FrameScope {
    enum Phase : unsigned { command, display, effects, placement, update, move, late, count };
    inline static thread_local Phase current=count;
    const Phase previous;
    explicit FrameScope(Phase phase) noexcept:previous(current) {current=phase;}
    ~FrameScope(){current=previous;}
    FrameScope(const FrameScope&)=delete;
    FrameScope& operator=(const FrameScope&)=delete;
};
}
