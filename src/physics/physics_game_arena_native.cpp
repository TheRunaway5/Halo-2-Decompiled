#include "physics/runtime/native_tu15_arena_world_publication.hpp"
#include "physics/runtime/native_tu15_arena_schedule_policy.hpp"
#include "physics/runtime/native_tu15_arena_publication.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "campaign/native_campaign_cache_read_progress_tu15.hpp"
#include "campaign/native_campaign_cache_request_queue_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/native_tu15_async_order.hpp"
#include <exception>
#include "halo2/physics_game_arena_native.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/native_campaign_checkpoint_write_progress_tu15.hpp"
#include "halo2/native_campaign_checkpoint_write_request_tu15.hpp"
#include "halo2/physics_physical_storage_runtime.hpp"
#include "physics/physics_game_arena_call_frames.hpp"
#include "halo2/native_threads.hpp"
#include "platform/native_startup_resources.hpp"
#include "platform/native_crt_file_open.hpp"
#include "halo2/source_runtime_host_storage.hpp"
#include <atomic>
#include <bit>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <mutex>
#include <sstream>
#include <thread>
#include <algorithm>
#include <limits>
#include <system_error>
#include <utility>
#include <set>
#include <optional>
#if defined(_WIN32)
#include "platform/windows_api.hpp"
#include <io.h>
#include <fcntl.h>
#elif defined(__linux__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace halo2 {
namespace {
std::uint32_t word(const SourcePhysicsContactMemory &m, std::uint32_t p) {
  std::array<std::byte,4> raw;
  m.read(p, raw);
  std::uint32_t v = 0;
  for (unsigned i = 0; i < 4; ++i) v |= std::to_integer<std::uint32_t>(raw[i]) << (8*i);
  return v;
}
void put(SourcePhysicsContactMemory &m, std::uint32_t p, std::uint32_t v) {
  std::array<std::byte,4> raw;
  for (unsigned i = 0; i < 4; ++i) raw[i] = std::byte(v >> (8*i));
  m.write(p, raw);
}
std::string string(const SourcePhysicsContactMemory &m, std::uint32_t p) {
  std::string out;
  for (unsigned i = 0; i < 4096; ++i) {
    std::array<std::byte,1> raw;
    m.read(p+i, raw);
    if (raw[0] == std::byte{}) return out;
    out.push_back(char(std::to_integer<unsigned char>(raw[0])));
  }
  throw std::runtime_error("Original startup platform string is unterminated");
}
void require(bool ok, const char *why) {
  if (!ok) throw std::invalid_argument(why);
}
constexpr auto worker_stack_owner="actual host arena worker stack";
constexpr std::uint32_t first_file=0xf4000001u;
constexpr std::uint32_t checkpoint_slots=0x4ecc38u, checkpoint_record_size=0x40u,
    checkpoint_queue_end=checkpoint_slots+150u*checkpoint_record_size;
constexpr bool checkpoint_record(std::uint32_t node) {
  return node>=checkpoint_slots && node<checkpoint_queue_end && (node-checkpoint_slots)%checkpoint_record_size==0;
}
std::span<const std::byte> saved_bytes(const SourceRuntimeMemory::Checkpoint &bank,
                                     std::uint32_t address,std::size_t bytes) {
  const auto at=std::upper_bound(bank.regions.begin(),bank.regions.end(),address,
      [](auto p,const auto &region){return p<region.address;});
  require(at!=bank.regions.begin(),"Arena checkpoint lacks required source backing");
  const auto &region=*std::prev(at);const auto offset=std::uint64_t(address)-region.address;
  require(offset<=region.bytes.size() && bytes<=region.bytes.size()-offset,
          "Arena checkpoint source extent differs");
  if(region.page_bytes && bytes)
    for(auto page=offset/region.page_bytes;page<=(offset+bytes-1)/region.page_bytes;++page)
      require(region.committed[page]!=0,"Arena checkpoint source extent is uncommitted");
  return std::span(region.bytes).subspan(offset,bytes);
}
std::uint32_t saved_word(const SourceRuntimeMemory::Checkpoint &bank,std::uint32_t address) {
  const auto bytes=saved_bytes(bank,address,4);std::uint32_t value=0;
  for(unsigned i=0;i<4;++i)value|=std::to_integer<std::uint32_t>(bytes[i])<<(8*i);
  return value;
}
struct ArenaMemoryShape {
  std::size_t stack_owners{};
  std::optional<SourceRuntimeMemory::RegionMetadata> stack;
};
void arena_region(ArenaMemoryShape &shape,std::uint32_t stack,const SourceRuntimeMemory::RegionMetadata &region) {
  shape.stack_owners+=region.owner==worker_stack_owner;
  if(region.address==stack)shape.stack=region;
}
template<class ReadWord>
void validate_arena_ownership_fields(const SourcePhysicsGameArenaNative::OwnershipCheckpoint &saved,
    const ArenaMemoryShape &shape,ReadWord read_word) {
  require(saved.version==1 && saved.worker && saved.worker_stack && saved.worker_semaphore,
          "Unsupported or unfinished arena checkpoint");
  require(read_word(0x4ecc24u)==saved.worker && read_word(0x4ecc30u)==saved.worker_semaphore &&
          read_word(0x4ef1bcu)==0,"Arena checkpoint worker/queue binding differs");
  require(shape.stack_owners==1,"Arena checkpoint worker-stack owner differs");
  const auto &stack=shape.stack;
  require(stack && stack->address==saved.worker_stack && stack->owner==worker_stack_owner &&
          stack->bytes==0x10000u && stack->access==SourceRuntimeMemory::Access::ReadWrite &&
          !stack->page_bytes && !stack->committed_pages &&
          std::uint64_t(saved.worker_stack)+stack->bytes==saved.scratch.next,
          "Arena checkpoint scratch extent/cursor differs");
  require(saved.synchronization.objects.size()==3,"Arena checkpoint synchronization topology differs");
  std::set<std::uint32_t> handles;
  for(const auto address:{0x4ecc28u,0x4ecc2cu,0x4ecc30u}) {
    const auto handle=read_word(address);
    require(handles.insert(handle).second,"Arena checkpoint duplicates a synchronization binding");
    const auto object=std::ranges::find(saved.synchronization.objects,handle,&NativeSynchronization::ObjectCheckpoint::handle);
    require(object!=saved.synchronization.objects.end(),"Arena checkpoint lacks a bound synchronization object");
    if(address==0x4ecc30u)
      require(object->kind==NativeSynchronization::ObjectKind::Semaphore && !object->count && object->limit==150,
              "Arena checkpoint has pending worker permits");
    else require(object->kind==NativeSynchronization::ObjectKind::Mutex,"Arena checkpoint mutex binding differs");
  }
  require(saved.files.size()==2 && saved.next_file==std::uint64_t(first_file)+saved.files.size(),
          "Arena checkpoint file namespace differs");
  std::set<std::string> names;auto expected=first_file;
  for(const auto &file:saved.files) {
    require(file.alias==expected++ && (file.name=="savegame0.bin" || file.name=="savegame1.bin") &&
            names.insert(file.name).second && file.bytes.size()<=UINT32_MAX,
            "Arena checkpoint file identity or extent differs");
  }
}
void validate_arena_ownership(const SourcePhysicsGameArenaNative::OwnershipCheckpoint &saved,
                              const SourceRuntimeMemory::Checkpoint &bank) {
  SourceRuntimeMemory::validate_checkpoint(bank);ArenaMemoryShape shape;
  for(const auto &region:bank.regions)
    arena_region(shape,saved.worker_stack,{region.address,region.access,region.owner,region.bytes.size(),
        region.page_bytes,region.committed.size()});
  validate_arena_ownership_fields(saved,shape,[&](auto address){return saved_word(bank,address);});
}
void validate_arena_ownership(const SourcePhysicsGameArenaNative::OwnershipCheckpoint &saved,
                              const SourceRuntimeMemory &bank) {
  // The enclosing operation/shared-memory gates still own this complete live
  // bank and its retired worker. Validate the same metadata and checked reads
  // without manufacturing and discarding another full byte checkpoint.
  ArenaMemoryShape shape;
  bank.visit_region_metadata([&](const auto &region){arena_region(shape,saved.worker_stack,region);});
  validate_arena_ownership_fields(saved,shape,[&](auto address){return word(bank,address);});
}
}
struct SourcePhysicsGameArenaNative::Impl {
  struct SharedMemory final : SourcePhysicsContactMemory, NativeTu15RetainedCounterStorage {
    SourceRuntimeMemory &bank;
    mutable std::recursive_mutex mutex;
    explicit SharedMemory(SourceRuntimeMemory &m):bank(m){}
    void read(std::uint32_t p, std::span<std::byte> b) const override {
      std::lock_guard lock(mutex); bank.read(p,b);
    }
    void write(std::uint32_t p, std::span<const std::byte> b) override {
      std::lock_guard lock(mutex); bank.write(p,b);
    }
    NativeTu15RetainedCounterUpdate adjust_counter(std::uint32_t p, unsigned width, std::uint32_t delta) override {
      std::lock_guard lock(mutex); return bank.adjust_counter(p,width,delta);
    }
    NativeTu15RetainedCounterUpdate exchange_word(
        std::uint32_t p, std::uint32_t replacement, std::optional<std::uint32_t> expected) override {
      std::lock_guard lock(mutex);
      return bank.exchange_word(p,replacement,expected);
    }
  } shared;
  const std::thread::id parent_executor=std::this_thread::get_id();
  SourcePhysicsGameArenaConfiguration config;
  SourcePhysicsWorldRuntimeServices lower;
  SourcePhysicsContactRecordObserver observe;
  SourceRuntimeHostPhysicalMemory physical;
  SourceRuntimeHostStorage scratch;
  NativeSynchronization synchronization{{0xf3000001u,0xf3000100ull}};
  NativeSynchronizationServices sync = synchronization.services();
  mutable std::recursive_mutex operation_gate;
  std::size_t active_calls{};
  bool staging{};
  struct RestoreBarrier {
    Impl &owner;
    explicit RestoreBarrier(Impl &owner):owner(owner) {
      require(!owner.active_calls && !owner.staging,"Arena already has an active call or staged restore");
      owner.staging=true;
    }
    ~RestoreBarrier(){owner.staging=false;}
  };
  // Lower source callbacks can reenter protect_pages during run(). Retain a
  // recursive call gate and an explicit depth; reentrant checkpoints must
  // still reject instead of mistaking same-thread lock ownership for a barrier.
  struct ActiveCall {
    Impl &owner;
    explicit ActiveCall(Impl &owner):owner(owner) {
      std::lock_guard gate(owner.operation_gate);
      require(!owner.staging,"Arena resources have a staged restore");++owner.active_calls;
    }
    ~ActiveCall(){std::lock_guard gate(owner.operation_gate);--owner.active_calls;}
  };
  struct NativeFile {
    int fd;
    std::string name;
    NativeFile(int fd,std::string name) noexcept:fd(fd),name(std::move(name)) {}
    NativeFile(NativeFile &&other) noexcept:fd(std::exchange(other.fd,-1)),name(std::move(other.name)) {}
    ~NativeFile() {
#if defined(_WIN32)
      if(fd>=0)::_close(fd);
#elif defined(__linux__) || defined(__APPLE__)
      if(fd>=0)::close(fd);
#endif
    }
  };
  std::map<std::uint32_t,NativeFile> files;
  native_crt_file_services::CrtFiles crt_files;
  std::uint32_t next_file = first_file, worker = 0,worker_semaphore=0;
  std::uint32_t worker_stack = 0;
  std::uint32_t checkpoint_node = 0;
  std::optional<SourcePhysicsWorldRuntimeAbi> checkpoint_worker_frame;
  std::atomic<bool> stopped = false;
  std::atomic<bool> worker_joined=false;
  std::atomic<bool> stopped_at_idle=false;
  native_startup_resources::Worker native_worker;
  // Declared last: stop/join actual workers before captured resources retire.
  NativeThreads threads{{0xf5000001u,0xf5000100ull}};
  NativeThreadServices workers = threads.services();

