#include "halo2/source_presented_model_pose_tu15.hpp"
#include "halo2/physics_contact_record.hpp"
#include "halo2/presented_model_node_bank.hpp"
#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <thread>

namespace halo2 {
namespace {
using Poses=SourcePresentedModelFrameTu15;
struct Binding {const Poses *poses{};std::uint32_t frame{};std::set<std::uint32_t> built;};
thread_local std::map<const SourcePhysicsContactMemory *,const Binding *> bindings;
}
SourcePresentedModelFrameTu15::SourcePresentedModelFrameTu15(std::vector<SourcePresentedModelPoseTu15>&& rows,
    bool render_node_inputs,std::shared_ptr<const PresentedModelNodeBank> late_nodes)
    :rows_(std::move(rows)),render_node_inputs_(render_node_inputs),late_nodes_(std::move(late_nodes)) {
    if(rows_.size()>source_presented_model_owner_capacity_tu15)
        throw FormatError("Presented WORLD input exceeds the native2048-object lifetime pool");
    order_.resize(rows_.size());
    std::iota(order_.begin(),order_.end(),std::uint16_t{});
    const auto less=[this](auto a,auto b){return rows_[a].object<rows_[b].object;};
    if(!std::is_sorted(order_.begin(),order_.end(),less))
        std::sort(order_.begin(),order_.end(),less);
    static const bool reference=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_PRESENTED_ROW_LOOKUP");
        return value && *value && *value!='0';
    }();
    if(!reference && !rows_.empty()) {
        auto& slots=by_slot_.emplace();
        for(const auto index:order_) {
            auto& slot=slots[rows_[index].object%slots.size()];
            if(!slot)slot=std::uint16_t(index+1u);
        }
    }
}
std::span<const Transform> SourcePresentedModelFrameTu15::nodes(const SourcePresentedModelPoseTu15& pose) const {
    if(late_nodes_)return late_nodes_->nodes(pose.object);
    return pose.nodes;
}
PresentedModelNodeRead SourcePresentedModelFrameTu15::acquire(const SourcePresentedModelPoseTu15& pose) const {
    if(late_nodes_)return {late_nodes_,pose.object};
    return std::span<const Transform>(pose.nodes);
}
unsigned SourcePresentedModelFrameTu15::count(const SourcePresentedModelPoseTu15& pose) const {
    if(late_nodes_)return late_nodes_->count(pose.object);
    return unsigned(pose.nodes.size());
}
const Transform& SourcePresentedModelFrameTu15::first(const SourcePresentedModelPoseTu15& pose) const {
    if(late_nodes_)return late_nodes_->first(pose.object);
    if(pose.nodes.empty())throw FormatError("Presented WORLD input lacks its first node");
    return pose.nodes.front();
}
const SourcePresentedModelPoseTu15* SourcePresentedModelFrameTu15::find(std::uint32_t object) const noexcept {
    if(by_slot_) {
        const auto slot=(*by_slot_)[object%by_slot_->size()];
        if(!slot)return nullptr;
        const auto& candidate=rows_[slot-1u];
        if(candidate.object==object)return &candidate;
        // Distinct full datums can share a slot in imported frames.
    }
    const auto it=std::lower_bound(order_.begin(),order_.end(),object,
        [this](auto index,auto key){return rows_[index].object<key;});
    return it!=order_.end() && rows_[*it].object==object?&rows_[*it]:nullptr;
}
struct SourcePresentedModelInputBindingTu15::Impl {
    SourcePhysicsContactMemory &memory;Binding value;
    const std::thread::id executor=std::this_thread::get_id();bool registered{};
    Impl(SourcePhysicsContactMemory &m,const Poses &p,std::uint32_t frame,std::set<std::uint32_t> built)
        :memory(m),value{&p,frame,std::move(built)}{}
    ~Impl(){if(executor!=std::this_thread::get_id())std::terminate();if(registered)bindings.erase(&memory);}
};
SourcePresentedModelInputBindingTu15::SourcePresentedModelInputBindingTu15(SourcePhysicsContactMemory &memory,
    const Poses &poses,std::uint32_t frame,std::set<std::uint32_t> built)
    :impl_(std::make_unique<Impl>(memory,poses,frame,std::move(built))) {
    if(!bindings.emplace(&memory,&impl_->value).second)
        throw FormatError("Native presented WORLD inputs already have a frame owner");
    impl_->registered=true;
}
SourcePresentedModelInputBindingTu15::~SourcePresentedModelInputBindingTu15()=default;
bool source_has_presented_model_pose_tu15(const SourcePhysicsContactMemory &memory)noexcept {
    return bindings.contains(&memory);
}
static PresentedModelNodeRead presented_nodes(const SourcePhysicsContactMemory& memory,
    std::uint32_t object,std::uint32_t model,unsigned count,bool retain) {
    const auto it=bindings.find(&memory);
    if(it==bindings.end() || !it->second->poses->render_node_inputs())return {};
    static const bool reference=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_RENDER_NODE_INPUTS");
        return value && *value && *value!='0';
    }();
    if(reference)return {};
    const auto* pose=it->second->poses->find(object);
    if(!pose || pose->render_model!=model)return {};
    const auto input=retain?it->second->poses->acquire(*pose):PresentedModelNodeRead(it->second->poses->nodes(*pose));
    if(input.nodes().size()!=count)throw FormatError("Native palette lost its presented full-salt WORLD input owner");
    return input;
}
std::span<const Transform> source_presented_render_nodes_tu15(const SourcePhysicsContactMemory& memory,
    std::uint32_t object,std::uint32_t model,unsigned count) {
    return presented_nodes(memory,object,model,count,false).nodes();
}
PresentedModelNodeRead source_acquire_presented_render_nodes_tu15(const SourcePhysicsContactMemory& memory,
    std::uint32_t object,std::uint32_t model,unsigned count) {
    return presented_nodes(memory,object,model,count,true);
}
void source_validate_presented_model_frame_tu15(const SourcePhysicsContactMemory &memory,
    std::uint32_t object,std::uint32_t frame) {
    const auto it=bindings.find(&memory);
    if(it!=bindings.end() && it->second->frame==(frame&0x3fffffffu) && it->second->built.contains(object))
        throw FormatError("Presented WORLD inputs require a fresh native model frame before cached palette reuse");
}
SourcePresentedModelNodeUseTu15::SourcePresentedModelNodeUseTu15(SourcePhysicsContactMemory &m):memory_(m){}
SourcePresentedModelNodeUseTu15::~SourcePresentedModelNodeUseTu15() {
    if(before_.empty())return;
    try{memory_.write(address_,before_);}catch(...){std::terminate();}
}
void SourcePresentedModelNodeUseTu15::publish(std::uint32_t object,std::uint32_t model,
    std::uint32_t nodes,unsigned count,bool first_person) {
    const auto bound=bindings.find(&memory_);if(first_person || bound==bindings.end())return;
    const auto* pose=bound->second->poses->find(object);if(!pose)return;
    if(!before_.empty() || pose->render_model!=model || bound->second->poses->count(*pose)!=count)
        throw FormatError("Native palette lost its presented full-salt WORLD input owner");
    const auto bytes=std::as_bytes(bound->second->poses->nodes(*pose));
    if(bytes.size()!=std::size_t(count)*sizeof(Transform))
        throw FormatError("Native palette lost its presented full-salt WORLD input owner");
    before_.resize(bytes.size());memory_.read(nodes,before_);address_=nodes;
    memory_.write(nodes,bytes);
}
}
