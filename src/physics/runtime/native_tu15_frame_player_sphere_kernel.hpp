#pragma once
#include "gameplay/multiplayer/native_tu15_frame_player_sphere.hpp"
#include "gameplay/multiplayer/native_tu15_player_unit_search_systems.hpp"
#include "physics/runtime/native_tu15_object_sphere_query.hpp"
#include "physics/runtime/native_tu15_sphere_flood_transfer_kernel.hpp"
#include "halo2/source_combat_action_tu15.hpp"

namespace halo2::native_frame_player_sphere {
using Owner = native_frame_tick::Owner;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;

inline bool reference() {
    static const bool disabled =
        std::getenv("HALO2_REFERENCE_FRAME_PLAYER_SPHERE") ||
        std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
        std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") ||
        std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") ||
        std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") ||
        std::getenv("HALO2_INSTRUCTION_CENSUS") ||
        std::getenv("HALO2_REFERENCE_PLAYER_UNIT_SEARCH") ||
        std::getenv("HALO2_VERIFY_PLAYER_UNIT_SEARCH") ||
        native_object_sphere_query_detail::reference_mode() ||
        native_object_sphere_query_detail::verify_mode();
    return disabled;
}
inline Counts *metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    struct Report : Counts {
        ~Report() {
            std::fprintf(stderr,"Native player sphere: calls=%llu direct=%llu declined=%llu faults=%llu "
                "inputs=%llu stores=%llu claims=%llu resumes=%llu invalidated=%llu reads=%llu returns=%llu\n",
                calls,direct,declined,faults,7*(direct+faults),11*(direct+faults),
                claims,resumes,invalidated,reads,returns);
        }
    };
    thread_local Report report;
    return &report;
}

class Scope final {
    Owner owner_;
    const Services &live_;
    const void *world_;
    Validate validate_;
    Word outer_;
    SourcePhysicsFactoryFloatingPoint fp_;
    const Provider *previous_{Provider::current};
    const Provider provider_{this, stage, enter};

    bool policy() const noexcept {
        const auto &c=live_.instruction_cursor;
        return world_ && validate_ && c.position==&owner_.cursor && c.executor==std::this_thread::get_id() &&
            live_.instruction && c.callback_type && live_.instruction.target_type()==*c.callback_type &&
            State::has_literal_service_sites(c) && !(c.first_trace && *c.first_trace) &&
            !(c.second_trace && *c.second_trace) && live_.immutable_instruction_cursor.identifies(live_) &&
            live_.required_owner && native_required_owner_policy_detail::preserves_instruction_policy(live_) &&
            validate_(world_,owner_,live_);
    }

