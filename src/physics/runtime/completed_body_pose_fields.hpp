#pragma once

#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include "halo2/source_runtime_undo_journal.hpp"
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <utility>

namespace halo2::detail {

// The model builder's completed pose is sampled while the simulation owner
// is idle. BF640 can touch the stack, animation cache and WORLD output.
// Every write belongs to this one sample, including overlapping scratch.
// External observers still see the original ordered stores and rollback.
class CompletedBodyPoseFields final {
    SourceRuntimeMemory& memory_;
    std::optional<SourceRuntimeRenderFields> fields_;
    std::optional<SourceRuntimeUndoJournal> journal_;

    struct Totals {
        std::size_t samples{},journal{},pages{},writes{},published{};
        ~Totals() {
            std::fprintf(stderr,
                "Completed body fields samples=%zu journal=%zu pages=%zu writes=%zu published=%zu\n",
                samples,journal,pages,writes,published);
        }
    };
    static Totals* totals() noexcept {
        static const bool measure=[] {
            const auto* v=std::getenv("HALO2_COMPLETED_BODY_FIELD_STATS");
            return v && *v && *v!='0';
        }();
        if(!measure)return nullptr;
        static thread_local Totals data;
        return &data;
    }
public:
    CompletedBodyPoseFields(SourceRuntimeMemory& memory, bool allow_fields, bool vector_reference,
                            SourceRuntimeWriteGuard guard,const void* receipt_owner=nullptr) : memory_(memory) {
        if(vector_reference || !allow_fields || !SourceRuntimeRenderFields::supported(memory_,receipt_owner)) {
            journal_.emplace(memory_,vector_reference?SourceRuntimeUndoJournal::Storage::store_vectors:
                SourceRuntimeUndoJournal::Storage::packed,std::move(guard));
            return;
        }
        fields_.emplace(memory_);
        // The display journal normally excludes stack and persistent cache
        // spans. This publication has no surviving writes of either kind.
        SourceRuntimeExcludedWrites capture(0,0,[this](std::uint32_t at,std::size_t size) {
            fields_->claim(at,size);
        });
        capture.capture_into(*fields_,{});
        source_runtime_register_topology_guard(memory_,this,std::move(guard));
        try {
            source_runtime_register_write_observer(memory_,this,std::move(capture));
        } catch(...) {
            source_runtime_unregister_topology_guard(memory_,this);
            throw;
        }
    }
    CompletedBodyPoseFields(const CompletedBodyPoseFields&)=delete;
    CompletedBodyPoseFields& operator=(const CompletedBodyPoseFields&)=delete;
    bool isolated() const noexcept {return fields_.has_value();}
    ~CompletedBodyPoseFields() {
        SourceRuntimeRenderFields::Stats stats;
        if(fields_) {
            source_runtime_unregister_write_observer(memory_,this);
            stats=fields_->finish();
            source_runtime_unregister_topology_guard(memory_,this);
        }
        if(auto* t=totals()) {
            ++t->samples;
            t->journal+=journal_.has_value();
            t->pages+=stats.pages;
            t->writes+=stats.render_writes;
            t->published+=stats.output_bytes;
        }
    }
};
} // namespace halo2::detail
