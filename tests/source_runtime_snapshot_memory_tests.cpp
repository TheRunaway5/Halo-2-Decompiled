#include "halo2/source_runtime_host_physical_memory.hpp"
#include "halo2/cache_file_snapshot.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include "halo2/detail/source_runtime_word_watch.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <optional>

using namespace halo2;
namespace {
using Bank=SourceRuntimeMemory;
constexpr auto data_base=0x20000000u;
void check(bool value,const char *message){if(!value)throw std::runtime_error(message);}
template<class F>void rejects(F &&f){bool rejected=false;try{f();}catch(const std::exception &){rejected=true;}check(rejected,"Invalid checkpoint operation was admitted");}
std::byte sample(std::uint32_t n){auto value=n*0x9e3779b9u;value^=value>>16;return std::byte(value>>24);}
void initialize(Bank &bank,std::uint32_t bytes){
  bank.reserve(data_base,bytes,4096,"nonuniform live source bank");std::array<std::byte,4096> page;
  for(std::uint32_t offset=0;offset<bytes;offset+=page.size()){
    for(unsigned i=0;i<page.size();++i)page[i]=sample(offset+i);
    bank.commit(data_base+offset,page);
  }
}
void verify(std::span<const std::byte> bytes){
  for(std::uint32_t i=0;i<bytes.size();++i)check(bytes[i]==sample(i),"Complete nonuniform snapshot bytes differ");
}
void checkpoint(){
  Bank bank;initialize(bank,20u*1024u*1024u);SourceRuntimeHostPhysicalMemory physical(bank);
  constexpr auto extent=0x30e4000u;
  const auto token=physical.allocate({extent,0x61000u,0x61000u+extent-1,4096,4});
  bank.write(token+4097,std::array{std::byte{0x85}});bank.write(token+extent-1,std::array{std::byte{0xa7}});
  std::cout<<"READY 20 MiB live nonuniform bytes and original-size actual physical allocation\n";
  const auto saved=bank.checkpoint();
  check(saved.regions.size()==2,"Checkpoint lost an owner");verify(saved.regions[0].bytes);
  const auto &bytes=saved.regions[1].bytes;check(bytes.size()==extent,"Physical snapshot extent differs");
  for(std::uint32_t i=0;i<extent;++i)check(bytes[i]==(i==4097?std::byte{0x85}:i==extent-1?std::byte{0xa7}:std::byte{}),"Complete physical snapshot bytes differ");
  bank.write(token+4097,std::array{std::byte{0x19}});
  check(bytes[4097]==std::byte{0x85},"Snapshot aliases live physical writes");
  std::cout<<"PASS complete large live-bank/physical checkpoint with independent bytes\n";
}
Bank::Checkpoint incoming(std::uint32_t size){
  std::vector<std::byte> input(size);for(std::uint32_t i=0;i<size;++i)input[i]=sample(i);
  Bank::Checkpoint saved;saved.regions.push_back({data_base,Bank::Access::ReadWrite,"complete incoming snapshot",0,std::move(input),{}});
  return saved;
}
void restore(){
  auto saved=incoming(48u*1024u*1024u);std::cout<<"READY complete 48 MiB nonuniform incoming checkpoint\n";
  const auto before=CacheFileSnapshot::storage_stats();Bank restored;restored.restore(saved);
  const auto after=CacheFileSnapshot::storage_stats();
  check(after.capture_input_bytes==before.capture_input_bytes && after.capture_written_bytes==before.capture_written_bytes &&
      after.independent_mapping_bytes-before.independent_mapping_bytes==saved.regions[0].bytes.size(),
      "Native restore recaptured/wrote its pristine complete byte bank");
  std::cout<<"Native restore storage: mapped="<<after.independent_mapping_bytes-before.independent_mapping_bytes
      <<" captured="<<after.capture_input_bytes-before.capture_input_bytes<<" written="<<after.capture_written_bytes-before.capture_written_bytes<<'\n';
  verify(restored.view(data_base,saved.regions[0].bytes.size()));
  saved.regions[0].bytes[7]^=std::byte{0xff};check(restored.view(data_base+7,1)[0]==sample(7),"Restored bank aliases checkpoint writes");
  restored.write(data_base+8,std::array{std::byte{0x94}});check(saved.regions[0].bytes[8]==sample(8),"Checkpoint aliases restored bank writes");
  check(restored.native_address(data_base,1).value>0xffffffffu,"Restored native address was truncated");
  std::cout<<"PASS complete large restore, native address and two-way isolation\n";
}
void copy(){
  {
    const auto pristine=incoming(4u*1024u*1024u);
    const auto before=CacheFileSnapshot::storage_stats();
    auto independent=pristine;
    const auto after=CacheFileSnapshot::storage_stats();
    const auto &original=pristine.regions[0].bytes;
    const auto &copied=independent.regions[0].bytes;
    check(original==copied && original.data()!=copied.data(),"Pristine snapshot copy lost complete bytes or independent mapping");
    check(after.capture_input_bytes==before.capture_input_bytes && after.capture_written_bytes==before.capture_written_bytes &&
        after.independent_mapping_bytes-before.independent_mapping_bytes==original.size(),
        "Pristine snapshot copy recaptured/wrote unchanged payload");
    std::cout<<"Pristine copy storage: mapped="<<after.independent_mapping_bytes-before.independent_mapping_bytes
        <<" captured="<<after.capture_input_bytes-before.capture_input_bytes<<" written="<<after.capture_written_bytes-before.capture_written_bytes<<'\n';
    independent.regions[0].bytes[7]^=std::byte{0xff};
    check(original[7]==sample(7),"Private copied mapping changed the original immutable snapshot");
  }
  auto saved=incoming(40u*1024u*1024u);auto *borrowed=saved.regions[0].bytes.data();
  std::cout<<"READY complete 40 MiB nonuniform checkpoint with borrowed mutable bytes\n";
  const auto before=CacheFileSnapshot::storage_stats();auto clone=saved;
  const auto after=CacheFileSnapshot::storage_stats();
  check(after.capture_input_bytes-before.capture_input_bytes==saved.regions[0].bytes.size() &&
      after.capture_written_bytes>before.capture_written_bytes && after.independent_mapping_bytes==before.independent_mapping_bytes,
      "Escaped mutable snapshot pointer bypassed complete independent capture");
  std::cout<<"Escaped copy storage: mapped="<<after.independent_mapping_bytes-before.independent_mapping_bytes
      <<" captured="<<after.capture_input_bytes-before.capture_input_bytes<<" written="<<after.capture_written_bytes-before.capture_written_bytes<<'\n';
  verify(clone.regions[0].bytes);borrowed[17]^=std::byte{0xff};
  check(clone.regions[0].bytes[17]==sample(17),"Checkpoint copy aliases a pre-existing mutable borrower");
  clone.regions[0].bytes[18]^=std::byte{0xff};check(saved.regions[0].bytes[18]==sample(18),"Checkpoint copies share mutable bytes");
  std::cout<<"PASS complete large checkpoint copy and pre-existing borrower isolation\n";
}
void render_protection(bool reserve);
void contracts(){
  // Exercise cold private pages under the same physical protection,
  // retained-address and dirty-page contracts as eager adoption.
  render_protection(true);
  Bank bank;const std::array initial{std::byte{1},std::byte{2},std::byte{3},std::byte{4}};
  bank.mount(0x1000,initial,Bank::Access::ReadOnly,"immutable image");
  bank.reserve(0x2000,0x3000,0x1000,"reservation with holes");std::array<std::byte,4096> page{};page[7]=std::byte{0x87};
  bank.commit(0x2000,page);bank.commit(0x4000,page);auto saved=bank.checkpoint();
  saved.regions[1].bytes[0x1008]=std::byte{0x62}; // Preserve inaccessible hole bytes too.
  Bank restored;restored.restore(saved);check(restored.checkpoint()==saved,"Snapshot lost complete bytes, holes or metadata");
  std::vector<Bank::RegionMetadata> layout;
  restored.visit_region_metadata([&](const auto &region){layout.push_back(region);});
  check(layout.size()==saved.regions.size(),"Live metadata lost an actual region");
  for(std::size_t i=0;i<layout.size();++i) {
    const auto &live=layout[i];const auto &captured=saved.regions[i];
    check(live.address==captured.address && live.access==captured.access && live.owner==captured.owner &&
        live.bytes==captured.bytes.size() && live.page_bytes==captured.page_bytes &&
        live.committed_pages==captured.committed.size(),"Live metadata differs from complete admitted checkpoint topology");
  }
  rejects([&]{restored.view(0x3000,1);});rejects([&]{restored.mutable_view(0x1000,1);});
  const auto before=restored.checkpoint();const auto native=restored.native_address(0x2000,1);
  auto invalid=saved;invalid.regions[1].committed[0]=2;rejects([&]{restored.restore(invalid);});
  check(restored.checkpoint()==before && restored.native_address(0x2000,1)==native,"Rejected snapshot publication changed current memory");
  invalid=saved;invalid.regions[1].bytes.pop_back();rejects([&]{restored.restore(invalid);});
  invalid=saved;invalid.regions[0].bytes.clear();rejects([&]{restored.restore(invalid);});
  restored.commit(0x3000,page);check(restored.view(0x3000,4096)[7]==page[7],"Commit after restore differs");
  auto moved=std::move(saved);check(moved.regions.size()==2,"Checkpoint move lost regions");
  std::cout<<"PASS version-1 topology/access, exact hole bytes, atomic rejection and future commitment\n";
}

void render_protection(bool reserve){
  Bank bank;
  SourceRuntimeHostPhysicalMemory physical(bank);
  const auto base=physical.allocate({0x4000,0x61000,0x64fff,4096,4});
  const auto at=base+0xffeu;
  const auto native=bank.native_address(at,4);
  const auto range=physical.retain_range(at,4);
  const auto token=range.physical_address(at);
  SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
  detail::SourceRuntimeDirtyPages dirty(bank);
  detail::SourceRuntimeRenderFields fields(bank);
  if(reserve)fields.reserve_nodes(at+1,2);
  else fields.claim(at+1,2);
  constexpr std::array value{std::byte{0x51},std::byte{0x52},std::byte{0x53},std::byte{0x54}};
  bank.write(at,value);
  std::array<std::byte,4> read{};
  range.read(token,read);
  check(read==value && bank.native_address(at,4)!=native,
        "Retained physical read bypassed the active render bank");
  physical.protect(at+1,2,2);
  physical.protect(at,1,2);
  rejects([&]{bank.write(at,value);});
  range.read(token,read);
  check(read==value,"Changing physical permissions replaced the projected fields");
  physical.protect(at,1,4);
  fields.claim(at,1);
  bank.write(at,std::array{std::byte{0x77}});
  physical.protect(at,1,2);
  const auto stats=fields.finish();
  range.read(token,read);
  check(read==std::array{value[0],std::byte{},std::byte{},value[3]} && bank.native_address(at,4)==native,
        "Read-only publication lost output, changed an input or restored a stale preimage");
  check(stats.private_bytes==3 && stats.output_bytes==2 && serial.load()==2,
        "Physical protection duplicated a store, a private byte or an output");
  unsigned pages{};
  dirty.drain([&](auto page){check(page==base+4096u*pages++,"Unexpected dirty physical page");});
  check(pages==2,"Physical writes did not mark both pages");
  physical.release(base);
  rejects([&]{range.read(token,read);});
}
void physical_windows(){
  using Physical=SourceRuntimeHostPhysicalMemory;
  using Window=SourceRuntimeNativeWriteWindow;
  using Serial=SourceRuntimeWriteSerial;
  Bank source,target,replacement,other;
  Physical original(source),resumed(target),alternate(other);
  constexpr auto bytes=2u*1024u*1024u;
  const auto base=original.allocate({bytes,0x61000u,0x61000u+bytes-1,4096,4});
  const auto page=base+4096u;
  constexpr std::array value{std::byte{0x1f},std::byte{0x03},std::byte{},std::byte{0x80}};
  original.protect(base,4096,2);
  const auto saved=source.checkpoint();
  const auto ownership=original.ownership_checkpoint();
  replacement.restore(saved);
  const auto native=replacement.native_address(page,4096);
  {
    detail::SourceRuntimeRenderFields fields(replacement);
    fields.claim(page,value.size());
    replacement.write(page,value);
    // A restored mapping can keep its address and replace just the staged
    // guard. Even that transition must not invalidate a frame's page slots.
    rejects([&]{(void)resumed.prepare_ownership(ownership,saved,replacement);});
    check(replacement.native_address(page,4096)!=native && replacement.view(page,1)[0]==value[0],
          "Rejected guard replacement displaced live render fields");
  }
  check(replacement.native_address(page,4096)==native && replacement.checkpoint()==saved,
        "Rejected guard replacement changed snapshot input");
  auto abandoned=resumed.prepare_ownership(ownership,saved,replacement);
  {
    auto held=std::move(abandoned);
    check(!replacement.try_write_extent(page,4),"Active physical staging admitted a raw range");
    check(!resumed.commit_ownership(std::move(held)),"Committed physical ownership before the bank");
    check(!replacement.try_write_extent(page,4),"Failed publication released the staging guard");
  }
  rejects([&]{replacement.write(base,value);});
  check(!replacement.try_write_extent(page,4),"Canceled physical staging released its guard");
  auto next=resumed.prepare_ownership(ownership,saved,replacement);
  check(replacement.native_address(page,4096)==native,"Repeated preparation did not use the same backing");
  target.swap_backing(replacement);
  check(!resumed.commit_ownership(std::move(abandoned)) &&
        !alternate.commit_ownership(std::move(next)) && !target.try_write_extent(page,4),
        "A stale or wrong-owner token released a later preparation");
  check(resumed.commit_ownership(std::move(next)) && !resumed.commit_ownership(std::move(next)),
        "Physical publication was lost or consumed twice");
  check(target.try_write_extent(page,4) && target.try_write_extent(page+4094,4) &&
        !target.try_write_extent(base,4) && !target.try_write_extent(page-2,4),
        "Committed staging guard does not follow actual physical permissions");
  replacement.swap_backing(target);
  check(!replacement.try_write_extent(page,4),"Physical staging receipt escaped its committed bank");
  target.swap_backing(replacement);
  Serial serial(target,Serial::Visibility::CallBoundary);
  detail::SourceRuntimeDirtyPages dirty(target);
  const auto store=[&] {
    Window window(target,{page+3u,0xa8u-3u},serial,{},Window::PinPhysicalPages{});
    if(!window)return false;
    check(window.store(page+0x54u,value) && window.store(page+0x54u,value) && window.writes()==2,
          "Physical window lost a repeated lighting store");
    return true;
  };
  check(store() && serial.load()==2 && target.view(page+0x54,1)[0]==value[0],
        "Committed physical allocation lost a native window or its write serial");
  unsigned visited{};
  dirty.drain([&](auto p){check(p==page,"Physical native store marked another page");++visited;});
  check(visited==1,"Physical native window bypassed the display dirty tracker");
  resumed.protect(page,4096,2);
  check(!store() && !target.try_write_extent(page,4),"Re-protected live page admitted native stores");
  rejects([&]{target.write(page,value);});
  resumed.protect(page,4096,4);
  unsigned observed{};
  source_runtime_register_write_observer(target,&observed,[&](auto,auto){++observed;});
  check(!store() && !observed,"Native admission skipped or called a non-inert observer");
  target.write(page,value);
  check(observed==1,"A refused native window lost ordinary observation");
  source_runtime_unregister_write_observer(target,&observed);
  {Serial individual(target);check(!store(),"Native window bypassed a per-store serial");}
  source_runtime_register_write_guard(target,&observed,[&](auto,auto){++observed;});
  check(!store() && observed==1,"Native window invoked or skipped a later write guard");
  source_runtime_unregister_write_guard(target,&observed);
  check(store() && serial.load()==5,"Restoring writable permissions lost physical store accounting");

  {
    using Journal=detail::SourceRuntimeExcludedWrites;
    const auto at=page+0x100u;
    const auto before=serial.load();
    detail::SourceRuntimeRenderFields fields(target);
    const std::array keep{Journal::Range{at+24u,at+28u}};
    unsigned persistent{},watched{};
    Journal owner(0x60000000u,0x60100000u,[&](auto p,auto n){
      if(p==at+24u && n==4u){++persistent;return;}
      if(p<at+28u && std::uint64_t(p)+n>at+24u)throw std::runtime_error("mixed field");
      fields.claim(p,n);
    });
    owner.capture_into(fields,keep);
    detail::SourceRuntimeWordWatch watch([&](auto p,auto n){
      if(p==at+12u && n==4u) {
        check(target.view(p,n)[0]==std::byte{},"Restored page callback ran after the write");
        ++watched;
      }
    });
    source_runtime_register_write_observer(target,&owner,owner);
    source_runtime_register_write_observer(target,&watch,std::ref(watch));
    target.write(at,value);
    target.write(at+3u,value);
    watch.reset(std::array{at+13u});
    target.write(at+12u,value);
    watch.reset();
    target.write(at+24u,value);
    rejects([&]{target.write(at+22u,value);});
    resumed.protect(page,4096,2);
    rejects([&]{target.write(at+3u,value);});
    resumed.protect(page,4096,4);
    target.write(page+4094u,value);
    target.write(at+3u,value);
    source_runtime_unregister_write_observer(target,&watch);
    source_runtime_unregister_write_observer(target,&owner);
    const auto r=fields.finish();
    check(watched==1 && persistent==1 && serial.load()==before+7 && r.render_writes==5 &&
          r.pages==2 && r.private_bytes==15 && r.output_bytes==3 && target.view(at,1)[0]==std::byte{} &&
          target.view(at+24u,1)[0]==value[0],"Restored physical fields lost a check, observer or output");
    if(!std::getenv("HALO2_REFERENCE_STAGED_FIELD_STORES") && !std::getenv("HALO2_REFERENCE_WARM_SCALAR_STORE") &&
       !std::getenv("HALO2_REFERENCE_DIRECT_WRITE_FUSION") && !std::getenv("HALO2_REFERENCE_PAIRED_POSE_WRITES") &&
       !std::getenv("HALO2_REFERENCE_DISPATCH_PHYSICAL_WRITES"))
      check(r.pinned_writes==2,"Restored physical field missed warm dispatch");
  }

  // An old, still-live preparation cannot publish a later replacement for
  // a second owner. These preparations retain different allocation leases.
  Bank staged,first,last;
  Physical owner_a(first),owner_b(last);
  staged.restore(saved);
  auto older=owner_a.prepare_ownership(ownership,saved,staged);
  auto newer=owner_b.prepare_ownership(ownership,saved,staged);
  first.swap_backing(staged);
  check(!owner_a.commit_ownership(std::move(older)) && !first.try_write_extent(page,4),
        "An earlier physical preparation authorized a newer backing");
  last.swap_backing(first);
  check(owner_b.commit_ownership(std::move(newer)) && last.try_write_extent(page,4),
        "A superseded token damaged the matching physical publication");

  // An unrelated high backing with an arbitrary callback remains guarded.
  auto raw=std::make_shared<std::array<std::byte,4096>>();
  auto custom=std::make_shared<SourceRuntimeMemoryBacking>(raw,std::span(*raw),[&](auto,auto){++observed;});
  staged.mount(page,custom,Bank::Access::ReadWrite,"unrelated physical guard");
  check(!staged.try_write_extent(page,4) && observed==1,"Unrelated backing guard was admitted or invoked");
}
void adoption(){
  render_protection(false);
  physical_windows();
  Bank source;initialize(source,42u*1024u*1024u);SourceRuntimeHostPhysicalMemory physical(source);
  constexpr auto extent=0x30e4000u,used=10u*1024u*1024u;
  const auto token=physical.allocate({extent,0x61000u,0x61000u+extent-1,4096,4});
  std::array<std::byte,4096> page;
  for(std::uint32_t offset=0;offset<used;offset+=page.size()){
    for(unsigned i=0;i<page.size();++i)page[i]=sample(offset+i);
    source.write(token+offset,page);
  }
  physical.protect(token,4096,2);const auto saved=source.checkpoint();const auto owner=physical.ownership_checkpoint();
  Bank target,replacement;SourceRuntimeHostPhysicalMemory resumed(target);replacement.restore(saved);
  const auto native=replacement.native_address(token,extent);
  std::cout<<"READY 52 MiB actual nonuniform live bytes and independent restored physical snapshot\n";
  auto prepared=resumed.prepare_ownership(owner,saved,replacement);
  check(replacement.native_address(token,extent)==native,"Physical preparation copied the restored snapshot pages");
  rejects([&]{replacement.mutable_view(token,1);});
  target.swap_backing(replacement);check(resumed.commit_ownership(std::move(prepared)),"Physical snapshot adoption failed publication");
  verify(target.view(token,used));check(target.view(token+extent-1,1)[0]==std::byte{},"Unused physical page bytes changed");
  resumed.protect(token,4096,4);target.write(token+17,std::array{std::byte{0x97}});
  check(source.view(token+17,1)[0]==sample(17) && saved.regions[1].bytes[17]==sample(17),"Adopted physical writes reached source or snapshot");
  std::cout<<"PASS aligned snapshot physical adoption, protection, publication and complete bytes without another resident copy\n";
}

void storage(){
  using Buffer=decltype(Bank::CheckpointRegion{}.bytes);
  constexpr auto boundary=1024u*1024u;
  Buffer bytes(std::vector<std::byte>(boundary-1,std::byte{0x22}));
  bytes.push_back(std::byte{0x33});check(bytes.size()==boundary && bytes[boundary-1]==std::byte{0x33},"Growth across storage boundary differs");
  bytes.pop_back();bytes.push_back(std::byte{0x44});
  check(bytes.size()==boundary && bytes[boundary-1]==std::byte{0x44},"Mapped buffer regrowth differs");
  auto *borrowed=bytes.data();auto moved=std::move(bytes);
  check(moved.data()==borrowed && moved.size()==boundary,"Byte-buffer move invalidated a retained borrower");
  moved=moved;check(moved.data()==borrowed,"Self-assignment invalidated a retained borrower");
  auto copy=moved;borrowed[17]=std::byte{0x95};check(copy[17]==std::byte{0x22},"Copy shares an earlier mutable borrower");
  copy.clear();check(copy.empty(),"Byte-buffer clear differs");
#if defined(__linux__) || defined(__APPLE__)
  const auto immutable=incoming(2u*1024u*1024u);
  auto saved=incoming(2u*1024u*1024u);saved.regions[0].bytes[17]^=std::byte{0x15};
  Bank target;const std::array marker{std::byte{0x71}};
  target.mount(0x1000,marker,Bank::Access::ReadWrite,"existing target");
  const auto before=target.checkpoint();const auto native=target.native_address(0x1000,1);
  const auto old=std::getenv("XDG_CACHE_HOME");const std::optional<std::string> old_cache=old?std::optional<std::string>(old):std::nullopt;
  struct RestoreEnvironment {std::optional<std::string> previous;~RestoreEnvironment(){if(previous)::setenv("XDG_CACHE_HOME",previous->c_str(),1);else ::unsetenv("XDG_CACHE_HOME");}} environment{old_cache};
  check(::setenv("XDG_CACHE_HOME","/dev/null",1)==0,"Cannot select unavailable snapshot backing");
  Bank independent;independent.restore(immutable);verify(independent.view(data_base,immutable.regions[0].bytes.size()));
  independent.write(data_base+17,std::array{std::byte{0x28}});
  check(immutable.regions[0].bytes[17]==sample(17),"Retained immutable file copy depended on a fresh path or shared writable pages");
  rejects([&]{target.restore(saved);});
  check(target.checkpoint()==before && target.native_address(0x1000,1)==native,"Unavailable backing changed current memory or views");
#endif
  std::cout<<"PASS storage-boundary growth, pointer-stable moves/self-assignment and atomic storage failure\n";
}
}
int main(int argc,char **argv)try{
  std::cout<<std::unitbuf;check(argc==2,"Select checkpoint, restore, copy or contracts");const std::string_view mode=argv[1];
  if(mode=="checkpoint")checkpoint();else if(mode=="restore")restore();else if(mode=="copy")copy();else if(mode=="storage")storage();else if(mode=="adoption")adoption();else{check(mode=="contracts","Unknown snapshot case");contracts();}return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
