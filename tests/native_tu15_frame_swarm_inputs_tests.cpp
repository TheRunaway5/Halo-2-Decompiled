// Run with tools/validate_native_frame_swarm_inputs_tu15.py. Both caller
// fragments stop at 2C3840's first instruction after the return.
#include "rendering/effects/native_tu15_frame_swarm_inputs_kernel.hpp"
#include "rendering/effects/native_tu15_particle_swarm_step_flocking.hpp"
#include "native_tu15_local_vector_common.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"

namespace {
using namespace motion_transfer_test;
namespace inputs = native_frame_swarm_inputs;
namespace flock = native_particle_swarm_step_flocking;
using Mode = local_vector_test::Mode;

struct Swarm {
    using Provider = inputs::Provider;
    template<class World> using Scope = inputs::Scope<World>;
    static constexpr Word target=0x176a40u, output_offset=0x70u, split_depth=12, short_depth=24,
                          short_size=0xbau, misalignment=2, limit=76;
    static constexpr std::array routes{false};
    static Word site(const Json &row) { return row.at("entry") == 0x2c3898u ? 0x2c38a7u : 0x2c3946u; }
    static Word last(const Json &) { return 0x176a9fu; }
    static bool before_call(Mode mode, const Json &row) {
        return mode==Mode::protected_arg || (mode==Mode::short_input && site(row)==0x2c3946u);
    }
    static void rewrite(auto &fixture, Word address) {
        const auto top=fixture.input.gp[4];
        if(address==top-4u) fixture.put(top+0xb4u,0u);
        if(address==top-8u) fixture.put(top+0xb8u,0u);
    }
    struct Normalize {
        void operator()(WorldState &s,Word) const {
            namespace direction = native_frame_particle_direction;
            native_vector3_normalize_detail::Adapter<WorldState,const direction::Spill> body{
                s,s.services.instruction_cursor.position,nullptr,direction::spill_value};
            body.load();
            body.run();
        }
    };
    inline static Normalize normalize;
    static auto child(WorldState &s,Word &pc) {
        return native_effect_owner_detail::ParticleInputs<WorldState,Normalize>{s,&pc,nullptr,normalize};
    }
    static void call(WorldState &s, Word &pc, const Abi &input, Word site, bool) {
        auto route=[](WorldState &s,Word to,Word at){s.required(at,to,false);};
        auto unused=[](WorldState &){throw std::logic_error("Unexpected flock child");};
        using Child=decltype(unused);
        native_particle_swarm_step_flocking_detail::Adapter<WorldState,decltype(route),Child,Child,Child,Child>
            frame(s,&pc,nullptr,route,unused,unused,unused,unused);
        frame.load();
        const auto flags=input.gp[6],location=input.gp[2];
        if(site==0x2c38a7u) frame.eval_global_context(flags,flock::kEvalGlobalMask,target);
        else if(!frame.evaluate_particle_inputs(flags,location)) {
            using A=flock::particle_swarm_step_flocking::Access;
            native_object_tick_detail::boundary::Memory memory{frame};
            frame.push_eval_ctx_buf();
            const auto mask=memory.load32(A::ctx_mask_particle_read,frame.esp_val()+0xb8u);
            frame.push_particle_for_eval();
            const auto owner=memory.load32(A::ctx_owner_particle_read,frame.esp_val()+0xc0u);
            frame.finish_particle_eval(location,mask,flags,owner,flock::kEvalPerParticleMask,target);
        }
        frame.publish(pc);
    }
    static auto measured(local_vector_test::Fixture<Swarm> &fixture, const Json &row, Mode mode) {
        if (mode!=Mode::ordinary) return fixture.run();
        halo2::detail::SourceRuntimeDirtyPages dirty(fixture.bank);
        // The forwarded 4EFA0 calls bypass the normalizer's usual entry.
        // Check the child counters against the original CALL and FSTP sites.
        const auto *child_stats=inputs::vector::metrics();
        const auto snapshot=[&] {
            using Row=std::array<unsigned long long,5>;
            return child_stats ? Row{child_stats->calls,child_stats->animation,child_stats->rotation,
                                     child_stats->scaled,child_stats->stores} : Row{};
        };
        const auto before=snapshot();
        auto state = fixture.run();
        unsigned animation{},rotation{},scaled{};
        std::vector<Word> touched, expected;
        for (const auto &write : row.at("writes")) {
            const Word site=write.at("instruction").get<Word>();
            animation+=site==0x252289u;
            rotation+=site==0x2523afu;
            scaled+=site==0x4eff9u;
            const Word page = write.at("address").get<Word>() & ~4095u;
            if (std::ranges::find(expected,page)==expected.end()) expected.push_back(page);
        }
        if (child_stats && !state.calls) {
            auto after=snapshot();
            const auto calls=animation+rotation;
            const std::array<unsigned long long,5> increment{calls,animation,rotation,scaled,3u*(calls+scaled)};
            for (std::size_t n=0;n<after.size();++n)
                require(after[n]-before[n]==increment[n],"Swarm direction accounting differs from Xbox stores");
        }
        std::ranges::sort(expected);
        dirty.drain([&](Word page){ touched.push_back(page); });
        require(touched==expected,"Swarm touched-page coverage");
        return state;
    }
    // The first per-particle vector straddles a page boundary. Request
    // an age from a missing record. Only the call stack, below the
    // second page, may be dirty when 252121 fails.
    static void verify_extra(const Json &rows) {
        if (rows.size() < 2) return;
        local_vector_test::Fixture<Swarm> checked(rows[1],Mode::ordinary,false,false);
        local_vector_test::Fixture<Swarm> actual(rows[1],Mode::ordinary,true,false);
        for (auto *f : {&checked, &actual}) {
            f->input.gp[0] = 0x63000000u;
            f->input.gp[6] = 1;
            f->put(f->input.gp[4]+0xb4u,0);
        }
        halo2::detail::SourceRuntimeDirtyPages dirty(actual.bank);
        const auto prior = checked.run(), next = actual.run();
        std::vector<Word> pages;
        dirty.drain([&](Word page){ pages.push_back(page); });
        require(pages == std::vector<Word>{stack}, "Swarm failure marked an unwritten page");
        if(prior.cursor!=next.cursor || prior.cursor!=0x252121u || prior.writes!=14 ||
           prior.writes!=next.writes || prior.fault!=next.fault || !same(prior.abi,next.abi)) {
            differences(prior.abi,next.abi);
            std::cerr<<"failure "<<std::hex<<prior.cursor<<"/"<<next.cursor<<std::dec
                     <<" writes "<<prior.writes<<"/"<<next.writes<<" faults "<<prior.fault<<"/"<<next.fault<<"\n";
        }
        require(!prior.fault.empty() && prior.cursor==0x252121u && prior.calls==1 && prior.writes==14 &&
                next.fault==prior.fault && next.cursor==prior.cursor && next.writes==prior.writes &&
                next.memory==prior.memory && same(prior.abi,next.abi), "Swarm failure state");
    }
    // Replay the same direct publication against the initial bytes. This
    // sink permits comparison of every PC and before-image independently
    // from the write serial and final bank check on the live window.
    static void write(WorldState &s, SourceRuntimeMemory &bank, const Json &row, Word site, Word top, auto capture) {
        auto original=decode(row.at("banks").back().at("before"));
        bank.write(stack,original);
        Word pc{}, index{};
        struct Sink {
            SourceRuntimeMemory &bank;
            std::span<std::byte> local;
            Word &pc, &index;
            const Json &row;
            decltype(capture) &record;
            void operator()(Word at,Word value) {
                const auto data=std::as_bytes(std::span(&value,1));
                const auto before=decode(row.at("writes").at(index++).at("before"));
                std::array<std::byte,4> now;
                bank.read(at,now);
                require(std::ranges::equal(now,before) && data.size()==4,"Swarm store preimage");
                record(pc,at,value);
                bank.write(at,data);
                std::ranges::copy(data,local.subspan(at-stack,data.size()).begin());
            }
        } sink{bank,original,pc,index,row,capture};
        using Stack=inputs::InputStack<Sink>;
        const auto data=std::span(original).subspan(top-stack-Stack::depth,inputs::Layout::extent);
        Stack call{top,data,pc,sink,{r(bank,0x46a0d0u),r(bank,0x46a0e8u)}};
        call.publish(site==0x2c38a7u?inputs::Source::swarm:inputs::Source::particle,s.gp,s.flags);
        inputs::Prepared frame(s,call);
        frame.evaluate();
    }
};
} // namespace
int main(int argc,char **argv) {return local_vector_test::run<Swarm>(argc,argv);}
