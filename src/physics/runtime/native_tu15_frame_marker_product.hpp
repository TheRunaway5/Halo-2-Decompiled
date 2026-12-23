#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif

#include "gameplay/weapons/native_tu15_frame_marker.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>

namespace halo2::native_frame_gather {
using Owner=native_frame_tick::Owner;
using Word=std::uint32_t;
using Range=SourceRuntimeNativeWriteRange;
using Window=SourceRuntimeNativeWriteWindow;
using Bytes=std::span<const std::byte>;
inline constexpr Word transform_size=0x34u;

struct Counts {
    std::uint64_t batches{},products{},skips{},markers{},rotations{},policy{},bounds{},aliases{},writes{};
    std::uint64_t world_markers{},world_fields{};
    ~Counts() {
        std::fprintf(stderr,"Native matrix gather: batches=%llu products=%llu skips=%llu markers=%llu "
            "rotations=%llu policy=%llu bounds=%llu aliases=%llu writes=%llu world_markers=%llu world_fields=%llu\n",
            (unsigned long long)batches,(unsigned long long)products,(unsigned long long)skips,
            (unsigned long long)markers,(unsigned long long)rotations,(unsigned long long)policy,(unsigned long long)bounds,
            (unsigned long long)aliases,(unsigned long long)writes,(unsigned long long)world_markers,
            (unsigned long long)world_fields);
    }
};
inline Counts *metrics() {
    static const bool measure=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!measure)return nullptr;
    thread_local Counts total;
    return &total;
}

// Addresses are valid only through the current synchronous call. Compare
// actual backing too, so a second mapping cannot alias a later source.
inline Bytes view(const SourceRuntimeMemory &bank,std::uint64_t at,Word bytes) {
    if(at+bytes>(1ull<<32))return {};
    return bank.try_read_view(Word(at),bytes).value_or(Bytes{});
}
inline bool overlaps(Bytes a,Bytes b) {
    const auto x=reinterpret_cast<std::uintptr_t>(a.data());
    const auto y=reinterpret_cast<std::uintptr_t>(b.data());
    return x<y+b.size() && y<x+a.size();
}
inline Word load(const std::byte *p) {
    Word result;
    std::memcpy(&result,p,sizeof(result));
    return result;
}
struct Product {
    Window &window;
    static Word rd(Word,const std::byte *p,unsigned) { return load(p); }
    static __m128 half(Word,const std::byte *p,__m128 v,unsigned offset) {
        std::memcpy(reinterpret_cast<std::byte*>(&v)+offset,p,8);
        return v;
    }
    void st(Word,Word address,unsigned bytes,std::uint64_t bits) {
        if(!window.store(address,std::as_bytes(std::span(&bits,1)).first(bytes)))std::terminate();
    }
    void word(Word address,Word bits) { st(0,address,4,bits); }
};

#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
// Keep the original address beside each borrow. Two different inputs may
// share backing. The local matrix can be written after its view was granted
// and compose_transform fetches some coefficients after its first stores.
struct MarkerProduct : Product {
    struct Input {
        const SourceRuntimeMemory &bank;
        const std::byte *bytes;
        Word address;
        friend Input operator+(Word offset,Input p) {
            return {p.bank,p.bytes+offset,p.address+offset};
        }
    };
    static Word rd(Word pc,Input p,unsigned width) {
        const auto value=Product::rd(pc,p.bytes,width);
        execution_accounting::RequiredCall::copied(p.bank,p.address,sizeof(value));
        return value;
    }
    static __m128 half(Word pc,Input p,__m128 v,unsigned offset) {
        const auto value=Product::half(pc,p.bytes,v,offset);
        execution_accounting::RequiredCall::copied(p.bank,p.address,8u);
        return value;
    }
};
#endif

inline bool decline(std::uint64_t Counts::*reason) {
    if(auto *stats=metrics())++(stats->*reason);
    return false;
}

inline bool gather_reference() {
    static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_GATHER") ||
        std::getenv("HALO2_REFERENCE_EFFECT_TRANSFORM_PRODUCT") ||
        std::getenv("HALO2_REFERENCE_TRANSFORM_PRODUCT") || std::getenv("HALO2_VERIFY_TRANSFORM_PRODUCT") ||
        native_tu15_leaves::reference_mode() || native_tu15_leaves::verify_mode();
    return reference;
}