  Impl(SourceRuntimeMemory &m, SourcePhysicsGameArenaConfiguration c,
       SourcePhysicsWorldRuntimeServices s, SourcePhysicsContactRecordObserver o)
      :shared(m),config(std::move(c)),lower(std::move(s)),observe(std::move(o)),
       physical(m),scratch(m,config.worker_stack_address) {
    require(!config.savegame_directory.empty() && config.worker_stack_address,
            "Native startup needs explicit file and private-stack owners");
#if !defined(__linux__) && !defined(__APPLE__) && !defined(_WIN32)
    throw std::runtime_error("Native arena startup platform is unavailable");
#endif
  }
  ~Impl() {
    try { stop(); } catch (...) {}
    if (worker_stack) {
      try { shared.bank.release(worker_stack); } catch (...) {}
    }
  }
  void check_worker(bool teardown = false) {
    if (stopped && !teardown)
      throw std::runtime_error("Native source startup owner has stopped");
    if (!worker) return;
    const auto state = workers.outcome(worker);
    if (state.state == NativeThreadState::Failed) {
      if (state.failure) std::rethrow_exception(state.failure);
      throw std::runtime_error("Native source startup worker failed");
    }
    if (state.state == NativeThreadState::Returned)
      throw std::runtime_error("Original immortal source worker returned");
  }
  void stop() {
    stopped = true;
    if (!worker) return;
    if (auto e=workers.request_stop(worker)) throw std::system_error(e);
    if (auto e=workers.join(worker)) throw std::system_error(e);
    check_worker(true);
    worker_joined=true;
  }
  void require_retired_worker() const {
    require(stopped,"Arena continuation requires stopped execution");
    require(worker && worker_joined && stopped_at_idle && workers.outcome(worker).state==NativeThreadState::Stopped,
            "Arena continuation requires joined source-idle worker");
  }
  struct RequiredOwner {
    Impl *const owner;
    const std::stop_token stop;
    void operator()(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsWorldRuntimeAbi &abi,const SourcePhysicsContactRecordObserver &o)const {
      owner->required_entry(m,call,abi,o,stop);
    }
    static bool matches(const SourcePhysicsWorldRuntimeServices::RequiredOwner &callback,
                        const void *expected)noexcept {
      const auto *actual=callback.target<RequiredOwner>();
      return actual && actual->owner==expected && actual->owner &&
          actual->owner->preserves_parent_instruction_policy();
    }
    static bool matches_publication(const SourcePhysicsWorldRuntimeServices &services,
                                    const void *expected)noexcept {
      const auto *actual=services.required_owner.target<RequiredOwner>();
      return actual && actual->owner==expected && actual->owner &&
          !services.instruction && !actual->owner->lower.instruction &&
          native_required_owner_policy_detail::preserves_instruction_policy(services);
    }
    static bool matches_world_publication(const SourcePhysicsWorldRuntimeServices&services,
        const void*expected,const SourcePhysicsGameArenaNative&arena)noexcept {
      const auto*actual=services.required_owner.target<RequiredOwner>();
      if(!actual||actual->owner!=expected||!actual->owner)return false;
      const auto&owner=*actual->owner;
      return owner.parent_executor==std::this_thread::get_id()&&!owner.observe&&
          !owner.config.schedule.before_worker_wait&&!owner.config.schedule.before_main_yield&&
          native_arena_world_publication_detail::Construction::qualified(arena,owner.shared.bank,owner.lower)&&
          native_arena_world_publication_detail::same_instruction(services,owner.lower)&&
          native_required_owner_policy_detail::preserves_instruction_policy(services);
    }
  };
  bool preserves_parent_instruction_policy()const noexcept {
    return parent_executor==std::this_thread::get_id() &&
        native_arena_schedule_detail::preserves_parent_policy(config.schedule) &&
        native_required_owner_policy_detail::preserves_instruction_policy(lower);
  }
  void required_entry(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,
                      SourcePhysicsWorldRuntimeAbi &abi,const SourcePhysicsContactRecordObserver &o,
                      std::stop_token stop) {
      require(&m==&shared,"Native arena startup shared bank owner differs");
      bool authenticated=false;
      for(const auto &frame:physics_game_arena_frames::frames)
        if(frame.site==call.instruction && frame.target==call.target && !call.tail &&
            word(shared,abi.gp[4])==frame.return_address)authenticated=true;
      require(authenticated,"Original TU1.5 arena resource call frame differs");
      if(call.target==0x21b920u) {
        std::lock_guard lock(shared.mutex);
        source_run_physics_physical_storage_with_native_pages(shared.bank,0x217020,abi,
            config.floating_point,lower,physical,o);return;
      }
      if (platform(call,abi,stop)) return;
      if (!lower.required_owner) {
        std::ostringstream message;
        message << "Required original startup platform/resource owner unavailable at "
                << std::hex << call.instruction << " -> " << call.target;
        throw std::runtime_error(message.str());
      }
      lower.required_owner(m,call,abi,o);
  }
  SourcePhysicsWorldRuntimeServices services(std::stop_token stop = {}) {
    auto joined = lower;
    joined.required_owner=RequiredOwner{this,stop};
    joined.required_owner_policy={&joined.required_owner.target_type(),parent_executor,this,&RequiredOwner::matches};
    return joined;
  }

