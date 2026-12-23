#pragma once
#include "gameplay/objects/native_tu15_frame_node_chain.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>

namespace halo2::native_frame_nodes {
struct Owner {
    SourceRuntimeMemory &memory;
    const SourceRuntimeWriteSerial &serial;
    const SourceRuntimeNativeWriteLease &placement;
    const void *journal;
    const void *receipts;
    bool (*clear)(const void *,Word,std::size_t);
};

struct Counts {
    RotationCounts rotations;
    unsigned long long chains{},nodes{},stores{},declined{};
    unsigned long long defaults{},orientations{},orientation_stores{};
    unsigned long long tracks{},channels{},codec_stores{};
    unsigned long long direct_chains{},direct_nodes{},direct_stores{};
    unsigned long long bounds{},bounds_stores{},bounds_declined{};
    ~Counts() {
        std::fprintf(stderr,"Native node chains: chains=%llu nodes=%llu stores=%llu declined=%llu "
                     "defaults=%llu orientations=%llu orientation_stores=%llu "
                     "tracks=%llu channels=%llu codec_stores=%llu "
                     "direct_chains=%llu direct_nodes=%llu direct_stores=%llu "
                     "bounds=%llu bounds_stores=%llu bounds_declined=%llu "
                     "codec_normalized=%llu codec_products=%llu codec_interpolated=%llu\n",
                     chains,nodes,stores,declined,defaults,orientations,orientation_stores,
                     tracks,channels,codec_stores,direct_chains,direct_nodes,direct_stores,
                     bounds,bounds_stores,bounds_declined,rotations.normalized,rotations.products,rotations.interpolated);
    }
};

inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counters;
    return &counters;
}

// The per-channel bitmaps and codec state are fixed TU1.5 globals. Only
// temporarily redirected, fully overwritten fields qualify here. End the
// window before ordinary writes, including the four intervening words.
template<Word Begin,Word Length,class Emit>
inline bool codec_fields(const void *context, Emit emit) {
    static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_CODEC_SETUP")!=nullptr;
    if(reference || std::endian::native!=std::endian::little)return false;
    const auto &owner=*static_cast<const Owner *>(context);
    if(!owner.journal || !owner.receipts || !owner.clear(owner.receipts,Begin,Length))return false;
    SourceRuntimeNativeWriteWindow writes(owner.memory,{Begin,Length},owner.serial,
        std::array{owner.receipts,owner.journal},
        SourceRuntimeNativeWriteWindow::WithinRenderFields{owner.placement,owner.journal});
    if(!writes)return false;
    if(!emit(writes,Begin))std::terminate();
    detail::SourceRuntimeRenderFields::record_direct(owner.memory,writes.writes()-1);
    if(auto *stats=counts()) {
        if constexpr(Begin==0x56e000u)++stats->tracks;
        else ++stats->channels;
        stats->codec_stores+=writes.writes();
    }
    return true;
}

inline bool clear_tracks(const void *context) {
    return codec_fields<0x56e000u,0x58u>(context,[](auto &writes,Word base) {
        return writes.store_words(base,std::array<Word,22>{});
    });
}

inline bool store_channel(SourceRuntimeNativeWriteWindow& writes,const CodecChannel &c) {
    constexpr Word base=0x510f30u;
    const std::array flag{std::byte(c.flag)};
    // Original order. The final flag is a byte, not a padded dword.
    return writes.store_words(base+0x28u,std::array{c.entry,c.mask}) &&
           writes.store_words(base+0x34u,std::array<Word,3>{}) &&
           writes.store_words(base+0x20u,std::array{0x3f800000u}) &&
           writes.store_words(base+0x14u,std::array{c.index,c.index,0u}) &&
           writes.store_words(base+0x24u,std::array{c.animation}) &&
           writes.store_words(base+0x30u,std::array{0u}) &&
           writes.store_words(base+0x40u,std::array{0u,0u,0u,c.orientations}) &&
           writes.store(base+0x50u,flag);
}

inline bool reset_channel(const void *context,const CodecChannel &c) {
    return codec_fields<0x510f30u+0x14u,0x3du>(context,[&](auto &writes,Word) {
        return store_channel(writes,c);
    });
}