// The original 1E12E6 PUSH precedes the caller's [ESP+2C] model-base
// read. Borrow the matrices and base only when neither residue store
// can affect them. No read pointer survives the synchronous write window.
template<bool fill_local=false>
inline bool marker_product(const Owner& owner,native_frame_marker::ProductArguments args) {
    const Word sp=args.stack, out=args.output;
    if(sp<8u || sp-8u<owner.low || std::uint64_t(sp)+44u>owner.high)return decline(&Counts::bounds);
    const auto model_argument=args.supplied_base?Bytes{}:view(owner.bank,sp+40u,4u);
    const auto stack=view(owner.bank,sp-8u,8u);
    if(stack.empty() || (!args.supplied_base && model_argument.empty()))return decline(&Counts::bounds);
    const Word source=args.supplied_base?*args.supplied_base:load(model_argument.data());
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    if(!args.supplied_base)execution_accounting::RequiredCall::copied(owner.bank,sp+40u,sizeof(Word));
#endif
    const auto cursor=std::as_bytes(std::span(&owner.cursor,1));
    Bytes translation,scale;
    if constexpr(fill_local) {
        // All 1E12AB input words must survive the local stores. In
        // particular, the three zeroes precede the authored XYZ reads.
        const auto& fields=*args.translation;
        if(std::uint64_t(fields.record)+56u!=out || args.local!=fields.record+4u)
            return decline(&Counts::bounds);
        const auto node=view(owner.bank,fields.record,2u);
        scale=view(owner.bank,0x46a0d0u,4u);
        translation=view(owner.bank,std::uint64_t(fields.authored)+4u,12u);
        if(node.empty() || scale.empty() || translation.empty())return decline(&Counts::bounds);
        if(overlaps(cursor,node) || overlaps(cursor,scale) || overlaps(cursor,translation))
            return decline(&Counts::aliases);
        std::int16_t signed_node;
        std::memcpy(&signed_node,node.data(),sizeof(signed_node));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(owner.bank,fields.record,sizeof(signed_node));
#endif
        args.node_offset=std::int32_t(signed_node)*52;
    }
    const auto left_at=std::int64_t(source)+args.node_offset;
    if(left_at<0 || left_at>0xffffffffll)return decline(&Counts::bounds);
    const auto left=view(owner.bank,std::uint64_t(left_at),transform_size);
    const auto right=view(owner.bank,args.local,transform_size);
    const auto output=view(owner.bank,out,transform_size);
    if(left.empty() || right.empty() || output.empty())return decline(&Counts::bounds);
    if(overlaps(stack,output) || overlaps(stack,cursor) || overlaps(output,cursor))return decline(&Counts::aliases);
    for(auto input:{model_argument,left,right})
        if(overlaps(stack,input) || overlaps(output,input) || overlaps(cursor,input))return decline(&Counts::aliases);
    if constexpr(fill_local)
        for(auto input:{translation,scale,model_argument,left})
            if(overlaps(right,input))return decline(&Counts::aliases);
    const std::array all{Range{out,transform_size},Range{sp-8u,8u},Range{args.local,transform_size}};
    const auto ranges=std::span(all).first(fill_local?3u:2u);
    for(auto range:ranges)if(!owner.unwatched(owner.receipts,range.address,range.bytes))return decline(&Counts::policy);
    Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if(!window)return decline(&Counts::writes);

#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    MarkerProduct product{{window}};
#else
    Product product{window};
#endif
    if constexpr(fill_local) {
        for(Word axis=0;axis<12u;axis+=4u)product.word(args.local+40u+axis,0u);
        product.word(args.local,load(scale.data()));
        for(Word axis=0;axis<12u;axis+=4u)product.word(args.local+40u+axis,load(translation.data()+axis));
        args.translation->offset=args.node_offset;
    }
    product.word(sp-4u,out);
    product.word(sp-8u,0x1e12f0u);
    __m128 result[8];
    const auto host=_mm_getcsr();
    _mm_setcsr(args.mxcsr);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    const MarkerProduct::Input a{owner.bank,left.data(),Word(left_at)}, b{owner.bank,right.data(),args.local};
    native_tu15_leaves::compose_transform(product,result,a,b,out);
#else
    native_tu15_leaves::compose_transform(product,result,left.data(),right.data(),out);
#endif
    args.mxcsr=_mm_getcsr();
    _mm_setcsr(host);
    static_assert(sizeof(result)==sizeof(args.vectors));
    std::memcpy(args.vectors.data(),result,sizeof(result));
    args.model_base=source;
    owner.cursor=0x14566eu;
    if(auto *stats=metrics())++stats->markers;
    return true;
}

// A matching world grant is separate from the older gather scope. Keep
// the same direct product and the reference controls of both owners.
inline bool world_marker_product(const Owner& owner,native_frame_marker::ProductArguments args) {
    static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_MARKER_PRODUCT") ||
        std::getenv("HALO2_REFERENCE_MATRIX_INPUTS");
    if(reference || gather_reference() || !owner.receipts || !owner.unwatched ||
       std::endian::native!=std::endian::little)return false;
    if(args.translation) {
        if(!marker_product<true>(owner,args))return false;
        if(auto* stats=metrics())++stats->world_fields;
    } else if(!marker_product(owner,args))return false;
    if(auto* stats=metrics())++stats->world_markers;
    return true;
}

} // namespace halo2::native_frame_gather