  bool platform(const SourcePhysicsContactRuntimeCall &call,
                SourcePhysicsWorldRuntimeAbi &abi,std::stop_token stop) {
    const auto sp=abi.gp[4];
    const auto arg=[&](unsigned i){return word(shared,sp+4+i*4);};
    const auto finish=[&](unsigned bytes,std::optional<std::uint32_t> result={}) {
      (void)word(shared,sp); // Require actual readable return backing.
      if(result) abi.gp[0]=*result;
      abi.gp[4]=sp+4+bytes;
    };
    if (call.tail) return false;
    switch(call.target) {
    case 0x2e02ea: {
      require(arg(0)==0 && arg(1)==0 && arg(2)==0,"Original async mutex request differs");
      const auto result=sync.create_mutex(false);
      if(result.error)throw std::system_error(result.error);
      finish(12,result.handle);return true;
    }
    case 0x2e0269: {
      require(arg(0)==0 && arg(1)==0 && arg(2)==150 && arg(3)==0,"Original async semaphore request differs");
      const auto result=sync.create_semaphore(0,150);
      if(result.error)throw std::system_error(result.error);
      worker_semaphore=result.handle;finish(16,result.handle);return true;
    }
    case 0x2dc0b6: {
      require(!worker && arg(0)==0 && arg(1)==0x4000 && arg(2)==0x1235f0 &&
              arg(3)==0 && arg(4)==0 && arg(5)==0,"Original async thread request differs");
      {
        std::lock_guard lock(shared.mutex);
        worker_stack=scratch.allocate({0,0,0x10000,0x101000,4},worker_stack_owner).base;
      }
      std::promise<native_startup_resources::Worker> id;
      auto ready=id.get_future();
      const auto result=workers.create([this,&id](std::stop_token stopped) {
        try {id.set_value(native_startup_resources::current_worker());}
        catch(...) {id.set_exception(std::current_exception());throw;}
        SourcePhysicsWorldRuntimeAbi state{};
        state.eflags=2;
        // Original122350 is CALL122360 followed by an unreachable INT3.
        // This explicit native thread ABI supplies private scratch only.
        state.gp[4]=worker_stack+0xf000;
        put(shared,state.gp[4],0x60200000u);
        source_run_physics_game_arena_runtime(shared,0x122350,state,
            SourcePhysicsContactImage::TitleUpdate15,config.floating_point,services(stopped),observe);
        throw std::runtime_error("Original startup thread reached INT3 after worker return");
      });
      if(result.error)throw std::system_error(result.error);
      worker=result.handle;
      native_worker=ready.get();
      finish(24,worker);return true;
    }
    case 0x2dbea6: {
      require(arg(0)==worker && arg(1)==1 && native_worker,
              "Original async priority request differs");
#if defined(__linux__) || defined(__APPLE__) || defined(_WIN32)
      // Named native priority policy with the real host success/failure BOOL;
      // the original12226A caller consumes no BOOL or last-error value.
      const auto result=native_startup_resources::raise_worker_priority(native_worker);
      finish(8,std::uint32_t(result));return true;
#else
      throw std::runtime_error("Native worker priority operation unavailable");
#endif
    }
    case 0x2e0478: {
      const auto h=arg(0),ms=arg(1);
      require(ms==0xffffffffu,"Original async wait request differs");
      const bool idle=call.instruction==0x12236au && h==worker_semaphore;
      try {
        if(stop.stop_possible() && config.schedule.before_worker_wait)
          config.schedule.before_worker_wait(h,stop);
        // A completed source job must retire its queue/free-list ownership
        // and release its mutexes before cancellation. Only the original
        // worker's idle semaphore wait is a native shutdown boundary.
        acquire_native_synchronization(sync,h,ms,idle?stop:std::stop_token{},5);
      } catch(const NativeWorkerStopped &) {
        if(stop.stop_possible())stopped_at_idle=idle;
        throw;
      }
      finish(8,0);return true;
    }
    case 0x2e0342:
      if(auto error=sync.release_mutex(arg(0)))throw std::system_error(error);
      finish(4,1);return true;
    case 0x2e02c4: {
      require(arg(1)==1,"Original async semaphore count differs");
      const auto result=sync.release_semaphore(arg(0),1);
      if(result.error)throw std::system_error(result.error);
      require(result.previous_count.has_value(),"Native semaphore release has no real outcome");
      if(arg(2))put(shared,arg(2),std::uint32_t(*result.previous_count));
      finish(12,1);return true;
    }
    case 0x2dbf74:
      if(config.schedule.before_main_yield)config.schedule.before_main_yield();
      std::this_thread::yield();check_worker();finish(0);return true;
    case 0x32ba80: {
      const auto destination=arg(0),capacity=arg(1),arguments=arg(3);
      const auto pattern=string(shared,arg(2));
      require(pattern=="n:\\savegame%d.bin" || pattern=="cluster %s" ||
              pattern=="%s cluster" || pattern=="%s reference",
              "Reached startup CRT format owner unavailable");
      require(capacity && capacity<=4096,"Reached startup CRT extent owner unavailable");
      std::vector<char> output(capacity);
      int n;
      if(pattern.find("%s")!=std::string::npos) {
        const auto value=string(shared,word(shared,arguments));
        n=std::snprintf(output.data(),output.size(),pattern.c_str(),value.c_str());
      } else n=std::snprintf(output.data(),output.size(),pattern.c_str(),
                            std::bit_cast<std::int32_t>(word(shared,arguments)));
      require(n>=0 && std::uint32_t(n)<capacity,"Reached truncating startup CRT owner unavailable");
      shared.write(destination,std::as_bytes(std::span(output).first(std::size_t(n)+1)));
      finish(0,std::uint32_t(n));return true; // cdecl caller owns its four args.
    }
    case 0x2dc640: {
      std::lock_guard lock(shared.mutex);
      require(arg(1)==0xc0000000u && !arg(2) && !arg(3) && arg(4)==4 && !arg(5) && !arg(6),
              "Reached startup CreateFile argument owner unavailable");
      const auto name=string(shared,arg(0));
      require(name=="n:\\savegame0.bin" || name=="n:\\savegame1.bin",
              "Reached source file namespace owner unavailable");
#if defined(_WIN32)
      const auto path=config.savegame_directory/name.substr(3);
      const auto handle=::CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,
          FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
      if(handle==INVALID_HANDLE_VALUE){finish(28,0xffffffffu);return true;}
      const auto fd=::_open_osfhandle(reinterpret_cast<intptr_t>(handle),_O_RDWR|_O_BINARY|_O_NOINHERIT);
      if(fd<0){::CloseHandle(handle);finish(28,0xffffffffu);return true;}
      const auto alias=next_file;NativeFile opened(fd,name.substr(3));
      files.emplace(alias,std::move(opened));++next_file;finish(28,alias);return true;
#elif defined(__linux__) || defined(__APPLE__)
      const auto path=config.savegame_directory/name.substr(3);
      auto retained_name=name.substr(3);
      const auto fd=::open(path.c_str(),O_RDWR|O_CREAT|O_CLOEXEC,0600);
      if(fd<0){finish(28,0xffffffffu);return true;}
      const auto alias=next_file;NativeFile opened(fd,std::move(retained_name));
      files.emplace(alias,std::move(opened));++next_file;
      finish(28,alias);return true;
#else
      throw std::runtime_error("Native source file opening unavailable");
#endif
    }
    case 0x2dc378: {
      std::lock_guard lock(shared.mutex);
      const auto found=files.find(arg(0));
      require(found!=files.end() && arg(2) && word(shared,arg(2))==0 && arg(3)==0,
              "Reached startup seek owner unavailable");
#if defined(_WIN32)
      const auto offset=::_lseeki64(found->second.fd,arg(1),SEEK_SET);
      require(offset<=UINT32_MAX,"Native source file position exceeds reached ABI");
      finish(16,offset<0?0xffffffffu:std::uint32_t(offset));return true;
#elif defined(__linux__) || defined(__APPLE__)
      const auto offset=::lseek(found->second.fd,arg(1),SEEK_SET);
      require(offset<=UINT32_MAX,"Native source file position exceeds reached ABI");
      finish(16,offset<0?0xffffffffu:std::uint32_t(offset));return true;
#else
      throw std::runtime_error("Native source file seek unavailable");
#endif
    }
    case 0x2dc2f4: {
      std::lock_guard lock(shared.mutex);
      const auto found=files.find(arg(0));require(found!=files.end(),"Reached startup file extent owner unavailable");
#if defined(_WIN32)
      const auto position=::_lseeki64(found->second.fd,0,SEEK_CUR);
      finish(4,std::uint32_t(position>=0 && ::_chsize_s(found->second.fd,position)==0));return true;
#elif defined(__linux__) || defined(__APPLE__)
      const auto position=::lseek(found->second.fd,0,SEEK_CUR);
      const auto ok=position>=0 && ::ftruncate(found->second.fd,position)==0;
      finish(4,std::uint32_t(ok));return true;
#else
      throw std::runtime_error("Native source file extent operation unavailable");
#endif
    }
    default:return false;
    }
  }