// 1707A0 initializes a private orientation palette from the model's
// authored nodes. A preceding placement or palette claim can already have
// materialized the page. A cold page, alias, watch, stack or persistent
// resource remains on the ordered path.
inline bool defaults(const void *context,Word model,Word output,Word count) {
    static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_DEFAULT_ORIENTATIONS")!=nullptr;
    if(reference || count<4 || count>256 || std::endian::native!=std::endian::little)return false;
    const auto &owner=*static_cast<const Owner *>(context);
    auto &bank=owner.memory;
    using Fields=detail::SourceRuntimeRenderFields;
    const auto length=count*sizeof(Orientation);
    const auto end=std::uint64_t(output)+length;
    if(!owner.journal || !owner.receipts || end>0xfffe0000u || model>0xfffe0000u-0x50u ||
       length>4096u-(output&4095u) || !owner.clear(owner.receipts,output,length))return false;
    const auto inputs=[&](Word at,std::size_t size) -> Bytes {
        const auto last=std::uint64_t(at)+size;
        if(last>0xfffe0000u || (at<end && last>output))return {};
        return bank.try_read_view(at,size).value_or(Bytes{});
    };
    const auto descriptor=inputs(model+0x48u,8);
    if(descriptor.empty())return false;
    std::array<Word,2> nodes;
    std::memcpy(nodes.data(),descriptor.data(),8);
    if(nodes[0]!=count)return false;
    const auto records=inputs(nodes[1],count*0x60u);
    if(records.empty())return false;
    SourceRuntimeNativeWriteWindow writes(bank,{output,length},owner.serial,
        std::array{owner.receipts,owner.journal},
        SourceRuntimeNativeWriteWindow::WithinRenderFields{owner.placement,owner.journal});
    if(!writes)return false;
    for(Word i=0;i<count;++i) {
        const auto row=records.subspan(i*0x60u,0x60u);
        Orientation local;
        std::memcpy(local.data(),row.data()+0x18u,16);
        std::memcpy(local.data()+4,row.data()+0x0cu,12);
        local[7]=0x3f800000u;
        if(!writes.store_words(output+i*sizeof(Orientation),local))std::terminate();
    }
    // capture_fields has counted the first claim.
    Fields::record_direct(bank,writes.writes()-1);
    if(auto *stats=counts()) {
        ++stats->defaults;
        stats->orientations+=count;
        stats->orientation_stores+=writes.writes();
    }
    return true;
}

// BFF20 follows the rebuild while the root is detached. The three
// spheres are adjacent and fully overwritten. The placement's journal
// must still own the precise output page, including its direct pointer.
// Require ordinary indexed inputs so even a failed preflight cannot
// request a delayed child, touch a partial page or call a read adapter.
inline bool bounds(const void *context,Word body,Word definition,Word nodes,Word mxcsr,ComposeBounds compose) {
    static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_BOUNDS")!=nullptr;
    auto* stats=counts();
    const auto refuse=[&] {if(stats)++stats->bounds_declined;return false;};
    constexpr Word limit=0xfffe0000u,bytes=0x30u;
    if(reference || std::endian::native!=std::endian::little || body>limit-0x118u || !compose)return refuse();
    const auto& owner=*static_cast<const Owner*>(context);
    auto& bank=owner.memory;
    const Word output=body+0x30u;
    if(!owner.journal || !owner.receipts || !owner.clear || !owner.clear(owner.receipts,output,bytes) ||
       !bank.direct_page(output,bytes))return refuse();
    BoundsInput input;
    {
        const auto target=bank.try_write_extent(output,bytes);
        if(!target)return refuse();
        const auto load=[&](Word address,auto& data) {
            constexpr auto size=sizeof(data);
            if(address>limit-size || (address<output+bytes && address+size>output) ||
               !bank.direct_page(address,size))return false;
            const auto view=bank.try_read_view(address,size);
            if(!view)return false;
            const std::less<const std::byte*> before;
            if(before(view->data(),target->data()+bytes) && before(target->data(),view->data()+size))
                return false;
            std::memcpy(&data,view->data(),size);
            return true;
        };
        if(!load(definition,input.definition) || !load(nodes,input.node) || !load(body+0xa0u,input.scale))
            return refuse();
    }
    // COMISS/UCOMISS on denormals or NaNs can set caller flags. Only
    // normal finite numbers and signed zeros allow bit comparisons here.
    const auto ordinary=[](Word bits) {
        const auto magnitude=bits&0x7fffffffu;
        return !magnitude || (magnitude>=0x00800000u && magnitude<0x7f800000u);
    };
    if(!ordinary(input.node[0]) || !ordinary(input.definition[8]))return refuse();
    SourceRuntimeNativeWriteWindow writes(bank,{output,bytes},owner.serial,
        std::array{owner.receipts,owner.journal},
        SourceRuntimeNativeWriteWindow::WithinRenderFields{owner.placement,owner.journal});
    if(!writes)return refuse();
    const auto result=compose(input,mxcsr);
    if(!writes.store_words(output,result.model) || !writes.store_words(output+0x20u,result.secondary) ||
       !writes.store_words(output+0x10u,result.partition))std::terminate();
    detail::SourceRuntimeRenderFields::record_direct(bank,writes.writes()-1u);
    if(stats) {
        ++stats->bounds;
        stats->bounds_stores+=writes.writes();
    }
    return true;
}

