#include "rendering/mcc_cpu_bitmap_backing.hpp"
#include "halo2/mcc_cpu_bitmap_projection.hpp"
#include "halo2/source_memory_read_alias_observation_tu15.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include <algorithm>
#include <atomic>
#include <iostream>
#include <nlohmann/json.hpp>
#include <thread>
using namespace halo2;using namespace halo2::private_cpu_bitmap;
namespace {
void need(bool v,const char*m){if(!v)throw FormatError(m);}
std::array<std::byte,4>w(unsigned n){return{std::byte(n),std::byte(n>>8),std::byte(n>>16),std::byte(n>>24)};}
void initial(SourceRuntimeMemory&m){m.mount(0x4f2d58u,w(123),SourceRuntimeMemory::Access::ReadWrite,"declared current source clock");m.mount(0x20000000u,std::array{std::byte{1},std::byte{2},std::byte{3},std::byte{4}},SourceRuntimeMemory::Access::ReadOnly,"retained unrelated immutable operand");m.mount(0x62000000u,std::vector<std::byte>(4096),SourceRuntimeMemory::Access::ReadWrite,"completed source caller stack");}
template<class F>void reject(F&&f){bool no=false;try{f();}catch(const std::exception&){no=true;}need(no,"negative recovery control admitted");}

bool ordinary_dispatch() {
    const char* reference=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");
    return reference && *reference;
}
std::vector<unsigned> touched(detail::SourceRuntimeDirtyPages& dirty) {
    std::vector<unsigned> pages;
    dirty.drain([&](unsigned page){pages.push_back(page);});
    return pages;
}

// D5506 uses the same retained image and sparse row for repeated CPU reads.
// Keep the actual lens lookup, input-alias record, caller ABI and cache clock.
void repeated_stamp(const Cache&cache,TagHandle tag) {
    SourceRuntimeMemory bank;
    const auto canonical=MccRuntimeCacheDelivery::plan(cache,0x90000000u,0x60000000u);
    const auto image=std::make_shared<SourceRuntimeCacheTagImage>(canonical.tag_image());
    for(auto& region:image->regions)
        bank.mount(region.address,std::make_shared<SourceRuntimeMemoryBacking>(image,std::span(region.bytes)),
            SourceRuntimeMemory::Access::ReadOnly,"canonical bitmap source");
    constexpr auto clock=0x4f2d58u,stack=0x70000800u;
    bank.mount(0x4f0414u,w(image->table),SourceRuntimeMemory::Access::ReadWrite,"canonical table");
    bank.mount(clock,w(123),SourceRuntimeMemory::Access::ReadWrite,"resource clock");
    bank.mount(stack-64u,std::vector<std::byte>(128),SourceRuntimeMemory::Access::ReadWrite,"D5506 caller");
    bank.write(stack,w(0xd550bu));
    WorldProjection projection(cache,bank,canonical);
    const auto word=[&](unsigned at){return Bytes(bank.view(at,4)).u32(0);};
    unsigned aliases{},row{},expected_stamp=125u,pc{};
    const auto root=word(image->table+16u*(tag.value&0xffffu)+8u);
    SourceMemoryReadAliasObserverBindingTu15 records(bank,[&](const auto&event) {
        need(event.entry==0x13a030u && event.caller==0xd550bu && event.tag==tag.value &&
             !event.selector && event.address==root+0x48u && event.canonical_value==word(root+0x48u) &&
             (!row || row==event.read_value) && word(event.read_value+0x70u)==expected_stamp,
             "Retained stamp lost its source descriptor, selected row or clock");
        ++aliases;
    });
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    bool allow=true;
    native_frame_tick::Owner owner{bank,serial,&allow,pc,0u,0u,
        [](const void *value,unsigned,std::size_t) noexcept {return *static_cast<const bool*>(value);}};
    const bool enabled=!ordinary_dispatch() && !std::getenv("HALO2_REFERENCE_BITMAP_STAMPS");
    SourcePhysicsContactRecordObserver observe;
    const auto invoke=[&] {
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp[0]=tag.value;abi.gp[4]=stack;abi.gp[6]=0x12345678u;abi.eflags=0x202u;
        projection.lookup(abi,{0x27f,0x1f80},{},observe);
        return abi;
    };
    // The cold miss must retain all staging, resource and topology callbacks.
    {
        StampScope authority(projection,owner);
        row=invoke().gp[0];
        need(!authority.published() && row && aliases==1u,"Cold bitmap bypassed staging");
    }
    const auto expected=invoke();
    detail::SourceRuntimeDirtyPages dirty(bank);
    const auto check=[&](bool direct) {
        const auto before=serial.load();
        const auto events=aliases;
        (void)touched(dirty);
        StampScope authority(projection,owner);
        const auto actual=invoke();
        need(authority.published()==(enabled && direct),"Unexpected bitmap stamp admission");
        need(actual.gp==expected.gp && actual.eflags==expected.eflags && actual.xmm==expected.xmm &&
             actual.x87_depth==expected.x87_depth && actual.x87_status==expected.x87_status &&
             actual.fs_base==expected.fs_base && aliases==events+1u && serial.load()==before+2u &&
             word(row+0x70u)==expected_stamp && word(stack-4u)==0x12345678u,
             "Retained bitmap ABI, accesses, serial or clock differs");
        need(touched(dirty)==std::vector<unsigned>{(stack-4u)&~4095u,(row+0x70u)&~4095u},
             "D5506 omitted an output or marked an unrelated page");
    };
    bank.write(clock,w(124));expected_stamp=126u;
    check(true);
    allow=false;check(false);allow=true;
    {
        SourceRuntimeWriteSerial watch(bank);
        check(false);
        need(watch.load()==2u,"Every-store subscriber missed bitmap activity");
    }
    unsigned observed{};
    observe=[&](const auto&){++observed;};
    check(false);observe={};
    need(observed==1u,"Lens lookup observer lost the original saved register");
    const auto effects=[&](bool bind) {
        std::vector<std::pair<unsigned,std::size_t>> events;
        int guard{},watch{};
        source_runtime_register_write_guard(bank,&guard,[&](unsigned at,std::size_t n){
            events.emplace_back(at,n);
        });
        source_runtime_register_write_observer(bank,&watch,[&](unsigned at,std::size_t n){
            events.emplace_back(at,n|0x100u);
        });
        if(bind)check(false);
        else invoke();
        source_runtime_unregister_write_observer(bank,&watch);
        source_runtime_unregister_write_guard(bank,&guard);
        return events;
    };
    const auto baseline=effects(false);
    need(!baseline.empty() && baseline==effects(true),"Stamp guard/observer order changed");

    const auto denied=[&] {
        const auto before=serial.load();
        const auto events=aliases;
        (void)touched(dirty);
        StampScope authority(projection,owner);
        reject(invoke);
        need(!authority.published() && aliases==events && serial.load()==before,
             "Invalid stamp changed memory or produced an alias record");
        need(touched(dirty).empty(),"Invalid D5506 stamp dirtied a page");
    };
    int guard{};
    source_runtime_register_write_guard(bank,&guard,[&](unsigned at,std::size_t) {
        if(at==row+0x70u)throw FormatError("denied bitmap stamp");
    });
    denied();
    source_runtime_unregister_write_guard(bank,&guard);
    bank.write(clock,w(0x7ffffffeu));denied();
    bank.write(clock,w(124));
    bank.write(row+0x70u,w(0));denied();
    bank.write(row+0x70u,w(expected_stamp));
    const auto saved=word(row+0x50u);
    bank.write(row+0x50u,w(saved+4u));denied();
    bank.write(row+0x50u,w(saved));
    reject([&]{bank.write(word(row+0x54u),w(0));});
    check(true);
}
// D5610 owns the first sampled row only. The cache stamp is still published
// once per read, including repeated samples at exactly the same clock.
void inline_stamp(const Cache&cache,TagHandle tag) {
    using Stamp=InlineBitmapStamp;
    SourceRuntimeMemory bank;
    const auto canonical=MccRuntimeCacheDelivery::plan(cache,0x90000000u,0x60000000u);
    const auto image=std::make_shared<SourceRuntimeCacheTagImage>(canonical.tag_image());
    for(auto& region:image->regions)
        bank.mount(region.address,std::make_shared<SourceRuntimeMemoryBacking>(image,std::span(region.bytes)),
            SourceRuntimeMemory::Access::ReadOnly,"canonical D5610 source");
    constexpr auto directory=0x4f0414u,clock=0x4f2d58u;
    bank.mount(directory,w(image->table),SourceRuntimeMemory::Access::ReadWrite,"canonical table");
    bank.mount(clock,w(123),SourceRuntimeMemory::Access::ReadWrite,"resource clock");
    const auto word=[&](unsigned at){return Bytes(bank.view(at,4)).u32(0);};
    const auto root=word(image->table+16u*(tag.value&0xffffu)+8u),raw=word(root+0x48u);
    WorldProjection projection(cache,bank,canonical);
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    bool allow=true;
    unsigned pc=0xd563bu;
    native_frame_tick::Owner owner{bank,serial,&allow,pc,0u,0u,
        [](const void *value,unsigned,std::size_t) noexcept {return *static_cast<const bool*>(value);}};
    const bool enabled=!ordinary_dispatch() && !std::getenv("HALO2_REFERENCE_INLINE_BITMAP_STAMPS");
    const auto read=[&](bool eligible=true,Stamp::Caller caller=Stamp::Caller::model){
        return Stamp::read(projection,tag,root,owner,caller,eligible);
    };
    const auto cold=read();
    const auto row=cold.row;
    detail::SourceRuntimeDirtyPages dirty(bank);
    need(row && row!=raw && !cold.direct && word(row+0x70u)==125u,"Cold D5610 bypassed staging");
    const auto check=[&](bool direct,bool eligible=true,Stamp::Caller caller=Stamp::Caller::model) {
        const auto before=serial.load();
        (void)touched(dirty);
        const auto result=read(eligible,caller);
        need(result.row==row && result.direct==(enabled && direct) && serial.load()==before+1u &&
             pc==0xd563bu && word(row+0x70u)==word(clock)+2u && word(root+0x48u)==raw &&
             std::ranges::equal(bank.view(raw,24),bank.view(row,24)),
             "D5610 admission, stamp, descriptor or common prefix differs");
        need(touched(dirty)==std::vector<unsigned>{(row+0x70u)&~4095u},
             "D5610 omitted its stamp or marked an unrelated page");
    };
    check(true);
    bank.write(clock,w(0x7ffffffdu));
    check(true,true,Stamp::Caller::combat);
    bank.write(clock,w(124));
    check(false,false);
    allow=false;check(false);allow=true;
    {
        SourceRuntimeMemory other;
        SourceRuntimeWriteSerial watch(other,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        native_frame_tick::Owner foreign{other,watch,&allow,pc,0u,0u,owner.unwatched};
        const auto before=serial.load();
        const auto result=Stamp::read(projection,tag,root,foreign,Stamp::Caller::model,true);
        need(result.row==row && !result.direct && !watch.load() && serial.load()==before+1u,
             "D5610 accepted a different bank or lost its ordinary stamp");
    }
    {
        SourceRuntimeWriteSerial watch(bank);
        check(false);
        need(watch.load()==1u,"Every-store subscriber missed D5610");
    }
    const auto events=[&](bool permit) {
        int guard{},watch{};
        std::vector<std::pair<unsigned,std::size_t>> seen;
        source_runtime_register_write_guard(bank,&guard,[&](unsigned at,std::size_t n){
            seen.emplace_back(at,n);
        });
        source_runtime_register_write_observer(bank,&watch,[&](unsigned at,std::size_t n){
            seen.emplace_back(at,n|0x100u);
        });
        if(permit)check(false);
        else need(projection.first_row_for_canonical_root(tag,root)==row,"D5610 reference row changed");
        source_runtime_unregister_write_observer(bank,&watch);
        source_runtime_unregister_write_guard(bank,&guard);
        return seen;
    };
    const auto reference=events(false);
    need(!reference.empty() && events(true)==reference,"D5610 changed guard/observer order");
    const auto denied=[&](TagHandle handle,unsigned requested) {
        const auto before=serial.load();
        const auto message=[&](bool permit)->std::string {
            try {
                if(permit)(void)Stamp::read(projection,handle,requested,owner,Stamp::Caller::model,true);
                else (void)projection.first_row_for_canonical_root(handle,requested);
            } catch(const FormatError& e) {return e.what();}
            return {};
        };
        (void)touched(dirty);
        const auto reason=message(false);
        need(!reason.empty() && message(true)==reason && serial.load()==before,
             "D5610 invalid input changed failure or published memory");
        need(touched(dirty).empty(),"Invalid D5610 stamp dirtied a page");
    };
    int guard{};
    source_runtime_register_write_guard(bank,&guard,[&](unsigned at,std::size_t){
        if(at==row+0x70u)throw FormatError("D5610 stamp blocked");
    });
    denied(tag,root);
    source_runtime_unregister_write_guard(bank,&guard);
    denied(TagHandle{tag.value^0x10000u},root);
    denied(tag,root+4u);
    bank.write(clock,w(0x7ffffffeu));denied(tag,root);
    bank.write(clock,w(124));
    for(auto offset:{0x34u,0x50u,0x54u,0x70u}) {
        const auto saved=word(row+offset);
        bank.write(row+offset,w(saved^4u));denied(tag,root);
        bank.write(row+offset,w(saved));
    }
    check(true);
    int watch{};
    unsigned reentries{};
    source_runtime_register_write_observer(bank,&watch,[&](unsigned at,std::size_t){
        if(at==row+0x70u) {
            reject([&]{(void)read();});
            ++reentries;
        }
    });
    check(false);
    source_runtime_unregister_write_observer(bank,&watch);
    need(reentries==1u,"Reentered D5610 reused the outer stamp or skipped its observer");
    source_runtime_register_write_observer(bank,&watch,[&](unsigned at,std::size_t){
        if(at==row+0x70u)bank.write(directory,w(image->table+16u));
    });
    reject([&]{(void)read();});
    source_runtime_unregister_write_observer(bank,&watch);
    need(word(directory)==image->table+16u,"D5610 skipped the observer or post-publication check");
    bank.write(directory,w(image->table));check(true);
    source_runtime_register_write_observer(bank,&watch,[&](unsigned at,std::size_t){
        if(at==row+0x70u)throw FormatError("D5610 denied write");
    });
    reject([&]{(void)read();});
    source_runtime_unregister_write_observer(bank,&watch);
    reject([&]{(void)read();});
}
}
int main(int argc,char**argv)try{
 if(argc!=2||!std::filesystem::is_regular_file(argv[1]))return 77;
 const Cache cache(argv[1]);const auto*t=cache.query_tag({.handle=TagHandle{0xf7e500c9u},.group=tag_groups::bitmap,.require_address=true});need(t,"actual full-salt owner missing");const auto source=load(cache,t->handle(),0);
 unsigned groups{},negative{};auto group=[&](const char*n,auto&&f){f();++groups;std::cerr<<"PASS "<<n<<'\n';};auto no=[&](auto&&f){reject(f);++negative;};
 group("retained stamp validation and ordered fallback",[&]{repeated_stamp(cache,t->handle());});
 group("D5610 first-row stamp admission, data and observer order",[&]{inline_stamp(cache,t->handle());});
 group("retained bitmap rejects changed full source and physical mismatches",[&]{
     SourceRuntimeMemory m;initial(m);Backing b(m);
     auto supplied=source;
     auto frame=b.stage(supplied,b.reserve_sparse_rows(supplied.count));
     m.write(0x4f2d58u,w(124));
     const auto before=m.checkpoint();
     supplied.encoded.back()^=std::byte{1};
     no([&]{(void)b.refresh(supplied,frame);});
     no([&]{(void)delivery(supplied,m,frame.native_encoded(),frame.native_header());});
     supplied.encoded.back()^=std::byte{1};
     supplied.rows.back()^=std::byte{1};
     no([&]{(void)b.refresh(supplied,frame);});
     need(!b.poisoned()&&before==m.checkpoint(),"Rejected external preimage mutated the retained bitmap");
     const auto plan=b.refresh(source,frame);
     need(plan.cached_until==126&&Bytes(m.view(frame.row()+0x70,4)).u32(0)==126,
         "Retained bitmap lost its complete original owner after rejection");
     frame.validate(m);
 });
 group("healthy strict export and recovery immutable domain agree",[&]{SourceRuntimeMemory m;initial(m);Backing b(m);auto f=b.stage(source,b.reserve_sparse_rows(source.count));const auto before=m.checkpoint();const auto clean=b.checkpoint_without_resources();need(b.matches_read_only_checkpoint_for_restore(clean)&&before==m.checkpoint(),"healthy recovery changed bank or rejected original domain");f.validate(m);});
 group("poisoned refresh retains ownership but denies continued use/export",[&]{SourceRuntimeMemory m;initial(m);Backing b(m);auto f=b.stage(source,b.reserve_sparse_rows(source.count));const auto clean=b.checkpoint_without_resources();m.write(0x4f2d58u,w(9));int observer;source_runtime_register_write_observer(m,&observer,[&](auto p,auto){if(p==f.row()+0x70)throw FormatError("declared failed source stamp callback");});no([&]{(void)b.refresh(source,f);});source_runtime_unregister_write_observer(m,&observer);need(b.poisoned(),"failed refresh did not revoke use");no([&]{(void)b.checkpoint_without_resources();});no([&]{f.validate(m);});const auto failed=m.checkpoint();need(b.matches_read_only_checkpoint_for_restore(clean)&&failed==m.checkpoint(),"poisoned ownership could not recover without mutation");});
 group("mutable delivery corruption can roll back under exact owned topology",[&]{SourceRuntimeMemory m;initial(m);Backing b(m);auto f=b.stage(source,b.reserve_sparse_rows(source.count));const auto clean=b.checkpoint_without_resources();m.write(f.row()+0x34,w(1));no([&]{(void)b.checkpoint_without_resources();});const auto before=m.checkpoint();need(b.matches_read_only_checkpoint_for_restore(clean)&&before==m.checkpoint(),"unusable mutable postimage was confused with lost owner");});
 group("failed stage records exact partial commitment and remains recoverable",[&]{SourceRuntimeMemory m;initial(m);const auto clean=m.checkpoint();Backing b(m);const auto rows=b.reserve_sparse_rows(source.count);int guard;source_runtime_register_topology_guard(m,&guard,[&](auto p,auto){if(p==rows.base()+0x34)throw FormatError("declared second delivery commit denial");});no([&]{(void)b.stage(source,rows);});source_runtime_unregister_topology_guard(m,&guard);need(b.poisoned(),"partial stage did not revoke use");no([&]{(void)b.checkpoint_without_resources();});const auto failed=m.checkpoint();const auto row=std::ranges::find(failed.regions,rows.base(),&SourceRuntimeMemory::CheckpointRegion::address);need(row!=failed.regions.end()&&std::ranges::count(row->committed,1)==6,"partial common24 receipt differs");need(b.matches_read_only_checkpoint_for_restore(clean)&&failed==m.checkpoint(),"known partial source publication could not recover");});
 group("failed rollback retains pending header and physical leases",[&]{SourceRuntimeMemory m;initial(m);const auto clean=m.checkpoint();auto b=std::make_unique<Backing>(m);const auto rows=b->reserve_sparse_rows(source.count);int guard;bool failed{};unsigned header{},encoded{};const auto pages=(source.encoded.size()+4095)&~std::size_t(4095);source_runtime_register_topology_guard(m,&guard,[&](auto p,auto n){if(!failed&&n==20)header=p;if(!failed&&n==pages)encoded=p;if(p==rows.base()+0x34){failed=true;throw FormatError("declared partial stage fault");}if(failed&&(p==header||p==encoded))throw FormatError("declared rollback permission denial");});no([&]{(void)b->stage(source,rows);});source_runtime_unregister_topology_guard(m,&guard);need(header&&encoded&&b->poisoned(),"failed rollback did not retain exact pending owners");const auto before=m.checkpoint();need(b->matches_read_only_checkpoint_for_restore(clean)&&before==m.checkpoint(),"pending RO/physical leases were not recoverable");SourceRuntimeMemory replacement;replacement.restore(clean);m.swap_backing(replacement);const auto after=m.checkpoint();b.reset();need(after==m.checkpoint()&&after==clean,"stale pending teardown touched restored bytes");});
 group("denied restore preserves poisoned owner and retry succeeds",[&]{SourceRuntimeMemory m;initial(m);auto b=std::make_unique<Backing>(m);auto f=b->stage(source,b->reserve_sparse_rows(source.count));const auto clean=b->checkpoint_without_resources();m.write(f.row()+0x70,w(1));const auto failed=m.checkpoint();need(b->matches_read_only_checkpoint_for_restore(clean),"known mutable row cannot prepare");SourceRuntimeMemory replacement;replacement.restore(clean);int guard;source_runtime_register_topology_guard(m,&guard,[](auto p,auto n){if(!p&&!n)throw FormatError("declared denied recovery swap");});no([&]{m.swap_backing(replacement);});source_runtime_unregister_topology_guard(m,&guard);need(failed==m.checkpoint()&&b->matches_read_only_checkpoint_for_restore(clean),"denied recovery changed owner");m.swap_backing(replacement);b.reset();need(m.checkpoint()==clean,"successful recovery changed clean input");Backing fresh(m);auto next=fresh.stage(source,fresh.reserve_sparse_rows(source.count));next.validate(m);});
 group("same-byte foreign header replacement remains rejected",[&]{SourceRuntimeMemory m;initial(m);Backing b(m);auto f=b.stage(source,b.reserve_sparse_rows(source.count));const auto clean=b.checkpoint_without_resources();const auto h=std::vector<std::byte>(m.view(f.header(),20).begin(),m.view(f.header(),20).end());m.release(f.header());m.mount(f.header(),h,SourceRuntimeMemory::Access::ReadOnly,"private exact CPU bitmap metadata header");need(!b.matches_read_only_checkpoint_for_restore(clean),"foreign same-byte header gained ownership");++negative;});
 group("foreign same-name RO and changed reservation topology stay strict",[&]{SourceRuntimeMemory m;initial(m);Backing b(m);auto f=b.stage(source,b.reserve_sparse_rows(source.count));const auto clean=b.checkpoint_without_resources();m.mount(0x70000000u,m.view(f.header(),20),SourceRuntimeMemory::Access::ReadOnly,"private exact CPU bitmap metadata header");need(!b.matches_read_only_checkpoint_for_restore(clean),"foreign RO domain was exempted");++negative;});
 group("external committed hole cannot be reclassified as failed stage",[&]{SourceRuntimeMemory m;initial(m);Backing b(m);auto f=b.stage(source,b.reserve_sparse_rows(source.count));const auto clean=b.checkpoint_without_resources();m.commit(f.row()+0x18,w(0));need(!b.matches_read_only_checkpoint_for_restore(clean),"unknown commitment gained producer receipt");++negative;});
 group("nested foreign topology during internal operation revokes ownership",[&]{SourceRuntimeMemory m;initial(m);const auto clean=m.checkpoint();Backing b(m);int guard;bool nested{};source_runtime_register_topology_guard(m,&guard,[&](auto p,auto n){if(!nested&&p>=0x80000000u&&n==116){nested=true;m.mount(0x70000000u,w(0),SourceRuntimeMemory::Access::ReadOnly,"foreign nested owner");}});no([&]{(void)b.reserve_sparse_rows(source.count);});source_runtime_unregister_topology_guard(m,&guard);need(nested&&!b.matches_read_only_checkpoint_for_restore(clean),"internal flag blessed foreign nested topology");++negative;});
 group("recovery compare invokes no future mutable write policy",[&]{SourceRuntimeMemory m;initial(m);Backing b(m);auto f=b.stage(source,b.reserve_sparse_rows(source.count));const auto clean=b.checkpoint_without_resources();int guard;unsigned calls{};source_runtime_register_write_guard(m,&guard,[&](auto,auto){++calls;throw FormatError("future writes denied");});need(b.matches_read_only_checkpoint_for_restore(clean)&&!calls,"recovery comparison invoked mutable policy");source_runtime_unregister_write_guard(m,&guard);});
 group("foreign thread and malformed incoming domains reject",[&]{SourceRuntimeMemory m;initial(m);Backing b(m);auto f=b.stage(source,b.reserve_sparse_rows(source.count));const auto clean=b.checkpoint_without_resources();std::atomic<bool> rejected{};std::thread t([&]{rejected=!b.matches_read_only_checkpoint_for_restore(clean);});t.join();need(rejected,"foreign thread recovery admitted");++negative;auto bad=clean;bad.version=99;need(!b.matches_read_only_checkpoint_for_restore(bad),"malformed recovery domain admitted");++negative;f.validate(m);});
 std::cout<<nlohmann::json{{"status","PASS private ownership-only restore comparison; strict export unchanged"},{"groups",groups},{"negative_controls",negative},{"actual_source",source.bitmap.name},{"partial_stage_and_failed_rollback",true},{"unusable_postimage_admits_ownership_only",true},{"scope","Actual Cache-backed pure resource owner; no actual World authority or gameplay/framebuffer claim"}}.dump(2)<<'\n';
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