  template<class Action> decltype(auto) checkpoint_operation(Action action) {
    require(parent_executor == std::this_thread::get_id(), "Native checkpoint queue requires its arena thread");
    std::lock_guard operation(operation_gate);
    require(!active_calls, "Native checkpoint queue cannot enter another arena operation");
    ActiveCall active(*this);
    std::lock_guard lock(shared.mutex);
    require_retired_worker();
    return action();
  }

  auto checkpoint_file(std::uint32_t handle) {
    constexpr std::uint32_t slot_files = 0x50ebd0u;
    const auto found = files.find(handle);
    require(found != files.end() &&
            ((found->second.name == "savegame0.bin" && handle == word(shared, slot_files)) ||
             (found->second.name == "savegame1.bin" && handle == word(shared, slot_files + 4u))),
            "Native checkpoint write file is absent from its arena slot");
    return found;
  }

  void checkpoint_write_step(SourcePhysicsWorldRuntimeAbi &abi, CheckpointWriteStep step,
      const SourcePhysicsContactRecordObserver &record) {
    constexpr std::uint32_t current_job = 0x51db10u, write_callback = 0x1aabc0u, dispatcher_return = 0x12363cu;
    constexpr std::uint32_t count_output = 0x50ebc4u;
    constexpr std::uint32_t max_chunk = 0x40000u;
    constexpr unsigned eax = 0, esp = 4, esi = 6;

    require(step, "Native checkpoint write requires its worker owner");

    const auto read = [&](std::uint32_t address) { return word(shared, address); };
    const auto caller_sp = abi.gp[esp], node = abi.gp[esi];
    require(checkpoint_record(node) && read(current_job) == node,
            "Native checkpoint write lacks the current queue record");
    const auto job = read(node + 4u), request = node + 8u;
    require(job != UINT32_MAX && (job & 255u) == (node - checkpoint_slots) / checkpoint_record_size &&
            read(node + 0x34u) == write_callback &&
            caller_sp >= 40u && caller_sp <= UINT32_MAX - 8u && read(caller_sp) == dispatcher_return &&
            read(caller_sp + 4u) == request,
            "Native checkpoint write lost its dispatcher frame");
    // 21BC00 queues the arena's persistent slots with a zero close flag.
    require(read(request + 0x10u) == count_output && read(request + 0x18u) == 0,
            "Native checkpoint write requires its persistent save request");
    const auto handle = read(request);
    const auto found = checkpoint_file(handle);
#if defined(_WIN32)
    require(::GetFileType(reinterpret_cast<HANDLE>(::_get_osfhandle(found->second.fd))) == FILE_TYPE_DISK,
            "Native checkpoint write requires a regular save file");
#elif defined(__linux__) || defined(__APPLE__)
    struct stat status{};
    if (::fstat(found->second.fd, &status))
      throw std::system_error(errno, std::generic_category(), "Inspect native checkpoint file");
    require(S_ISREG(status.st_mode), "Native checkpoint write requires a regular save file");
#endif

    const auto total = read(request + 8u), progress = read(request + 0x14u), position = read(request + 0x0cu);
    require(progress <= total && position != UINT32_MAX && read(0x47b14cu) == max_chunk,
            "Native checkpoint write violates its original chunk extent");
    const auto length = std::min(total - progress, max_chunk);
    const auto data_address = std::uint64_t(read(request + 4u)) + progress;
    require(data_address <= UINT32_MAX && std::uint64_t(position) + length <= UINT32_MAX,
            "Native checkpoint write extent escapes the source ABI");
    if (length) (void)shared.bank.view(std::uint32_t(data_address), length);
    shared.bank.validate_mutable_view(caller_sp - 40u, 48u);
    shared.bank.validate_mutable_view(request + 0x0cu, 0x0cu);
    shared.bank.validate_mutable_view(count_output, 4u);

    enum class FilePhase { seek, write, finished };
    auto phase = FilePhase::seek;
    SourcePhysicsWorldRuntimeServices io;
    io.required_owner = [&](auto &memory, const auto &call, auto &at, const auto &notify) {
      const auto sp = at.gp[esp];
      require(&memory == &shared && !call.tail && at.gp[esi] == request &&
              (sp == caller_sp - 36u || sp == caller_sp - 40u) && read(sp + 4u) == handle,
              "Native checkpoint file call lost its worker frame");
      if (call.instruction == 0x1aabe3u && call.target == 0x2dc378u) {
        const auto high = caller_sp + 4u;
        require(phase == FilePhase::seek && sp == caller_sp - 36u && read(sp) == 0x1aabe8u &&
                read(sp + 8u) == position && read(sp + 12u) == high && !read(high) && !read(sp + 16u),
                "Native checkpoint seek differs from its absolute source frame");
        if (!platform(call, at, {}))
          throw std::logic_error("Native checkpoint seek owner is unavailable");
        const bool sought = at.gp[eax] != UINT32_MAX;
        phase = sought ? FilePhase::write : FilePhase::finished;
        physics_step_detail::w(shared, notify, sought ? 0x2dc448u : 0x2dc469u, high, 4u,
            sought ? 0u : UINT32_MAX);
        return;
      }
      if (call.instruction == 0x1aac10u && call.target == 0x2dc21eu) {
        const auto transferred = caller_sp - 4u;
        require(phase == FilePhase::write && sp == caller_sp - 40u && read(sp) == 0x1aac15u &&
                read(sp + 8u) == data_address && read(sp + 12u) == length && read(sp + 16u) == transferred &&
                !read(sp + 20u), "Native checkpoint write differs from its synchronous source frame");
        physics_step_detail::w(shared, notify, 0x2dc230u, transferred, 4u, 0u);
        const auto bytes = length ? shared.bank.view(std::uint32_t(data_address), length) : std::span<const std::byte>{};
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
        const std::byte empty{};
        const auto *data = length ? bytes.data() : &empty;
        std::int64_t written;
        do {
#if defined(_WIN32)
          written = ::_write(found->second.fd, data, length);
#else
          written = ::write(found->second.fd, data, length);
#endif
        } while (written < 0 && errno == EINTR);
        phase = FilePhase::finished;
        if (written >= 0) {
          require(std::uint64_t(written) <= length, "Native checkpoint write exceeded its requested extent");
          physics_step_detail::w(shared, notify, 0x2dc2ccu, transferred, 4u, std::uint32_t(written));
        }
        // The worker consumes the retained count, including the zero from
        // the failed synchronous WriteFile branch. Host errno stays local.
        at.gp[eax] = std::uint32_t(written >= 0);
        at.gp[esp] = sp + 24u;
#else
        throw std::runtime_error("Native checkpoint file writing unavailable");
#endif
        return;
      }
      throw std::runtime_error("Native checkpoint file call escaped its persistent-slot services");
    };

    step(shared, abi, config.floating_point, io, record, NativeCheckpointWriteProgressPhaseTu15::begin);
    require(phase == FilePhase::finished && abi.gp[esp] == caller_sp + 8u && abi.gp[eax] <= 1u,
            "Native checkpoint worker returned an invalid source frame");
  }