// Only BF0C0's original private write window can publish a deferred
// program. Any earlier borrower, driven descendant or exceptional
// quaternion keeps the eager path, including its exact serial delta.
struct NodeOutput {
private:
    friend bool build(const void *,const Chain &,void *,Build);
    using Fields=detail::SourceRuntimeRenderFields;
    using Program=detail::SourceRenderNodeProgram;
    static bool emit(SourceRuntimeNativeWriteWindow& writes,const Chain& c,const Views& data,
                     void *math,Build writer) {
        static const bool reference=std::getenv("HALO2_REFERENCE_DIRECT_PLACEMENT_MATRICES")!=nullptr;
        if(!reference && writer.direct && Fields::write_node_output(writes,c.nodes,data.matrices,
            [&](std::span<std::byte> output) noexcept {
                return writer.direct(math,c,data,output);
            }))return true;
        writer.stores(math,c,data,writes);
        return false;
    }
    static unsigned open(SourceRuntimeMemory& bank,const Chain& c) noexcept {
        if(!c.compose || c.count>Program::max_children+1u)return 0;
        return Fields::open_node_output(bank,c.nodes,c.count*sizeof(Matrix));
    }
    static bool submit(SourceRuntimeMemory& bank,unsigned index,SourceRuntimeNativeWriteWindow& writes,
                       const Chain& c,const Views& data) noexcept {
        if(!index || !c.compose || c.count<2 || c.count>Program::max_children+1u ||
           data.epsilon!=0x38d1b717u)return false;
        std::array<Program::Child,Program::max_children> children;
        for(unsigned i=1;i<c.count;++i) {
            if(c.driven(i) || data.parent[i]>=i)return false;
            auto& child=children[i-1];
            child.parent=data.parent[i];
            std::memcpy(&child.local,data.orientations.data()+i*sizeof(Orientation),sizeof(Orientation));
            // A finite component in [0.25,2] and no larger component
            // prove 144CF0 takes the nonzero branch under every rounding
            // and denormal policy. No FP instruction is speculated here.
            Word largest=0;
            for(unsigned j=0;j<4;++j)largest=std::max(largest,child.local[j]&0x7fffffffu);
            if(largest<0x3e800000u || largest>0x40000000u)return false;
        }
        Program::Root root{{},c.mxcsr,data.epsilon};
        std::memcpy(&root.matrix,data.matrices.data(),sizeof(Matrix));
        return Fields::submit_node_output(bank,index,writes,c.compose,root,
            std::span(children).first(c.count-1u));
    }
};

