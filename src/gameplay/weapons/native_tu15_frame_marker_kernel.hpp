#pragma once

#include "gameplay/weapons/native_tu15_frame_marker.hpp"
#include "gameplay/weapons/native_tu15_frame_marker_lookup.hpp"
#include "gameplay/weapons/native_tu15_frame_effect_location_copy.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_frame_marker_product.hpp"
#include "physics/runtime/native_tu15_frame_marker_rotation.hpp"
#include "physics/runtime/native_tu15_frame_marker_emission.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/vehicles/vehicle_marker_matrix_instruction.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_marker {
using Owner=native_frame_tick::Owner;

// The original lookup indexes the low 16 bits even for a stale datum.
// Keep the complete handle for the result and for each inherited owner.
struct ObjectHeader { Word flags,unknown,object; };
struct Object {
    Word definition;
    std::uint8_t flags;
    std::byte unused[15];
    Word parent;
};
struct Tag { Word group,unknown,definition,unused; };
static_assert(sizeof(ObjectHeader)==12 && sizeof(Tag)==16 &&
              offsetof(Object,parent)==0x14 && sizeof(Object)==0x18);

struct Counts {
    std::uint64_t world{},vehicle{},inherited{},stores{},refused{},callbacks{};
};
inline Counts* metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if (!enabled) return nullptr;
    struct Totals : Counts {
        ~Totals() {
            std::fprintf(stderr,"Native frame markers: world=%llu vehicle=%llu inherited=%llu stores=%llu "
                         "refused=%llu callbacks=%llu\n",
                         (unsigned long long)world,(unsigned long long)vehicle,(unsigned long long)inherited,
                         (unsigned long long)stores,(unsigned long long)refused,(unsigned long long)callbacks);
        }
    };
    thread_local Totals result;
    return &result;
}

// All reads finish before any writes. Decline if a read would alias a
// stack word, including through a second address mapping of the same bank.
struct Inputs {
    const SourceRuntimeMemory& bank;
    std::span<const std::byte> scratch;
    template<class T> bool read(std::uint64_t address,T& result) const {
        if (address + sizeof(T) > (1ull<<32)) return false;
        const auto region=bank.try_read_view(Word(address),sizeof(T));
        if (!region) return false;
        const auto p=reinterpret_cast<std::uintptr_t>(region->data());
        const auto out=reinterpret_cast<std::uintptr_t>(scratch.data());
        if (p<out+scratch.size() && out<p+sizeof(T)) return false;
        std::memcpy(&result,region->data(),sizeof(T));
        return true;
    }
    template<class T> bool index(Word base,Word datum,T& result) const {
        return read(std::uint64_t(base)+sizeof(T)*(datum&0xffffu),result);
    }
};

struct Selection {
    std::array<Word,16> handles;
    unsigned depth{};
    Word ecx{},edx{};
};
enum class Result { selected, callback, unavailable };
inline Result lookup(const Inputs& in,Word handle,Selection& out) {
    Word array,rows,tags{};
    if (!in.read(0x4ecbd0u,array) || !in.read(std::uint64_t(array)+0x44u,rows))
        return Result::unavailable;
    bool have_tags{};
    // Resolve one chain without an intervening call. A longer chain or
    // a cycle is left to the real caller, without modifying any slot.
    while (out.depth<out.handles.size()) {
        ObjectHeader header;
        Object object;
        if (!in.index(rows,handle,header) || !in.read(header.object,object)) return Result::unavailable;
        out.handles[out.depth++]=handle;
        out.ecx=array;
        out.edx=rows;
        if (object.parent!=0xffffffffu) {
            Tag tag;
            std::uint8_t flags;
            if (!have_tags && !in.read(0x4f0414u,tags)) return Result::unavailable;
            have_tags=true;
            if (!in.index(tags,object.definition,tag) ||
                !in.read(std::uint64_t(tag.definition)+2u,flags)) return Result::unavailable;
            if (flags&0x10u) {
                handle=object.parent;
                continue;
            }
            out.ecx=tag.definition;
            out.edx=(tags&0xffffff00u)|(flags>>4u);
        }
        if (object.flags&1u) {
            std::uint8_t kind;
            if (!in.read(std::uint64_t(header.object)+0xaau,kind)) return Result::unavailable;
            if ((1u<<(kind&31u))&0x1cu) return Result::callback;
            out.ecx=(out.ecx&0xffffff00u)|kind;
        }
        return Result::selected;
    }
    return Result::unavailable;
}

