#pragma once
#include "native_tu15_effect_slot_scan.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include <cstdio>
#include <optional>

namespace halo2::native_effect_transform_product_detail {
inline bool reference_mode(){
    static const bool enabled=[]{const auto*p=std::getenv("HALO2_REFERENCE_EFFECT_TRANSFORM_PRODUCT");return p&&*p;}();
    return enabled||native_tu15_leaves::reference_mode();
}
struct UnchangedFlags {};
using Machine=native_tu15_leaves::Machine<UnchangedFlags>;
struct SseEnvironment {
    SourcePhysicsWorldRuntimeAbi&abi;unsigned host;
    explicit SseEnvironment(SourcePhysicsWorldRuntimeAbi&a):abi(a),host(_mm_getcsr()){
        _mm_setcsr(abi.floating_point->mxcsr);
    }
    ~SseEnvironment(){abi.floating_point->mxcsr=_mm_getcsr();_mm_setcsr(host);}
};
// Only transport the complete retained ABI at observable boundaries. The shared
// matrix kernel owns the row composition, aliases and exact 4/8-byte accesses.
struct Access {
    SourcePhysicsContactMemory&memory;SourcePhysicsWorldRuntimeAbi&abi;
    const SourcePhysicsContactRecordObserver&observe;Machine&machine;
    std::uint32_t*position;std::optional<SseEnvironment>environment;
    void publish(){
        abi.gp=machine.gp;
        for(unsigned n=0;n<8;++n)std::memcpy(abi.xmm[n].data(),&machine.x[n],16);
        if(environment)abi.floating_point->mxcsr=_mm_getcsr();
    }
    void at(std::uint32_t pc){publish();if(position)*position=pc;}
    void begin_arithmetic(std::uint32_t pc){at(pc);environment.emplace(abi);}
    std::uint32_t rd(std::uint32_t pc,std::uint32_t address,unsigned bytes){
        at(pc);std::array<std::byte,4>storage{};memory.read(address,std::span(storage).first(bytes));
        std::uint32_t value{};for(unsigned n=0;n<bytes;++n)value|=std::to_integer<unsigned>(storage[n])<<(8u*n);
        return value;
    }
    __m128 half(std::uint32_t pc,std::uint32_t address,__m128 value,unsigned offset){
        at(pc);std::array<std::byte,8>storage{};memory.read(address,storage);
        std::memcpy(reinterpret_cast<std::byte*>(&value)+offset,storage.data(),8);return value;
    }
    void st(std::uint32_t pc,std::uint32_t address,unsigned bytes,std::uint64_t value){
        at(pc);SourcePhysicsContactRecordStore event{pc,address,{},std::vector<std::byte>(bytes)};
        if(observe){event.before.resize(bytes);memory.read(address,event.before);}
        for(unsigned n=0;n<bytes;++n)event.written[n]=std::byte(value>>(8u*n));
        memory.write(address,event.written);if(observe)observe(event);
    }
};
struct BasisCounts {
    std::uint64_t calls{}, accepted{}, reads{}, stack_reads{}, fallback_reads{}, stores{};
    ~BasisCounts() {
        std::fprintf(stderr, "Native effect basis fields: calls=%llu accepted=%llu reads=%llu stack_reads=%llu fallback_reads=%llu stores=%llu\n",
            (unsigned long long)calls, (unsigned long long)accepted, (unsigned long long)reads,
            (unsigned long long)stack_reads, (unsigned long long)fallback_reads, (unsigned long long)stores);
    }
};
inline BasisCounts *basis_counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local BasisCounts totals;
    return &totals;
}
inline bool basis_reference() {
    static const bool reference = [] {
        const auto *inputs = std::getenv("HALO2_REFERENCE_MATRIX_INPUTS");
        return std::getenv("HALO2_REFERENCE_FRAME_EFFECT_BASIS_FIELDS") || (inputs && *inputs);
    }();
    return reference;
}

