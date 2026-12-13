#pragma once

#include "halo2/world_material_uniform.hpp"
#include "halo2/render_program.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace halo2::detail {

// A resident mesh may have tens of thousands of material slots. Keep the
// immutable defaults in place and restore only pipeline overrides on the next
// use of this view. Clear all views when replacing the resident defaults.
class FramePipelineSlots {
    std::vector<unsigned> slots_,changed_;
public:
    void clear() {
        slots_.clear();
        changed_.clear();
    }
    void prepare(std::span<const unsigned> resident) {
        if(slots_.size()!=resident.size())slots_.assign(resident.begin(),resident.end());
        else for(auto m:changed_)slots_[m]=resident[m];
        changed_.clear();
    }
    void prepare_depth(std::size_t count) {
        if(slots_.size()!=count)slots_.assign(count,~0u);
        else for(auto m:changed_)slots_[m]=~0u;
        changed_.clear();
    }
    void set(unsigned m,unsigned pipeline) {
        auto& slot=slots_.at(m);
        if(slot==pipeline)return;
        changed_.push_back(m);
        slot=pipeline;
    }
    unsigned at(unsigned m)const {return slots_.at(m);}
    bool has_depth(unsigned m)const {return m<slots_.size() && slots_[m]!=~0u;}
};

// Native shaders have no uploaded vertex instructions. Refresh the two
// live ranges in place, including the full pixel program for the binding
// and pipeline selection step. The callback edits only live fields and
// must not retain the reference. Strip controls only after it returns.
class NativeMaterialSlot {
    using Uniform=WorldMaterialUniform;
    Uniform value_{};
public:
    const Uniform& value()const {return value_;}
    template<class Bind>
    const Uniform& complete(const Uniform& logical,Bind bind) {
        constexpr auto end=offsetof(Uniform,vertex_instructions);
        constexpr auto tail=offsetof(Uniform,vertex_constants);
        static_assert(std::is_trivially_copyable_v<Uniform> && tail-end==sizeof(Uniform::vertex_instructions));
        const auto src=std::as_bytes(std::span(&logical,1));
        auto dst=std::as_writable_bytes(std::span(&value_,1));
        std::memcpy(dst.data(),src.data(),end);
        std::memcpy(dst.data()+tail,src.data()+tail,sizeof(Uniform)-tail);
        bind(value_);
        value_.program=native_fragment_uniform_words(value_.program);
        value_.flags[3]=0;
        value_.vertex_declaration={};
        return value_;
    }
};

class NativeMaterialBank {
    using Uniform=WorldMaterialUniform;
    std::vector<NativeMaterialSlot> storage_;
public:
    // Prepare all slots before publishing addresses. The owner pass can
    // grow incrementally while assigning aliases, before its upload starts.
    void prepare(std::size_t slots) {storage_.resize(slots);}
    const Uniform& at(std::size_t slot)const {return storage_.at(slot).value();}
    NativeMaterialSlot& slot(std::size_t index) {return storage_.at(index);}
    NativeMaterialSlot& grow(std::size_t index) {
        if(index==storage_.size())storage_.emplace_back();
        return slot(index);
    }
    const Uniform& store(std::size_t index,const Uniform& logical) {
        return slot(index).complete(logical,[](Uniform&){});
    }
};

// Index expanded material slots once per resident mesh. The frame can then
// visit only the families of the roots actually drawn in the global bank.
class MaterialFamilies {
    std::vector<unsigned> first_,next_;
public:
    void reset(std::size_t roots,std::span<const unsigned> owners) {
        first_.assign(roots,~0u);
        next_.resize(owners.size());
        for(std::size_t i=owners.size();i--;) {
            auto& head=first_.at(owners[i]);
            next_[i]=head;
            head=unsigned(i);
        }
    }
    void append(unsigned root,std::vector<unsigned>& slots)const {
        for(auto i=first_.at(root);i!=~0u;i=next_[i])slots.push_back(i);
    }
};