// The sound loop parks its FP environment around each operation. The
// integer-only BACD0 still loads the sound packet into the host and
// publishes it on return. Keep that transition local to a sealed BAD73.
struct AudioParentTransfer {
    Word mxcsr_delta{};
    bool control{},status{};
    bool changed() const {return control || status || mxcsr_delta;}
    void record(ParentCounts* parent) const {
        if (!parent) return;
        parent->control+=control;
        parent->status+=status;
        parent->mxcsr_control+=(mxcsr_delta&~0x3fu)!=0;
        parent->mxcsr_status+=(mxcsr_delta&0x3fu)!=0;
    }
    static bool prepare(const Abi& abi,ParentCounts* parent,AudioParentTransfer* transfer) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        std::uint16_t cw,sw;
        asm volatile("fnstcw %0; fnstsw %1":"=m"(cw),"=m"(sw)::"memory");
        const auto& packet=*abi.floating_point;
        const AudioParentTransfer difference{_mm_getcsr()^packet.mxcsr,
            cw!=packet.x87_control_word,(sw&0xbfu)!=(abi.x87_status&0x3fu)};
        if (!difference.changed()) return true;
        static const bool reference=std::getenv("HALO2_REFERENCE_AUDIO_PARENT_FP")!=nullptr;
        // A pending host exception must reach the original waiting
        // instruction with the original argument and return stores visible.
        if (transfer && !(sw&0x8080u) && !reference) {
            *transfer=difference;
            return true;
        }
        difference.record(parent);
#else
        if (parent) ++parent->backend;
#endif
        return false;
    }
    void commit(Abi& abi,ParentCounts* parent) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        // Match State::load_scalar_state and State::save. The source TOP,
        // condition bits, logical x87 stack and XMM lanes do not change.
        auto& packet=*abi.floating_point;
        asm volatile("fldcw %0"::"m"(packet.x87_control_word):"memory");
        _mm_setcsr(packet.mxcsr);
        std::uint16_t sw;
        asm volatile("fnstsw %0":"=m"(sw)::"memory");
        if ((sw&0xbfu)!=(abi.x87_status&0x3fu))
            physics_contact_runtime_detail::source_load_x87_exception_flags(abi.x87_status);
        asm volatile("fnstcw %0":"=m"(packet.x87_control_word)::"memory");
        abi.x87_status=(abi.x87_status&~0x3fu)|physics_contact_runtime_detail::source_x87_exception_flags();
        packet.mxcsr=_mm_getcsr();
        record(parent);
        if (parent) ++parent->synced;
#endif
    }
};

// BAD72 passes the starting datum in ESI. Consume it by value and
// reproduce the original memory residue and exact logical store count.
inline bool select(const Owner& owner,Abi& abi,Counts* count,bool vehicle,ParentCounts* parent=nullptr,
                   AudioParentTransfer transfer={}) {
    auto& gp=abi.gp;
    const auto top=gp[4];
    const auto refuse=[&](auto reason){if (count) ++count->refused;return decline_parent(parent,reason);};
    if (std::endian::native!=std::endian::little || top<16u || top>owner.high || top-16u<owner.low)
        return refuse(&ParentCounts::inputs);
    if (!owner.receipts || !owner.unwatched || !owner.unwatched(owner.receipts,top-16u,16u))
        return refuse(&ParentCounts::writes);
    const auto scratch=owner.bank.try_write_extent(top-16u,16u);
    if (!scratch) return refuse(&ParentCounts::writes);
    Selection out;
    const auto status=lookup({owner.bank,*scratch},gp[6],out);
    if (status==Result::callback) {
        // A pickup requires FC510 and can rebind the table. Run its full
        // original parent, including the authentic call and observation.
        if (count) ++count->callbacks;
        return decline_parent(parent,&ParentCounts::callback);
    }
    if (status!=Result::selected) return refuse(&ParentCounts::inputs);
    const std::array ranges{SourceRuntimeNativeWriteRange{top-16u,16u}};
    SourceRuntimeNativeWriteWindow window(owner.bank,ranges,owner.serial,std::array{owner.receipts});
    if (!window) return refuse(&ParentCounts::writes);
    // A callback, alias, missing input or refused write must see the
    // original host environment on entry to the checked service.
    if (transfer.changed()) transfer.commit(abi,parent);
    const auto residue=[&](Word offset,Word value) {
        if (!window.store(top-offset,std::as_bytes(std::span(&value,1)))) std::terminate();
    };
    residue(4,gp[6]);
    residue(8,0xbad78u);
    for (unsigned i=0;i<out.depth;++i) {
        if (i) residue(4,out.handles[i]);
        residue(12,gp[6]);
        residue(16,gp[7]);
    }
    gp[0]=out.handles[out.depth-1];
    gp[1]=out.ecx;
    gp[2]=out.edx;
    abi.eflags=(abi.eflags&~0x8d5u)|0x44u; // last test was zero
    owner.cursor=0xbad51u;
    if (count) {
        ++(vehicle ? count->vehicle : count->world);
        count->inherited+=out.depth-1;
        count->stores+=window.writes();
    }
    return true;
}

enum class Caller { object_pass, world_root, audio_root };

// A render attachment or sound emitter borrows the provider for one BAD60.
// Recheck the enclosing World's authority after each nested service.
struct WorldGuard {
    const void *context{};
    bool (*valid)(const void *, const Owner &, const Services &) noexcept{};
};

