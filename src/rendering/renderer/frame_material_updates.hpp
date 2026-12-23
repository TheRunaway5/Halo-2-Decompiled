#pragma once

#include "halo2/world_material_uniform.hpp"
#include "halo2/render_program.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <type_traits>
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
        return complete_bytes(std::as_bytes(std::span<const Uniform,1>{&logical,1}),bind);
    }
    template<class Bind>
    const Uniform& complete_bytes(std::span<const std::byte,sizeof(Uniform)> src,Bind&& bind) {
        constexpr auto end=offsetof(Uniform,vertex_instructions);
        constexpr auto tail=offsetof(Uniform,vertex_constants);
        static_assert(std::is_trivially_copyable_v<Uniform> && tail-end==sizeof(Uniform::vertex_instructions));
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

// Camera motion also changes the fog vectors. Compare their neighbours in
// the retained CPU copy, never in mapped memory. A changed material, water
// matrix or missing shadow still uses the original complete constants write.
struct MaterialConstantWrites {
    using Uniform=WorldMaterialUniform;
    static constexpr auto first=offsetof(Uniform,vertex_constants);
    static constexpr auto fog=offsetof(Uniform,fog_constants);
    static constexpr auto bump=offsetof(Uniform,bump_matrices);
    static constexpr auto end=offsetof(Uniform,source_camera_world);
    static_assert(bump-fog==sizeof(Uniform::fog_constants));
    bool whole=[] {
        const int saved=errno;
        const auto* value=std::getenv("HALO2_REFERENCE_MATERIAL_BANK_WRITES");
        const bool enabled=value && *value;
        errno=saved;
        return enabled;
    }();
    // Both pointers start at vertex_constants. Each cache decides whether
    // its saved slot still describes the destination before calling this.
    bool unchanged_around_fog(const std::byte* saved,const std::byte* input) const {
        return !whole && !std::memcmp(saved,input,fog-first) &&
            !std::memcmp(saved+(bump-first),input+(bump-first),end-bump);
    }
};

// Keep a bounded CPU shadow instead of reading back write-combined memory.
// The GPU form always has an empty vertex instruction stream. On first use
// initialize the full slot, then update its program, constants and camera
// independently. Eviction only forces another write of the mutable bytes.
class ViewMaterialUpdates {
    using Uniform=WorldMaterialUniform;
    MaterialConstantWrites constants_;
    static constexpr auto prefix=offsetof(Uniform,vertex_instructions);
    static constexpr auto tail=offsetof(Uniform,vertex_constants);
    static constexpr auto camera=offsetof(Uniform,source_camera_world);
    struct Entry {
        unsigned slot=~0u;
        std::optional<unsigned> plain_pipeline;
        bool lighting{};
        std::uint64_t view{};
        std::array<std::byte,prefix+sizeof(Uniform)-tail> bytes;
    };
    // Fog and the three camera banks are shared by every plain material
    // in one local view. An inactive material can lag by many views.
    struct Inputs {
        decltype(Uniform::fog_constants) fog;
        decltype(Uniform::source_camera_world) world;
        decltype(Uniform::source_camera_reflection) reflection;
        decltype(Uniform::source_camera_foreground) foreground;
        std::uint32_t mode;
    };
    Inputs inputs_{};
    std::uint64_t view_{};
    // Pack active materials contiguously regardless of the gaps between
    // their expanded indices. An evicted slot keeps its old index to record
    // that its GPU instructions have already been initialized to zero.
    static constexpr std::uint16_t unused=0xffffu;
    std::vector<std::uint16_t> indices_;
    std::vector<Entry> entries_;
    std::size_t next_{};
    Entry* find(unsigned slot) {
        if(slot>=indices_.size())return nullptr;
        const auto index=indices_[slot];
        if(index==unused || entries_[index].slot!=slot)return nullptr;
        return &entries_[index];
    }
public:
    static constexpr unsigned capacity=2048;
    static_assert(capacity<=unused);
    void clear() {
        indices_.clear();
        entries_.clear();
        next_=0;
        view_=0;
    }
    void prepare(std::size_t count) {
        if(indices_.size()!=count) {
            clear();
            entries_.resize(std::min<std::size_t>(count,capacity));
            // Publish the new size only after both allocations succeed.
            indices_.assign(count,unused);
        }
    }
    void invalidate(unsigned slot) {
        if(auto* entry=find(slot))entry->plain_pipeline.reset();
    }
    void begin_view(const auto& source,std::uint32_t camera_mode,const decltype(Inputs::fog)& fog) {
        const auto replace=[](auto& previous,const auto& value) {
            static_assert(std::is_same_v<std::remove_cvref_t<decltype(previous)>,
                                         std::remove_cvref_t<decltype(value)>>);
            if(!std::memcmp(&previous,&value,sizeof(value)))return false;
            std::memcpy(&previous,&value,sizeof(value));
            return true;
        };
        bool changed=replace(inputs_.world,source.world);
        changed|=replace(inputs_.reflection,source.reflection);
        changed|=replace(inputs_.foreground,source.foreground);
        changed|=replace(inputs_.mode,camera_mode);
        changed|=replace(inputs_.fog,fog);
        if(!changed && view_)return;
        if(++view_==0) {
            for(auto& entry:entries_)entry.view=0;
            ++view_;
        }
    }
    // Plain view bindings replace only fog and camera data. Keep the first
    // completed slot's layer stipple and raster phase. Refresh the changing
    // words byte-for-byte and write exactly the same banks as upload().
    std::optional<unsigned> reuse(unsigned slot,std::byte* destination,const auto& source,
        std::uint32_t camera_mode,const decltype(Uniform::fog_constants)& fog,std::size_t& written) {
        begin_view(source,camera_mode,fog);
        return reuse_current(slot,destination,written);
    }
    std::optional<unsigned> reuse_current(unsigned slot,std::byte* destination,std::size_t& written) {
        auto* entry=find(slot);
        if(!view_ || !entry || !entry->plain_pipeline || entry->lighting)return {};
        return update_current(*entry,destination,written,false);
    }
    // The last full completion selected this pipeline. Evaluate the
    // original light every time, before publishing any changed banks.
    template<class Apply,class Admit>
    bool update_light(unsigned slot,std::byte* destination,std::size_t& written,
        const Uniform& logical,const decltype(PixelProgram::fragment_offsets)& offsets,
        Apply apply,Admit admit) {
        auto* entry=find(slot);
        if(!view_ || !entry || !entry->plain_pipeline || !entry->lighting || constants_.whole)
            return false;
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
        unsigned csr;std::uint16_t control;
        asm volatile("stmxcsr %0\n\tfnstcw %1":"=m"(csr),"=m"(control)::"memory");
        if((csr&0x1f80)!=0x1f80 || (control&0x3f)!=0x3f)return false;
#else
        return false;
#endif
        PixelProgram program{logical.program,offsets};
        ShaderConstants constants{logical.vertex_attributes,logical.vertex_constants};
        apply(program,constants);
        // The remaps can write only 10..25 and 43..44. None of these
        // words participates in the immutable combiner control key.
        admit(*entry->plain_pipeline);
        const auto replace=[&](std::size_t offset,const void* source,std::size_t size) {
            auto* saved=entry->bytes.data()+offset;
            if(!std::memcmp(saved,source,size))return false;
            std::memcpy(saved,source,size);return true;
        };
        static_assert(offsetof(Uniform,program)==0 && offsetof(Uniform,vertex_attributes)==tail+sizeof(constants[1]));
        bool program_dirty=replace(10*4,program.words.data()+10,16*4);
        program_dirty|=replace(43*4,program.words.data()+43,2*4);
        if(program_dirty) {
            std::memcpy(destination,entry->bytes.data(),prefix);
            written+=prefix;
        }
        bool dirty=replace(prefix,constants[1].data(),sizeof(constants[1]));
        dirty|=replace(prefix+sizeof(constants[1]),constants[0].data(),sizeof(constants[0]));
        update_current(*entry,destination,written,dirty);
        return true;
    }
    bool matches_current(unsigned slot,const Uniform& u) {
        const auto* e=find(slot);
        const auto* src=reinterpret_cast<const std::byte*>(&u);
        return e && !std::memcmp(e->bytes.data(),src,prefix) &&
            !std::memcmp(e->bytes.data()+prefix,src+tail,sizeof(Uniform)-tail);
    }
private:
    std::optional<unsigned> update_current(Entry& active,std::byte* destination,std::size_t& written,bool dirty) {
        auto* entry=&active;
        if(!dirty && entry->view==view_)return entry->plain_pipeline;
        const auto update=[&](std::size_t offset,const auto& value) {
            auto* saved=entry->bytes.data()+prefix+(offset-tail);
            if(!std::memcmp(saved,&value,sizeof(value)))return false;
            std::memcpy(saved,&value,sizeof(value));
            return true;
        };
        // A plain completion changes only the fog within this bank.
        if(update(constants_.fog,inputs_.fog) || dirty) {
            if(dirty || constants_.whole) {
                std::memcpy(destination+tail,entry->bytes.data()+prefix,camera-tail);
                written+=camera-tail;
            } else {
                std::memcpy(destination+constants_.fog,&inputs_.fog,sizeof(inputs_.fog));
                written+=sizeof(inputs_.fog);
            }
        }
        bool changed=update(offsetof(Uniform,source_camera_world),inputs_.world);
        changed|=update(offsetof(Uniform,source_camera_reflection),inputs_.reflection);
        changed|=update(offsetof(Uniform,source_camera_foreground),inputs_.foreground);
        changed|=update(offsetof(Uniform,source_camera_control),inputs_.mode);
        if(changed) {
            std::memcpy(destination+camera,entry->bytes.data()+prefix+(camera-tail),sizeof(Uniform)-camera);
            written+=sizeof(Uniform)-camera;
        }
        entry->view=view_;
        return entry->plain_pipeline;
    }
public:
    std::size_t upload(unsigned slot,std::byte* destination,const Uniform& uniform,
                       std::optional<unsigned> plain_pipeline={},bool lit=false) {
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
        if(hit && constants_.unchanged_around_fog(entry.bytes.data()+prefix,source+tail))
            bank(constants_.fog,constants_.bump,prefix+(constants_.fog-tail));
        else bank(tail,camera,prefix);
        bank(camera,sizeof(Uniform),prefix+camera-tail);
        entry.slot=slot;
        entry.plain_pipeline=plain_pipeline;
        entry.lighting=lit;
        entry.view=0;
        return written;
    }
};

// Owner slots may change identity or gain a private vertex bank on any
// frame. Compare bytes at the destination slot, independent of descriptor
// reuse. The renderer never reads the mapped GPU buffer to find changes.
class OwnerConstantUpdates {
    using Uniform=WorldMaterialUniform;
    MaterialConstantWrites constants_;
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
        if(slot.initialized && constants_.unchanged_around_fog(slot.bytes.data()+constants_.first,
                                                               source.data()+constants_.first))
            copy(constants_.fog,constants_.bump);
        else copy(constants_.first,constants_.end);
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