inline bool build(const void *context, const Chain &c, void *math, Build emit) {
    auto *stats=counts();
    const auto refuse = [&] { if (stats) ++stats->declined; return false; };
    const auto &owner = *static_cast<const Owner *>(context);
    auto &bank = owner.memory;
    using Fields = detail::SourceRuntimeRenderFields;
    if (std::endian::native != std::endian::little || c.count < 2 || c.count > 256 ||
        !owner.journal || !owner.receipts) return refuse();
    const auto length = c.count*sizeof(Matrix);
    if (std::uint64_t(c.nodes)+length>0xfffe0000u || !Fields::prepare_owned(bank,c.nodes,length) ||
        !owner.clear(owner.receipts,c.nodes,length))
        return refuse();

    // The output can be unaligned or span pages. Reject aliases with
    // inputs that the scalar routine reloads following each matrix.
    const auto readable = [&](Word at,std::size_t size) {
        const auto end = std::uint64_t(at)+size;
        return end<=0xfffe0000u && (at>=c.nodes+length || end<=c.nodes);
    };
    const auto view = [&](Word at,std::size_t size) -> Bytes {
        if (!readable(at,size)) return {};
        return bank.try_read_view(at,size).value_or(Bytes{});
    };
    if (c.model > 0xfffe0000u-0x50u) return refuse();
    const auto model = view(c.model+0x48,8);
    const auto initialized = view(c.initialized,1);
    const auto epsilon = view(c.epsilon,4);
    const auto size = c.count*sizeof(Orientation);
    if (!readable(c.orientations,size)) return refuse();
    auto rotations = view(c.orientations,size);
    if (model.empty() || initialized.empty() || (initialized[0]&std::byte{1})==std::byte{} ||
        epsilon.empty()) return refuse();
    // Orientations may begin on the final page of the private matrix
    // bank and finish on a page still owned by the input. Gather only
    // already readable pieces. Never create pages to satisfy a borrow.
    std::array<std::byte,256*sizeof(Orientation)> snapshot;
    if (rotations.empty()) {
        for (std::size_t offset=0;offset<size;) {
            const auto at=c.orientations+Word(offset);
            const auto n=std::min<std::size_t>(4096u-(at&4095u),size-offset);
            const auto part=bank.try_read_view(at,n);
            if (!part) return refuse();
            std::memcpy(snapshot.data()+offset,part->data(),n);
            offset+=n;
        }
        rotations=Bytes(snapshot).first(size);
    }
    const auto word = [](const std::byte *bytes) {
        Word value;
        std::memcpy(&value,bytes,4);
        return value;
    };
    if (word(model.data()) != c.count) return refuse();
    const auto records = view(word(model.data()+4),c.count*0x60u);
    const auto pending=NodeOutput::open(bank,c);
    const auto matrices = bank.try_write_extent(c.nodes,length);
    if (records.empty() || !matrices) return refuse();
    Views data{rotations,*matrices,{},word(epsilon.data())};
    Word selected=0;
    for (Word i=1;i<c.count;++i) {
        if (c.driven(i)) continue;
        std::memcpy(&data.parent[i],records.data()+i*0x60u+4,2);
        if (data.parent[i]>=i) return refuse();
        ++selected;
    }
    if (!selected) return true;
    // Only the journal that already owns every destination byte and
    // the checked receipt observer are inert. All other registrations
    // require the original per-store sequence.
    SourceRuntimeNativeWriteWindow writes(bank,{c.nodes,length},owner.serial,
        std::array{owner.receipts,owner.journal},SourceRuntimeNativeWriteWindow::WithinCall{owner.placement});
    if (!writes) return refuse();
    const bool delayed=pending && NodeOutput::submit(bank,pending,writes,c,data);
    const bool direct=!delayed && NodeOutput::emit(writes,c,data,math,emit);
    Fields::record_direct(bank,writes.writes());
    if (stats) {
        ++stats->chains;
        stats->nodes+=selected;
        stats->stores+=writes.writes();
        if(direct) {
            ++stats->direct_chains;
            stats->direct_nodes+=selected;
            stats->direct_stores+=writes.writes();
        }
    }
    return true;
}

class Scope {
    const Provider *prior = Provider::current;
    Owner owner;
    Provider local{&owner.memory,&owner,build,defaults,clear_tracks,reset_channel,bounds};
public:
    explicit Scope(Owner current) : owner(current) {
        static const bool reference = [] {
            for (const auto *key : {"HALO2_REFERENCE_FRAME_NODE_CHAIN", "HALO2_REFERENCE_NODE_ORIENTATION_MATH",
                                    "HALO2_REFERENCE_NODE_ORIENTATION_READS", "HALO2_REFERENCE_NODE_MATRIX_READS",
                                    "HALO2_REFERENCE_NODE_MATRIX_PRODUCT", "HALO2_VERIFY_NODE_REBUILD"})
                if (const auto *v=std::getenv(key); v && *v) return true;
            return false;
        }();
        if(auto* c=counts())local.rotations=&c->rotations;
        Provider::current = reference ? nullptr : &local;
    }
    ~Scope() { Provider::current = prior; }
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
};
} // namespace halo2::native_frame_nodes
