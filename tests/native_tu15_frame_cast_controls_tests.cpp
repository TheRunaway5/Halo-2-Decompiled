// Run with tools/validate_native_frame_cast_controls_tu15.py.
#include "physics/runtime/native_tu15_frame_cast_controls_scope.hpp"
#include "physics/runtime/native_tu15_havok_swept_sphere_cast.hpp"
#include "physics/runtime/native_tu15_world_float_controls.hpp"
#include "native_tu15_local_vector_common.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"

namespace {
using namespace motion_transfer_test;
namespace control = native_frame_cast_controls;
namespace cast = native_havok_swept_sphere_cast_detail;
using local_vector_test::Mode;
using local_vector_test::Fixture;
template<class State> struct Pair {
    unsigned entry;
    void (*original)(State&);
    void (*native)(State&);
};
#include "fp-bodies.inc"

struct Cast {
    using Provider = control::Provider;
    template<class World> using Scope = control::Scope<World>;
    static constexpr Word output_offset = Word(-16), split_depth=12, short_depth=24, short_size=58,
                          misalignment=2, limit=36;
    static Word site(const Json &row) {return row.at("entry");}
    static void rewrite(auto &fixture, Word at) {
        const auto top = fixture.input.gp[4];
        if (at == top-8u) fixture.put(top-4u, 0x8001fu);
    }
    // Use the pinned, unmodified WORLD helpers for all nested calls in
    // the control arm, including calls interrupted by the memory owner.
    static void required(auto &fixture, SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                         Abi &abi, const Observer &observe) {
        require(&memory == &fixture.bank && !call.tail, "Cast owner differs");
        const bool clear = call.instruction == 0x1857fbu;
        require((clear || call.instruction==0x1857b6u || call.instruction==0x18580au) &&
                call.target == (clear ? 0x32b3c5u : 0x32b3d6u), "Cast child differs");
        ++fixture.external;
        physics_step_detail::FpScope fp(*abi.floating_point);
        world_test::ObservedWorldState state(memory, observe, fixture.services, SourcePhysicsContactImage::TitleUpdate15);
        state.selected_observation_pcs=true;
        state.load(abi);
        try {
            if (clear) world_test::run_327855(state);
            else world_test::run_327866(state);
        } catch (...) {
            abi=state.save();
            throw;
        }
        abi=state.save();
    }
    static void call(WorldState &s, Word &pc, const Abi &, Word start, bool) {
        auto dispatch=[](WorldState &child, Word target, Word at){child.required(at,target,false);};
        auto unused=[](WorldState &){throw std::logic_error("Unexpected broadphase");};
        cast::Adapter<WorldState,decltype(dispatch),decltype(unused)> frame{s,&pc,nullptr,dispatch,unused};
        frame.load();
        if (start == 0x1857a6u) {
            if (!frame.mask_cast_exceptions()) {
                frame.push_controlfp_mask_args();
                frame.store(0x1857b0u,frame.slot(0x40u),4,frame.xmm_bits(4));
                frame.call_controlfp_enter();
            }
        } else frame.call_clearfp_and_restore_controlfp();
    }
    static void write(WorldState &s, SourceRuntimeMemory &, const Json &, Word site, Word, auto capture) {
        control::run(s, s.gp, s.flags, site == 0x1857a6u ? control::Phase::mask : control::Phase::restore, capture);
    }
};
}

int main(int argc, char **argv) try {
    require(argc==2,"Expected physical cast control fixture");
    const auto rows=Json::parse(std::ifstream(argv[1]));
    unsigned compared{},direct{},ordered{},faults{};
    for (const auto &row:rows) {
        const bool begin=Cast::site(row)==0x1857a6u;
        const unsigned limit=row.at("id").get<unsigned>()<12 ? unsigned(Mode::count) : 1;
        for (unsigned i=0;i<limit;++i) {
            const auto mode=Mode(i);
            if (mode==Mode::unmapped_constants || (!begin && mode==Mode::short_input)) continue;
            Fixture<Cast> prior(row,mode,false,false), actual(row,mode,true,false);
            const auto baseline=prior.run();
            std::optional<halo2::detail::SourceRuntimeDirtyPages> dirty;
            if (mode==Mode::ordinary) dirty.emplace(actual.bank);
            const auto result=actual.run();
            if (!same(baseline.abi,result.abi) || baseline.memory!=result.memory ||
                baseline.cursor!=result.cursor || baseline.events!=result.events || baseline.writes!=result.writes ||
                baseline.fault!=result.fault || (mode!=Mode::ordinary && baseline.observed!=result.observed)) {
                differences(baseline.abi,result.abi);
                std::cerr<<"case "<<row.at("id")<<" mode "<<i<<" pc "<<std::hex<<baseline.cursor<<"/"
                         <<result.cursor<<std::dec<<" faults "<<baseline.fault<<"/"<<result.fault<<"\n";
                throw std::runtime_error("Cast differs from checked dispatch");
            }
            if (mode==Mode::ordinary) {
                require(result.fault.empty() && result.cursor==0x32b407u, "Cast control not completed");
                require(baseline.calls==(begin?1u:2u), "Unexpected cast fallback sites");
                require(result.calls==(control::reference()?baseline.calls:0), "Cast control not selected");
                std::vector<Word> pages,expected;
                dirty->drain([&](Word page){pages.push_back(page);});
                for (const auto &store:baseline.observed) {
                    const auto page=store.address&~4095u;
                    if (std::ranges::find(expected,page)==expected.end()) expected.push_back(page);
                }
                std::ranges::sort(expected);
                require(pages==expected, "Dirty control stack pages");
                local_vector_test::original(row,actual,result,baseline);
                direct+=result.calls==0;
                ordered+=unsigned(result.writes);
            } else require(baseline.calls==result.calls,"Observed or incomplete control frame admitted");
            ++compared;
            faults+=!result.fault.empty();
        }
    }
    std::cout<<Json{{"physical",rows.size()},{"direct",direct},{"ordered",ordered},
                    {"comparisons",compared},{"interrupted",faults}}<<"\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