    // 1503D0 has C8 bytes of locals, four PUSHes and one player argument
    // at 15082A. 153360 has a 40-byte (hex) output list and saves EBX
    // before the eleven stores. Authenticate its return and the complete
    // BD080 stack, including BA970/BAA40's deepest spills, as one extent.
    bool frame(Word entry,const Inputs *expected=nullptr) const noexcept {
        constexpr Word below=0x448u, above=0x70u;
        if((entry&3u) || entry<below || entry-below<owner_.low ||
            std::uint64_t(entry)+0x14cu!=outer_ || outer_>owner_.high ||
            !owner_.receipts || !owner_.unwatched || !owner_.unwatched(owner_.receipts,entry,40))return false;
        const auto stack=owner_.bank.try_write_extent(entry-below,below+above);
        if(!stack)return false;
        const auto pc=std::as_bytes(std::span(&owner_.cursor,1));
        const std::less<const std::byte *> before;
        if(before(pc.data(),stack->data()+stack->size()) && before(stack->data(),pc.data()+4))return false;
        const auto *slots=stack->data()+below;
        Word parent;
        std::memcpy(&parent,slots+0x6c,4);
        if(parent!=0x15082fu)return false;
        if(!expected)return true;
        Word ret;
        std::memcpy(&ret,slots,4);
        return ret==0x1533d9u && !std::memcmp(slots+4,expected,sizeof(*expected));
    }
    static bool stage(const void *context,const State &s,Word *cursor,Word entry,const Inputs &args,
                      Word ebp,Word esi) {
        const auto &self=*static_cast<const Scope *>(context);
        const auto &owner=self.owner_;
        auto *stats=metrics();
        if(stats)++stats->calls;
        const auto decline=[&] {if(stats)++stats->declined;return false;};
        if(std::endian::native!=std::endian::little || !native_object_sphere_query_detail::backend ||
           native_object_sphere_query_detail::bypass() || (_mm_getcsr()&0x1f80u)!=0x1f80u ||
           s.observe || s.active_mmx || s.fp.count || s.fp.top || (s.other_flags&0x400u) ||
           s.image!=SourcePhysicsContactImage::TitleUpdate15 || Pending::current ||
           native_frame_sphere_flood::Provider::current || &s.memory!=&owner.bank ||
           &s.services!=&self.live_ || cursor!=&owner.cursor || *cursor!=0x1533aeu ||
           !s.literal_service_sites || s.instruction_cursor!=&self.live_.instruction_cursor ||
           !self.policy() || s.gp[4]!=entry+0x6cu ||
           args.lists || args.types!=native_player_unit_search::search_types ||
           args.capacity!=native_player_unit_search::capacity || args.output!=entry+0x2cu ||
           args.center!=args.location+8u || !self.frame(entry))return decline();

        // The write policy and physical backing are held only for the
        // original eleven ordered stores. No borrow crosses Combat.
        using Window=SourceRuntimeNativeWriteWindow;
        Window frame(owner.bank,SourceRuntimeNativeWriteRange{entry,40},owner.serial,
                     {&owner.receipts,1},Window::PinPhysicalPages{});
        if(!frame)return decline();
        const auto store=[&](Word pc,Word offset,Word word) {
            *cursor=pc;
            if(!frame.store(entry+offset,std::as_bytes(std::span(&word,1))))std::terminate();
        };
        store(0x1533b6u,36,ebp);
        store(0x1533b7u,32,esi);
        store(0x1533b8u,28,args.capacity);
        store(0x1533beu,24,args.output);
        store(0x1533bfu,20,args.output);
        store(0x1533c0u,20,args.radius);
        store(0x1533c8u,16,args.center);
        store(0x1533ccu,12,args.location);
        store(0x1533cdu,8,args.types);
        store(0x1533d2u,4,args.lists);
        store(0x1533d4u,0,0x1533d9u);
        return true;
    }
    static bool resume(const void *context,Word entry,const Inputs &args) noexcept {
        const auto &self=*static_cast<const Scope *>(context);
        return self.policy() && self.frame(entry,&args);
    }
    static void enter(const void *context,State &s,Word entry,const Inputs &args) {
        const auto &self=*static_cast<const Scope *>(context);
        auto abi=s.save();
        Pending pending{&self.provider_,&s.memory,&s.services,&self.owner_.cursor,entry,args,metrics(),resume};
        struct Restore {
            Pending *previous;
            ~Restore(){Pending::current=previous;}
        } restore{std::exchange(Pending::current,&pending)};
        // The same Combat owner as World::required, including Shadow's
        // independent permission for BD114 and the interrupted ABI.
        native_frame_sphere_flood::Scope child(self.owner_,self.live_,self.world_,self.validate_,self.fp_);
        try {
            source_run_combat_action_tu15(s.memory,0xbd080u,abi,self.fp_,s.services,s.observe);
        } catch(...) {
            if(pending.stats)++pending.stats->faults;
            s.load(abi);
            throw;
        }
        if(pending.stats) {
            ++pending.stats->direct;
            if(!pending.claimed)++pending.stats->invalidated;
        }
        s.load(abi);
    }

public:
    Scope(Owner owner,const Services &live,const void *world,Validate validate,Word outer,
          SourcePhysicsFactoryFloatingPoint fp)
        :owner_(owner),live_(live),world_(world),validate_(validate),outer_(outer),fp_(fp) {
        Provider::current=previous_ || reference() ? nullptr : &provider_;
    }
    Scope(const Scope &)=delete;
    Scope &operator=(const Scope &)=delete;
    ~Scope(){Provider::current=previous_;}
};
} // namespace halo2::native_frame_player_sphere