  using QueueState = physics_world_runtime_detail::WorldState;
  static constexpr std::uint32_t queue_free = 0x4ef1b8u, queue_pending = 0x4ef1bcu;
  static constexpr std::uint32_t checkpoint_completion = 0x50ebc0u, checkpoint_count = 0x50ebc4u;

  struct CheckpointQueueServices {
    Impl &arena;
    std::uint32_t free_mutex, pending_mutex;
    std::uint32_t acquired_mutex = 0;
    bool consumed_permit = false;
    bool submitted_permit = false;

    ~CheckpointQueueServices() {
      if (acquired_mutex && arena.sync.release_mutex(acquired_mutex)) std::terminate();
      if (consumed_permit && arena.sync.release_semaphore(arena.worker_semaphore, 1).error) std::terminate();
    }

    void operator()(QueueState &state, std::uint32_t target, std::uint32_t site) {
      auto &g = state.gp;
      const auto sp = g[4];
      const auto read = [&](std::uint32_t address) { return word(arena.shared, address); };
      const auto continuation = site == 0x123639u ? 0x12363cu : site + 5u;
      require(read(sp) == continuation, "Checkpoint queue service lost its original return word");
      if (site == 0x123639u && target == 0x1aabc0u) {
        auto abi = state.save();
        arena.checkpoint_write_step(abi, native_campaign_checkpoint_write_progress_tu15, state.observe);
        state.load(abi);
        return;
      }
      if (site == 0x123392u && target == 0x1232c0u) {
        require(!read(queue_pending) && native_raw_x87_detail::supported(state),
                "Checkpoint request insertion requires its empty native queue");
        // Reuse the original ordered insertion implementation. This lane
        // has a single request, so the comparator must never be called.
        auto compare = [](QueueState &) { throw std::logic_error("Checkpoint queue unexpectedly compared two jobs"); };
        native_async_queue_abi_detail::Noop before;
        native_raw_x87_detail::Scope scope(state);
        native_async_queue_abi_detail::Insertion insert(state, target, compare, before, scope);
        NativeAsyncInsertion request;
        native_async_insert(insert, request);
        return;
      }

      const auto handle = read(sp + 4u);
      if (target == 0x2e0478u) {
        const bool permit = site == 0x12360au;
        const bool free_access = site == 0x12327bu || site == 0x12365du;
        const bool pending_access = site == 0x12338cu || site == 0x123618u || site == 0x1233f8u;
        require((permit || free_access || pending_access) && read(sp + 8u) == UINT32_MAX && !acquired_mutex &&
                handle == (permit ? arena.worker_semaphore : free_access ? free_mutex : pending_mutex),
                "Checkpoint queue wait differs from its original handle or frame");
        // The bound lane has no competing thread. A missing permit or busy
        // mutex is an ownership violation instead of an indefinite host wait.
        const auto result = arena.sync.wait(handle, 0u);
        require(result.state == NativeSynchronizationWaitState::Acquired && !result.error,
                "Checkpoint queue lost its native semaphore permit or mutex");
        if (permit) consumed_permit = true;
        else acquired_mutex = handle;
        g[0] = 0u;
        g[4] += 12u;
        return;
      }
      if (target == 0x2e0342u) {
        const bool free_access = site == 0x1232a2u || site == 0x123677u;
        const bool pending_access = site == 0x1233c9u || site == 0x12362au || site == 0x12341cu || site == 0x123442u;
        require((free_access || pending_access) && handle == acquired_mutex &&
                handle == (free_access ? free_mutex : pending_mutex), "Checkpoint queue mutex release differs");
        if (const auto error = arena.sync.release_mutex(handle)) throw std::system_error(error);
        acquired_mutex = 0;
        g[0] = 1u;
        g[4] += 8u;
        return;
      }
      const auto previous = read(sp + 12u);
      require(target == 0x2e02c4u && (site == 0x1233e4u || site == 0x123694u) &&
              handle == arena.worker_semaphore && read(sp + 8u) == 1u && previous == sp + 0x14u &&
              consumed_permit == (site == 0x123694u), "Checkpoint queue signal differs from its original frame");
      const auto result = arena.sync.release_semaphore(handle, 1);
      if (result.error) throw std::system_error(result.error);
      require(result.previous_count && *result.previous_count == 0, "Checkpoint queue already held a worker permit");
      submitted_permit = site == 0x1233e4u;
      consumed_permit = false;
      put(arena.shared, previous, std::uint32_t(*result.previous_count));
      g[0] = 1u;
      g[4] += 16u;
    }
  };

  CheckpointQueueServices checkpoint_queue_services(bool pending) {
    require(word(shared, 0x4ecc24u) == worker && word(shared, 0x4ecc30u) == worker_semaphore,
            "Checkpoint queue is borrowed by another arena worker owner");
    const auto free_mutex = word(shared, 0x4ecc28u), pending_mutex = word(shared, 0x4ecc2cu);
    const auto topology = synchronization.checkpoint();
    const auto owned = [&](std::uint32_t handle, NativeSynchronization::ObjectKind kind, int count) {
      const auto entry = std::ranges::find(topology.objects, handle, &NativeSynchronization::ObjectCheckpoint::handle);
      return entry != topology.objects.end() && entry->kind == kind && entry->count == count;
    };
    using Kind = NativeSynchronization::ObjectKind;
    require(free_mutex != pending_mutex && topology.objects.size() == 3u && owned(free_mutex, Kind::Mutex, 0) &&
            owned(pending_mutex, Kind::Mutex, 0) && owned(worker_semaphore, Kind::Semaphore, int(pending)),
            "Checkpoint queue synchronization ownership differs");
    return CheckpointQueueServices{*this, free_mutex, pending_mutex};
  }

