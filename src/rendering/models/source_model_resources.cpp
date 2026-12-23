#include "halo2/source_model_resources.hpp"
#include "model_page_reads.hpp"
#include "model_cache_link.hpp"
#include "halo2/source_geometry_resource_request.hpp"
#include "halo2/source_render_cache.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/object_lighting.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2 {
namespace {
template<class T>T read(const SourceModelResourceWorld& w,std::uint32_t at,bool* direct=nullptr) {
    return model_page_reads::read<T>(w,at,"source model resource reader absent","source model resource read truncated",direct);
}
template<class T>void put(const SourceModelResourceWorld& w,std::uint32_t at,T v) {
    if(!w.write)throw FormatError("source model resource writer absent");
    if(model_page_reads::ScalarStores::store(w,at,v))return;
    auto raw=w.write(at,sizeof(T));
    if(raw.size()!=sizeof(T))throw FormatError("source model resource write truncated");
    std::memcpy(raw.data(),&v,sizeof(T));
}
std::uint32_t metadata(const SourceModelResourceWorld& w,std::uint32_t model) {
    return read<std::uint32_t>(w,w.banks.tag_table+(model&65535u)*16+8);
}
std::uint32_t permutation_section(const SourceModelResourceWorld& w,
    std::uint32_t region,std::uint32_t permutation,std::int32_t lod) {
    return read<std::uint32_t>(w,region+0xc)+permutation*16+std::uint32_t(lod)*2+4;
}
bool request(const SourceModelResourceWorld& w,std::uint32_t mode,std::uint32_t at) {
    if(!w.banks.request)throw FormatError("source model resource publication owner absent");
    return w.banks.request(mode,at);
}
std::uint32_t resource(const SourceModelResourceWorld& w,std::uint32_t model,std::uint32_t section_word) {
    const auto section=read<std::int16_t>(w,section_word);
    return read<std::uint32_t>(w,model+0x28)+std::uint32_t(std::int32_t(section))*0x5c+0x38;
}
bool valid_view(const SourceModelResourceWorld& w){return w.view>=0 && w.view<4;}
std::uint32_t acquire(const SourceModelResourceWorld& w,std::uint32_t owner) {
    const auto result=source_model_acquire_cache(owner,w);
    if(w.cache_acquired)w.cache_acquired(owner,result);
    return result;
}
std::uint32_t cache_record(const SourceModelResourceWorld& w,std::uint32_t token) {
    if((token&65535u)>=256)throw FormatError("source model resource cache token escapes256 records");
    return read<std::uint32_t>(w,w.render_cache_pool+0x44)+(token&65535u)*256;
}
}
void source_model_build_inputs(std::uint32_t cached,std::uint32_t cache_index,
    std::uint32_t flags,std::uint32_t source_owner,std::uint32_t model,
    std::uint32_t transforms,std::uint32_t count,std::uint32_t owner,
    std::uint32_t cached_models,const SourceModelResourceWorld& w) {
    if(cached&255u) {
        const auto index=std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(cache_index)));
        const auto entry=cached_models+std::uint32_t(index)*0xd0c;
        const auto tag=read<std::uint32_t>(w,entry),m=metadata(w,tag);
        put(w,model,tag);put(w,transforms,entry+12);
        put(w,count,std::min(read<std::uint32_t>(w,m+0x48),64u));
        put(w,flags,read<std::uint32_t>(w,entry+8));
        put(w,source_owner,read<std::uint32_t>(w,entry+4));
    } else {
        const auto headers=read<std::uint32_t>(w,w.banks.objects+0x44);
        const auto at=headers+(owner&65535u)*12+8;
        const auto body=read<std::uint32_t>(w,at);
        const auto definition=metadata(w,read<std::uint32_t>(w,body));
        const auto hlmt=metadata(w,read<std::uint32_t>(w,definition+0x38));
        const auto tag=read<std::uint32_t>(w,hlmt+4),m=metadata(w,tag);
        put(w,model,tag);
        // The original rereads the pool body after the model output, then
        // publishes an unsigned quotient before reading the signed offset.
        const auto current_headers=read<std::uint32_t>(w,w.banks.objects+0x44);
        const auto current_body=read<std::uint32_t>(w,current_headers+(owner&65535u)*12+8);
        const auto bytes=std::uint32_t(std::int32_t(read<std::int16_t>(w,current_body+0x114)));
        const auto intermediate=std::uint32_t((std::uint64_t(bytes)*0x4ec4ec4fu)>>32)>>4;
        put(w,count,intermediate);
        put(w,transforms,current_body+std::uint32_t(std::int32_t(read<std::int16_t>(w,current_body+0x116))));
        put(w,count,read<std::uint32_t>(w,m+0x48));
        put<std::uint32_t>(w,flags,0);put(w,source_owner,owner);
    }
}
std::int32_t source_model_geometry_node_count(std::uint32_t model,std::int32_t lod,
    std::uint32_t selected,const SourceModelResourceWorld& w) {
    const auto m=metadata(w,model);std::uint32_t count=1;
    if(!(read<std::uint8_t>(w,m+4)&4)) {
        const auto group=read<std::int8_t>(w,m+std::uint32_t(lod)+0x3c);
        const auto groups=read<std::uint32_t>(w,m+0x38);
        count=read<std::uint32_t>(w,groups+std::uint32_t(std::int32_t(group))*12+4)+read<std::uint32_t>(w,m+0x48);
    }
    const auto regions=read<std::int32_t>(w,m+0x1c);
    for(std::int32_t i=0;i<regions;++i) {
        const auto section=read<std::uint8_t>(w,selected+std::uint32_t(i));
        if(section!=255)count+=read<std::uint8_t>(w,read<std::uint32_t>(w,m+0x28)+std::uint32_t(section)*0x5c+0x25);
    }
    return std::bit_cast<std::int32_t>(count);
}
void source_model_refresh_colors(std::uint32_t owner,std::uint32_t force,const SourceModelResourceWorld& w) {
    const auto headers=read<std::uint32_t>(w,w.banks.objects+0x44);
    const auto body=read<std::uint32_t>(w,headers+(owner&65535u)*12+8);
    const auto token=read<std::uint32_t>(w,body+0xcc);
    if(token==0xffffffffu)return;
    if(!(force&255u) && !(read<std::uint8_t>(w,metadata(w,read<std::uint32_t>(w,body))+0x1c)&1))return;
    const auto record=cache_record(w,token);
    put<std::uint8_t>(w,record+0xb8,0);
    for(std::uint32_t i=0;i<4;++i) {
        const auto current_headers=read<std::uint32_t>(w,w.banks.objects+0x44);
        const auto current_body=read<std::uint32_t>(w,current_headers+(owner&65535u)*12+8);
        const auto offset=std::uint32_t(std::int32_t(read<std::int16_t>(w,current_body+0x126)));
        // BAD50 uses unsigned MUL after sign-extending the byte extent.
        const auto extent=std::uint32_t(std::int32_t(read<std::int16_t>(w,current_body+0x124)));
        const auto count=std::uint32_t((std::uint64_t(extent)*0xaaaaaaabu)>>32)>>4;
        if(i<count) {
            const auto rgb=read<Vec3>(w,current_body+offset+(count+i)*12);
            put(w,record+0xa8+i*4,pack_object_lighting_rgb(rgb));
            put(w,record+0xb8,std::uint8_t(read<std::uint8_t>(w,record+0xb8)+1));
        }
    }
}
std::uint32_t source_model_acquire_cache(std::uint32_t owner,const SourceModelResourceWorld& w) {
    const auto headers=read<std::uint32_t>(w,w.banks.objects+0x44);
    const auto body=read<std::uint32_t>(w,headers+(owner&65535u)*12+8);
    auto token=read<std::uint32_t>(w,body+0xcc);
    bool direct;
    const auto records=read<std::uint32_t>(w,w.render_cache_pool+0x44,&direct);
    // Source does not inspect occupancy/salt, pool counters or object regions
    // and colors when the full owner matches. In particular stale region
    // extents on this path must not become eager native input validation.
    if(token!=0xffffffffu) {
        const auto index=token&65535u;
        // Only reuse an ordinary read. A callback can rebind this table.
        const bool reuse=direct && index<256 && !model_cache::reference();
        if(reuse) {
            if(auto* stats=model_cache::counts())++stats->tables;
        }
        const auto at=reuse?records+index*256:cache_record(w,token);
        if(read<std::uint32_t>(w,at+4)==owner)return token;
    }
    const auto pool=w.render_cache_pool;
    if(read<std::uint32_t>(w,pool+0x20)!=256 || read<std::uint32_t>(w,pool+0x24)!=256)
        throw FormatError("source model cache requires its original256-record pool and stride");
    SourceRenderCachePool p;
    p.context_callback=w.context_callback;
    p.cursor=read<std::uint32_t>(w,pool+0x34);p.highwater=read<std::uint32_t>(w,pool+0x38);
    p.active_count=read<std::uint32_t>(w,pool+0x3c);p.next_generation=read<std::uint16_t>(w,pool+0x40);
    const auto bits=read<std::uint32_t>(w,pool+0x48);
    const auto copy_in=[&](std::uint32_t at,auto& value) {
        const auto bytes=w.banks.read(at,sizeof(value));
        if(bytes.size()!=sizeof(value))throw FormatError("source model cache input bank truncated");
        std::memcpy(&value,bytes.data(),sizeof(value));
    };
    copy_in(records,p.records);copy_in(bits,p.occupied);
    // With the scan exhausted and no occupied record, neither allocation nor
    // pressure rebind can succeed. Source returns before reading body inputs.
    if(p.cursor==256 && p.highwater==256 && std::ranges::all_of(p.occupied,[](auto word){return word==0;}))
        return 0xffffffffu;
    const auto region_count=read<std::int16_t>(w,body+0x118)/10;
    if(region_count<0 || region_count>16)throw FormatError("source model cache region extent exceeds16 slots");
    const auto regions_at=body+std::uint32_t(std::int32_t(read<std::int16_t>(w,body+0x11a)));
    std::array<std::uint8_t,16> regions{};
    if(region_count) {
        const auto bytes=w.banks.read(regions_at,std::size_t(region_count));
        if(bytes.size()!=std::size_t(region_count))throw FormatError("source model cache regions truncated");
        std::memcpy(regions.data(),bytes.data(),bytes.size());
    }
    const auto result=p.acquire(owner,token,std::span(regions).first(region_count),
        {},w.render_frame);
    if(result==0xffffffffu)return result;
    const auto copy_out=[&](std::uint32_t at,const auto& value) {
        auto bytes=w.write(at,sizeof(value));
        if(bytes.size()!=sizeof(value))throw FormatError("source model cache output bank truncated");
        std::memcpy(bytes.data(),&value,sizeof(value));
    };
    copy_out(records,p.records);copy_out(bits,p.occupied);
    put(w,pool+0x34,p.cursor);put(w,pool+0x38,p.highwater);put(w,pool+0x3c,p.active_count);
    put(w,pool+0x40,p.next_generation);put(w,body+0xcc,token);
    source_model_refresh_colors(owner,1,w);
    return result;
}
void SourceModelResidentSelection::operator()() const {
    const auto store=[&](auto address,auto value){put(world,address,value);};
    publish(store,store);
}
namespace {
using RegionBytes=std::span<const std::byte>;
using Range=SourceRuntimeNativeWriteRange;
// A selection is a property of the model, LOD and complete permutation
// sequence. A previous view's admission mask, age or resolved physical
// record is never a property of that selection.
struct SectionPlan {
    struct Request {std::uint32_t word,header,index;};
    std::uint32_t model{},sections{},count{},requests{},frame{};
    std::int32_t lod{};
    std::array<std::uint8_t,16> active{},selected{};
    std::array<std::byte,16*16> regions{};
    std::array<Request,16> ordered{};
};
struct SectionStats {
    std::uint64_t builds{},hits{},new_frames{},requests{},refused{};
    std::uint64_t windows{},window_requests{},window_stores{};
    ~SectionStats() {
        std::fprintf(stderr,"Retained model sections builds=%llu hits=%llu new_frames=%llu requests=%llu refused=%llu"
            " windows=%llu window_requests=%llu window_stores=%llu\n",
            (unsigned long long)builds,(unsigned long long)hits,(unsigned long long)new_frames,
            (unsigned long long)requests,(unsigned long long)refused,(unsigned long long)windows,
            (unsigned long long)window_requests,(unsigned long long)window_stores);
    }
};
SectionStats* section_stats() {
    static const bool enabled=[] {
        const auto* p=std::getenv("HALO2_RENDER_NODE_INPUT_STATS");return p && *p && *p!='0';
    }();
    if(!enabled)return nullptr;
    static thread_local SectionStats stats;
    return &stats;
}
RegionBytes peek(const SourcePhysicsContactMemory& bank,std::uint64_t at,std::size_t bytes) {
    if(!bytes || at>UINT32_MAX || bytes>0x100000000ull-at)return {};
    if(const auto* page=bank.direct_page(std::uint32_t(at),bytes))
        return {page->bytes+(at&4095u),bytes};
    const auto view=bank.try_read_view(std::uint32_t(at),bytes);
    return view && view->size()==bytes?*view:RegionBytes{};
}
std::uint32_t field(RegionBytes row,unsigned at,unsigned width=4) {
    std::uint32_t value=0;std::memcpy(&value,row.data()+at,width);return value;
}
bool overlaps(RegionBytes a,RegionBytes b) {
    const std::less<const std::byte*> before;
    return before(a.data(),b.data()+b.size()) && before(b.data(),a.data()+a.size());
}
bool resident_sections(const SourceModelResourceWorld& w,std::uint32_t model,std::uint32_t m,
    std::uint32_t active,std::uint32_t cached,std::int32_t lod,std::uint32_t flags,std::uint32_t selected) {
    static const bool reference=[] {
        const auto* p=std::getenv("HALO2_REFERENCE_RETAINED_MODEL_SECTIONS");return p && *p;
    }();
    if(reference || lod<0 || lod>=6 || !w.banks.request || std::endian::native!=std::endian::little)return false;
    const auto& bank=*w.direct_memory;
    const auto fields=peek(bank,std::uint64_t(m)+0x1c,16);
    if(fields.empty())return false;
    const auto count=field(fields,0),sections=field(fields,12);
    if(!count || count>16)return false;
    const auto permutations=peek(bank,active,count);
    const auto regions=peek(bank,field(fields,4),16u*count);
    if(permutations.empty() || regions.empty())return false;
    constexpr auto root=SourceGeometryResourceGlobals::title_update_1_5().physical;
    const auto physical=peek(bank,root,4);
    if(physical.empty())return false;
    const auto cache=peek(bank,field(physical,0),0x68);
    if(cache.empty())return false;
    const auto pool=peek(bank,field(cache,0x64),0x48);
    if(pool.empty() || field(pool,0x20)!=512 || field(pool,0x24)!=24)return false;
    // Exclude aliasing of either selection pass with any live operand.
    // First-person owners intentionally share the active and cached array.
    const std::array writes{Range{field(pool,0x44),512u*24u},Range{selected,count},Range{cached,count}};
    const auto ages=peek(bank,writes[0].address,writes[0].bytes);
    const auto dest=peek(bank,selected,count),prior=peek(bank,cached,count);
    if(ages.empty() || dest.empty() || prior.empty() || overlaps(ages,dest) || overlaps(ages,prior) ||
       overlaps(dest,prior) || overlaps(permutations,ages) || overlaps(permutations,dest) ||
       (active!=cached && overlaps(permutations,prior)))return false;
    const auto stable=[&](RegionBytes bytes) {
        return !bytes.empty() && !overlaps(bytes,ages) && !overlaps(bytes,dest) && !overlaps(bytes,prior);
    };
    if(!stable(fields) || !stable(regions) || !stable(physical) || !stable(cache) || !stable(pool))return false;
    static thread_local std::array<SectionPlan,128> plans;
    const auto key=model*0x9e3779b9u+std::uint32_t(lod)*0x85ebca6bu+field(permutations,0,std::min(count,4u));
    auto& plan=plans[key>>25];
    bool hit=plan.count==count && plan.model==model && plan.sections==sections && plan.lod==lod &&
        !std::memcmp(plan.active.data(),permutations.data(),count) &&
        !std::memcmp(plan.regions.data(),regions.data(),regions.size());
    if(hit)for(unsigned i=0;i<plan.requests;++i) {
        const auto& row=plan.ordered[i];
        const auto word=peek(bank,row.word,2);
        if(!stable(word))return false;
        if(field(word,0,2)!=plan.selected[row.index]){hit=false;break;}
    }
    if(!hit) {
        plan.count=0;plan.requests=0;
        for(unsigned i=0;i<count;++i) {
            const auto permutation=std::to_integer<unsigned>(permutations[i]);
            const auto limit=std::bit_cast<std::int32_t>(field(regions,i*16+8));
            if(std::int32_t(permutation)>=limit) {
                if(permutation!=255)return false; // May require cached permutation fallback.
                plan.selected[i]=255;continue;
            }
            // 4C2B0 zero-extends for the request, sign-extends on the
            // second pass. Keep differing indices on the ordered owner.
            if(permutation>=128)return false;
            const auto at=std::uint64_t(field(regions,i*16+12))+permutation*16+4+unsigned(lod)*2;
            const auto word=peek(bank,at,2);
            if(!stable(word))return false;
            const auto section=field(word,0,2);
            if(section>=255 || std::uint64_t(sections)+section*0x5c+0x5c>0x100000000ull)return false;
            plan.selected[i]=std::uint8_t(section);
            plan.ordered[plan.requests++]={std::uint32_t(at),sections+section*0x5c+0x38,i};
        }
        std::memcpy(plan.active.data(),permutations.data(),count);
        std::memcpy(plan.regions.data(),regions.data(),regions.size());
        plan.model=model;plan.sections=sections;plan.lod=lod;plan.count=count;
    }
    // Re-resolve each resident token and use the current physical clock.
    // A single pending link restores both complete scalar passes.
    std::array<SourceModelResidentRequest,16> requests;
    for(unsigned i=0;i<plan.requests;++i) {
        const auto header=plan.ordered[i].header;
        const auto link=peek(bank,header+0x1e,6);
        if(!stable(link) || link[0]==std::byte{})return false;
        const auto index=field(link,2)&65535u;
        if(index>=512)return false;
        requests[i]={header,flags,writes[0].address+index*24+0x14};
    }
    const auto choices=plan.selected,values=plan.active;
    const auto n=plan.requests;
    const bool new_frame=plan.frame!=w.render_frame;
    plan.frame=w.render_frame;
    SourceModelResidentSelection output{w,selected,cached,std::span(choices).first(count),std::span(values).first(count)};
    if(!w.with_resident_sections(bank,writes,std::span(requests).first(n),field(cache,0x38),output))return false;
    if(auto* stats=section_stats()) {
        stats->hits+=hit;stats->new_frames+=hit && new_frame;
        stats->builds+=!hit;stats->requests+=n;
        if(output.window_stores) {
            ++stats->windows;stats->window_requests+=n;stats->window_stores+=output.window_stores;
        }
    }
    return true;
}
}
bool source_model_resource_sections(std::uint32_t model,std::uint32_t active,
    std::uint32_t cached,std::int32_t lod,std::uint32_t do_request,
    std::uint32_t selected,std::uint32_t changed,const SourceModelResourceWorld& w) {
    const auto m=metadata(w,model);put<std::uint8_t>(w,changed,0);
    if(w.direct_memory && w.with_resident_sections) {
        if(resident_sections(w,model,m,active,cached,lod,(do_request&255u)?3u:0u,selected))return true;
        if(auto* stats=section_stats())++stats->refused;
    }
    std::uint32_t admitted=0;auto count=read<std::int32_t>(w,m+0x1c);
    for(std::uint32_t i=0;std::bit_cast<std::int32_t>(i)<count;++i) {
        const auto permutation=read<std::uint8_t>(w,active+i);
        const auto region=read<std::uint32_t>(w,m+0x20)+i*16;
        // The source's MOVZX followed by CMP -1 does not exclude byteFF.
        // Signed permutation-count comparison is the actual admission gate.
        if(std::int32_t(permutation)<read<std::int32_t>(w,region+8)) {
            const auto section=permutation_section(w,region,permutation,lod);
            if(request(w,(do_request&255u)?3u:0u,resource(w,m,section)))
                admitted|=1u<<(i&31u);
        }
        count=read<std::int32_t>(w,m+0x1c);
    }
    admitted&=65535u;bool success=true;count=read<std::int32_t>(w,m+0x1c);
    for(std::uint32_t i=0;std::bit_cast<std::int32_t>(i)<count;++i) {
        const auto region=read<std::uint32_t>(w,m+0x20)+i*16;
        if(admitted&(1u<<(i&31u))) {
            const auto permutation=read<std::int8_t>(w,active+i);
            const auto section=permutation_section(w,region,std::uint32_t(std::int32_t(permutation)),lod);
            put(w,selected+i,read<std::uint8_t>(w,section));
            put(w,cached+i,read<std::uint8_t>(w,active+i));
        } else if(read<std::uint8_t>(w,active+i)==255)put<std::uint8_t>(w,selected+i,255);
        else if(const auto prior=read<std::uint8_t>(w,cached+i);prior!=255) {
            const auto section=permutation_section(w,region,
                std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(prior))),lod);
            if(request(w,0,resource(w,m,section))) {
                put(w,selected+i,read<std::uint8_t>(w,section));put<std::uint8_t>(w,changed,1);
            } else success=false; // Selected and cached bytes survive failure.
        } else {
            put<std::uint8_t>(w,changed,1);put<std::uint8_t>(w,selected+i,255);
        }
        count=read<std::int32_t>(w,m+0x1c);
    }
    return success;
}
std::uint32_t source_model_cached_regions(std::uint32_t owner,const SourceModelResourceWorld& w) {
    if(!valid_view(w))return 0;
    const auto token=acquire(w,owner);
    if(token==0xffffffffu)return 0;
    return cache_record(w,token)+0xc0+std::uint32_t(w.view)*16;
}
std::int8_t source_model_prior_lod(std::uint32_t owner,const SourceModelResourceWorld& w) {
    if(!valid_view(w))return -1;
    const auto token=acquire(w,owner);
    if(token==0xffffffffu)throw FormatError("source prior LOD requires an allocated cache record");
    return read<std::int8_t>(w,cache_record(w,token)+0xbc+std::uint32_t(w.view));
}
void source_model_cache_lod(std::uint32_t owner,std::uint32_t lod,const SourceModelResourceWorld& w) {
    if(!valid_view(w))return;
    const auto token=acquire(w,owner);
    if(token==0xffffffffu)throw FormatError("source4C640 requires an actual allocated cache record");
    put(w,cache_record(w,token)+0xbc+std::uint32_t(w.view),std::uint8_t(lod));
}
bool source_model_resources(std::uint32_t owner,std::uint32_t first_person,
    std::uint32_t model,std::uint32_t region_count,std::uint32_t lod,
    std::uint32_t prior_lod,std::uint32_t selected,std::uint32_t changed,
    const SourceModelResourceWorld& w) {
    const auto m=metadata(w,model);std::uint32_t active,cached;
    if(!(first_person&255u)) {
        const auto headers=read<std::uint32_t>(w,w.banks.objects+0x44);
        const auto body=read<std::uint32_t>(w,headers+(owner&65535u)*12+8);
        const auto bytes=read<std::int16_t>(w,body+0x118);
        put(w,region_count,std::int32_t(bytes));
        active=body+std::uint32_t(std::int32_t(read<std::int16_t>(w,body+0x11a)));
        put(w,region_count,std::int32_t(bytes/10));
        cached=source_model_cached_regions(owner,w);
    } else {
        if(!w.temporary_regions)throw FormatError("source first-person resource region bank absent");
        active=cached=w.temporary_regions;
        const auto count=read<std::int32_t>(w,m+0x1c);
        put<std::uint32_t>(w,active,0);put<std::uint32_t>(w,active+4,0);
        put(w,region_count,count);
        put<std::uint32_t>(w,active+8,0);put<std::uint32_t>(w,active+12,0);
    }
    bool ok=source_model_resource_sections(model,active,cached,read<std::int16_t>(w,lod),1,selected,changed,w);
    if(!ok && (prior_lod&255u)!=255u) {
        const auto prior=std::bit_cast<std::int8_t>(std::uint8_t(prior_lod));
        ok=source_model_resource_sections(model,active,cached,prior,0,selected,changed,w);
        if(ok)put(w,lod,std::int16_t(prior));
    } else source_model_cache_lod(owner,read<std::uint8_t>(w,lod),w);
    if(!ok)source_model_cache_lod(owner,0xffffffffu,w);
    return ok;
}
}