// Only the event-location composition at 17BA85 enters this adapter.
// ECX/EDX name the two matrices, [ESP+4] is the destination, and [ESP]
// remains live until RET 4. A matrix store may overwrite a later input or
// the return word, so no input pointer survives even one virtual access.
struct BasisAccess : Access {
    BasisCounts *counts;

    const std::byte *field(std::uint32_t pc, std::uint32_t address, unsigned width) {
        if (!observe) {
            if (const auto *page = memory.direct_page(address, width)) {
                if (counts) {
                    ++counts->reads;
                    if (pc == 0x145560u || pc == 0x14566eu) ++counts->stack_reads;
                }
                return page->bytes + (address & 4095u);
            }
        }
        if (counts) ++counts->fallback_reads;
        return nullptr;
    }
    std::uint32_t rd(std::uint32_t pc, std::uint32_t address, unsigned bytes) {
        const auto *source = field(pc, address, bytes);
        if (!source) return Access::rd(pc, address, bytes);
        at(pc);
        std::uint32_t value{};
        std::memcpy(&value, source, bytes);
        return value;
    }
    __m128 half(std::uint32_t pc, std::uint32_t address, __m128 value, unsigned offset) {
        const auto *source = field(pc, address, 8);
        if (!source) return Access::half(pc, address, value, offset);
        at(pc);
        std::memcpy(reinterpret_cast<std::byte *>(&value) + offset, source, 8);
        return value;
    }
    void st(std::uint32_t pc, std::uint32_t address, unsigned bytes, std::uint64_t value) {
        if (observe) return Access::st(pc, address, bytes, value);
        at(pc);
        const auto data = std::as_bytes(std::span(&value, 1)).first(bytes);
        memory.write(address, data);
        if (counts) ++counts->stores;
        // A writer can install observation after a store with no preimage.
        if (observe) observe({pc, address, {}, {data.begin(), data.end()}});
    }
};

inline bool basis_fields(std::uint32_t caller, const SourcePhysicsContactRecordObserver &observe,
                         BasisCounts *&counts) {
    if (caller != 0x17ba85u) return false;
    counts = basis_counts();
    if (counts) ++counts->calls;
    if (observe || basis_reference() || std::endian::native != std::endian::little) return false;
    if (counts) ++counts->accepted;
    return true;
}

template<class Io>
inline void run(Io &access) {
    try { native_tu15_leaves::kernel_145560(access, access.machine); }
    catch (...) { access.publish(); throw; }
    access.publish();
}

inline void product(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
                    const SourcePhysicsContactRecordObserver &observe, std::uint32_t *position, std::uint32_t caller) {
    Machine machine{};
    machine.gp = abi.gp;
    for (unsigned n = 0; n < 8; ++n) std::memcpy(&machine.x[n], abi.xmm[n].data(), 16);
    BasisCounts *counts{};
    if (basis_fields(caller, observe, counts)) {
        BasisAccess access{{memory, abi, observe, machine, position, {}}, counts};
        run(access);
    } else {
        Access access{memory, abi, observe, machine, position, {}};
        run(access);
    }
}

inline bool try_native(SourcePhysicsContactMemory&memory,SourcePhysicsWorldRuntimeAbi&abi,
    const SourcePhysicsWorldRuntimeServices&services,const SourcePhysicsContactRecordObserver&observe){
#if !(defined(__i386__) || defined(__x86_64__)) || defined(_MSC_VER)
    return false;
#else
    if(reference_mode()||native_tu15_leaves::verify_mode()||abi.active_mmx||!abi.floating_point||
       (abi.floating_point->mxcsr&0x1f80u)!=0x1f80u||(abi.floating_point->mxcsr&~0xffffu)||
       !native_effect_slot_scan_detail::admitted_protocol(services,observe))return false;
    // Only a World-sealed cursor also identifies the original CALL site.
    // Other instruction cursors are outputs and may be uninitialized.
    auto *position = services.instruction ? services.instruction_cursor.position : nullptr;
    const auto caller = position && services.immutable_instruction_cursor.identifies(services) ? *position : 0u;
    product(memory, abi, observe, position, caller);
    return true;
#endif
}
} // namespace halo2::native_effect_transform_product_detail