class Batch {
    // A live root constructs its descriptor locally. The bank, cursor and
    // serial belong to the world and outlive this batch.
    const Owner owner_;
    const Caller caller_;
    const Services& world_;
    const WorldGuard guard_;
    const Provider* previous_{Provider::current};
    Provider provider_{this,invoke,authorize,native_frame_gather::world_marker_product,lookup_group,
                       emission::prepare,copy_location,native_frame_gather::world_marker_rotation};
    bool compatible(const SourcePhysicsContactMemory& memory,const Abi& abi,Word* cursor,ParentCounts* parent) const {
        if (&owner_.bank!=&memory) return ParentCounts::reject(parent,&ParentCounts::policy_bank);
        if (cursor!=&owner_.cursor) return decline_parent(parent,&ParentCounts::cursor);
        if (!abi.floating_point || abi.active_mmx || abi.x87_depth>8u || (abi.x87_status&0x8080u) ||
            (abi.floating_point->x87_control_word&0x3fu)!=0x3fu ||
            (abi.floating_point->mxcsr&0x1f80u)!=0x1f80u || (abi.floating_point->mxcsr&0xffff0000u))
            return decline_parent(parent,&ParentCounts::packet);
        return true;
    }
    static const Owner* authorize(const void* context,SourcePhysicsContactMemory& memory,
                                  const Abi& abi,const Services& services,Word* cursor) {
        return checked(context,memory,abi,services,cursor,nullptr);
    }
    static const Owner* checked(const void* context,SourcePhysicsContactMemory& memory,
                                const Abi& abi,const Services& services,Word* cursor,ParentCounts* parent,
                                AudioParentTransfer* transfer=nullptr) {
        const auto& self=*static_cast<const Batch*>(context);
        const auto& policy=services.instruction_cursor;
        const auto deny=[&](auto reason) -> const Owner* {decline_parent(parent,reason);return nullptr;};
        const auto reject=[&](auto reason) -> const Owner* {ParentCounts::reject(parent,reason);return nullptr;};
        if (&services!=&self.world_) return reject(&ParentCounts::policy_table);
        if (!services.immutable_instruction_cursor.identifies(services)) return reject(&ParentCounts::policy_binding);
        if (self.guard_.valid && !self.guard_.valid(self.guard_.context,self.owner_,services))
            return reject(&ParentCounts::policy_world);
        if (!self.compatible(memory,abi,cursor,parent)) return nullptr;
        if (!services.required_owner) return reject(&ParentCounts::policy_owner);
        if (policy.position!=cursor) return deny(&ParentCounts::cursor);
        if (!policy.literal_service_sites) return reject(&ParentCounts::policy_literal);
        if ((policy.first_trace && *policy.first_trace) || (policy.second_trace && *policy.second_trace))
            return reject(&ParentCounts::policy_trace);
        if (!native_required_owner_policy_detail::preserves_instruction_policy(services))
            return reject(&ParentCounts::policy_handler);
        // The later group lookup (BADFF) and every other authorization
        // remain read-only and require an already matching packet.
        if (self.caller_==Caller::audio_root && (*cursor==0xbad6du || *cursor==0xbadfbu) &&
            !AudioParentTransfer::prepare(abi,parent,*cursor==0xbad6du?transfer:nullptr))
            return deny(&ParentCounts::audio_fp);
        return &self.owner_;
    }
    static bool invoke(const void* context,SourcePhysicsContactMemory& memory,Abi& abi,
                       const Services& services,Word* cursor,ParentCounts* parent) {
        const auto& self=*static_cast<const Batch*>(context);
        if (const auto* vehicle=services.instruction.target<VehicleMarkerMatrixInstruction>()) {
            if (self.caller_!=Caller::object_pass) return ParentCounts::reject(parent,&ParentCounts::policy_vehicle_batch);
            if (!self.compatible(memory,abi,cursor,parent)) return false;
            if (!vehicle->parent_route(services,cursor)) return ParentCounts::reject(parent,&ParentCounts::policy_vehicle_route);
            return select(self.owner_,abi,metrics(),true,parent);
        }
        AudioParentTransfer transfer;
        const auto* owner=checked(context,memory,abi,services,cursor,parent,&transfer);
        return owner && select(*owner,abi,metrics(),false,parent,transfer);
    }
public:
    Batch(const Owner& owner,const Services& services,Caller caller=Caller::object_pass,WorldGuard guard={})
        :owner_(owner),caller_(caller),world_(services),guard_(guard) {
        static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_MARKERS") ||
            std::getenv("HALO2_REFERENCE_MARKER_OWNER") || std::getenv("HALO2_REFERENCE_OBJECT_PARENT_MODE");
        if (!reference) Provider::current=&provider_;
    }
    Batch(const Batch&)=delete;
    Batch& operator=(const Batch&)=delete;
    ~Batch(){Provider::current=previous_;}
};
}
