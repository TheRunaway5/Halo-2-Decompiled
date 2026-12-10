#include "halo2/source_runtime_sound_pio_resources.hpp"
#include "audio/native_tu15_sound_sdk_buffer_dma.hpp"
#include "halo2/source_sound_pio_storage_tu15.hpp"
#include "halo2/source_sound_pio_native_tu15.hpp"
#include <algorithm>
#include <cstring>
#include <map>
#include <mutex>
#include <stdexcept>

namespace halo2 {namespace {
std::uint32_t word(const SourceRuntimeMemory& m,std::uint32_t p){const auto b=m.view(p,4);std::uint32_t v{};for(unsigned i=0;i<4;++i)v|=std::to_integer<unsigned>(b[i])<<(8*i);return v;}
std::mutex registry_mutex;
std::map<std::uint64_t,const SourceRuntimeSoundPioResources*> registry;
struct Boundary{};
bool same(const SourceRuntimeSoundDmaResources::Allocation& a,const SourceRuntimeSoundDmaResources::Allocation& b){return a.source==b.source&&a.physical==b.physical&&a.requested==b.requested&&a.capacity==b.capacity&&a.native==b.native&&a.source_descriptor==b.source_descriptor;}
}
struct SourceRuntimeSoundPioResources::Queue {
    struct Command {
        enum class Kind { SelectInput, BindInput, SetHrtfSubmixes };
        Kind kind{};
        std::uint32_t slot{},value{},mapping{};
        NativeRuntimeAddress destination{};
    };
    // Each real slot owns one source DWORD payload plus typed metadata. FREE
    // counts payload bytes, never sizeof(metadata) or invented hardware space.
    std::array<Command,8> slots{};
    std::size_t head{},count{};
    void push(const Command& command) {
        if(count==slots.size())throw std::runtime_error("Native PIO queue has no payload slot");
        slots[(head+count)%slots.size()]=command;
        ++count;
    }
};
struct SourceRuntimeSoundPioResources::CpuMemory final:SourceSoundPioActionMemory {
    SourceRuntimeSoundPioResources& p;
    explicit CpuMemory(SourceRuntimeSoundPioResources& owner):p(owner){}
    void read(std::uint32_t address,std::span<std::byte> bytes)const override{
        p.require_live();
        if(p.buffer_mapping_ && address==p.buffer_fs_+0x24u && bytes.size()==1) {
            bytes[0]=std::byte(p.buffer_excluded_?2:0);return;
        }
        if(address==0xfe820010u && bytes.size()==4 && p.running_ &&
           (p.pc_==0x38e0ceu || (p.buffer_mapping_ && p.buffer_excluded_ && p.pc_==0x38a533u))) {
            // An actual full queue yields to the worker. The source receives
            // the free payload bytes after that work has been consumed.
            if(p.buffer_mapping_ && p.available_payload_bytes()<8u)p.drain();
            const auto value=p.available_payload_bytes();
            for(unsigned i=0;i<4;++i)bytes[i]=std::byte(value>>(8u*i));
            return;
        }
        if(std::uint64_t(address)+bytes.size()>0xfe800000u)throw std::runtime_error("Unowned native PIO read remains required");
        p.memory_.read(address,bytes);
    }
    void write(std::uint32_t address,std::span<const std::byte> bytes)override{
        p.require_live();if(std::uint64_t(address)+bytes.size()>0xfe800000u)throw std::runtime_error("Native PIO actions require their exact action-store path");p.memory_.write(address,bytes);
    }
    void write_pio_action(std::uint32_t pc,std::uint32_t address,std::span<const std::byte> bytes)override{p.write_action(pc,address,bytes);}
};
SourceRuntimeSoundPioResources::SourceRuntimeSoundPioResources(SourceRuntimeMemory& memory,
    std::shared_ptr<SourceRuntimeSoundDmaResources> dma,std::shared_ptr<SourceRuntimeSoundEpOutputResources> ep,
    std::shared_ptr<SourceRuntimeSoundTableLimits> tables,std::shared_ptr<SdlSoundPlatform> output,
    SourceRuntimeSoundResetResources::ControlLease control):memory_(memory),dma_(std::move(dma)),ep_(std::move(ep)),
    tables_(std::move(tables)),output_(std::move(output)),control_(std::move(control)),generation_(control_.generation()){
    require_live();
    const auto table_state=tables_->diagnostics();
    if(std::ranges::any_of(table_state.ranges,[](const auto& r){return !r.source_limit_observed;})||
        std::ranges::any_of(table_state.contexts,[](const auto& c){return !c.base_observed||!c.length_observed;}))
        throw std::invalid_argument("Native PIO lacks the genuinely observed table capacities/physical contexts");
    const auto rows=dma_->allocations();
    auto allocation=[&](std::uint32_t descriptor){const auto at=std::ranges::find_if(rows,[&](const auto& r){return r.source_descriptor==descriptor;});if(at==rows.end())throw std::invalid_argument("Native PIO allocation descriptor is absent");return *at;};
    notifiers_=allocation(0x3913a0);input_page_=allocation(0x391410);
    if(notifiers_.requested!=0x4020||input_page_.requested!=0x1000||(input_page_.physical&0xfffu))throw std::invalid_argument("Native PIO notifier/input page extent differs from authentic resources");
    memory_.validate_mutable_view(notifiers_.source,notifiers_.requested);
    // Allocate all local metadata before publishing exclusive ownership.
    queue_=std::make_unique<Queue>();cpu_=std::make_unique<CpuMemory>(*this);
    if(reinterpret_cast<std::uintptr_t>(queue_.get())<=0xffffffffu)throw std::runtime_error("Native PIO queue lacks actual native64 storage");
    {std::lock_guard lock(registry_mutex);if(!registry.emplace(notifiers_.native.value,this).second)throw std::invalid_argument("Actual native PIO notifier/controller domain already has an owner");claimed_=true;}
}
SourceRuntimeSoundPioResources::~SourceRuntimeSoundPioResources(){if(std::this_thread::get_id()!=thread_)std::terminate();retire();}
void SourceRuntimeSoundPioResources::require_thread()const{if(std::this_thread::get_id()!=thread_)throw std::runtime_error("Native PIO requires its creating owner thread");}
void SourceRuntimeSoundPioResources::require_live()const{
    require_thread();if(retired_||fault_||!dma_||!ep_||!tables_||!output_||!generation_)throw std::runtime_error("Native PIO retained resources are not live");
    control_.require_bank(memory_);control_.require_output(*output_);
    if(control_.generation()!=generation_||dma_->device_id()!=output_->device_id())throw std::runtime_error("Native PIO actual worker/output generation changed");
    tables_->require_control(memory_,control_);
    const auto ep=ep_->diagnostics();const auto rows=dma_->allocations();
    if(rows.size()!=16||ep.output_device!=output_->device_id()||ep.retired||ep.faulted||ep.callback_leases||ep.active_copies)throw std::runtime_error("Native PIO source transactions require the same quiescent EP resource domain");
    for(const auto& r:rows)if(memory_.native_address(r.source,r.capacity)!=r.native||word(memory_,r.source_descriptor)!=r.source||word(memory_,r.source_descriptor+4)!=r.physical||word(memory_,r.source_descriptor+8)!=r.requested)throw std::invalid_argument("Native PIO DMA page belongs to another actual source bank");
    for(const auto* r:{&ep.layout.data,&ep.layout.scatter_gather})if(std::ranges::none_of(rows,[&](const auto& own){return same(*r,own);}))throw std::invalid_argument("Native PIO EP/DMA page identity differs");
    if(claimed_){std::lock_guard lock(registry_mutex);const auto at=registry.find(notifiers_.native.value);if(at==registry.end()||at->second!=this)throw std::runtime_error("Native PIO lost its exact exclusive domain claim");}
}
void SourceRuntimeSoundPioResources::require_control(const SourceRuntimeMemory& bank,const SourceRuntimeSoundResetResources::ControlLease& control)const{require_thread();if(&bank!=&memory_||!control_.same_owner(control))throw std::invalid_argument("Native PIO belongs to another bank or actual worker");require_live();}
std::uint32_t SourceRuntimeSoundPioResources::available_payload_bytes()const{require_live();return std::uint32_t((queue_->slots.size()-queue_->count)*4);}

std::uint32_t SourceRuntimeSoundPioResources::mapped_page(std::uint32_t mapping,std::uint32_t slot)const {
    const auto physical=dma_->buffer_page_physical(mapping,control_.source_apu(),slot);
    const auto context=tables_->diagnostics().contexts.at(static_cast<std::size_t>(
        SourceRuntimeSoundTableLimits::Context::InputScatterGather));
    if(slot>=0x7ffu || (physical&0xfffu) || !context.base_observed || !context.length_observed ||
       physical<context.base || std::uint64_t(physical)+0x1000u>std::uint64_t(context.base)+context.length)
        throw std::invalid_argument("Native buffer page is outside the published input context");
    return physical;
}

bool SourceRuntimeSoundPioResources::enqueue(bool selection,std::uint32_t index,std::uint32_t mapping){
    require_live();if(queue_->count==queue_->slots.size())return false;
    const auto view=tables_->bound_record(SourceRuntimeSoundTableLimits::Table::InputScatterGather,index);
    const auto physical=mapping?mapped_page(mapping,index):input_page_.physical;
    if(!mapping) {
        const auto page=tables_->resolve_physical(SourceRuntimeSoundTableLimits::Context::InputScatterGather,physical,0x1000u);
        if(index!=0x7ffu || page.source!=input_page_.source || page.native!=input_page_.native)
            throw std::invalid_argument("Native PIO input page is not the actual retained context");
    }
    if(view.bytes.size()!=8u)throw std::invalid_argument("Native input scatter-gather record width differs");
    memory_.validate_mutable_view(view.source,8);
    const auto kind=selection?Queue::Command::Kind::SelectInput:Queue::Command::Kind::BindInput;
    control_.run(generation_,[&]{queue_->push({kind,index,physical,mapping,view.native});});
    return true;
}
void SourceRuntimeSoundPioResources::write_action(std::uint32_t pc,std::uint32_t address,std::span<const std::byte> bytes){
    require_live();if(!running_||pc!=pc_||bytes.size()!=4)throw std::invalid_argument("Native PIO source action lacks its authentic CPU context");
    std::uint32_t value{};for(unsigned i=0;i<4;++i)value|=std::to_integer<unsigned>(bytes[i])<<(8*i);
    if(buffer_mapping_) {
        if(buffer_excluded_ && pc==0x38a540u && address==0xfe820804u && !buffer_pending_slot_) {
            if(!enqueue(true,value,buffer_mapping_))throw std::runtime_error("Native buffer PIO selection has no queue space");
            buffer_pending_slot_=value;
            return;
        }
        if(buffer_excluded_ && pc==0x38a549u && address==0xfe820808u && buffer_pending_slot_ &&
           value==mapped_page(buffer_mapping_,*buffer_pending_slot_)) {
            if(!enqueue(false,*buffer_pending_slot_,buffer_mapping_))throw std::runtime_error("Native buffer PIO offset has no queue space");
            buffer_pending_slot_.reset();
            return;
        }
        throw std::invalid_argument("Native buffer PIO method lost its selected slot or actual translated page");
    }
    if(tables_->apply_physical_base(pc,address,value))return;
    if(pc==0x38e136&&address==0xfe80115c&&value==notifiers_.physical&&!notifier_published_){
        control_.run(generation_,[&]{notifier_published_=true;});return;
    }
    if(pc==0x38e159&&address==0xfe820804&&value==0x7ff&&notifier_published_&&!selection_queued_&&!input_bound_){
        if(!enqueue(true))throw std::runtime_error("Actual native PIO queue has no selection payload slot");selection_queued_=true;return;
    }
    if(pc==0x38e168&&address==0xfe820808&&value==input_page_.physical&&selection_queued_&&!input_queued_){
        if(!enqueue(false))throw std::runtime_error("Actual native PIO queue has no input-page payload slot");input_queued_=true;return;
    }
    if(pc==0x38e197u&&address==0xfe8202c0u&&input_bound_&&!hrtf_submixes_&&!(value&0xe0e0e0e0u)) {
        control_.run(generation_,[&]{queue_->push({Queue::Command::Kind::SetHrtfSubmixes,0,value});});
        return;
    }
    throw std::runtime_error("Unsupported native PIO method remains required");
}
std::uint32_t SourceRuntimeSoundPioResources::run(std::uint32_t entry,std::uint32_t stop,SourcePhysicsWorldRuntimeAbi& abi,SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsWorldRuntimeServices& services,const SourcePhysicsContactRecordObserver& observe){
    require_live();if(running_)throw std::runtime_error("Native PIO source execution cannot reenter");running_=true;auto scoped=services;
    scoped.instruction=[&](auto pc){pc_=pc;if(pc==stop)throw Boundary{};if(services.instruction)services.instruction(pc);};
    scoped.required_owner=[](auto&,const auto&,auto&,const auto&){throw std::runtime_error("Unsupported native PIO CPU dependency remains required");};
    try {
        source_run_sound_pio_native_tu15(*cpu_,entry,abi,fp,scoped,observe);
        if(stop)throw std::runtime_error("Native PIO crossed its suspended source boundary");
        running_=false;
        return 0u;
    }
    catch(const Boundary&){running_=false;return stop;}
    catch(...){running_=false;abort();throw;}
}
std::uint32_t SourceRuntimeSoundPioResources::run_prefix(SourcePhysicsWorldRuntimeAbi& abi,SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsWorldRuntimeServices& services,const SourcePhysicsContactRecordObserver& observe){require_live();const auto state=tables_->diagnostics();if(notifier_published_||queue_->count||std::ranges::any_of(state.ranges,[](const auto& r){return r.source_base_observed;})||abi.gp[1]!=control_.source_apu()+8||word(memory_,abi.gp[4])!=0x38ecb5)throw std::invalid_argument("Native PIO prefix was already prepared or lacks the genuine38ECB0 caller frame");return run(0x38e0ce,0x38e140,abi,fp,services,observe);}
std::uint32_t SourceRuntimeSoundPioResources::run_input_component(SourcePhysicsWorldRuntimeAbi& abi,SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsWorldRuntimeServices& services,const SourcePhysicsContactRecordObserver& observe){
    require_live();const auto voice=tables_->bound_record(SourceRuntimeSoundTableLimits::Table::Voice,0);if(!notifier_published_||selection_queued_||queue_->count||abi.gp[0]!=0xfff||abi.gp[1]!=256||abi.gp[2]!=255||abi.gp[6]!=voice.source||word(memory_,abi.gp[4])!=control_.source_apu()+8||word(memory_,abi.gp[4]+4)!=0x38ecb5)throw std::invalid_argument("Native PIO input component lacks its exact prepared resource/caller state");const auto end=run(0x38e159,0x38e16d,abi,fp,services,observe);try{drain();return end;}catch(...){abort();throw;}
}

void SourceRuntimeSoundPioResources::run_hrtf_routing_component(SourcePhysicsWorldRuntimeAbi& abi,
    SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsWorldRuntimeServices& services,
    const SourcePhysicsContactRecordObserver& observe) {
    require_live();
    control_.require_passive_context(memory_,abi.fs_base);
    const auto sp=abi.gp[4],apu_control=control_.source_apu()+8u;
    const auto voice=tables_->bound_record(SourceRuntimeSoundTableLimits::Table::Voice,0);
    if(!input_bound_ || hrtf_submixes_ || queue_->count || abi.gp[0]!=input_page_.physical ||
       abi.gp[1]!=256u || abi.gp[2]!=255u || abi.gp[6]!=voice.source ||
       word(memory_,sp)!=apu_control || word(memory_,sp+4u)!=0x38ecb5u)
        throw std::invalid_argument("Native HRTF submix routing lacks the prepared input and source return frame");
    try {
        run(0x38e16du,0u,abi,fp,services,observe);
        if(abi.gp[4]!=sp+8u || abi.gp[0] || abi.gp[6]!=apu_control || word(memory_,sp+4u)!=0x38ecb5u ||
           queue_->count!=1u || queue_->slots[queue_->head].kind!=Queue::Command::Kind::SetHrtfSubmixes)
            throw std::runtime_error("Native HRTF routing did not return with exactly one pending source method");
        drain();
    } catch(...) {
        abort();
        throw;
    }
}

std::array<std::uint8_t,4> SourceRuntimeSoundPioResources::hrtf_submixes() const {
    require_thread();
    if(retired_ || fault_ || !hrtf_submixes_ || control_.generation()!=generation_)
        throw std::runtime_error("No committed HRTF route for the current native audio generation");
    return *hrtf_submixes_;
}

bool SourceRuntimeSoundPioResources::try_publish_buffer_pages(SourcePhysicsContactMemory& bank,
    const SourcePhysicsContactRuntimeCall& call,SourcePhysicsWorldRuntimeAbi& abi,SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices& services,const SourcePhysicsContactRecordObserver& observe) {
    if(call.instruction!=0x38a810u)return false;
    require_live();
    const auto sp=abi.gp[4],node=abi.gp[7];
    control_.require_passive_context(memory_,abi.fs_base);
    if(&bank!=&memory_ || call.tail || call.target!=0x38a4f9u || word(memory_,sp)!=0x38a815u ||
       !input_bound_ || running_ || queue_->count || !node)
        throw std::invalid_argument("Native buffer PIO publisher lacks its original frame and prepared input table");
    const auto first=word(memory_,sp+4u),source=word(memory_,sp+8u),count=word(memory_,sp+12u);
    if(first>=0x7ffu || !count || count>0x7ffu-first ||
       word(memory_,node+8u)!=(first|(count<<16u)) || word(memory_,node+0xcu)!=1u || word(memory_,node+0x10u)!=source)
        throw std::invalid_argument("Native buffer PIO publisher has no newly reserved input slot range");

    auto scoped=services;
    scoped.instruction=[&](auto pc){pc_=pc;if(services.instruction)services.instruction(pc);};
    scoped.required_owner=[&](auto&,const auto& child,auto& state,const auto&) {
        if(control_.try_exclusion(memory_,child,state)) {
            buffer_excluded_=child.instruction==0x383d88u;
            return;
        }
        if(dma_->dispatch(memory_,child,state))return;
        throw std::runtime_error("Unowned buffer PIO platform request");
    };
    running_=true;
    buffer_mapping_=node;
    buffer_fs_=abi.fs_base;
    try {
        SourceRuntimeSoundDmaResources::CallScope dma_scope(dma_.get());
        {
            native_tu15_sound::FpScope fp_scope(fp);
            native_tu15_sound::source_eligibility::Call native{*cpu_,abi,observe,scoped};
            native_tu15_sound::sdk_buffer_dma::publish_mapping_pages(native);
        }
        if(buffer_pending_slot_ || buffer_excluded_ || abi.gp[4]!=sp+16u)
            throw std::runtime_error("Native buffer PIO publisher did not finish its original command pair and scope");
        drain();
        running_=false;
        buffer_mapping_=0;
        return true;
    } catch(...) {
        running_=false;
        buffer_mapping_=0;
        buffer_pending_slot_.reset();
        abort();
        throw;
    }
}

bool SourceRuntimeSoundPioResources::queue_native_input_page(){require_live();if(!input_bound_||selected_!=0x7ff)throw std::runtime_error("Native input page queue lacks its executed source selection/binding");return enqueue(false);}
SourceRuntimeSoundPioResources::NotifierView SourceRuntimeSoundPioResources::notifier(std::uint16_t voice)const{
    require_live();if(!notifier_published_||voice>=256)throw std::out_of_range("Native PIO notifier row lacks its actual published voice domain");
    const auto source=notifiers_.source+32+std::uint32_t(voice)*64;const auto native=memory_.native_address(source,64);
    if(native.value!=notifiers_.native.value+32+std::uint64_t(voice)*64)throw std::runtime_error("Native PIO notifier row lost its actual contiguous backing");return {source,native,memory_.view(source,64)};
}
void SourceRuntimeSoundPioResources::drain(){
    require_live();
    using Kind=Queue::Command::Kind;
    try {
        while(queue_->count) {
            const auto command=queue_->slots[queue_->head];
            std::span<std::byte> destination;
            if(command.kind==Kind::SetHrtfSubmixes) {
                if(running_ || !input_bound_ || hrtf_submixes_)
                    throw std::runtime_error("Native HRTF routing was drained without its completed source transaction");
            } else {
                const auto view=tables_->bound_record(SourceRuntimeSoundTableLimits::Table::InputScatterGather,command.slot);
                if(command.destination!=view.native || (command.mapping && command.value!=mapped_page(command.mapping,command.slot)))
                    throw std::runtime_error("Native PIO queued page or destination changed");
                // Refuse writes without the creating executor's actual writable
                // borrow. A selection consumes only queue space.
                if(command.kind==Kind::BindInput)destination=memory_.mutable_view(view.native,8);
            }
            control_.run(generation_,[&]{
                switch(command.kind) {
                case Kind::SelectInput:
                    selected_=command.slot;
                    if(!command.mapping)input_record_=command.destination;
                    break;
                case Kind::BindInput:
                    if(selected_!=command.slot)throw std::runtime_error("Native PIO input bind lacks its actual selection");
                    for(unsigned i=0;i<4;++i)destination[i]=std::byte(command.value>>(8u*i));
                    if(!command.mapping) {
                        std::fill(destination.begin()+4,destination.end(),std::byte{});
                        input_bound_=true;
                    }
                    break;
                case Kind::SetHrtfSubmixes:
                    hrtf_submixes_.emplace();
                    for(unsigned i=0;i<hrtf_submixes_->size();++i)(*hrtf_submixes_)[i]=std::uint8_t(command.value>>(8u*i));
                    break;
                }
                queue_->head=(queue_->head+1)%queue_->slots.size();
                --queue_->count;
                ++completed_;
            });
        }
    } catch(...){abort();throw;}
}
SourceRuntimeSoundPioResources::State SourceRuntimeSoundPioResources::diagnostics()const {
    require_thread();
    auto submixes=hrtf_submixes_;
    if(submixes) {
        try {
            if(control_.generation()!=generation_)submixes.reset();
        } catch(const std::runtime_error&) {
            // The shared reset owner's fault or output loss invalidates the
            // active route. Retain the completed command count for diagnosis.
            submixes.reset();
        }
    }
    return {NativeRuntimeAddress{reinterpret_cast<std::uintptr_t>(queue_.get())},notifiers_.native,input_record_,
            input_page_.native,32u,std::uint32_t((queue_->slots.size()-queue_->count)*4),
            std::uint32_t(queue_->count),selected_,generation_,completed_,cancelled_,notifier_published_,
            input_bound_,retired_,fault_,false,submixes};
}
void SourceRuntimeSoundPioResources::release_claim()noexcept{std::lock_guard lock(registry_mutex);if(!claimed_)return;const auto at=registry.find(notifiers_.native.value);if(at!=registry.end()&&at->second==this)registry.erase(at);claimed_=false;}
void SourceRuntimeSoundPioResources::abort()noexcept{if(std::this_thread::get_id()!=thread_)std::terminate();if(fault_)return;fault_=true;try{control_.abort_transaction();control_.fence_retirement();}catch(...){std::terminate();}if(queue_){cancelled_+=queue_->count;queue_->count=0;}hrtf_submixes_.reset();release_claim();}
void SourceRuntimeSoundPioResources::retire(){require_thread();if(retired_)return;if(running_)throw std::runtime_error("Cannot retire executing native PIO CPU work");control_.fence_retirement();if(queue_){cancelled_+=queue_->count;queue_->count=0;}hrtf_submixes_.reset();release_claim();retired_=true;}
}