  void submit_checkpoint_request(SourcePhysicsWorldRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &record) {
    const auto sp = abi.gp[4];
    const auto read = [&](std::uint32_t address) { return word(shared, address); };
    const auto node = read(queue_free);
    require(!checkpoint_node && !read(queue_pending) && checkpoint_record(node) && read(node + 4u) == UINT32_MAX,
            "Checkpoint queue cannot submit before the previous request retires");
    auto platform_service = checkpoint_queue_services(false);
    require(sp >= 0x5cu && sp <= UINT32_MAX - 32u && read(sp) == 0x21bca0u &&
            abi.gp[0] == checkpoint_count && abi.gp[3] == checkpoint_completion && !(abi.eflags & 0x400u) &&
            read(sp + 16u) == 0 && read(sp + 20u) == 0 && read(sp + 24u) == 8u &&
            (read(sp + 28u) == 2u || read(sp + 28u) == 3u),
            "Checkpoint queue submission differs from 21BC9B's owned save request");
    static_cast<void>(checkpoint_file(read(sp + 4u)));
    const auto length = read(sp + 12u);
    if (length) (void)shared.bank.view(read(sp + 8u), length);
    // The request has no file side effects until the first pass. Retain the
    // complete producer mutation footprint so a rejected observation or
    // platform service cannot leave a half-published queue record.
    const auto preserve = [&](std::uint32_t address, std::size_t bytes) {
      auto destination = shared.bank.mutable_view(address, bytes);
      return std::pair{destination, std::vector<std::byte>(destination.begin(), destination.end())};
    };
    const std::array retained{preserve(sp - 0x5cu, 0x7cu), preserve(node, checkpoint_record_size),
        preserve(checkpoint_completion, 8u), preserve(queue_free, 12u), preserve(0x4ecc34u, 4u)};
    const auto initial_abi = abi;
    SourcePhysicsWorldRuntimeServices queue;
    queue.required_owner = [&](auto &memory, const auto &call, auto &at, const auto &notify) {
      require(&memory == &shared && !call.tail, "Checkpoint producer lost its arena memory owner");
      QueueState state{shared, notify, queue, SourcePhysicsContactImage::TitleUpdate15};
      state.load(at);
      auto dispatch = [&](QueueState &child, auto target, auto site) { platform_service(child, target, site); };
      native_campaign_cache_request_queue_tu15::ReadRequestQueue records(state, dispatch);
      if (call.instruction == 0x1aacd1u && call.target == 0x123270u && read(at.gp[4]) == 0x1aacd6u)
        records.acquire_record();
      else if (call.instruction == 0x1aacfbu && call.target == 0x123380u && read(at.gp[4]) == 0x1aad00u)
        records.publish_record();
      else throw std::runtime_error("Checkpoint producer escaped its native queue calls");
      at = state.save();
    };
    try {
      native_campaign_checkpoint_write_request_tu15(shared, abi, config.floating_point, queue, record);
      require(platform_service.submitted_permit && abi.gp[4] == sp + 32u && read(queue_pending) == node &&
              read(node + 4u) == abi.gp[0] && read(node + 0x34u) == 0x1aabc0u &&
              read(node + 0x38u) == checkpoint_completion,
              "Checkpoint producer did not publish its source ticket and callback");
    } catch (...) {
      if (platform_service.submitted_permit &&
          sync.wait(worker_semaphore, 0u).state != NativeSynchronizationWaitState::Acquired) std::terminate();
      for (const auto &[destination, before] : retained) std::ranges::copy(before, destination.begin());
      abi = initial_abi;
      throw;
    }
    checkpoint_node = node;
  }

