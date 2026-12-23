// Built by tools/validate_native_object_sound_request_tu15.py. Exercise
// the complete native 18D5A0 caller, including its consumption of AL,
// the live World's request hook, and the independent 18F9B0 publication.
#include "native_tu15_object_sound_request_fixture.hpp"

namespace halo2::native_tu15_sound {
const Views *object_loop_views() { return nullptr; }
void object_loop_call(LoopContext &c, Abi &a, std::uint32_t address) {
    for (const auto &entry : object_loop_source_routines())
        if (entry.address == address) return entry.run(c, a);
#include "audio_resolver.inc"
}
} // namespace halo2::native_tu15_sound

namespace halo2::native_object_sound_transfer {
// The fixture's first object scale callback revokes the nested grant.
// The three independently tested transfers must then use ordinary services.
void marker_locations(Memory &, Abi &, const Services &, MarkerInput) { std::terminate(); }
void model_channel(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &,
                   const Observer &, ChannelInputs) { std::terminate(); }
void map_relation(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &,
                  const Observer &, RelationInputs) { std::terminate(); }
} // namespace halo2::native_object_sound_transfer

namespace {
struct Checks {
    bool direct;
    unsigned total{}, original{}, fault{}, service{}, notification{}, observed{}, interrupts{}, instructions{};
    void compare(Word entry,Test test,Word seed) {
        const bool publish=entry==emitter;
        const bool admitted=direct && test<Test::no_mixer;
        const auto reference=World(entry,test,Mode::ordinary,seed).run();
        const auto actual=World(entry,test,Mode::direct,seed).run();
        auto match=[&](const Outcome &other,bool literal) {
            const bool error_match=literal && publish ? actual.cause==other.cause : actual.error==other.error;
            if (same(actual.abi,other.abi,literal) && actual.bytes==other.bytes && actual.events==other.events &&
                error_match && actual.writes==other.writes && actual.records==other.records &&
                (literal || actual.cursor==other.cursor) && actual.ordinary+admitted==other.ordinary) return;
            std::cerr<<"Mismatch "<<(literal ? "Xbox" : "ordinary")<<" entry="<<std::hex<<entry<<std::dec
                     <<" test="<<int(test)<<" seed="<<seed<<" admitted="<<admitted
                     <<" calls="<<actual.ordinary<<"/"<<other.ordinary<<" bytes="<<(actual.bytes==other.bytes)
                     <<" events="<<(actual.events==other.events)<<" gp="<<(actual.abi.gp==other.abi.gp)
                     <<" xmm="<<(actual.abi.xmm==other.abi.xmm)<<" fp="<<actual.abi.x87_status<<"/"<<other.abi.x87_status
                     <<" serial="<<actual.writes<<"/"<<other.writes<<" error="<<actual.error<<"/"<<other.error<<"\n";
            for (unsigned i=0;i<8;++i) if (actual.abi.gp[i]!=other.abi.gp[i])
                std::cerr<<"reg "<<i<<' '<<std::hex<<actual.abi.gp[i]<<"/"<<other.abi.gp[i]<<std::dec<<"\n";
            throw std::runtime_error("object audio comparison failed");
        };
        match(reference,false);
        const bool failure=test==Test::bad_pool || test==Test::bad_tags || test==Test::bad_owner ||
            test==Test::missing_state || test==Test::missing_location || test==Test::missing_return ||
            test==Test::service_fault || test==Test::second_fault || test==Test::completion_fault ||
            test==Test::notification_fault || test==Test::voice || test==Test::voice_source ||
            test==Test::deny_after_service || test==Test::observe_fault || test==Test::no_owner ||
            (test>=Test::deny_first && test<=Test::deny_lookup) || test==Test::read_only;
        if (failure!=!actual.error.empty() || actual.error.find("Unexpected")!=std::string::npos) {
            std::cerr<<"Unexpected result entry="<<std::hex<<entry<<std::dec<<" test="<<int(test)
                     <<" error="<<actual.error<<"\n";
            throw std::runtime_error("wrong outcome");
        }
        if (!failure) {
            require(actual.abi.gp[4]==root+(publish ? 4u : 8u),"Return cleanup differs");
            if (!publish && test!=Test::no_mixer) require(actual.notifications==1u,"Missing mixer notification");
        }
        // The sound-manager contract excludes EFLAGS and the generated
        // instruction cursor. Compare both exactly to the ordinary native
        // owner above, then compare the remaining full state to TU1.5.
        if (test<Test::no_mixer) {
            const auto source=World(entry,test,Mode::original,seed).run();
            match(source,true);
            instructions+=source.instructions;
            ++original;
        }
        ++total;
        fault+=failure;
        interrupts+=failure && admitted;
        service+=actual.lookups;
        notification+=actual.notifications;
        observed+=actual.records.size();
    }
    void all() {
        for (Word seed=0;seed<8;++seed) {
            for (Word entry:{emitter,update})
                for (auto test:{Test::ordinary,Test::bad_pool,Test::bad_tags,Test::changed_save,Test::missing_return,
                               Test::service_fault,Test::second_fault,Test::guard_after_service,Test::deny_after_service,
                               Test::observer_after_service,Test::observer,Test::observe_fault,Test::observe_change,
                               Test::bank_observer,Test::guard,Test::deny_first,Test::deny_last,Test::split,Test::read_only,
                               Test::wrong_world,Test::wrong_policy,Test::wrong_services,Test::stale_cursor,
                               Test::changed_instruction,Test::extra_service,Test::no_owner,Test::wrong_thread,
                               Test::trace,Test::second_trace,Test::depth,Test::nested,Test::every_store,Test::anchor,
                               Test::held,Test::df,Test::x87,Test::mmx,Test::absent_fp})
                    compare(entry,test,seed);
            for (auto test:{Test::no_definition,Test::no_sound,Test::second_disabled,Test::third_disabled,
                           Test::finished,Test::no_completion,Test::grouped,Test::detached,Test::stale_salt,
                           Test::bad_owner,Test::missing_state,Test::missing_location,Test::changed_arguments,
                           Test::completion_fault,Test::notification_fault,Test::voice,Test::voice_source,
                           Test::no_mixer,Test::deny_return,Test::deny_save,Test::deny_lookup,Test::late_policy})
                compare(update,test,seed);
            for (auto test:{Test::particle,Test::projectile,Test::static_gain,Test::bad_destination})
                compare(emitter,test,seed);
        }
        auto *stats=transfer::audio_metrics();
        require(stats && stats->faults==interrupts && stats->inputs==stats->emitters*2u+stats->requests*8u &&
                stats->stores==stats->requests*9u && stats->returns+stats->faults==stats->emitters+stats->requests &&
                (direct ? stats->emitters && stats->requests : !stats->emitters && !stats->requests),
                "Object audio counters differ");
        std::cout<<"{\"cases\":"<<total<<",\"original\":"<<original<<",\"instructions\":"<<instructions
                 <<",\"faults\":"<<fault<<",\"direct_faults\":"<<interrupts<<",\"lookups\":"<<service
                 <<",\"notifications\":"<<notification<<",\"observer_stores\":"<<observed<<"}\n";
    }
};
} // namespace

int main(int argc,char **argv) try {
    Checks{argc==2 && std::string_view(argv[1])=="direct"}.all();
} catch (const std::exception &e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
