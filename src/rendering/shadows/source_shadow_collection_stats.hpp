#pragma once
#include <atomic>
#include <cstdio>
#include <cstdlib>

namespace halo2::detail {
struct ShadowCollectionStats {
    using Count=std::atomic<unsigned long long>;
    Count views{},admitted{},class_checks{},class_hits{};
    Count resident{},opacity_builds{},opacity_hits{},full{};
    Count geometry_hits{},object_hits{},pass_hits{},phase_hits{},source_calls{};
    Count constant_hits{},prior_hits{},shared_passes{};
    Count native_queues{},reference_queues{};
    Count eligibility{},lighting{},projection{},direct_queues{};
    Count planned_models{},model_reuses{},planned_draws{},draw_reuses{},range_reuses{};
    ~ShadowCollectionStats() {
        std::fprintf(stderr,"Native320A0 stats: calls=%llu admitted=%llu\n",views.load(),admitted.load());
        std::fprintf(stderr,"Native shadow collection stats: class_checks=%llu class_hits=%llu "
            "resident=%llu opacity_builds=%llu opacity_hits=%llu full=%llu\n",
            class_checks.load(),class_hits.load(),resident.load(),
            opacity_builds.load(),opacity_hits.load(),full.load());
        std::fprintf(stderr,"Native shadow root reuse: geometry=%llu object=%llu pass=%llu phase=%llu "
            "bitmap_barriers=%llu\n",geometry_hits.load(),object_hits.load(),pass_hits.load(),
            phase_hits.load(),source_calls.load());
        std::fprintf(stderr,"Native shadow material reuse: constants=%llu prior_opacity=%llu shared_passes=%llu\n",
            constant_hits.load(),prior_hits.load(),shared_passes.load());
        std::fprintf(stderr,"Shadow queue classifier native=%llu reference=%llu\n",
            native_queues.load(),reference_queues.load());
        std::fprintf(stderr,"Native shadow dispatch eligibility=%llu lighting=%llu projection=%llu queues=%llu\n",
            eligibility.load(),lighting.load(),projection.load(),direct_queues.load());
        std::fprintf(stderr,"Shadow ordered plans models=%llu reused_models=%llu draws=%llu reused_draws=%llu reused_ranges=%llu\n",
            planned_models.load(),model_reuses.load(),planned_draws.load(),draw_reuses.load(),range_reuses.load());
    }
};
inline ShadowCollectionStats* shadow_collection_stats() {
    static auto* const enabled=[]() -> ShadowCollectionStats* {
        const auto* value=std::getenv("HALO2_NATIVE_SHADOW_VIEW_STATS");
        if(!value || !*value || *value=='0')return nullptr;
        static ShadowCollectionStats stats;
        return &stats;
    }();
    return enabled;
}
} // namespace halo2::detail
