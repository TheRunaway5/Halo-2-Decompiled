#include "halo2/native_execution_accounting.hpp"
#include "halo2/detail/native_frame_accounting.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace halo2::execution_accounting {
namespace {
constexpr std::size_t report_limit=2u<<20;
struct FrameStatistics {
    std::atomic<std::uint64_t> entries{},bodies{},statements{};
};
using FrameTotals=std::array<FrameStatistics,FrameScope::count>;
using Transfer=std::array<std::uint32_t,3>;
using Operand=std::array<std::uint64_t,7>;
constexpr std::array register_fields{
    "measured","unwound","same_except_esp","gp_except_esp","xmm",
    "eax","ecx","edx","ebx","esp","ebp","esi","edi",
    "eflags","fs_base",
    "xmm0_lo","xmm1_lo","xmm2_lo","xmm3_lo","xmm4_lo","xmm5_lo","xmm6_lo","xmm7_lo",
    "xmm0_hi","xmm1_hi","xmm2_hi","xmm3_hi","xmm4_hi","xmm5_hi","xmm6_hi","xmm7_hi",
    "x87_depth","x87_status","controls","mmx_present"};
struct RequiredRow {
    const Transfer transfer;
    std::array<std::unordered_map<const Statistics *,std::uint64_t>,2> links;
    // Four bits per GP register, one bit per changed byte. Keep joint
    // masks so a call touching two operands is counted only once.
    std::map<std::pair<std::uint32_t,bool>,std::uint64_t> gp_bytes;
    // Sparse per-return deltas, joined to the GP mask. No FP arithmetic,
    // payloads, or reads from possibly uninitialized x87 or MMX lanes.
    std::map<std::array<std::uint32_t,7>,std::uint64_t> lanes;
    explicit RequiredRow(Transfer key) noexcept : transfer(key) {}
    std::array<std::atomic<std::uint64_t>, register_fields.size()> registers{};
    std::atomic<std::uint64_t> entries{}, measured{}, return_reads{}, near_reads{}, return_views{}, near_views{},
        reading{}, viewing{}, scalar_reading{}, return_scalars{}, near_scalars{};
};
struct Registry {
    std::mutex mutex;
    std::vector<Counter*> counters;
    std::unordered_map<const Statistics*,FrameTotals> frames;
    using Children=std::unordered_map<const Statistics*,std::atomic<std::uint64_t>>;
    std::unordered_map<const Statistics*,Children> edges;
    std::map<Transfer,RequiredRow> required;
    std::map<Operand,std::atomic<std::uint64_t>> operands;
};
std::atomic<std::uint64_t> registration_failures{};
std::atomic<std::uint64_t> orphan_literal_events{};
thread_local Scope* current_scope{};
// Deliberately process-lifetime storage: generated calls made by later static
// destructors still register valid counters. The pointer remains reachable.
std::atomic<Registry*>& registry_pointer() { static std::atomic<Registry*> value{};return value; }
Registry& registry() {
    static Registry* const instance=[] {auto* value=new Registry;registry_pointer().store(value,std::memory_order_release);return value;}();
    return *instance;
}
bool measure_edges() noexcept {
    static const bool enabled=[] {
        const char* p=std::getenv("HALO2_NATIVE_EXECUTION_EDGES");
        return p && *p && *p!='0';
    }();
    return enabled;
}
bool measure_registers() noexcept {
    static const bool enabled=[] {
        const char* p=std::getenv("HALO2_NATIVE_EXECUTION_REGISTERS");
        return p && *p && *p!='0';
    }();
    return enabled;
}
bool measure_operands() noexcept {
    static const bool enabled=[] {
        const char* p=std::getenv("HALO2_NATIVE_EXECUTION_OPERANDS");
        return p && *p && *p!='0';
    }();
    return enabled;
}
// Link observed calls to the nearest measured caller and each immediate
// child of this dispatcher activation. A child can be a helper. A native
// owner without an instrumented scope contributes no child event.
void link_transfer(RequiredRow &row, bool outgoing, const Statistics *other) noexcept {
    const int saved=errno;
    try {
        std::lock_guard lock(registry().mutex);
        ++row.links[outgoing][other];
    } catch(...) {
        registration_failures.fetch_add(1,std::memory_order_relaxed);
    }
    errno=saved;
}
// Record the nearest enclosing instrumented scope on the same executor.
// Native code between two instrumented scopes is deliberately transparent.
// A null parent marks an entry without a measured caller on this thread.
void enter_edge(const Statistics* parent,const Statistics* child) noexcept {
    struct Slot {
        const Statistics* parent;
        const Statistics* child;
        std::atomic<std::uint64_t>* count;
    };
    static thread_local std::array<Slot,256> recent{};
    const auto hash=(reinterpret_cast<std::uintptr_t>(parent)>>4u)
                  ^ (reinterpret_cast<std::uintptr_t>(child)>>6u);
    auto& slot=recent[hash%recent.size()];
    if(slot.parent!=parent || slot.child!=child) {
        const int saved=errno;
        try {
            auto& r=registry();
            std::lock_guard lock(r.mutex);
            // Neither map erases elements. References remain stable across
            // rehash, including for concurrent increments from other threads.
            slot={parent,child,&r.edges[parent][child]};
        }catch(...) {
            registration_failures.fetch_add(1,std::memory_order_relaxed);
            errno=saved;
            return;
        }
        errno=saved;
    }
    slot.count->fetch_add(1,std::memory_order_relaxed);
}
bool measure_frames() noexcept {
    static const bool enabled=[] {
        const char* p=std::getenv("HALO2_NATIVE_EXECUTION_FRAMES");
        return p && *p && *p!='0';
    }();
    return enabled;
}
// Keep the unfiltered process totals authoritative. A second set of
// counters identifies the executor's innermost marked phase at the event.
// This separates startup, effects, placement and the three live passes
// without treating an uninstrumented service as a native activation.
void frame_event(const Statistics& owner,bool entry,bool first=false) noexcept {
    if(FrameScope::current==FrameScope::count || !measure_frames())return;
    struct Slot {const Statistics* key;FrameTotals* totals;};
    static thread_local std::array<Slot,512> recent{};
    auto& slot=recent[(reinterpret_cast<std::uintptr_t>(&owner)>>5u)%recent.size()];
    if(slot.key!=&owner) {
        const int saved=errno;
        try {
            auto& r=registry();
            std::lock_guard lock(r.mutex);
            // References survive rehash. The registry owns the counters
            // through static destruction, just like Counter::images.
            slot={&owner,&r.frames[&owner]};
        }catch(...) {
            registration_failures.fetch_add(1,std::memory_order_relaxed);
            errno=saved;
            return;
        }
        errno=saved;
    }
    auto& totals=(*slot.totals)[FrameScope::current];
    if(entry)totals.entries.fetch_add(1,std::memory_order_relaxed);
    else {
        if(first)totals.bodies.fetch_add(1,std::memory_order_relaxed);
        totals.statements.fetch_add(1,std::memory_order_relaxed);
    }
}
void quoted(std::string& out,const char* value) {
    constexpr char hex[]="0123456789abcdef";out+='"';
    for(const auto* p=reinterpret_cast<const unsigned char*>(value);*p;++p){
        if(*p=='"'||*p=='\\'){out+='\\';out+=char(*p);}
        else if(*p<32){out+="\\u00";out+=hex[*p>>4];out+=hex[*p&15];}
        else out+=char(*p);
    }
    out+='"';
}
void number(std::string& out,std::uint64_t value) {
    std::array<char,24> bytes{};const auto result=std::to_chars(bytes.data(),bytes.data()+bytes.size(),value);
    out.append(bytes.data(),result.ptr);
}
bool unit_less(const UnitIdentity* a,const UnitIdentity* b) {
    const int source=std::strcmp(a->source,b->source);if(source)return source<0;
    const int canonical=std::strcmp(a->canonical_sha256,b->canonical_sha256);if(canonical)return canonical<0;
    return std::strcmp(a->input_sha256,b->input_sha256)<0;
}
bool unit_equal(const UnitIdentity* a,const UnitIdentity* b) {return !unit_less(a,b)&&!unit_less(b,a);}
void at_exit_report() noexcept {
    const char* path=std::getenv("HALO2_NATIVE_EXECUTION_REPORT");
    if(path&&*path&&!write_report(path))std::fputs("Native execution accounting report failed\n",stderr);
}
#if defined(__GNUC__) || defined(__clang__)
// Run after ordinary C++ static destruction. No iostream/locale state is used.
__attribute__((destructor(101))) void late_report() {at_exit_report();}
#endif
}
Counter::Counter(const UnitIdentity* u,const char* s,std::uint32_t sites,std::uint32_t dynamic) noexcept:unit(u),symbol(s),literal_sites(sites),dynamic_forwarders(dynamic) {
    const int saved=errno;
    try {
    auto& r=registry();std::lock_guard guard(r.mutex);r.counters.push_back(this);
#if !defined(__GNUC__) && !defined(__clang__)
    static const bool registered=[] {std::atexit(at_exit_report);return true;}();(void)registered;
#endif
    }catch(...) {registration_failures.fetch_add(1,std::memory_order_relaxed);}
    errno=saved;
}
Scope::Scope(Counter& counter,unsigned image) noexcept:counter_(counter.images[image<3?image:2]),owner_(&counter),previous_(current_scope),exceptions_(std::uncaught_exceptions()) {
    current_scope=this;
    counter_.entries.fetch_add(1,std::memory_order_relaxed);counter_.active.fetch_add(1,std::memory_order_relaxed);
    frame_event(counter_,true);
    if(measure_edges())enter_edge(previous_?&previous_->counter_:nullptr,&counter_);
    const auto *call=RequiredCall::current_;
    if(previous_ && call && call->dispatcher_==previous_)
        link_transfer(*static_cast<RequiredRow*>(call->row_),true,&counter_);
}
Scope::~Scope() noexcept {
    current_scope=previous_;
    if(std::uncaught_exceptions()>exceptions_){
        counter_.unwinds.fetch_add(1,std::memory_order_relaxed);
        if(!body_)counter_.unwinds_without_body.fetch_add(1,std::memory_order_relaxed);
    }else{
        counter_.returns.fetch_add(1,std::memory_order_relaxed);
        if(!body_)counter_.returns_without_body.fetch_add(1,std::memory_order_relaxed);
    }
    counter_.active.fetch_sub(1,std::memory_order_relaxed);
}
void Scope::literal() noexcept {
    frame_event(counter_,false,!body_);
    if(!body_){body_=true;counter_.body_entries.fetch_add(1,std::memory_order_relaxed);}
    counter_.statements.fetch_add(1,std::memory_order_relaxed);
}
namespace {
RequiredRow* open_required(std::uint32_t site,std::uint32_t target,bool tail) noexcept {
    if(!measure_edges())return nullptr;
    struct Slot {Transfer key;RequiredRow* row;};
    static thread_local std::array<Slot,256> recent{};
    const Transfer key{site,target,tail};
    auto& slot=recent[(site^(target>>4u)^unsigned(tail))%recent.size()];
    if(!slot.row || slot.key!=key) {
        const int saved=errno;
        try {
            auto& r=registry();
            std::lock_guard lock(r.mutex);
            slot={key,&r.required.try_emplace(key,key).first->second};
        } catch(...) {
            registration_failures.fetch_add(1,std::memory_order_relaxed);
            errno=saved;
            return nullptr;
        }
        errno=saved;
    }
    slot.row->entries.fetch_add(1,std::memory_order_relaxed);
    return slot.row;
}
}
void required_call(std::uint32_t site,std::uint32_t target,bool tail) noexcept {
    RequiredCall call(site,target,tail,nullptr,0);
}
RequiredCall::RequiredCall(std::uint32_t site, std::uint32_t target, bool tail,
                           const void *bank, std::uint32_t sp, const std::uint32_t *cursor) noexcept :
    bank_(bank), sp_(sp), row_(open_required(site, target, tail)), previous_(current_), cursor_(cursor) {
    current_ = this;
    if(tracks_registers() && current_scope) {
        dispatcher_=current_scope;
        auto *parent=dispatcher_->previous_;
        link_transfer(*static_cast<RequiredRow*>(row_),false,parent?&parent->counter_:nullptr);
    }
}
bool RequiredCall::tracks_registers() const noexcept {
    return row_ && measure_registers();
}
void RequiredCall::register_changes(const RegisterSample &before,const RegisterSample &after,
                                    bool unwound) const noexcept {
    if(!row_)return;
    auto &row=*static_cast<RequiredRow *>(row_);
    auto &counts=row.registers;
    std::uint32_t mask{},lanes{};
    std::array<bool,register_fields.size()> changed{};
    constexpr auto field=[](std::string_view name) consteval {
        for(std::size_t i=0;i<register_fields.size();++i)
            if(register_fields[i]==name)return i;
        throw "Missing register field";
    };
    static_assert(field("edi")==field("eax")+7 && field("esp")==field("eax")+4);
    static_assert(field("xmm7_lo")==field("xmm0_lo")+7 && field("xmm7_hi")==field("xmm0_hi")+7);
    changed[field("measured")]=true;
    changed[field("unwound")]=unwound;
    for(unsigned i=0;i<8;++i) {
        changed[field("eax")+i]=before.gp[i]!=after.gp[i];
        const auto diff=before.gp[i]^after.gp[i];
        for(unsigned b=0;b<4;++b)
            if((diff>>(8*b))&255u)mask|=std::uint32_t{1}<<(4*i+b);
        changed[field("gp_except_esp")]|=i!=4 && changed[field("eax")+i];
        const auto &a=before.xmm[i],&b=after.xmm[i];
        for(unsigned j=0;j<4;++j)
            if(a[j]!=b[j])lanes|=std::uint32_t{1}<<(4*i+j);
        changed[field("xmm0_lo")+i]=a[0]!=b[0];
        changed[field("xmm0_hi")+i]=a[1]!=b[1] || a[2]!=b[2] || a[3]!=b[3];
        changed[field("xmm")]|=changed[field("xmm0_lo")+i] || changed[field("xmm0_hi")+i];
    }
    changed[field("eflags")]=before.eflags!=after.eflags;
    changed[field("fs_base")]=before.fs_base!=after.fs_base;
    changed[field("x87_depth")]=before.depth!=after.depth;
    changed[field("x87_status")]=before.status!=after.status;
    changed[field("controls")]=before.has_control!=after.has_control || before.control!=after.control ||
                before.mxcsr!=after.mxcsr;
    changed[field("mmx_present")]=before.mmx!=after.mmx;
    changed[field("same_except_esp")]=!(changed[field("gp_except_esp")] || changed[field("xmm")] ||
        changed[field("eflags")] || changed[field("fs_base")] || changed[field("x87_depth")] ||
        changed[field("x87_status")] || changed[field("controls")] || changed[field("mmx_present")]);
    for(unsigned i=0;i<changed.size();++i)
        if(changed[i])counts[i].fetch_add(1,std::memory_order_relaxed);
    const int saved=errno;
    try {
        std::lock_guard lock(registry().mutex);
        ++row.gp_bytes[{mask,unwound}];
        const std::uint32_t other = unsigned(unwound) | (unsigned(changed[field("fs_base")])<<1) |
            (unsigned(changed[field("x87_depth")])<<2) | (unsigned(before.has_control!=after.has_control)<<3) |
            (unsigned(changed[field("mmx_present")])<<4);
        if(lanes || other>1 || before.eflags!=after.eflags || before.status!=after.status ||
           before.control!=after.control || before.mxcsr!=after.mxcsr)
            ++row.lanes[{mask,lanes,before.eflags^after.eflags,before.status^after.status,
                          before.control^after.control,before.mxcsr^after.mxcsr,other}];
    } catch(...) {
        registration_failures.fetch_add(1,std::memory_order_relaxed);
    }
    errno=saved;
}
void RequiredCall::operand(std::uint32_t offset, std::size_t size, unsigned kind) const noexcept {
    if(!measure_operands())return;
    const auto& t=static_cast<const RequiredRow*>(row_)->transfer;
    const auto pc=cursor_?*cursor_:0;
    const Operand key{t[0],t[1],t[2],pc,offset,size,kind};
    // Like the edge counters, rows live until process exit. Resolve a new
    // key under the registry lock only on a cache miss on this executor.
    struct Slot {Operand key;std::atomic<std::uint64_t>* count;};
    static thread_local std::array<Slot,256> recent{};
    auto& slot=recent[(t[0]^(pc>>1u)^(offset*7u)^kind)%recent.size()];
    if(!slot.count || slot.key!=key) {
        const int saved=errno;
        try {
            auto& r=registry();
            std::lock_guard lock(r.mutex);
            slot={key,&r.operands[key]};
        } catch(...) {
            registration_failures.fetch_add(1,std::memory_order_relaxed);
            errno=saved;
            return;
        }
        errno=saved;
    }
    slot.count->fetch_add(1,std::memory_order_relaxed);
}
RequiredCall::~RequiredCall() noexcept {
    current_ = previous_;
    if (auto *row = static_cast<RequiredRow *>(row_)) {
        const auto add = [](auto &count, std::uint64_t value) {
            if (value) count.fetch_add(value, std::memory_order_relaxed);
        };
        add(row->measured, bank_ && sp_);
        add(row->return_reads, return_reads_);
        add(row->near_reads, near_reads_);
        add(row->return_views, return_views_);
        add(row->near_views, near_views_);
        add(row->reading, near_reads_ != 0);
        add(row->viewing, near_views_ != 0);
        add(row->scalar_reading, near_scalars_ != 0);
        add(row->return_scalars, return_scalars_);
        add(row->near_scalars, near_scalars_);
    }
}
void record_literal(Counter& counter) noexcept {
    for(auto* scope=current_scope;scope;scope=scope->previous_)
        if(scope->owner_==&counter){scope->literal();return;}
    orphan_literal_events.fetch_add(1,std::memory_order_relaxed);
}
bool write_report(const char* path) noexcept try {
    const int saved=errno;
    auto* r=registry_pointer().load(std::memory_order_acquire);if(!r)return false;
    std::vector<Counter*> records;
    {std::lock_guard guard(r->mutex);records=r->counters;}
    std::sort(records.begin(),records.end(),[](const auto* a,const auto* b){
        if(!unit_equal(a->unit,b->unit))return unit_less(a->unit,b->unit);
        return std::strcmp(a->symbol,b->symbol)<0;
    });
    std::vector<const UnitIdentity*> units;
    for(const auto* record:records)
        if(units.empty()||!unit_equal(units.back(),record->unit))units.push_back(record->unit);
    std::string out="{\"schema\":\"native-execution-accounting-v1\",\"units\":[";
    for(std::size_t i=0;i<units.size();++i){
        if(i)out+=',';out+='[';quoted(out,units[i]->source);out+=',';quoted(out,units[i]->canonical_sha256);
        out+=',';quoted(out,units[i]->input_sha256);out+=',';quoted(out,units[i]->image_scope);out+=']';
    }
    out+="],\"image_names\":[\"map-pack11\",\"tu15\",\"unknown\"],\"row_fields\":[\"unit\",\"symbol\",\"image\",\"literal_sites\",\"dynamic_forwarders\",\"entries\",\"body_entries\",\"literal_statements\",\"returns\",\"unwinds\",\"returns_without_body\",\"unwinds_without_body\",\"active\"],\"rows\":[";
    std::size_t published=0,omitted=0;std::uint64_t active=0;
    std::string frames;
    std::unordered_map<const Statistics*,std::size_t> ordinals;
    for(const auto* record:records)for(unsigned image=0;image<3;++image){
        const auto& stats=record->images[image];
        if(!stats.entries.load(std::memory_order_relaxed))continue;
        std::string row="[";const auto unit=std::lower_bound(units.begin(),units.end(),record->unit,unit_less)-units.begin();
        number(row,unit);row+=',';quoted(row,record->symbol);row+=',';number(row,image);row+=',';number(row,record->literal_sites);
        row+=',';number(row,record->dynamic_forwarders);
        const std::array values{stats.entries.load(std::memory_order_relaxed),stats.body_entries.load(std::memory_order_relaxed),
            stats.statements.load(std::memory_order_relaxed),stats.returns.load(std::memory_order_relaxed),
            stats.unwinds.load(std::memory_order_relaxed),stats.returns_without_body.load(std::memory_order_relaxed),
            stats.unwinds_without_body.load(std::memory_order_relaxed),stats.active.load(std::memory_order_relaxed)};
        active+=values.back();for(auto value:values){row+=',';number(row,value);}row+=']';
        if(out.size()+row.size()+1024u>report_limit){++omitted;continue;}
        if(measure_frames()) {
            std::lock_guard lock(r->mutex);
            if(const auto found=r->frames.find(&stats);found!=r->frames.end())
                for(unsigned i=0;i<FrameScope::count;++i) {
                    const auto& f=found->second[i];
                    const auto calls=f.entries.load(std::memory_order_relaxed);
                    const auto statements=f.statements.load(std::memory_order_relaxed);
                    if(!calls && !statements)continue;
                    if(!frames.empty())frames+=',';
                    frames+='[';number(frames,published);frames+=',';number(frames,i);
                    frames+=',';number(frames,calls);frames+=',';number(frames,f.bodies.load(std::memory_order_relaxed));
                    frames+=',';number(frames,statements);frames+=']';
                }
        }
        if(measure_edges())ordinals.emplace(&stats,published+1);
        if(published++)out+=',';out+=row;
    }
    out+="],\"omitted_records\":";number(out,omitted);out+=" ,\"active_scopes\":";number(out,active);
    out+=" ,\"registered_records\":";number(out,records.size());
    out+=" ,\"registration_failures\":";number(out,registration_failures.load(std::memory_order_relaxed));
    out+=" ,\"orphan_literal_events\":";number(out,orphan_literal_events.load(std::memory_order_relaxed));
    if(measure_edges()) {
        // The snapshots used for interval comparisons are taken only
        // after all submitting threads and workers have joined.
        std::vector<std::array<std::uint64_t,3>> edges;
        {
            std::lock_guard lock(r->mutex);
            for(const auto& [parent,children]:r->edges)
                for(const auto& [child,value]:children) {
                    const auto n=value.load(std::memory_order_relaxed);
                    if(!n)continue;
                    if(!ordinals.contains(child) || (parent && !ordinals.contains(parent))) {
                        errno=saved;
                        return false;
                    }
                    // Zero is the thread root. Real rows are one-based here.
                    edges.push_back({parent?ordinals.at(parent):0,ordinals.at(child),n});
                }
        }
        std::sort(edges.begin(),edges.end());
        out+=",\"edge_fields\":[\"parent_plus_one\",\"child_plus_one\",\"entries\"],\"edge_rows\":[";
        bool first=true;
        for(const auto& e:edges) {
            if(!first)out+=',';
            first=false;
            out+='[';number(out,e[0]);out+=',';number(out,e[1]);out+=',';number(out,e[2]);out+=']';
        }
        out+=']';
        out+=R"(,"required_fields":["site","target","tail","entries"],"required_rows":[)";
        first=true;
        std::lock_guard lock(r->mutex);
        for(const auto& [key,count]:r->required) {
            const auto n=count.entries.load(std::memory_order_relaxed);
            if(!n)continue;
            if(!first)out+=',';
            first=false;
            out+='[';
            for(auto part:key){number(out,part);out+=',';}
            number(out,n);out+=']';
        }
        out+=']';
        out+=R"(,"stack_fields":["site","target","tail","measured","reading","viewing","return_reads","near_reads","return_views","near_views")";
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        out+=R"(,"scalar_reading","return_scalars","near_scalars")";
#endif
        out+=R"(],"stack_rows":[)";
        first=true;
        for(const auto &[key,row]:r->required) {
            if(!row.measured.load(std::memory_order_relaxed))continue;
            if(!first)out+=',';
            first=false;
            out+='[';
            for(auto part:key){number(out,part);out+=',';}
            const auto field=[&](const auto &value) { number(out,value.load(std::memory_order_relaxed)); };
            field(row.measured);out+=',';field(row.reading);out+=',';field(row.viewing);out+=',';
            field(row.return_reads);out+=',';field(row.near_reads);out+=',';field(row.return_views);out+=',';
            field(row.near_views);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            out+=',';field(row.scalar_reading);out+=',';field(row.return_scalars);out+=',';field(row.near_scalars);
#endif
            out+=']';
        }
        out+=']';
        if(measure_registers()) {
            out+=R"(,"dispatch_link_fields":["site","target","tail","outgoing","owner_plus_one","entries"],"dispatch_link_rows":[)";
            first=true;
            for(const auto &[key,row]:r->required) {
                for(unsigned side=0;side<row.links.size();++side) {
                    std::vector<std::array<std::uint64_t,2>> links;
                    for(const auto &[owner,n]:row.links[side]) {
                        if(owner && !ordinals.contains(owner)) {errno=saved;return false;}
                        links.push_back({owner?ordinals.at(owner):0,n});
                    }
                    std::sort(links.begin(),links.end());
                    for(const auto &[other,n]:links) {
                        if(!first)out+=',';
                        first=false;
                        out+='[';
                        for(auto part:key){number(out,part);out+=',';}
                        number(out,side);out+=',';number(out,other);out+=',';number(out,n);out+=']';
                    }
                }
            }
            out+=']';
            out+=R"(,"register_byte_fields":["site","target","tail","mask","unwound","entries"],"register_byte_rows":[)";
            first=true;
            for(const auto &[key,row]:r->required) {
                for(const auto &[event,n]:row.gp_bytes) {
                    if(!first)out+=',';
                    first=false;
                    out+='[';
                    for(auto part:key){number(out,part);out+=',';}
                    number(out,event.first);out+=',';number(out,event.second);out+=',';number(out,n);out+=']';
                }
            }
            out+=']';
            out+=R"(,"register_lane_fields":["site","target","tail","gp_bytes","xmm_lanes","eflags","x87_status","x87_control","mxcsr","other","entries"],"register_lane_rows":[)";
            first=true;
            for(const auto &[key,row]:r->required) {
                for(const auto &[event,n]:row.lanes) {
                    if(!first)out+=',';
                    first=false;
                    out+='[';
                    for(auto part:key){number(out,part);out+=',';}
                    for(auto part:event){number(out,part);out+=',';}
                    number(out,n);out+=']';
                }
            }
            out+=']';
            out+=R"(,"register_fields":["site","target","tail")";
            for(const auto *name:register_fields) {out+=",\"";out+=name;out+='"';}
            out+=R"(],"register_rows":[)";
            first=true;
            for(const auto &[key,row]:r->required) {
                if(!row.registers[0].load(std::memory_order_relaxed))continue;
                if(!first)out+=',';
                first=false;
                out+='[';
                for(auto part:key){number(out,part);out+=',';}
                for(unsigned i=0;i<row.registers.size();++i) {
                    if(i)out+=',';
                    number(out,row.registers[i].load(std::memory_order_relaxed));
                }
                out+=']';
            }
            out+=']';
        }
        if(measure_operands()) {
            out+=R"(,"operand_fields":["site","target","tail","cursor","offset","bytes","kind","count"],"operand_rows":[)";
            first=true;
            for(const auto &[key,count]:r->operands) {
                const auto n=count.load(std::memory_order_relaxed);
                if(!n)continue;
                if(!first)out+=',';
                first=false;
                out+='[';
                for(auto part:key){number(out,part);out+=',';}
                number(out,n);out+=']';
            }
            out+=']';
        }
    }
    if(measure_frames()) {
        out+=",\"frame_phases\":[\"command\",\"display\",\"effects\",\"placement\",\"update\",\"move\",\"late\"]";
        out+=",\"frame_fields\":[\"row\",\"phase\",\"entries\",\"body_entries\",\"literal_statements\"]";
        out+=",\"frame_rows\":[";out+=frames;out+=']';
    }
    out+=" ,\"counter_scope\":\"source-qualified literal-instruction functions; statement sites independent of service callbacks\",\"native_closure_proved\":false,\"snapshot\":\"process-exit or explicit caller synchronization\"}\n";
    if(out.size()>report_limit){errno=saved;return false;}
    auto* file=std::fopen(path,"wb");if(!file){errno=saved;return false;}
    const bool written=std::fwrite(out.data(),1,out.size(),file)==out.size();const bool closed=std::fclose(file)==0;
    errno=saved;return written&&closed;
} catch(...) {return false;}
}
