#include "halo2/source_model_node_bank.hpp"
#include "halo2/detail/source_render_node_extent.hpp"
#include "model_page_reads.hpp"
#include "halo2/source_model_palette.hpp"
#include "halo2/source_geometry_resource_request.hpp"
#include <bit>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#if defined(__x86_64__) || defined(_M_X64)
#include <emmintrin.h>
#endif

namespace halo2 {
namespace {
template<class T>T read(const SourceModelResourceWorld& w,std::uint32_t at) {
    return model_page_reads::read<T>(w,at,"source node bank reader absent","source node input truncated");
}
std::uint32_t metadata(const SourceModelResourceWorld& w,std::uint32_t tag) {
    return read<std::uint32_t>(w,w.banks.tag_table+(tag&65535u)*16+8);
}
using Matrix=std::array<float,12>;
#if defined(__x86_64__) || defined(_M_X64)
// Cache the pure SSE arithmetic only. 137800 rereads the active WORLD and
// inverse bind operands for every node, including after deferred callbacks
// or earlier palette stores that can alias a later input.
struct PaletteRows {
    struct Entry {
        Transform world,bind;
        Matrix matrix;
        unsigned mxcsr{};
    };
    std::array<Entry,512> rows;
    std::uint64_t hits{},builds{};
    ~PaletteRows() {
        if(std::getenv("HALO2_LIVE_PRT_STATS"))
            std::fprintf(stderr,"Live model palette builds=%llu hits=%llu\n",
                (unsigned long long)builds,(unsigned long long)hits);
    }
    Matrix resolve(std::uint32_t at,const Transform& world,const Transform& bind) {
        const auto control=_mm_getcsr();
        if((control&0x1f80u)!=0x1f80u)return source_model_skin_matrix(world,bind);
        auto& row=rows[(at*2654435761u)>>23];
        // A matching address only selects a slot. The transform bytes include
        // signed zeros, NaN payloads and all per-view interpolation results.
        if((row.mxcsr&~63u)==(control&~63u) && !(row.mxcsr&~control) &&
           !std::memcmp(&row.world,&world,sizeof(world)) && !std::memcmp(&row.bind,&bind,sizeof(bind))) {
            ++hits;
            return row.matrix;
        }
        const auto matrix=source_model_skin_matrix(world,bind);
        row={world,bind,matrix,_mm_getcsr()};
        ++builds;
        return matrix;
    }
};
PaletteRows* palette_cache(const SourceModelResourceWorld& memory) {
    if(!memory.direct_memory)return nullptr;
    static const bool reference=[] {
        const auto* p=std::getenv("HALO2_REFERENCE_MODEL_PALETTE_REUSE");
        return p && *p;
    }();
    if(reference)return nullptr;
    thread_local const auto cache=[] {
        const auto saved=errno;
        std::unique_ptr<PaletteRows> rows(new(std::nothrow) PaletteRows);
        errno=saved;
        return rows;
    }();
    return cache.get();
}
#endif
struct NodeOutput {
    const SourceModelResourceWorld& memory;
    std::span<const Transform> render_nodes{};
#if defined(__x86_64__) || defined(_M_X64)
    PaletteRows* palette=palette_cache(memory);
#endif
    model_writes::Scope stores{};
};
void put_bytes(NodeOutput& out,std::uint32_t at,std::span<const std::byte> bytes) {
    const auto& w=out.memory;
    if(!w.write)throw FormatError("source node bank writer absent");
    if(out.stores.store(at,bytes))return;
    auto raw=w.write(at,bytes.size());
    if(raw.size()!=bytes.size())throw FormatError("source node output truncated");
    std::memcpy(raw.data(),bytes.data(),bytes.size());
}
template<class T>void put(NodeOutput& out,std::uint32_t at,const T& value) {
    put_bytes(out,at,std::as_bytes(std::span(&value,1)));
}
Matrix skin(NodeOutput& dst,std::uint32_t nodes,std::uint32_t inverse,unsigned index) {
    static_assert(sizeof(Transform)==52);
    const auto& w=dst.memory;
    const auto world=dst.render_nodes.empty()?read<Transform>(w,nodes):dst.render_nodes[index];
    const auto bind=read<Transform>(w,inverse);
#if defined(__x86_64__) || defined(_M_X64)
    if(dst.palette)return dst.palette->resolve(nodes,world,bind);
#endif
    return source_model_skin_matrix(world,bind);
}
std::uint32_t deferred(std::uint32_t owner,std::uint32_t selected,std::uint32_t nodes,
    const SourceModelNodeWorld& world,const SourceModelResourceWorld& w) {
    const auto headers=read<std::uint32_t>(w,w.banks.objects+0x44);
    const auto body=read<std::uint32_t>(w,headers+(owner&65535u)*12+8);
    if(read<std::int16_t>(w,body+0x112)==-1)return nodes;
    if(owner!=0xffffffffu && read<std::uint8_t>(w,body+0xb3)>0)return nodes;
    if(!world.deferred_nodes)throw FormatError("sourceBD610 deferred-node owner absent");
    return world.deferred_nodes(owner,selected,nodes);
}
std::int32_t skin_bank(std::uint32_t model,std::uint32_t nodes,
    std::uint32_t output,NodeOutput& dst) {
    const auto& w=dst.memory;
    const auto m=metadata(w,model);auto count=read<std::int32_t>(w,m+0x48);
    for(std::int32_t i=0;i<count;++i) {
        if(i>=256)throw FormatError("source skin node bank exceeds256 nodes");
        const auto inverse=read<std::uint32_t>(w,m+0x4c)+std::uint32_t(i)*96+0x28;
        put(dst,output+std::uint32_t(i)*48,skin(dst,nodes+std::uint32_t(i)*52,inverse,unsigned(i)));
        count=read<std::int32_t>(w,m+0x48);
    }
    return read<std::int32_t>(w,m+0x48);
}
// The order and size of these writes are part of the model bank contract.
// A whole palette can be reused independently of its previous arena address,
// but the caller's current resource requests and untouched bytes still belong
// to this visit. No source span can be consumed after the read-only preflight.
using ByteView=std::span<const std::byte>;
struct PalettePlan {
    struct Shape {
        std::uint32_t owner{},model{};
        std::int32_t lod{};
        unsigned nodes{},extra{},regions{};
        std::int8_t group{};
        bool compact{};
        std::array<std::uint8_t,16> sections{},lengths{},fallback{};
        bool operator==(const Shape&)const=default;
    } shape;
    std::array<std::uint32_t,16> headers;
    unsigned matrices{};
    unsigned base()const{return shape.compact?1u:shape.nodes+shape.extra;}
};
struct PaletteLayout : PalettePlan {
    ByteView world,binds,compounds;
    std::array<ByteView,16> maps;
    // A noncompact map can refer to an earlier appended row. A reference
    // ahead of the cursor instead consumes the old allocation's contents.
    // Keep that input, including any out-of-range fault, on the scalar path.
    bool self_contained()const {
        const auto count=shape.nodes+shape.extra;
        if(shape.compact && count>255)return false;
        for(unsigned i=0;i<shape.extra;++i)for(unsigned j=0;j<4;++j) {
            const auto index=std::to_integer<unsigned>(compounds[16*i+j]);
            if(index==255)break;
            if(index>=shape.nodes+i)return false;
        }
        auto available=count;
        for(unsigned r=0;r<shape.regions;++r)for(auto entry:maps[r]) {
            if(std::to_integer<unsigned>(entry)>=available)return false;
            if(!shape.compact)++available;
        }
        return true;
    }
    template<class Visit>bool inputs(Visit visit)const {
        if(!visit(world) || !visit(binds) || (!compounds.empty() && !visit(compounds)))return false;
        for(unsigned i=0;i<shape.regions;++i)if(!maps[i].empty() && !visit(maps[i]))return false;
        return true;
    }
};
// A direct WORLD input skips the temporary write to BF640's returned bank.
// Prove the only references to it here are the skin operands. No speculative
// callback reads: a split, missing, unqualified or aliasing operand keeps the
// ordinary publication, ordered faults and callback-visible bank instead.
struct RenderNodeRanges {
    using Range=SourceRuntimeNativeWriteRange;
    const SourcePhysicsContactMemory& bank;
    const SourceModelNodeWorld& world;
    std::array<Range,3> writes{}; // WORLD input, palette and resident ages
    std::array<ByteView,3> backing{};
    detail::SourceRenderNodeExtent pending{};
    unsigned used{};
    bool disjoint(ByteView bytes)const {
        if(!pending.disjoint(bytes))return false;
        const std::less<const std::byte*> before;
        for(unsigned i=pending?1u:0u;i<used;++i) {
            const auto out=backing[i];
            if(before(out.data(),bytes.data()+bytes.size()) &&
               before(bytes.data(),out.data()+out.size()))return false;
        }
        return true;
    }
    bool separate(Range range) const {
        const auto end=std::uint64_t(range.address)+range.bytes;
        if(!range.bytes || end>0x100000000ull)return false;
        for(unsigned i=0;i<used;++i) {
            const auto& out=writes[i];
            if(out.address<end && range.address<std::uint64_t(out.address)+out.bytes)return false;
        }
        return true;
    }
    bool writable(Range range) {
        if(!separate(range))return false;
        // The first extent is the WORLD input replaced by an immutable
        // span. Its prior bytes are never a palette operand on this path.
        // Preserve host and source alias rejection for every later range.
        if(!used && range.address>=0x80000000u && !bank.direct_page(range.address,range.bytes)) {
            pending=detail::SourceRenderNodeOwner::pending(world.retained_render_extent,bank,range);
            if(pending) {
                writes[used++]=range;
                return true;
            }
        }
        auto bytes=bank.try_write_extent(range.address,range.bytes);
        if(!bytes && (!world.retained_render_extent ||
           !(bytes=bank.try_read_view(range.address,range.bytes)) ||
           !world.retained_render_extent(bank,range)))return false;
        if(bytes->size()!=range.bytes || !disjoint(*bytes))return false;
        backing[used]=*bytes;
        writes[used++]=range;return true;
    }
    std::span<const std::byte> input(std::uint64_t at,std::size_t bytes) const {
        if(at>UINT32_MAX || !separate({std::uint32_t(at),bytes}))return {};
        const auto view=bank.try_read_view(std::uint32_t(at),bytes);
        return view && view->size()==bytes && disjoint(*view)?*view:ByteView{};
    }
    static std::uint32_t word(std::span<const std::byte> data,unsigned offset) {
        std::uint32_t value;std::memcpy(&value,data.data()+offset,4);return value;
    }
    bool eligible(const SourceModelResourceWorld& w,std::uint32_t tag,std::uint32_t m,
        std::int8_t group,std::uint32_t selected,std::uint32_t count,bool cache,PaletteLayout& layout) {
        if(cache) {
            // The resident branch of TU1.5 130980 only writes a 24-byte
            // record's age. A pending request may publish or call services.
            constexpr auto owner=SourceGeometryResourceGlobals::title_update_1_5().physical;
            const auto root=input(owner,4);
            if(root.empty())return false;
            const auto physical=word(root,0);
            const auto cache_fields=input(physical,0x68);
            if(cache_fields.empty())return false;
            const auto pool=word(cache_fields,0x64);
            const auto fields=input(pool,0x48);
            if(fields.empty() || word(fields,0x20)!=512 || word(fields,0x24)!=24 ||
               !writable({word(fields,0x44),512u*24u}) || !separate({owner,4}) ||
               !separate({physical,0x68}) || !separate({pool,0x48}) ||
               !disjoint(root) || !disjoint(cache_fields) || !disjoint(fields))return false;
        }
        if(!disjoint(layout.world))return false;
        const auto entry=input(std::uint64_t(w.banks.tag_table)+(tag&65535u)*16+8,4);
        const auto model=input(m,0x50);
        if(entry.empty() || word(entry,0)!=m || model.empty() || word(model,0x48)!=count || group<0)return false;
        layout.binds=input(word(model,0x4c),count*96u);
        if(layout.binds.empty())return false;
        const auto compounds=input(std::uint64_t(word(model,0x38))+unsigned(group)*12u,12);
        if(compounds.empty())return false;
        const auto extra=word(compounds,4);
        if(extra>256u-count)return false;
        if(extra) {
            layout.compounds=input(word(compounds,8),extra*16u);
            if(layout.compounds.empty())return false;
        }
        const auto regions=word(model,0x1c);
        if(regions>16)return false;
        const auto choices=input(selected,regions);
        if(regions && choices.empty())return false;
        auto& shape=layout.shape;
        shape.nodes=count;shape.extra=extra;shape.regions=regions;shape.group=group;
        shape.compact=(word(model,4)&4u)!=0;
        auto matrices=layout.base();
        for(unsigned r=0;r<regions;++r) {
            const auto section=shape.sections[r]=std::to_integer<std::uint8_t>(choices[r]);
            if(section==255)continue;
            const auto address=std::uint64_t(word(model,0x28))+section*0x5cu;
            const auto row=input(address,0x5c);
            if(row.empty() || (cache && (row[0x56]==std::byte{} || (word(row,0x58)&65535u)>=512)))return false;
            const auto at=word(row,0x34);
            const auto resident=input(at,0x6c);
            if(!at || resident.empty())return false;
            const auto mapped=word(resident,0x64);
            if(mapped>256u-matrices)return false;
            layout.headers[r]=std::uint32_t(address)+0x38;
            shape.lengths[r]=std::uint8_t(mapped);
            if(mapped) {
                layout.maps[r]=input(word(resident,0x68),mapped);
                if(layout.maps[r].empty())return false;
            } else shape.fallback[r]=std::to_integer<std::uint8_t>(row[0x24]);
            matrices+=mapped;
        }
        if(68u+48u*matrices>writes[1].bytes)return false;
        layout.matrices=matrices;
        return true;
    }
};
}
std::int32_t source_model_skin_node_bank(std::uint32_t model,std::uint32_t nodes,
    std::uint32_t output,const SourceModelResourceWorld& w) {
    NodeOutput dst{w};
    return skin_bank(model,nodes,output,dst);
}
void source_model_geometry_node_bank(std::uint32_t owner,std::uint32_t model,
    std::uint32_t nodes,std::uint32_t selected,std::int32_t lod,
    std::uint32_t first_person,std::uint32_t output,const SourceModelNodeWorld& world) {
    source_model_geometry_node_bank(owner,model,nodes,selected,lod,first_person,output,world,world.memory,0);
}
namespace {
void build_palette(std::uint32_t model,std::uint32_t m,std::int8_t group,std::uint32_t nodes,
    std::uint32_t selected,std::uint32_t output,const SourceModelNodeWorld& world,
    const SourceModelResourceWorld& w,std::size_t allocation_bytes,std::span<const Transform> render_nodes) {
    const bool compact=(read<std::uint8_t>(w,m+4)&4)!=0;
    NodeOutput dst{w,render_nodes};
    dst.stores.begin(world.native_stores,output,allocation_bytes);
    put(dst,output+2,read<std::uint16_t>(w,m+0x1c));
    // Compact palettes have a private255-matrix bank. Ordinary palettes use
    // the current output directly, including already appended region nodes.
    std::array<Matrix,255> local;std::uint32_t initialized=0;
    std::int32_t count;
    if(compact) {
        count=read<std::int32_t>(w,m+0x48);
        for(std::int32_t i=0;i<count;++i) {
            if(i>=255)throw FormatError("source compact node bank exceeds255 nodes");
            local[unsigned(i)]=skin(dst,nodes+std::uint32_t(i)*52,
                read<std::uint32_t>(w,m+0x4c)+std::uint32_t(i)*96+0x28,unsigned(i));
            ++initialized;count=read<std::int32_t>(w,m+0x48);
        }
        count=read<std::int32_t>(w,m+0x48);
    } else count=skin_bank(model,nodes,output+0x44,dst);
    if(count>256)throw FormatError("source node bank invalid signed base count");
    const auto group_at=read<std::uint32_t>(w,m+0x38)+std::uint32_t(std::int32_t(group))*12;
    const auto get=[&](std::uint32_t index) {
        if(compact) {
            if(index>=initialized)throw FormatError("source compact node reads uninitialized matrix");
            return local[index];
        }
        return read<Matrix>(w,output+0x44+index*48);
    };
    for(std::uint32_t i=0;std::bit_cast<std::int32_t>(i)<read<std::int32_t>(w,group_at+4);++i) {
        const auto at=read<std::uint32_t>(w,group_at+8)+i*16;
        Matrix matrix{};float total=0;
        for(unsigned j=0;j<4;++j) {
            const auto index=read<std::uint8_t>(w,at+j);if(index==255)break;
            const float weight=j<3?read<float>(w,at+4+j*4):1.f-total;
            const auto prior=get(index);
            for(unsigned k=0;k<12;++k)matrix[k]=prior[k]*weight+matrix[k];
            total=weight+total;
        }
        if(count<0 || count>= (compact?255:256))throw FormatError("source compound node bank exceeds capacity");
        if(compact){local[unsigned(count)]=matrix;++initialized;}
        else put(dst,output+0x44+std::uint32_t(count)*48,matrix);
        ++count;
    }
    if(read<std::uint8_t>(w,m+4)&4) {
        if(!initialized)throw FormatError("source compact node bank lacks first matrix");
        put(dst,output+0x44,local[0]);count=1;
    }
    put(dst,output,std::uint16_t(count));
    for(std::uint32_t region=0;std::bit_cast<std::int32_t>(region)<read<std::int32_t>(w,m+0x1c);++region) {
        if(region>=16)throw FormatError("source node bank region count exceeds16");
        const auto range=output+4+region*4;
        const auto section=read<std::uint8_t>(w,selected+region);
        if(section==255) {put<std::uint16_t>(dst,range,0);put<std::uint16_t>(dst,range+2,0);continue;}
        const auto at=read<std::uint32_t>(w,m+0x28)+std::uint32_t(section)*0x5c;
        std::uint32_t resident=0;
        if(!world.resource_cache_present)resident=read<std::uint32_t>(w,at+0x34);
        else {
            dst.stores.close();
            if(!w.banks.request)throw FormatError("source node resource publication owner absent");
            if(w.banks.request(0,at+0x38))resident=read<std::uint32_t>(w,at+0x34);
        }
        // A failed source request dereferences a null resident bank. Reject
        // that undefined native input rather than invent a fallback palette.
        if(!resident)throw FormatError("source node map resident bank absent");
        if(read<std::int32_t>(w,resident+0x64)>0) {
            // After publication the same arena address can have a different
            // backing. Revalidate for the map and keep the ordered DWORD
            // copies, including source/destination aliases.
            if(world.resource_cache_present)
                dst.stores.begin(world.native_stores,output,allocation_bytes);
            const auto map=read<std::uint32_t>(w,resident+0x68);
            put(dst,range,std::uint16_t(count));put(dst,range+2,read<std::uint16_t>(w,resident+0x64));
            for(std::uint32_t i=0;std::bit_cast<std::int32_t>(i)<read<std::int32_t>(w,resident+0x64);++i) {
                if(count>=256)throw FormatError("source mapped node bank exceeds256 nodes");
                const auto index=read<std::uint8_t>(w,map+i);
                if(compact)put(dst,output+0x44+std::uint32_t(count)*48,get(index));
                else for(unsigned k=0;k<12;++k)put(dst,output+0x44+std::uint32_t(count)*48+k*4,
                    read<std::uint32_t>(w,output+0x44+std::uint32_t(index)*48+k*4));
                ++count;
            }
        } else {
            put<std::uint16_t>(dst,range,0);put(dst,range+2,std::uint16_t(read<std::uint8_t>(w,at+0x24)));
            if(!read<std::uint16_t>(w,range+2)) {
                const auto n=read<std::int32_t>(w,m+0x48);
                put(dst,range+2,std::uint16_t(std::min(n,40)));
            }
        }
    }
}
struct RenderNodeCounts {
    std::uint64_t direct{},nodes{},physical{},no_input{},ranges{},policy{};
    std::uint64_t builds{},hits{},hit_nodes{},hit_mapped{},hit_secondary{},changed_pose{};
    ~RenderNodeCounts() {
        std::fprintf(stderr,"Render node inputs direct=%llu nodes=%llu physical=%llu no_input=%llu ranges=%llu policy=%llu\n",
            (unsigned long long)direct,(unsigned long long)nodes,(unsigned long long)physical,
            (unsigned long long)no_input,(unsigned long long)ranges,(unsigned long long)policy);
        std::fprintf(stderr,"Retained model palettes builds=%llu hits=%llu hit_nodes=%llu hit_mapped=%llu secondary_hits=%llu changed_pose=%llu\n",
            (unsigned long long)builds,(unsigned long long)hits,(unsigned long long)hit_nodes,
            (unsigned long long)hit_mapped,(unsigned long long)hit_secondary,(unsigned long long)changed_pose);
    }
};
RenderNodeCounts* render_node_counts() {
    static const bool enabled=[]{
        const auto* value=std::getenv("HALO2_RENDER_NODE_INPUT_STATS");
        return value && *value && *value!='0';
    }();
    if(!enabled)return nullptr;
    thread_local RenderNodeCounts stats;
    return &stats;
}
#if defined(__x86_64__) || defined(_M_X64)
// 4B5C0 calls 13A2E0 for different arenas, passes and views. Retain only
// self-contained matrix rows. No pointer, ordinal, resource age, context
// stamp, construction scratch or allocation token survives a visit.
struct RetainedPalette {
    PalettePlan::Shape shape;
    std::unique_ptr<std::byte[]> storage;
    std::size_t capacity{};
    unsigned before{},after{};
    bool busy{};
    const std::byte* match(const PaletteLayout& layout,unsigned control,RenderNodeCounts* stats)const {
        // All exceptions are masked. An inherited sticky bit must also
        // be present now; extra caller bits will survive the computation.
        if(!before || (before&~63u)!=(control&~63u) || (before&~control) || shape!=layout.shape)
            return nullptr;
        const auto* cursor=storage.get();
        if(!layout.inputs([&](ByteView bytes) {
            if(std::memcmp(cursor,bytes.data(),bytes.size()))return false;
            cursor+=bytes.size();return true;
        })) {
            if(stats && cursor==storage.get())++stats->changed_pose;
            return nullptr;
        }
        return cursor;
    }
    std::byte* prepare(const PaletteLayout& layout) {
        if(!layout.self_contained())return nullptr;
        std::size_t bytes=layout.matrices*48u;
        layout.inputs([&](ByteView v){bytes+=v.size();return true;});
        if(bytes>capacity) {
            const auto saved=errno;
            std::unique_ptr<std::byte[]> replacement(new(std::nothrow) std::byte[bytes]);
            errno=saved;
            if(!replacement)return nullptr;
            storage=std::move(replacement);
            capacity=bytes;
        }
        before=0;
        shape=layout.shape;
        auto* cursor=storage.get();
        layout.inputs([&](ByteView v){
            std::memcpy(cursor,v.data(),v.size());cursor+=v.size();return true;
        });
        return cursor;
    }
    void publish(const PalettePlan& layout,std::uint32_t output,const SourceModelNodeWorld& world,
        const SourceModelResourceWorld& w,const std::byte* matrices,unsigned control)const {
        NodeOutput dst{w};
        const auto& s=layout.shape;
        put(dst,output+2,std::uint16_t(s.regions));
        unsigned count=layout.base();
        for(unsigned i=0;i<count;++i)
            put_bytes(dst,output+0x44+i*48,{matrices+i*48,48});
        if(after&~control)_mm_setcsr(after|control);
        put(dst,output,std::uint16_t(count));
        for(unsigned r=0;r<s.regions;++r) {
            const auto range=output+4+r*4;
            if(s.sections[r]==255) {
                put<std::uint16_t>(dst,range,0);put<std::uint16_t>(dst,range+2,0);
                continue;
            }
            if(world.resource_cache_present) {
                if(!w.banks.request)throw FormatError("source node resource publication owner absent");
                if(!w.banks.request(0,layout.headers[r]))throw FormatError("source node map resident bank absent");
            }
            if(!s.lengths[r]) {
                put<std::uint16_t>(dst,range,0);put<std::uint16_t>(dst,range+2,s.fallback[r]);
                if(!s.fallback[r])put<std::uint16_t>(dst,range+2,std::min(s.nodes,40u));
                continue;
            }
            put(dst,range,std::uint16_t(count));put<std::uint16_t>(dst,range+2,s.lengths[r]);
            // Noncompact maps issue twelve ordered DWORD stores per row.
            const unsigned width=s.compact?48u:4u;
            const auto end=count+s.lengths[r];
            for(unsigned at=count*48;at<end*48;at+=width)
                put_bytes(dst,output+0x44+at,{matrices+at,width});
            count=end;
        }
    }
};
RetainedPalette* retained_palette(std::uint32_t owner) {
    static const bool reference=[] {
        for(const auto* name:{"HALO2_REFERENCE_RETAINED_MODEL_PALETTES","HALO2_REFERENCE_MODEL_PALETTE_REUSE"}) {
            const auto* value=std::getenv(name);
            if(value && *value)return true;
        }
        return false;
    }();
    if(reference)return nullptr;
    // At most 128 payloads per executor. Storage grows to fit actual models.
    static thread_local std::array<RetainedPalette,128> entries;
    return &entries[(owner*2654435761u)>>25];
}
// Compare or copy only in the same read-only block as range admission.
// A policy refusal, nested visit, failed request or other exceptional exit
// cannot turn a partially built palette into the next frame's source.
struct PaletteVisit {
    RetainedPalette* slot{};
    unsigned control{};
    const std::byte* hit{};
    std::byte* pending{};
    PaletteVisit(const PaletteLayout& layout,RenderNodeCounts* stats) {
        control=_mm_getcsr();
        if((control&0x1f80u)!=0x1f80u)return;
        auto* entry=retained_palette(layout.shape.owner);
        if(!entry || entry->busy)return;
        slot=entry;slot->busy=true;
        hit=slot->match(layout,control,stats);
        if(!hit)pending=slot->prepare(layout);
    }
    ~PaletteVisit(){if(slot)slot->busy=false;}
    void finish(const SourcePhysicsContactMemory& bank,std::uint32_t output,unsigned count)const {
        if(!pending)return;
        const unsigned terminal=_mm_getcsr();
        if((terminal&~63u)!=(control&~63u) || (control&~terminal))return;
        const auto rows=bank.try_read_view(output+0x44,count*48u);
        if(!rows || rows->size()!=count*48u)return;
        std::memcpy(pending,rows->data(),rows->size());
        slot->before=control;slot->after=terminal;
    }
};
#endif
}
void source_model_geometry_node_bank(std::uint32_t owner,std::uint32_t model,
    std::uint32_t nodes,std::uint32_t selected,std::int32_t lod,
    std::uint32_t first_person,std::uint32_t output,const SourceModelNodeWorld& world,
    const SourceModelResourceWorld& w,std::size_t allocation_bytes) {
    const auto m=metadata(w,model);
    const auto group=read<std::int8_t>(w,m+std::uint32_t(lod)+0x3c);
    const bool ordinary=!(first_person&255u) && owner!=0xffffffffu;
    if(ordinary)nodes=deferred(owner,selected,nodes,world,w);
    std::shared_ptr<void> presented;
    if(!(first_person&255u) && world.presented_world_nodes) {
        const auto count=read<std::uint32_t>(w,m+0x48);
        auto* stats=ordinary?render_node_counts():nullptr;
        if(ordinary && world.render_world_nodes && world.with_render_nodes && w.direct_memory &&
           (!world.observed_world_nodes || world.observed_render_nodes) && count && count<=256 &&
           nodes && output && allocation_bytes && allocation_bytes<=68u+48u*256u) {
            const auto input=world.render_world_nodes(owner,model,count);
            const auto rows=input.nodes();
            RenderNodeRanges ranges{*w.direct_memory,world};
            PaletteLayout layout;
            layout.world=std::as_bytes(rows);
            layout.shape.owner=owner;layout.shape.model=model;layout.shape.lod=lod;
            if(rows.size()!=count) {
                if(stats)++stats->no_input;
            } else if(!ranges.writable({nodes,rows.size_bytes()}) ||
                // Ordinary compound/map indices also read prior palette slots.
                !ranges.separate({output,68u+48u*256u}) ||
                !ranges.writable({output,allocation_bytes}) ||
                !ranges.eligible(w,model,m,group,selected,count,world.resource_cache_present,layout)) {
                if(stats)++stats->ranges;
            } else {
#if defined(__x86_64__) || defined(_M_X64)
                PaletteVisit visit(layout,stats);
#endif
                const auto direct=[&] {
                    if(world.observed_world_nodes)world.observed_render_nodes(owner,input);
                    // The live owner already excludes policy changes through
                    // the last resident age write. Do not nest a write lease.
#if defined(__x86_64__) || defined(_M_X64)
                    const bool same_control=_mm_getcsr()==visit.control;
                    if(visit.hit && same_control) {
                        visit.slot->publish(layout,output,world,w,visit.hit,visit.control);
                        if(stats) {
                            ++stats->hits;stats->hit_nodes+=count;
                            stats->hit_mapped+=layout.matrices-layout.base();
                            stats->hit_secondary+=!world.observed_world_nodes;
                        }
                        return;
                    }
#endif
                    build_palette(model,m,group,nodes,selected,output,world,w,0,rows);
#if defined(__x86_64__) || defined(_M_X64)
                    if(same_control)visit.finish(*w.direct_memory,output,layout.matrices);
#endif
                    if(stats)++stats->builds;
                };
                if(world.with_render_nodes(*w.direct_memory,std::span(ranges.writes).first(ranges.used),
                    [&]{direct();})) {
                    if(stats){++stats->direct;stats->nodes+=count;}
                    return;
                }
                if(stats)++stats->policy;
            }
        }
        presented=world.presented_world_nodes(owner,model,nodes,count);
        if(stats)++stats->physical;
    }
    if(ordinary && world.observed_world_nodes)
        world.observed_world_nodes(owner,nodes,read<std::int32_t>(w,m+0x48));
    build_palette(model,m,group,nodes,selected,output,world,w,allocation_bytes,{});
}
}
