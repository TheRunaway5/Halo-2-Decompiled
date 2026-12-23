#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace halo2::detail {
// Opt-in accounting on the executor which owns the visibility walk. A
// rejection in one view never bars a later camera, attachment or light
// from asking for the same full datum.
struct RenderVisibilityStats {
    enum View { Main,Light,Secondary };
    // This binding is narrower than the executor-wide counters. Only the
    // display that owns a complete local WORLD bank can install one. Keep
    // diagnostic state out of the admission policy and its source inputs.
    struct Trace {
        inline static thread_local Trace *current{};
        virtual bool begin_memberships() noexcept=0;
        virtual void member(std::uint32_t owner,unsigned cluster) noexcept=0;
        virtual void location(std::uint32_t owner,std::uint32_t parent,unsigned cluster,
                              std::array<std::uint32_t,3> position) noexcept=0;
        virtual void begin(View view) noexcept=0;
        virtual void end() noexcept=0;
        virtual void visit(std::uint32_t owner,unsigned cluster) noexcept=0;
        virtual void decision(std::uint32_t owner,unsigned kind) noexcept=0;
        virtual void queued(std::uint32_t owner) noexcept=0;
    protected:
        ~Trace()=default;
    };
    struct TraceScope {
        Trace *previous=Trace::current;
        explicit TraceScope(Trace& trace) noexcept {Trace::current=&trace;}
        TraceScope(const TraceScope&)=delete;
        TraceScope& operator=(const TraceScope&)=delete;
        ~TraceScope() {Trace::current=previous;}
    };
    // The ordered collector may reject a full datum in one camera and
    // admit it to another. Keep one display-wide record on its owner, with
    // no lifetime dependency between a worker and this scoped callback.
    enum Decision : unsigned { rejected=1, visible=2, submitted=4 };
    // B95D0 can invoke BF050 recursively while it refreshes spatial
    // membership. Count its non-root products separately from interpolated
    // render palettes. These counters are never used for admission.
    struct Spatial {
        std::uint64_t relocations{},rebuilds{},matrices{};
        Spatial& operator+=(const Spatial& rhs) noexcept {
            relocations+=rhs.relocations;
            rebuilds+=rhs.rebuilds;
            matrices+=rhs.matrices;
            return *this;
        }
    };
    struct Command {
        inline static thread_local bool active{};
        bool previous=active;
        Command() noexcept {active=true;}
        Command(const Command&)=delete;
        Command& operator=(const Command&)=delete;
        ~Command(){active=previous;}
    };
    struct Frame {
        inline static thread_local Frame *current{};
        Frame *previous=current;
        const void *bank;
        void (*record)(const void*,std::uint32_t,unsigned) noexcept;
        void (*placement)(const void*,std::uint32_t,Spatial) noexcept;
        template<class Bank>
        explicit Frame(const Bank& source) noexcept
            :bank(&source),record([](const void *context,std::uint32_t id,unsigned decision) noexcept {
                static_cast<const Bank*>(context)->visibility(id,decision);
            }),placement([](const void *context,std::uint32_t id,Spatial work) noexcept {
                static_cast<const Bank*>(context)->placement(id,work);
            }) {current=this;}
        Frame(const Frame&)=delete;
        Frame& operator=(const Frame&)=delete;
        ~Frame(){current=previous;}
        static void note(std::uint32_t id,Decision decision) noexcept {
            if(decision==submitted && Trace::current)Trace::current->queued(id);
            if(current)current->record(current->bank,id,decision);
        }
    };
    // A placement can nest and can run on the command executor without
    // a display. Keep command and display counts disjoint. A nested call
    // operating on a different bank cannot contribute to this scope.
    struct Placement {
        inline static thread_local Placement *current{};
        Placement *previous=current;
        const void *memory;
        Spatial &totals;
        Frame *frame=Command::active?nullptr:Frame::current;
        Placement(const void *bank,Spatial& counts) noexcept :memory(bank),totals(counts) {current=this;}
        Placement(const Placement&)=delete;
        Placement& operator=(const Placement&)=delete;
        ~Placement(){current=previous;}
        void add(std::uint32_t id,Spatial work) noexcept {
            totals+=work;
            if(frame)frame->placement(frame->bank,id,work);
        }
        static void note(const void *bank,std::uint32_t id,Spatial work) noexcept {
            if(current && current->memory==bank)current->add(id,work);
        }
    };
    struct Ledger {
        std::uint64_t queries{},tested{},rejected{},accepted{},merged{},queued{},reads{},builds{},bound{};
        std::uint64_t order=14695981039346656037ull;
        void word(std::uint32_t v) noexcept {order=(order^v)*1099511628211ull;}
        // Keep the historical order comparable. A secondary walk consists
        // of one 135B60 decision, including a stamp hit that bypasses the
        // sphere test. Interleave those decisions with the actual products
        // in queue order, without reading back an Xbox row or its flags.
        std::uint64_t decisions{},queue_fields{},merge_associations{},merge_primary{},merge_secondary{};
        std::uint64_t decision_order=14695981039346656037ull;
        void decision_word(std::uint32_t v) noexcept {decision_order=(decision_order^v)*1099511628211ull;}
        void decision(std::uint32_t id,std::uint32_t kind) noexcept {
            ++decisions;
            decision_word(kind);decision_word(id);
            if(Trace::current)Trace::current->decision(id,kind);
        }
        void merge(std::uint32_t id) noexcept {
            ++merged;
            decision(id,3u);
        }
        void product(std::uint32_t site,std::uint32_t index,std::uint32_t value,std::uint32_t mask=0) noexcept {
            switch(site) {
            case 0x135d34u: ++merge_associations;break;
            case 0x135d65u: ++merge_primary;break;
            case 0x135da2u: ++merge_secondary;break;
            default: ++queue_fields;break;
            }
            decision_word(site);decision_word(index);decision_word(value);decision_word(mask);
        }
        void outcome(std::uint32_t id,bool visible) noexcept {
            word(id);word(visible);++tested;
            decision(id,visible?2u:1u);
            if(visible)++accepted;else ++rejected;
            Frame::note(id,visible?Decision::visible:Decision::rejected);
        }
    };
    std::array<Ledger,3> views;
    inline static thread_local Ledger *active{};
    static bool enabled() noexcept {
        static const bool enabled=[]{
            const auto *p=std::getenv("HALO2_RENDER_VISIBILITY_STATS");
            return p && *p;
        }();
        return enabled;
    }
    static Ledger *get(View view) noexcept {
        if(!enabled())return nullptr;
        thread_local RenderVisibilityStats stats;
        return &stats.views[view];
    }
    struct Walk {
        Ledger *ledger,*previous;
        explicit Walk(View view) noexcept:ledger(get(view)),previous(active) {
            if(ledger){
                active=ledger;++ledger->queries;
                if(Trace::current)Trace::current->begin(view);
            }
        }
        ~Walk(){
            if(ledger) {
                if(Trace::current)Trace::current->end();
                active=previous;
            }
        }
    };
    ~RenderVisibilityStats() {
        static constexpr const char* names[]={"main","light","secondary"};
        for(unsigned i=0;i<views.size();++i) {
            const auto& v=views[i];
            if(!v.queries)continue;
            char extra[256]{};
            if(i==Secondary)std::snprintf(extra,sizeof(extra),
                " decisions=%llu queue_fields=%llu merge_associations=%llu merge_primary=%llu "
                "merge_secondary=%llu decision_order=%llu",
                static_cast<unsigned long long>(v.decisions),static_cast<unsigned long long>(v.queue_fields),
                static_cast<unsigned long long>(v.merge_associations),static_cast<unsigned long long>(v.merge_primary),
                static_cast<unsigned long long>(v.merge_secondary),static_cast<unsigned long long>(v.decision_order));
            std::fprintf(stderr,"Render visibility %s: queries=%llu tested=%llu rejected=%llu accepted=%llu "
                "merged=%llu queued=%llu node_requests=%llu pose_builds=%llu bound_views=%llu order=%llu%s\n",
                names[i],static_cast<unsigned long long>(v.queries),static_cast<unsigned long long>(v.tested),
                static_cast<unsigned long long>(v.rejected),static_cast<unsigned long long>(v.accepted),
                static_cast<unsigned long long>(v.merged),static_cast<unsigned long long>(v.queued),
                static_cast<unsigned long long>(v.reads),static_cast<unsigned long long>(v.builds),
                static_cast<unsigned long long>(v.bound),static_cast<unsigned long long>(v.order),extra);
        }
    }
};
}
