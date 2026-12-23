#include "halo2/source_multiplayer_render_history_tu15.hpp"
#include "halo2/raw_datum_pool.hpp"
#include "halo2/source_shadow.hpp"
#include "halo2/source_render_cache.hpp"
#include "halo2/cache.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>

namespace halo2 {
namespace {
std::uint32_t word(const std::byte* b,unsigned n) {
    std::uint32_t v{};
    for(unsigned i=0;i<n;++i)v|=std::to_integer<std::uint32_t>(b[i])<<(i*8);
    return v;
}
std::uint32_t word(const SourceRuntimeMemory &m,std::uint32_t p,unsigned n=4) {
    return word(m.view(p,n).data(),n);
}
struct Pool {std::uint32_t header{},records{},bits{};};
Pool cache(const SourceRuntimeMemory &m) {
    Pool p{word(m,0x515f14u)};
    if(!p.header || word(m,p.header+0x20u)!=256 || word(m,p.header+0x24u)!=256 ||
       word(m,p.header+0x34u)>256 || word(m,p.header+0x38u)>256 || word(m,p.header+0x3cu)>256)
        throw FormatError("Native presentation lost its actual256-record render cache");
    p.records=word(m,p.header+0x44u);p.bits=word(m,p.header+0x48u);
    m.view(p.records,256u*256u);m.view(p.bits,32);return p;
}
struct ObjectPool {std::uint32_t pool,count,records;};
ObjectPool object_pool(const SourceRuntimeMemory &m) {
    const auto pool=word(m,0x4ecbd0u),count=word(m,pool+0x38u),records=word(m,pool+0x44u);
    if(word(m,pool+0x20u)>65536 || count>word(m,pool+0x20u) || word(m,pool+0x24u)!=12)
        throw FormatError("Native presentation lost its actual object-header pool");
    return {pool,count,records};
}
std::map<std::uint32_t,std::uint32_t> objects(const SourceRuntimeMemory &m,ObjectPool source) {
    const auto [pool,count,records]=source;
    const SourceRawDatumPoolServices storage{.read=[&](auto p,auto n){return m.view(p,n);}};
    std::map<std::uint32_t,std::uint32_t> out;
    for(unsigned i=0;i<count;++i)if(const auto salt=word(m,records+i*12u,2)) {
        const auto owner=(salt<<16)|i,header=source_raw_datum_lookup(pool,owner,storage);
        if(!header)throw FormatError("Native presentation lost an active object header");
        const auto body=word(m,header+8u);
        if(!body || word(m,header+6u,2)<0xd0)
            throw FormatError("Native presentation object lost its full-salt body/cache storage");
        m.view(body,word(m,header+6u,2));out.emplace(owner,body);
    }
    return out;
}
// A local camera visits the same objects before collection, when sealing
// feedback and again at the command boundary. Each visit has a fresh bank.
// Keep only value identities across validation and restore the original
// full-salt iteration order before consuming them or staging any writes.
using ObjectLinks=std::vector<std::pair<std::uint32_t,std::uint32_t>>;
std::optional<ObjectLinks> ordinary_links(const SourceRuntimeMemory& m,ObjectPool source) {
    const auto count=source.count,records=source.records;
    // Only side-effect-free reads within one committed backing qualify.
    // A checked read of a cold private body may complete deferred fields.
    // End every borrow before that path, including from a nested observer.
    const auto headers=m.try_read_view(records,count*12u);
    if(!headers)return std::nullopt;
    ObjectLinks out;
    out.reserve(count);
    for(unsigned i=0;i<count;++i) {
        const auto* row=headers->data()+12u*i;
        const auto salt=word(row,2);
        if(!salt)continue;
        // source_raw_datum_lookup sees this same validated high water,
        // stride, record address and nonzero generation. Its sentinel
        // rejection and a null returned header are still observable.
        const auto owner=(salt<<16)|i;
        if(owner==0xffffffffu || records+12u*i==0)
            throw FormatError("Native presentation lost an active object header");
        const auto body=word(row+8,4),capacity=word(row+6,2);
        if(!body || capacity<0xd0u)
            throw FormatError("Native presentation object lost its full-salt body/cache storage");
        if(!m.try_read_view(body,capacity))return std::nullopt;
        out.emplace_back(owner,body);
    }
    std::sort(out.begin(),out.end());
    return out;
}
ObjectLinks local_objects(const SourceRuntimeMemory& m) {
    const auto source=object_pool(m);
    if(!source.count)return {};
    static const bool reference=std::getenv("HALO2_REFERENCE_LOCAL_OBJECT_HEADERS")!=nullptr;
    if(!reference) {
        if(auto out=ordinary_links(m,source))return std::move(*out);
    }
    const auto checked=objects(m,source);
    return {checked.begin(),checked.end()};
}
struct Patch {std::uint32_t address;std::vector<std::byte> bytes;};
}
SourceLocalRenderCacheTu15::SourceLocalRenderCacheTu15(const SourceRuntimeMemory& display) {
    const auto pool=cache(display);
    header_=pool.header;
    records_=pool.records;
    bits_=pool.bits;
    objects_=word(display,0x4ecbd0u);
    frame_=word(display,0x4c6854u);
    display.read(header_+0x34u,allocator_);
    display.read(bits_,occupancy_);
    const auto rows=display.view(records_,SourceRenderCachePool::capacity*sizeof(SourceRenderCacheRecord));
    payload_.assign(rows.begin(),rows.end());
    const auto live=local_objects(display);
    links_.reserve(live.size());
    for(const auto& [owner,body]:live)
        links_.push_back({owner,body,word(display,body),word(display,body+0xccu)});
}

void SourceLocalRenderCacheTu15::collect(const SourceRuntimeMemory& simulation,
        const SourceLocalViewFieldTu15& stage) const {
    constexpr auto stride=sizeof(SourceRenderCacheRecord);
    const auto target=cache(simulation);
    if(!stage || header_!=target.header || records_!=target.records || bits_!=target.bits ||
       objects_!=word(simulation,0x4ecbd0u) || frame_!=word(simulation,0x4c6854u)+1u ||
       payload_.size()!=SourceRenderCachePool::capacity*stride)
        throw FormatError("Local render feedback lost its command or cache binding");
    // Gameplay reads +CC when resolving following effects and can update
    // colors through the token. Never publish a token from a previous birth
    // or rebind a slot to an evicted object's old render record.
    const auto live=local_objects(simulation);
    if(live.size()!=links_.size())
        throw FormatError("Local render feedback has different object generations or bodies");
    auto next=live.begin();
    const Bytes payload(payload_);
    for(const auto& link:links_) {
        if(next->first!=link.owner || next->second!=link.body ||
           word(simulation,link.body)!=link.definition)
            throw FormatError("Local render feedback has a different object or definition");
        ++next;
        if(link.token==word(simulation,link.body+0xccu) || link.token==0xffffffffu)continue;
        const auto index=link.token&0xffffu;
        if(index>=SourceRenderCachePool::capacity || payload.u32(index*stride+4u)!=link.owner)
            throw FormatError("Local render feedback has a stale object cache link");
    }
    // Retain all bytes of a changed record, including words left untouched
    // by 2C3B0/3DDD0. The data and occupancy pointers stay with each runtime.
    stage(header_+0x34u,allocator_);
    stage(bits_,occupancy_);
    for(unsigned i=0;i<SourceRenderCachePool::capacity;++i) {
        const auto record=records_+Word(i*stride);
        const auto bytes=std::span(payload_).subspan(i*stride,stride);
        if(std::memcmp(bytes.data(),simulation.view(record,stride).data(),stride))
            stage(record,bytes);
    }
    for(const auto& link:links_)if(link.token!=word(simulation,link.body+0xccu))
        stage(link.body+0xccu,std::as_bytes(std::span(&link.token,1)));
}

namespace {
constexpr std::uint32_t deferred=1u<<30;
using Blocks=std::array<std::uint32_t,8>;
Blocks model_blocks(const SourceRuntimeMemory& bank,std::uint32_t owner,
        std::uint32_t body,std::uint32_t definition) {
    const SourceRawDatumPoolServices storage{.read=[&](auto at,auto n){return bank.view(at,n);}};
    const auto header=source_raw_datum_lookup(word(bank,0x4ecbd0u),owner,storage);
    if(!header || word(bank,header+8u)!=body || word(bank,body)!=definition ||
       word(bank,header+6u,2)<0x12cu)
        throw FormatError("Local deferred pose lost its native object generation");
    const auto capacity=word(bank,header+6u,2);
    const Bytes object(bank.view(body,capacity));
    Blocks blocks;
    for(unsigned i=0;i<blocks.size();++i) {
        const auto block=blocks[i]=object.u32(0x10cu+i*4u);
        const auto size=block&65535u,at=block>>16;
        if(size && (at<0x12cu || at>0x7fffu || at+size>capacity))
            throw FormatError("Local deferred pose has an invalid native block extent");
    }
    return blocks;
}
void require_orientations(const Blocks& blocks) {
    // B9FE8..BA0CF allocate these eight model blocks. BA04E requests
    // 52 bytes per WORLD node. BA08E and BA0AE request 32 bytes per
    // orientation for the same node count when physics is present.
    const auto current=blocks[1],bytes=current&65535u,offset=current>>16;
    if(!bytes || bytes%32u || bytes/32u>256u || (blocks[0]&65535u)!=bytes ||
       (blocks[2]&65535u)!=bytes/32u*52u)
        throw FormatError("Local deferred pose lost its native node count");
    for(unsigned i=0;i<blocks.size();++i) {
        const auto size=blocks[i]&65535u,at=blocks[i]>>16;
        if(i!=1 && size && at<offset+bytes && offset<at+size)
            throw FormatError("Local deferred pose overlaps another native model block");
    }
}
}
SourceLocalDeferredNodesTu15::SourceLocalDeferredNodesTu15(const SourceRuntimeMemory& display) {
    for(const auto& [owner,body]:local_objects(display))if(word(display,body+4u)&deferred) {
        const auto definition=word(display,body);
        pending_.push_back({owner,body,definition,model_blocks(display,owner,body,definition)});
    }
}
void SourceLocalDeferredNodesTu15::Evidence::sample(const SourceLocalDeferredNodesTu15& before,
        const SourceRuntimeMemory& command) {
    if(before.sealed_)throw FormatError("Deferred verification lost its pre-display owners");
    auto next=*this;
    const auto mix=[&](std::uint64_t value){next.order=(next.order^value)*1099511628211ull;};
    // Empty displays and still-pending objects participate in the ordering.
    // Read back all flags, including bits that BF640 must leave alone.
    mix(++next.samples);
    mix(before.pending_.size());
    next.pending+=before.pending_.size();
    for(const auto& p:before.pending_) {
        if(model_blocks(command,p.owner,p.body,p.definition)!=p.blocks)
            throw FormatError("Deferred verification crossed a command model allocation");
        const auto flags=word(command,p.body+4u);
        mix(p.owner);mix(p.definition);mix(flags);
        if(flags&deferred)continue;
        require_orientations(p.blocks);
        const auto block=p.blocks[1];
        const auto current=command.view(p.body+(block>>16),block&65535u);
        mix(current.size());
        for(auto value:current)mix(std::to_integer<unsigned char>(value));
        ++next.completed;
        next.bytes+=current.size();
    }
    *this=next;
}
void SourceLocalDeferredNodesTu15::seal(const SourceRuntimeMemory& display) {
    if(sealed_)throw FormatError("Local deferred poses were already sealed");
    for(const auto& p:pending_) {
        if(p.blocks!=model_blocks(display,p.owner,p.body,p.definition))
            throw FormatError("Local deferred pose changed its model allocation during collection");
        if(word(display,p.body+4u)&deferred)continue;
        require_orientations(p.blocks);
        const auto block=p.blocks[1];
        const auto bytes=display.view(p.body+(block>>16),block&65535u);
        completed_.push_back({p,{bytes.begin(),bytes.end()}});
    }
    pending_.clear();
    sealed_=true;
}
void SourceLocalDeferredNodesTu15::collect(const SourceRuntimeMemory& simulation,
        const SourceLocalViewFieldTu15& stage) const {
    if(!sealed_ || !stage)throw FormatError("Local deferred pose has no completed display");
    for(const auto& c:completed_) {
        const auto& p=c.object;
        if(model_blocks(simulation,p.owner,p.body,p.definition)!=p.blocks ||
           !(word(simulation,p.body+4u)&deferred))
            throw FormatError("Local deferred feedback has a different command pose");
    }
    for(const auto& c:completed_) {
        const auto body=c.object.body;
        stage(body+(c.object.blocks[1]>>16),c.orientations);
        // BF640 clears only bit 30. The rest of this word still belongs to
        // the command, including any flags changed by its own audio phase.
        const auto flags=std::byte(word(simulation,body+7u,1)&0xbfu);
        stage(body+7u,std::span(&flags,1));
    }
}

void source_stage_multiplayer_render_history_tu15(const SourceRuntimeMemory &current,
    SourceRuntimeMemory &replacement) {
    if(&current==&replacement)throw FormatError("Native render history needs a distinct prepared world");
    const auto a=word(current,0x4f3218u),b=word(replacement,0x4f3218u);
    if(!a || !b || word(current,a+8u)==1 || word(current,a+8u)!=word(replacement,b+8u))
        throw FormatError("Native multiplayer render history has a different game owner");
    const auto old=cache(current),next=cache(replacement);
    const auto before=objects(current,object_pool(current)),after=objects(replacement,object_pool(replacement));
    std::vector<Patch> patches;
    const auto retain=[&](std::uint32_t dst,std::uint32_t src,std::size_t bytes) {
        replacement.validate_mutable_view(dst,bytes);const auto value=current.view(src,bytes);
        patches.push_back({dst,{value.begin(),value.end()}});
    };
    // Keep actual allocator cursor/high-water/count/salt, occupancy and every
    // uncleared payload byte. Pointer fields remain the replacement's real
    // backing owners; no process pointer or source allocation is transplanted.
    retain(next.header+0x34u,old.header+0x34u,14);
    retain(next.records,old.records,256u*256u);retain(next.bits,old.bits,32);
    retain(0x4c6854u,0x4c6854u,4);
    // MCC cold composition preserves1D640's counter and bank as distinct
    // native owners. Validate/copy both complete extents independently.
    retain(0x494338u,0x494338u,4u);
    retain(0x49433cu,0x49433cu,0x27000u);
    static_assert(sizeof(SourceShadowSelectionCache)==0x484);
    retain(0x5332c8u,0x5332c8u,4u*sizeof(SourceShadowSelectionCache));
    for(unsigned view=0;view<4;++view) {
        SourceShadowSelectionCache history;
        std::memcpy(&history,current.view(0x5332c8u+view*0x484u,sizeof(history)).data(),sizeof(history));
        if(history.count>history.entries.size())throw FormatError("Native shadow history exceeds32 actual roots");
    }
    for(const auto &[owner,body]:after) {
        auto token=0xffffffffu;
        const auto found=before.find(owner);
        if(found!=before.end() && word(current,found->second)==word(replacement,body)) {
            const auto candidate=word(current,found->second+0xccu);
            if(candidate!=0xffffffffu) {
                if((candidate&65535u)>=256)throw FormatError("Native object render-cache token exceeds its owner");
                if(word(current,old.records+(candidate&65535u)*256u+4u)==owner)token=candidate;
            }
        }
        // Retired/replaced salts never acquire the predecessor's cache. A new
        // native3DDD0 request owns subsequent allocation and initialization.
        replacement.validate_mutable_view(body+0xccu,4);
        std::vector<std::byte> bytes(4);std::memcpy(bytes.data(),&token,4);
        patches.push_back({body+0xccu,std::move(bytes)});
    }
    for(const auto &patch:patches)replacement.write(patch.address,patch.bytes);
}
}