  bool pump_checkpoint_request(const SourcePhysicsContactRecordObserver &record) {
    if (!checkpoint_node) return false;
    const auto node = checkpoint_node;
    require(word(shared, queue_pending) == node && word(shared, node + 4u) != UINT32_MAX &&
            word(shared, node + 0x34u) == 0x1aabc0u && word(shared, node + 0x38u) == checkpoint_completion &&
            word(shared, node + 0x3cu) == 0, "Checkpoint pump lost its live write request");
    auto platform_service = checkpoint_queue_services(true);
    const bool first = !checkpoint_worker_frame;
    SourcePhysicsWorldRuntimeAbi abi = checkpoint_worker_frame.value_or(SourcePhysicsWorldRuntimeAbi{});
    const auto idle_sp = worker_stack + 0xd000u;
    if (first) {
      abi.gp[4] = idle_sp;
      abi.eflags = 2u;
      abi.floating_point = config.floating_point;
    }
    const SourcePhysicsWorldRuntimeServices quiet;
    physics_step_detail::FpScope controls(abi.floating_point.value_or(config.floating_point));
    std::exception_ptr observer_error;
    SourcePhysicsContactRecordObserver observe;
    if (record) observe = [&](const SourcePhysicsContactRecordStore &event) {
      if (!observer_error) try { record(event); } catch (...) { observer_error = std::current_exception(); }
    };
    QueueState state{shared, observe, quiet, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    auto dispatch = [&](QueueState &child, auto target, auto site) { platform_service(child, target, site); };
    const auto join = native_campaign_cache_read_progress_tu15::ReadWorkerPass(state, dispatch).run(first);
    require(state.gp[4] == idle_sp - 8u, "Checkpoint worker did not retain its original pass frame");
    if (join == 0x123699u) {
      require(word(shared, queue_pending) == node && !platform_service.consumed_permit,
              "Checkpoint worker did not signal its genuine retry");
      checkpoint_worker_frame = state.save();
    } else {
      require(join == 0x12367cu && !word(shared, queue_pending) && word(shared, queue_free) == node &&
              word(shared, node + 4u) == UINT32_MAX, "Checkpoint worker did not recycle its genuine request");
      platform_service.consumed_permit = false;
      checkpoint_worker_frame.reset();
      checkpoint_node = 0;
    }
    // I/O may already be visible to the host. Report observation failure
    // only after the source pass has left a retry or terminal queue state.
    if (observer_error) std::rethrow_exception(observer_error);
    return true;
  }
};
SourcePhysicsGameArenaNative::SourcePhysicsGameArenaNative(SourceRuntimeMemory &m,
    SourcePhysicsGameArenaConfiguration c,const SourcePhysicsWorldRuntimeServices &s,
    const SourcePhysicsContactRecordObserver &o)
    :impl_(std::make_unique<Impl>(m,std::move(c),s,o)){}
SourcePhysicsGameArenaNative::~SourcePhysicsGameArenaNative()=default;
SourcePhysicsContactMemory &SourcePhysicsGameArenaNative::memory(){return impl_->shared;}
void SourcePhysicsGameArenaNative::run(std::uint32_t entry,SourcePhysicsWorldRuntimeAbi &abi){
  Impl::ActiveCall operation(*impl_);
  if(entry==0x2d79aau || entry==0x2d7a1au) {
    // Physical pages outlive the joined startup worker, like protect_pages.
    std::lock_guard lock(impl_->shared.mutex);
    source_run_physics_physical_storage_with_native_pages(impl_->shared.bank,entry,abi,
        impl_->config.floating_point,impl_->lower,impl_->physical,impl_->observe);
    return;
  }
  impl_->check_worker();
  if(entry==0x12cb70u) {
    std::lock_guard lock(impl_->shared.mutex);
    source_run_physics_physical_storage_with_native_pages(impl_->shared.bank,entry,abi,
        impl_->config.floating_point,impl_->lower,impl_->physical,impl_->observe);
    return;
  }
  const auto joined=impl_->services();
  native_arena_world_publication_detail::Borrow published_world{*this,impl_->shared,joined,impl_.get(),&Impl::RequiredOwner::matches_world_publication};
  native_arena_publication_detail::Borrow published{impl_->shared,joined,impl_.get(),&Impl::RequiredOwner::matches_publication};
  source_run_physics_game_arena_runtime(impl_->shared,entry,abi,SourcePhysicsContactImage::TitleUpdate15,
      impl_->config.floating_point,joined,impl_->observe);
}
void SourcePhysicsGameArenaNative::stop(){
  std::unique_lock operation(impl_->operation_gate);
  require(!impl_->active_calls && !impl_->staging,"Arena cannot stop inside an active source call or restore");
  // Refuse new source execution before joining, but let the real worker finish
  // any local resource callbacks; never hold the call gate while joining it.
  impl_->stopped=true;operation.unlock();impl_->stop();
}
bool SourcePhysicsGameArenaNative::try_crt_file_call(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call,SourcePhysicsWorldRuntimeAbi &abi,
    const SourcePhysicsContactRecordObserver &observe) {
  constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;
  if(!native_crt_file_services::binding(image,call) &&
     !native_crt_file_services::recognizes_status(image,call) &&
     !native_crt_file_services::recognizes_create(image,call)) return false;
  if(&memory!=&impl_->shared.bank && &memory!=&impl_->shared) return false;
  require(impl_->parent_executor==std::this_thread::get_id(),
          "Native CRT arena file call requires its retained executor");
  std::lock_guard operation_gate(impl_->operation_gate);
  Impl::ActiveCall operation(*impl_);
  std::lock_guard lock(impl_->shared.mutex);
  if (native_crt_file_services::try_create_call(impl_->shared.bank,memory,image,call,abi,observe,
        impl_->crt_files,impl_->config.savegame_directory,[&](char slot) {
          const auto name = slot == '0' ? "savegame0.bin" : "savegame1.bin";
          return std::ranges::any_of(impl_->files,[&](const auto &entry) { return entry.second.name == name; });
        })) return true;
  return native_crt_file_services::try_call(impl_->shared.bank,memory,image,call,abi,observe,
      [&](auto alias) -> std::optional<int> {
        if (const auto fd = impl_->crt_files.borrow(alias)) return fd;
        const auto file=impl_->files.find(alias);
        if(file==impl_->files.end()) return std::nullopt;
        return file->second.fd;
      },[&](auto alias) { return impl_->crt_files.retire(alias); });
}
void SourcePhysicsGameArenaNative::run_checkpoint_write_step(SourcePhysicsWorldRuntimeAbi &abi,
    CheckpointWriteStep step, const SourcePhysicsContactRecordObserver &record) {
  impl_->checkpoint_operation([&] { impl_->checkpoint_write_step(abi, step, record); });
}
void SourcePhysicsGameArenaNative::submit_checkpoint_write_request(SourcePhysicsWorldRuntimeAbi &abi,
    const SourcePhysicsContactRecordObserver &record) {
  impl_->checkpoint_operation([&] { impl_->submit_checkpoint_request(abi, record); });
}
bool SourcePhysicsGameArenaNative::pump_checkpoint_write_pass(const SourcePhysicsContactRecordObserver &record) {
  return impl_->checkpoint_operation([&] { return impl_->pump_checkpoint_request(record); });
}
void SourcePhysicsGameArenaNative::protect_pages(std::uint32_t p,std::uint32_t n,std::uint32_t protection){
  Impl::ActiveCall operation(*impl_);
  std::lock_guard lock(impl_->shared.mutex);
  impl_->physical.protect(p,n,protection);
}
SourceRuntimeHostPhysicalMemory::RetainedRange SourcePhysicsGameArenaNative::retain_physical_range(
    std::uint32_t address,std::uint32_t bytes) {
  Impl::ActiveCall operation(*impl_);
  std::lock_guard lock(impl_->shared.mutex);
  return impl_->physical.retain_range(address,bytes);
}
std::uint32_t SourcePhysicsGameArenaNative::allocate_native_pages(SourcePhysicalAllocationRequest request){
  Impl::ActiveCall operation(*impl_);
  std::lock_guard lock(impl_->shared.mutex);
  return impl_->physical.allocate(request);
}
SourcePhysicsGameArenaNative::OwnershipCheckpoint SourcePhysicsGameArenaNative::ownership_checkpoint() const {
  std::unique_lock operation(impl_->operation_gate,std::try_to_lock);
  require(operation.owns_lock() && !impl_->active_calls && !impl_->staging,"Arena checkpoint has active native callers or restore");
  std::lock_guard lock(impl_->shared.mutex);impl_->require_retired_worker();
  require(!impl_->checkpoint_node,"Arena checkpoint has a pending save-file write");
  require(!impl_->crt_files.has_open_files(),"Arena checkpoint requires independently opened CRT files to be closed");
  OwnershipCheckpoint saved{1,impl_->worker,impl_->worker_stack,impl_->worker_semaphore,impl_->next_file,
      impl_->scratch.cursor_checkpoint(),impl_->physical.ownership_checkpoint(),impl_->synchronization.checkpoint(),{}};
  for(const auto &[alias,file]:impl_->files) {
#if defined(_WIN32)
    const auto handle=reinterpret_cast<HANDLE>(::_get_osfhandle(file.fd));
    BY_HANDLE_FILE_INFORMATION before{},after{};
    if(!::GetFileInformationByHandle(handle,&before))throw std::system_error(::GetLastError(),std::system_category(),"Capture arena file extent");
    const auto position=::_lseeki64(file.fd,0,SEEK_CUR);
    const auto size=(std::uint64_t(before.nFileSizeHigh)<<32)|before.nFileSizeLow;
    require(!(before.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) && size<=UINT32_MAX && position>=0 &&
            std::uint64_t(position)<=UINT32_MAX,"Arena file exceeds retained source ABI");
    FileCheckpoint copy{alias,std::uint32_t(position),file.name,SourceRuntimeSnapshotBytes::capture_file(file.fd)};
    if(!::GetFileInformationByHandle(handle,&after))throw std::system_error(::GetLastError(),std::system_category(),"Recheck arena file extent");
    require(copy.bytes.size()==size && before.nFileSizeHigh==after.nFileSizeHigh && before.nFileSizeLow==after.nFileSizeLow &&
        ::CompareFileTime(&before.ftLastWriteTime,&after.ftLastWriteTime)==0 && ::_lseeki64(file.fd,0,SEEK_CUR)==position,
        "Arena file changed during checkpoint");
    saved.files.push_back(std::move(copy));
#elif defined(__linux__) || defined(__APPLE__)
    struct stat before{},after{};
    if(::fstat(file.fd,&before))throw std::system_error(errno,std::generic_category(),"Capture arena file extent");
    const auto position=::lseek(file.fd,0,SEEK_CUR);
    require(S_ISREG(before.st_mode) && before.st_size>=0 && std::uint64_t(before.st_size)<=UINT32_MAX &&
            position>=0 && std::uint64_t(position)<=UINT32_MAX,"Arena file exceeds retained source ABI");
    FileCheckpoint copy{alias,std::uint32_t(position),file.name,SourceRuntimeSnapshotBytes::capture_file(file.fd)};
    if(::fstat(file.fd,&after))throw std::system_error(errno,std::generic_category(),"Recheck arena file extent");
    require(copy.bytes.size()==std::uint64_t(before.st_size) && native_startup_resources::same_file_extent_and_time(before,after) &&
        ::lseek(file.fd,0,SEEK_CUR)==position,
        "Arena file changed during checkpoint");
    saved.files.push_back(std::move(copy));
#else
    throw std::runtime_error("Native arena file checkpoint platform unavailable");
#endif
  }
  validate_arena_ownership(saved,impl_->shared.bank);
  return saved;
}
struct SourcePhysicsGameArenaNative::PreparedOwnership::Impl {
  SourcePhysicsGameArenaNative::Impl *owner;
  std::unique_lock<std::recursive_mutex> operation;
  std::unique_lock<std::recursive_mutex> bank_lock;
  std::optional<SourcePhysicsGameArenaNative::Impl::RestoreBarrier> barrier;
  std::optional<SourceRuntimeHostStorage::PreparedCursor> scratch;
  std::optional<SourceRuntimeHostPhysicalMemory::PreparedOwnership> physical;
  std::optional<NativeSynchronization::PreparedRestore> synchronization;
  std::map<std::uint32_t,SourcePhysicsGameArenaNative::Impl::NativeFile> files;
  std::uint32_t next_file;
  Impl(SourcePhysicsGameArenaNative::Impl &target,const OwnershipCheckpoint &saved,
       const SourceRuntimeMemory::Checkpoint &bank,SourceRuntimeMemory &replacement)
      :owner(&target),operation(target.operation_gate,std::try_to_lock),
       bank_lock(target.shared.mutex,std::defer_lock),next_file(saved.next_file) {
    require(operation.owns_lock() && !target.active_calls && !target.staging,"Arena import has active native callers or restore");
    bank_lock.lock();target.require_retired_worker();
    require(!target.checkpoint_node,"Arena import has a pending save-file write");
    require(!target.crt_files.has_open_files(),"Arena import requires independently opened CRT files to be closed");
    require(saved.worker==target.worker && saved.worker_stack==target.worker_stack &&
            saved.worker_semaphore==target.worker_semaphore,"Arena import cannot rebind a different native worker namespace");
    barrier.emplace(target);
    scratch.emplace(target.scratch.prepare_cursor(saved.scratch));
    physical.emplace(target.physical.prepare_ownership(saved.physical,bank,replacement));
    synchronization.emplace(target.synchronization.prepare_restore(saved.synchronization));
    for(const auto &saved_file:saved.files) {
#if defined(_WIN32)
      std::array<wchar_t,MAX_PATH> temporary{};
      if(!::GetTempFileNameW(target.config.savegame_directory.c_str(),L"h2a",0,temporary.data()))
        throw std::system_error(::GetLastError(),std::system_category(),"Stage private arena file");
      const auto handle=::CreateFileW(temporary.data(),GENERIC_READ|GENERIC_WRITE,
          FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
          FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
      if(handle==INVALID_HANDLE_VALUE){const auto error=::GetLastError();::DeleteFileW(temporary.data());
        throw std::system_error(error,std::system_category(),"Open private arena file");}
      const auto fd=::_open_osfhandle(reinterpret_cast<intptr_t>(handle),_O_RDWR|_O_BINARY|_O_NOINHERIT);
      if(fd<0){::CloseHandle(handle);throw std::system_error(errno,std::generic_category(),"Own private arena file");}
      SourcePhysicsGameArenaNative::Impl::NativeFile file(fd,saved_file.name);
      if(::_chsize_s(fd,saved_file.bytes.size()))throw std::system_error(errno,std::generic_category(),"Stage arena file extent");
      for(std::size_t done=0;done<saved_file.bytes.size();) {
        const auto bytes=std::span(saved_file.bytes).subspan(done,std::min<std::size_t>(1024*1024,saved_file.bytes.size()-done));
        const auto count=::_write(fd,bytes.data(),unsigned(bytes.size()));
        if(count<=0)throw std::system_error(errno?errno:EIO,std::generic_category(),"Stage arena file bytes");
        done+=std::size_t(count);
      }
      if(::_commit(fd) || ::_lseeki64(fd,saved_file.position,SEEK_SET)<0)
        throw std::system_error(errno,std::generic_category(),"Stage arena file position");
      files.emplace(saved_file.alias,std::move(file));
#elif defined(__linux__) || defined(__APPLE__)
      auto name=saved_file.name;
      const auto pattern=(target.config.savegame_directory/".halo2-arena-XXXXXX").string();
      std::vector<char> path(pattern.begin(),pattern.end());path.push_back('\0');
      const auto fd=::mkstemp(path.data());
      if(fd<0)throw std::system_error(errno,std::generic_category(),"Stage private arena file");
      SourcePhysicsGameArenaNative::Impl::NativeFile file(fd,std::move(name));
      if(::unlink(path.data()))throw std::system_error(errno,std::generic_category(),"Unlink private arena staging file");
      if(::fcntl(fd,F_SETFD,FD_CLOEXEC)<0 || ::ftruncate(fd,off_t(saved_file.bytes.size())))
        throw std::system_error(errno,std::generic_category(),"Stage arena file extent/ownership");
      // The new file was extended with actual zero bytes. Preserve zero pages
      // as holes, including when the caller's save directory is on tmpfs;
      // writing them would create an unnecessary second resident file bank.
      std::size_t pending=0;
      for(std::size_t done=0;done<saved_file.bytes.size();) {
        const auto bytes=std::span(saved_file.bytes).subspan(done,
            std::min<std::size_t>(0x1000,saved_file.bytes.size()-done));
        if(std::any_of(bytes.begin(),bytes.end(),[](auto byte){return byte!=std::byte{};})) {
          for(std::size_t written=0;written<bytes.size();) {
            const auto count=::pwrite(fd,bytes.data()+written,bytes.size()-written,off_t(done+written));
            if(count<0 && errno==EINTR)continue;
            if(count<=0)throw std::system_error(count<0?errno:EIO,std::generic_category(),"Stage arena file bytes");
            written+=std::size_t(count);
          }
          pending+=bytes.size();
          if(pending>=1024*1024) {
            if(native_startup_resources::synchronize_file(fd))throw std::system_error(errno,std::generic_category(),"Synchronize staged arena bytes");
            pending=0;
          }
        }
        done+=bytes.size();
      }
      if(::lseek(fd,saved_file.position,SEEK_SET)<0)
        throw std::system_error(errno,std::generic_category(),"Stage arena file position");
      files.emplace(saved_file.alias,std::move(file));
#else
      throw std::runtime_error("Native arena file import platform unavailable");
#endif
    }
  }
};
SourcePhysicsGameArenaNative::PreparedOwnership::PreparedOwnership()=default;
SourcePhysicsGameArenaNative::PreparedOwnership::~PreparedOwnership()=default;
SourcePhysicsGameArenaNative::PreparedOwnership::PreparedOwnership(PreparedOwnership &&) noexcept=default;
SourcePhysicsGameArenaNative::PreparedOwnership &SourcePhysicsGameArenaNative::PreparedOwnership::operator=(PreparedOwnership &&) noexcept=default;
bool SourcePhysicsGameArenaNative::PreparedOwnership::for_owner(const SourcePhysicsGameArenaNative &owner) const noexcept {
  return impl_ && impl_->owner==owner.impl_.get();
}
bool SourcePhysicsGameArenaNative::PreparedOwnership::matches_memory(const SourceRuntimeMemory &bank) const noexcept {
  return impl_ && impl_->physical->matches_memory(bank);
}
SourcePhysicsGameArenaNative::PreparedOwnership SourcePhysicsGameArenaNative::prepare_ownership(
    const OwnershipCheckpoint &saved,const SourceRuntimeMemory::Checkpoint &bank,
    SourceRuntimeMemory &replacement) const {
  validate_arena_ownership(saved,bank);
  PreparedOwnership prepared;prepared.impl_=std::make_unique<PreparedOwnership::Impl>(*impl_,saved,bank,replacement);
  return prepared;
}
bool SourcePhysicsGameArenaNative::commit_ownership(PreparedOwnership &&prepared) noexcept {
  if(!prepared.for_owner(*this) || !prepared.matches_memory(impl_->shared.bank) ||
      !prepared.impl_->scratch->for_owner(impl_->scratch) ||
      !prepared.impl_->physical->for_owner(impl_->physical) ||
      !prepared.impl_->synchronization->for_owner(impl_->synchronization))return false;
  // All resources/locks were staged before bank publication. The retired local
  // native worker and callback closures remain; no remote thread is fabricated.
  impl_->scratch.commit_cursor(std::move(*prepared.impl_->scratch));
  impl_->physical.commit_ownership(std::move(*prepared.impl_->physical));
  impl_->synchronization.commit_restore(std::move(*prepared.impl_->synchronization));
  impl_->files.swap(prepared.impl_->files);impl_->next_file=prepared.impl_->next_file;
  prepared.impl_.reset();return true;
}
} // namespace halo2
