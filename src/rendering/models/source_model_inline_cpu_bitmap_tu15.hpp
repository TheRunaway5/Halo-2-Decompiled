#pragma once
#include "halo2/physics_world_runtime.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/tags/types.hpp"
#include <functional>
namespace halo2::private_cpu_bitmap {
// Exact3DAF0 (or its D3D90 query, entered from native 3DAF0) CPU bitmap boundary. The provider must authenticate
// this exact requested full-salt handle + canonical root/current source, then
// stage/refresh actual owned frame0 data through the retained Backing owner.
using InlineBitmapFirstRow = std::function<unsigned(TagHandle requested,
                                                   unsigned canonical_root)>;
// Only D459D's exact four-byte
// caller-stack read -> D45A5 -> D5610 -> D563B/root+48 read may be projected.
// All descendant services receive the actual bank after exact adapter identity
// validation. Original/non-MCC entrypoints must continue using the old runner.
void run_model_3daf0_with_inline_cpu_bitmaps(SourceRuntimeMemory&,
    SourcePhysicsWorldRuntimeAbi&,SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices&,
    const SourcePhysicsContactRecordObserver&,
    const InlineBitmapFirstRow&,std::uint32_t entry=0x3daf0u);

// This callback still delivers every instruction in unmodified model builds.
// The TU1.5 binder can separate its two responsibilities only after pinning
// both sides of D45A5. The nested services retain the adapter's bank owner.
// All references are local to the synchronous model call.
class BitmapInstructions final {
    using Memory=SourcePhysicsContactMemory;
    using Services=SourcePhysicsWorldRuntimeServices;
    Memory& memory_;
    const Services& routed_;
    const Services* original_;
    const Memory* bank_;
    bool (*idle_)(const Memory&) noexcept;
    void (*visit_)(Memory&,std::uint32_t);
    // Only the explicitly routed services expose the narrow observer. The
    // unmodified runner receives the full callback and the original owner.
    // Both paths forward descendants to that same checked adapter.
    struct RoutedOwner {
        const BitmapInstructions& binding;
        const Services::RequiredOwner& descendant;
        void operator()(Memory& source,const SourcePhysicsContactRuntimeCall& call,
                        SourcePhysicsWorldRuntimeAbi& state,const SourcePhysicsContactRecordObserver& observer)const {
            descendant(source,call,state,observer);
        }
    };
    BitmapInstructions(Memory& memory,const Services& routed,const Services& original,const Memory& bank,
                       bool (*idle)(const Memory&) noexcept,void (*visit)(Memory&,std::uint32_t))
        :memory_(memory),routed_(routed),original_(&original),bank_(&bank),idle_(idle),visit_(visit){}
    friend void run_model_3daf0_with_inline_cpu_bitmaps(SourceRuntimeMemory&,
        SourcePhysicsWorldRuntimeAbi&,SourcePhysicsFactoryFloatingPoint,const Services&,
        const SourcePhysicsContactRecordObserver&,const InlineBitmapFirstRow&,std::uint32_t);
public:
    // D3D90's collision child is already routed to the original bank by
    // the adapter. Only the exact live wrapper can attest that relationship.
    // Compare the caller identity without dereferencing a saved pointer.
    static bool routes_probe(const Memory& memory,const Services& routed,
                             const Memory& bank,const Services& original) noexcept {
        const auto* owner=routed.required_owner.target<RoutedOwner>();
        if(!owner)return false;
        const auto& b=owner->binding;
        return &b.routed_==&routed && &b.memory_==&memory && b.bank_==&bank &&
               b.original_==&original && original.immutable_instruction_cursor.identifies(original) &&
               b.idle_(memory);
    }
    void observe(std::uint32_t pc)const {visit_(memory_,pc);}
    void operator()(std::uint32_t pc)const {observe(pc);routed_.instruction(pc);}
    static void observe_routed(Memory& memory,const Services& services,std::uint32_t pc) {
        const auto* owner=services.required_owner.target<RoutedOwner>();
        if(owner && &owner->binding.memory_==&memory && &owner->binding.routed_==&services)
            owner->binding.observe(pc);
    }
    static const BitmapInstructions* for_model(Memory& memory,const Services& services,std::uint32_t entry) {
        const auto* binding=services.instruction.target<BitmapInstructions>();
        return binding && &binding->memory_==&memory && (entry==0xd3d90u || entry==0x3daf0u)
            ? binding : nullptr;
    }
    const Services& routed()const {return routed_;}
};
}