// Keep a bounded CPU shadow instead of reading back write-combined memory.
// The GPU form always has an empty vertex instruction stream. On first use
// initialize the full slot, then update its program, constants and camera
// independently. Eviction only forces another write of the mutable bytes.
class ViewMaterialUpdates {
    using Uniform=WorldMaterialUniform;
    static constexpr auto prefix=offsetof(Uniform,vertex_instructions);
    static constexpr auto tail=offsetof(Uniform,vertex_constants);
    static constexpr auto camera=offsetof(Uniform,source_camera_world);
    struct Entry {
        unsigned slot=~0u;
        std::array<std::byte,prefix+sizeof(Uniform)-tail> bytes;
    };
    // Pack active materials contiguously regardless of the gaps between
    // their expanded indices. An evicted slot keeps its old index to record
    // that its GPU instructions have already been initialized to zero.
    static constexpr std::uint16_t unused=0xffffu;
    std::vector<std::uint16_t> indices_;
    std::vector<Entry> entries_;
    std::size_t next_{};
public:
    static constexpr unsigned capacity=2048;
    static_assert(capacity<=unused);
    void clear() {
        indices_.clear();
        entries_.clear();
        next_=0;
    }
    void prepare(std::size_t count) {
        if(indices_.size()!=count) {
            clear();
            entries_.resize(std::min<std::size_t>(count,capacity));
            // Publish the new size only after both allocations succeed.
            indices_.assign(count,unused);
        }
    }
    std::size_t upload(unsigned slot,std::byte* destination,const Uniform& uniform) {
        auto& index=indices_[slot];
        const bool first=index==unused;
        const bool hit=!first && entries_[index].slot==slot;
        if(!hit) {
            index=std::uint16_t(next_);
            if(++next_==entries_.size())next_=0;
        }
        auto& entry=entries_[index];
        const auto* source=reinterpret_cast<const std::byte*>(&uniform);
        std::size_t written{};
        if(first) {
            std::memcpy(destination,source,sizeof(uniform));
            written=sizeof(uniform);
        }
        const auto bank=[&](std::size_t start,std::size_t end,std::size_t offset) {
            auto* saved=entry.bytes.data()+offset;
            const auto length=end-start;
            if(hit && !std::memcmp(saved,source+start,length))return;
            if(!first) {
                std::memcpy(destination+start,source+start,length);
                written+=length;
            }
            std::memcpy(saved,source+start,length);
        };
        bank(0,prefix,0);
        bank(tail,camera,prefix);
        bank(camera,sizeof(Uniform),prefix+camera-tail);
        entry.slot=slot;
        return written;
    }
};

// Owner slots may change identity or gain a private vertex bank on any
// frame. Compare bytes at the destination slot, independent of descriptor
// reuse. The renderer never reads the mapped GPU buffer to find changes.
class OwnerConstantUpdates {
    using Uniform=WorldMaterialUniform;
    struct Slot {
        std::array<std::byte,sizeof(Uniform)> bytes;
        bool initialized{};
        bool has_bank{};
    };
    std::vector<Slot> slots_;
    std::vector<PackedVertexProgramBank> banks_;
public:
    static constexpr std::size_t capacity=512;
    void reset() {slots_.clear();banks_.clear();}
    void prepare(std::size_t count) {
        slots_.resize(std::min(count,capacity));
    }
    std::size_t cpu_bytes()const noexcept {
        return slots_.capacity()*sizeof(Slot)+banks_.capacity()*sizeof(PackedVertexProgramBank);
    }
    std::size_t upload(std::size_t index,std::byte* destination,std::span<const std::byte> source,
        std::size_t offset,const PackedVertexProgramBank* bank) {
        if(index>=slots_.size() || source.size()!=sizeof(Uniform)) {
            std::memcpy(destination,source.data(),source.size());
            if(bank)std::memcpy(destination+offset,bank,sizeof(*bank));
            return source.size()+(bank?sizeof(*bank):0);
        }
        auto& slot=slots_[index];
        std::size_t written=0;
        const auto copy=[&](std::size_t first,std::size_t end) {
            const auto size=end-first;
            const auto* input=source.data()+first;
            auto* saved=slot.bytes.data()+first;
            if(slot.initialized && !std::memcmp(saved,input,size))return;
            std::memcpy(destination+first,input,size);
            std::memcpy(saved,input,size);
            written+=size;
        };
        // All bytes participate, including the instruction region. The
        // storage API accepts arbitrary uniforms of the same size.
        copy(0,offsetof(Uniform,vertex_instructions));
        copy(offsetof(Uniform,vertex_instructions),offsetof(Uniform,vertex_constants));
        copy(offsetof(Uniform,vertex_constants),offsetof(Uniform,source_camera_world));
        copy(offsetof(Uniform,source_camera_world),sizeof(Uniform));
        slot.initialized=true;
        if(bank) {
            if(index>=banks_.size())banks_.resize(index+1);
            if(!slot.has_bank || std::memcmp(&banks_[index],bank,sizeof(*bank))) {
                std::memcpy(destination+offset,bank,sizeof(*bank));
                std::memcpy(&banks_[index],bank,sizeof(*bank));
                written+=sizeof(*bank);
            }
        }
        slot.has_bank=bank!=nullptr;
        return written;
    }
};

}
