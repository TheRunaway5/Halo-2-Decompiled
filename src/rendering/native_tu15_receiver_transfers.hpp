#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/detail/render_visibility_stats.hpp"
#include "rendering/shadows/native_tu15_shadow_sphere_cache.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "rendering/native_tu15_view_setup_systems.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>

namespace halo2::native_receiver_transfers {
inline constexpr std::uint32_t secondary_view=0x5598f8u;
inline constexpr std::uint32_t camera_entry=0xc3dc0u;
inline constexpr std::uint32_t camera_words=111u;
inline constexpr std::uint32_t camera_bytes=camera_words*4u;

inline bool reference() {
    static const bool enabled=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_RECEIVER_TRANSFERS");
        return value && *value;
    }();
    return enabled;
}

inline bool reference_shadow_setup() {
    static const bool enabled=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_SHADOW_VIEW_SETUP");
        return value && *value;
    }();
    return enabled;
}

// Only the World's admitted secondary receiver installs this synchronous
// scope. The bank, original services and exact write counter belong to that
// executor for the entire call. Only consecutive rejected object calls
// in a partition walk can share a lease on their identical output ranges.
class Scope final {
public:
    enum class Root { View,Camera,Shadow };

    // Opted in only by the World-owned, unobserved 134C00 root. A walk
    // can retain a stack borrow. All input addresses and values remain live.
    // The memory owner closes it before a callback, retry or other write.
    class ObjectRun {
        friend class Scope;
        std::optional<SourceRuntimeNativeWriteWindow> writes_;
        const Scope *owner_{};
        std::size_t receipt_bytes_{};
        // Only addresses are borrowed. The list walk ends this run before
        // any callback, remap, retry or non-stack write.
        struct Fields {
            const std::byte *frame{},*state{},*view{},*epoch{},*pool{},*rows{},*owner{};
            const std::uint32_t *pc{};
            std::size_t size{};
            std::uint32_t array{},auxiliary{};
        } fields_;
        // An unbound instruction oracle has no runtime memory library.
        void (*release_)(ObjectRun&) noexcept;
    public:
        ObjectRun() : release_([](ObjectRun &run) noexcept {
            run.writes_.reset();
            run.owner_=nullptr;
            run.fields_.frame=nullptr;
        }) {}
        void end() noexcept {if(live())release_(*this);}
        bool live() const noexcept {return owner_!=nullptr;}
        bool bound_to(const Scope *scope,std::span<const std::byte> state,const std::uint32_t *pc) const noexcept {
            return owner_==scope && fields_.frame && fields_.state==state.data() &&
                fields_.size==state.size() && fields_.pc==pc;
        }
        std::uint32_t windows{},reused{},field_uses{};
        ~ObjectRun(){
            end();
            static const bool report=std::getenv("HALO2_RECEIVER_TRANSFER_STATS")!=nullptr;
            if(report && windows){
                struct Counts {
                    unsigned long long windows{},reused{},field_uses{};
                    ~Counts(){
                        std::fprintf(stderr,"Shadow object runs: windows=%llu reused=%llu uses=%llu\n",
                                     windows,reused,field_uses);
                    }
                };
                thread_local Counts counts;
                counts.windows+=windows;
                counts.reused+=reused;
                counts.field_uses+=field_uses;
            }
        }
    };
    ObjectRun *object_run() const noexcept {return run_;}

    Scope(SourceRuntimeMemory &bank,const SourceRuntimeWriteSerial &serial,
        const SourcePhysicsContactRuntimeServices &services,std::uint32_t root_stack,Root root=Root::View)
        :bank_(bank),serial_(serial),services_(services),root_stack_(root_stack),root_(root),previous_(active_),
         setup_(&setup_retained),fill_(&fill_retained),copy_(&copy_camera_retained),arguments_(&arguments_retained),
         geometry_(&geometry_retained),instance_(&instance_retained),frustum_(&frustum_retained),
         saves_(&object_saves_retained),reject_(&reject_retained),rejected_object_(&object_return_retained) {
        active_=this;
    }
    // Shadow roots run while the main camera receipt can still be live.
    // Its observer is inert only outside the clock and camera anchor words.
    template<class Receipts>
    Scope(SourceRuntimeMemory &bank,const SourceRuntimeWriteSerial &serial,
        const SourcePhysicsContactRuntimeServices &services,std::uint32_t root_stack,const Receipts &receipts,
        ShadowSphereCache *spheres=nullptr,ObjectRun *run=nullptr)
        :Scope(bank,serial,services,root_stack,Root::Shadow) {
        spheres_=spheres;
        static const bool single=std::getenv("HALO2_REFERENCE_SHADOW_OBJECT_RUN") ||
                                 std::getenv("HALO2_REFERENCE_SHADOW_REJECTION_STACK");
        if(run && spheres && !single) {
            run_=run;
            run_->receipt_bytes_=sizeof(Receipts);
        }
        receipts_=&receipts;
        anchors_=[](const void *p,std::uint32_t address,std::size_t bytes) noexcept {
            return static_cast<const Receipts*>(p)->anchors(address,bytes);
        };
    }
    ~Scope() { active_=previous_; }
    Scope(const Scope &)=delete;
    Scope &operator=(const Scope &)=delete;

    static const Scope *current(const SourcePhysicsContactMemory &bank,
        const SourcePhysicsContactRuntimeServices &services) {
        const auto *scope=active_;
        return scope && &scope->bank_==&bank && &scope->services_==&services ? scope : nullptr;
    }

    static bool owns_camera_root(const SourceRuntimeMemory &bank,std::uint32_t stack) {
        const auto frame=bank.try_read_view(stack,5u*sizeof(std::uint32_t));
        if(!frame)return false;
        std::array<std::uint32_t,5> args;
        std::memcpy(args.data(),frame->data(),frame->size());
        // Source caller prepares shape, output and count in separate slots
        // above its root. The natural 32812 caller uses different storage.
        return args[0]==0x60300000u && args[2]==stack+0x2f00u &&
            args[3]==stack+0x1000u && args[4]==stack+0x2900u;
    }

    static bool owns_shadow_root(const SourceRuntimeMemory &bank,std::uint32_t stack) {
        // source_live_shadow_root_frames_tu15 places one camera immediately
        // past the return word and seven arguments, followed by the center.
        ShadowArguments args;
        const auto frame=bank.try_read_view(stack,sizeof(args));
        if(!frame)return false;
        std::memcpy(&args,frame->data(),sizeof(args));
        return args.matches(stack);
    }

    bool fill(std::uint32_t stack,std::uint32_t site,std::uint32_t address,
        std::uint32_t count,std::uint32_t value) const {
        // Parent's three saved registers and saved EDI, return address,
        // then the three registers saved by 1373F0.
        return root_!=Root::Camera && stack==root_stack_-0x20u && fill_(*this,site,address,count,value);
    }

    bool copy_camera(std::uint32_t stack,std::uint32_t source,std::uint32_t destination,std::uint32_t count) const {
        // Same saved registers, nine arguments and return address, then
        // 135690's three saved registers. The camera is the root's scratch.
        if(root_==Root::Camera || stack!=root_stack_-0x44u)return false;
        if(root_==Root::Shadow) {
            if(count!=camera_words || source!=root_stack_+32u)return false;
        } else if(source!=root_stack_+0x1000u)return false;
        return copy_(*this,source,destination,count);
    }

    bool object_arguments(std::uint32_t stack,std::uint32_t site,std::uint32_t object,
        std::uint32_t position,std::uint32_t fog) const {
        // 134C00 keeps three registers, the view and the return word.
        // 134D30 then reserves 0x24 bytes and saves four registers.
        if(root_!=Root::Shadow || stack!=root_stack_-0x48u ||
           (site!=0x134e2au && site!=0x134ee0u))return false;
        const std::array words{site+5u,object,position,fog,0u};
        return arguments_(*this,site,stack-20u,words);
    }

    bool shadow_context(std::uint32_t stack) const {
        // 134C00 has restored EDI and still holds EBX, EBP and ESI.
        return root_==Root::Shadow && stack==root_stack_-12u;
    }

    struct GeometryInputs { std::uint32_t object,sky,mode,radius; };
    struct ObjectInputs { std::uint32_t stamp,data; GeometryInputs geometry; };
    enum class ObjectSaves { Refused, Saved, Geometry };
    template<class State> static ObjectSaves object_saves(State&,ObjectInputs&);
    template<class State> static bool shadow_setup(State&);
    template<class State> static bool instance_arguments(State&);
    template<class State> static bool frustum_arguments(State&,std::uint32_t&);
    template<class State> static bool reject_sphere(State&,ShadowSphereCache::Caller);
    // The return PC followed by the four original 135B60 arguments.
    using ObjectCall=std::array<std::uint32_t,5>;
    template<class State> static bool reuse_rejected_object(State&,const ObjectCall *call=nullptr,ObjectRun *run=nullptr);
    bool geometry_arguments(std::uint32_t stack,std::uint32_t auxiliary,std::uint32_t object_data,
        GeometryInputs &inputs) const {
        return root_==Root::Shadow && stack==root_stack_-0x80u &&
            geometry_(*this,stack,auxiliary,object_data,inputs);
    }

    bool clear_camera(std::uint32_t stack,std::uint32_t site,std::uint32_t address,
        std::uint32_t count,std::uint32_t value) const {
        // SUB ESP,138h and four saved registers. C3E51 follows EBP through
        // up to six original output rows. C45D4 revisits only the first row.
        if(root_!=Root::Camera || stack!=root_stack_-0x148u || count!=camera_words || value!=0)return false;
        const auto offset=address-(root_stack_+0x1000u);
        if(site==0xc3e51u && offset<6u*camera_bytes && offset%camera_bytes==0)
            return fill_(*this,site,address,count,value);
        return site==0xc45d4u && offset==0 && fill_(*this,site,address,count,value);
    }

private:
    struct Receipt {
        std::uint64_t calls{},words{},joined{};
    };
    inline static constexpr std::array sites_{0x13741eu,0x137435u,0x137457u,0x135768u,0xc3e51u,0xc45d4u,
        0x134e2au,0x134ee0u,0x135c02u,0x1371abu,0x1359b1u,0x135b69u,0x134c39u};
    struct Stats {
        std::array<Receipt,sites_.size()> transfers{};
        ~Stats() {
            for(std::size_t n=0;n<sites_.size();++n) {
                const auto &r=transfers[n];
                if(n==6 || n==7)
                    std::fprintf(stderr,"Receiver grouped transfer: site=0x%x calls=%llu words=%llu joined=%llu\n",sites_[n],
                        (unsigned long long)r.calls,(unsigned long long)r.words,(unsigned long long)r.joined);
                else std::fprintf(stderr,"Receiver grouped transfer: site=0x%x calls=%llu words=%llu\n",sites_[n],
                    (unsigned long long)r.calls,(unsigned long long)r.words);
            }
        }
    };
    static void record(unsigned transfer,std::size_t words,bool joined=false) {
        static const bool report=[] {
            const auto *value=std::getenv("HALO2_RECEIVER_TRANSFER_STATS");
            return value && *value;
        }();
        if(report) {
            thread_local Stats stats;
            auto &receipt=stats.transfers[transfer];
            ++receipt.calls;
            receipt.words+=words;
            receipt.joined+=joined;
        }
    }
    bool commit(unsigned transfer,std::uint32_t address,std::span<const std::uint32_t> words) const {
        std::span<const void *const> inert;
        if(receipts_) {
            if(anchors_(receipts_,address,words.size_bytes()))return false;
            inert={&receipts_,1};
        }
        if(!source_runtime_try_write_words(bank_,address,words,serial_,inert))return false;
        record(transfer,words.size());
        return true;
    }

    static bool arguments_retained(const Scope &scope,std::uint32_t site,std::uint32_t address,
        std::span<const std::uint32_t> words) {
        return scope.commit(site==0x134e2au?6:7,address,words);
    }

    static bool overlaps(std::span<const std::byte> bytes,const void *p,std::size_t n) {
        const auto a=reinterpret_cast<std::uintptr_t>(bytes.data()),b=reinterpret_cast<std::uintptr_t>(p);
        return a<b?b-a<bytes.size():a-b<n;
    }
    struct HostFrame {
        std::uint32_t &pc;
        std::span<const std::byte> state;
        bool aliases(std::span<const std::byte> bytes) const {
            return overlaps(bytes,&pc,sizeof pc) || overlaps(bytes,state.data(),state.size());
        }
    };

    struct ShadowArguments {
        std::uint32_t stop,flags,camera,center,threshold,auxiliary,bias,cluster;
        bool matches(std::uint32_t stack) const {
            return stop==0x60300000u && !flags && camera==stack+32u &&
                   center==camera+448u && auxiliary==0x556e18u && !bias;
        }
    };
    static_assert(sizeof(ShadowArguments)==32u);

    // The private 134C00 caller places its single frustum and centre next
    // to the seven arguments. 135690 may dispatch 11E600 on cluster NONE.
    // Only a distinct, unobserved transfer can publish the whole frame.
    static bool setup_retained(const Scope &scope,physics_contact_runtime_detail::State &s,HostFrame host) {
#if defined(__x86_64__) && !defined(_MSC_VER)
        namespace view=native_view_setup;
        using Word=std::uint32_t;
        auto &g=s.gp;
        const auto stack=g[4];
        if(stack!=scope.root_stack_ || stack<0x60000044u || stack>0x60100000u-492u || (stack&3u) ||
           g[0]!=2u || g[1]!=1u || g[2]!=((stack+32u)&0xffffff00u) || (s.other_flags&0x400u) ||
           (_mm_getcsr()&0x1f80u)!=0x1f80u)return false;
        constexpr Word header=secondary_view+offsetof(view::RenderView,first_handle);
        constexpr Word fields=secondary_view+offsetof(view::RenderView,flags);
        constexpr Word bytes=sizeof(view::RenderView)-offsetof(view::RenderView,flags);
        static_assert(bytes==0x74u && camera_bytes==view::frustum_node_stride);
        const auto frame=scope.bank_.try_read_view(stack,492u);
        const auto context=scope.bank_.try_read_view(secondary_view,4u);
        const auto tag=scope.bank_.try_read_view(view::globals::default_tag_low,2u);
        const auto one=scope.bank_.try_read_view(view::globals::one,4u);
        if(!frame || !context || !tag || !one)return false;
        ShadowArguments args;
        std::memcpy(&args,frame->data(),sizeof(args));
        const Word cluster=args.cluster;
        if(!args.matches(stack) || cluster==view::none ||
           cluster!=Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(cluster)))))return false;
        Word buffer;
        std::memcpy(&buffer,context->data(),4u);
        if(!buffer || (buffer&3u))return false;
        const std::array<SourceRuntimeNativeWriteRange,4> ranges{{
            {stack-68u,68u},{header,8u},{fields,bytes},{buffer,camera_bytes+4u}}};
        // Check actual host spans as well as the source layout. Distinct
        // source mappings can still name the same physical bytes.
        const std::array inputs{*frame,*context,*tag,*one};
        for(const auto input:inputs)if(host.aliases(input))return false;
        std::array<std::span<const std::byte>,4> outputs;
        for(std::size_t i=0;i<ranges.size();++i) {
            const auto [p,n]=ranges[i];
            if(scope.anchors_(scope.receipts_,p,n))return false;
            const auto extent=scope.bank_.try_write_extent(p,n);
            if(!extent || host.aliases(*extent))return false;
            for(const auto input:inputs)if(overlaps(input,extent->data(),n))return false;
            for(std::size_t j=0;j<i;++j)if(overlaps(outputs[j],extent->data(),n))return false;
            outputs[i]=*extent;
        }
        std::array<Word,camera_words> camera;
        std::array<Word,3> origin;
        Word limit;
        std::uint16_t default_tag;
        std::memcpy(camera.data(),frame->data()+32u,camera_bytes);
        std::memcpy(origin.data(),frame->data()+480u,sizeof(origin));
        std::memcpy(&limit,one->data(),sizeof limit);
        std::memcpy(&default_tag,tag->data(),sizeof default_tag);

        SourceRuntimeNativeWriteWindow writes(scope.bank_,ranges,scope.serial_,std::array{scope.receipts_},
            SourceRuntimeNativeWriteWindow::ShadowSetup{});
        if(!writes)return false;
        const auto store=[&](Word address,auto value) {
            if(!writes.store(address,std::as_bytes(std::span(&value,1))))std::terminate();
        };
        const auto words=[&](Word address,const auto &values) {
            if(!writes.store_words(address,values))std::terminate();
        };
        // Stack residue from the child's EDI, ESI, EBP, return address
        // and nine parameters through the four saved parent registers.
        const std::array residue{g[7],secondary_view,args.camera,0x134c3eu,secondary_view,
            g[0],args.camera,cluster,args.auxiliary,args.center,args.threshold,g[2],args.bias,g[7],g[6],g[5],g[3]};
        words(stack-68u,residue);
        store(header+4u,std::uint16_t(cluster));
        store(header+6u,default_tag);
        store(header,view::none);
        store(fields+0x18u,g[0]);
        store(fields,args.flags);
        store(fields+4u,std::uint16_t(1));
        words(fields+8u,origin);
        store(fields+0x14u,args.threshold);
        store(fields+0x24u,args.bias); // EDX carries the plane byte, argument six is the bias.
        store(fields,args.flags); // no plane
        words(buffer+4u,camera);
        store(buffer,std::uint16_t(1));
        store(fields+0x70u,args.auxiliary);
        store(fields+0x38u,0u);
        store(fields,view::view_flags::has_flag_ptr);
        words(fields+0x3cu,std::array<Word,12>{});
        // MOVSS clears the upper lanes. Keep the authored COMISS order for NaNs.
        // If the comparison is above, TEST CH,1 sees only the flag pointer.
        s.xmm[0]=_mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(limit)));
        s.xmm[3]=_mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(args.threshold)));
        s.flags.scalar_compare(s.xmm[0],s.xmm[3],false);
        const Word status=!(s.flags.cf || s.flags.zf);
        if(status)s.flags.logic(0u,1);
        store(fields+0x1cu,status);
        g[0]=status;g[1]=1u;g[2]=1u;g[3]=1u;g[4]=stack-16u;g[5]=args.camera;g[6]=secondary_view;
        host.pc=status?0x13586au:0x13585cu;
        record(3,camera_words);
        record(12,writes.writes()-camera_words);
        return true;
#else
        (void)scope;(void)s;(void)host;
        return false;
#endif
    }


    // The joined 135B60 exit has two writable ranges inside one checked
    // stack view. Bind them once. The two bytes at stack+16 and the five
    // caller words above stack+36 do not belong to these 25 stores.
    struct RejectionStack {
        std::uint32_t stack;
        std::byte *data;
        unsigned count{};

        static bool accepts(const SourceRuntimeNativeWriteWindow& window,std::uint32_t sp,
                            std::span<const std::byte> frame) {
            static const bool reference=std::getenv("HALO2_REFERENCE_SHADOW_REJECTION_STACK")!=nullptr;
            const auto &a=window.blocks_[0],&b=window.blocks_[1];
            return !reference && frame.size()>=84u && a.base==sp-48u && a.last==63u &&
                   b.base==sp+18u && b.last>=17u && a.bytes==frame.data() && b.bytes==frame.data()+66u;
        }
        bool store(std::uint32_t address,std::span<const std::byte> value) {
            const auto offset=address-(stack-48u);
            if((value.size()!=1u && value.size()!=4u) ||
               (offset>64u-value.size() && offset-66u>18u-value.size()))return false;
            std::memcpy(data+offset,value.data(),value.size());
            ++count;
            return true;
        }
        unsigned writes() const {return count;}
        void commit(SourceRuntimeNativeWriteWindow &window) const {
            window.writes_+=count;
            static const bool report=std::getenv("HALO2_RECEIVER_TRANSFER_STATS")!=nullptr;
            if(report) {
                struct Stats {
                    unsigned long long calls{},stores{};
                    ~Stats(){std::fprintf(stderr,"Shadow rejection stack: calls=%llu stores=%llu\n",calls,stores);}
                };
                thread_local Stats stats;
                ++stats.calls;
                stats.stores+=count;
            }
        }
    };

    template<class Stores>
    static void rejection_stores(Stores& window,HostFrame host,
        std::uint32_t entry,std::uint32_t ebx,std::uint32_t ebp,std::uint32_t esi,
        std::uint32_t containment,std::uint32_t first,std::uint32_t second) {
        const auto store=[&](std::uint32_t site,std::uint32_t address,auto value){
            host.pc=site;
            if(!window.store(address,std::as_bytes(std::span(&value,1))))std::terminate();
        };
        store(0x135974u,entry-4u,ebx);
        store(0x135975u,entry-8u,ebp);
        store(0x13597au,entry-12u,esi);
        store(0x135983u,first,std::uint8_t{1});
        store(0x135985u,second,std::uint8_t{1});
        store(0x135987u,containment,std::uint8_t{0});
    }
    template<class State> static void publish_rejection(State& state,const ShadowSphereCache::Result& result) {
        for(unsigned i=0;i<result.xmm.size();++i) {
            std::memset(&state.xmm[i],0,sizeof state.xmm[i]);
            std::memcpy(&state.xmm[i],&result.xmm[i],4u);
        }
    }

    // 135970's mode-1 negative exit. Prove the actual two caller layouts,
    // including output pointers, before replacing any part of the child.
    // Use the live saved registers and write all six stack stores in order,
    // even when the same sphere was rejected on an earlier display frame.
    static const ShadowSphereCache::Result *reject_retained(const Scope &scope,
        std::array<std::uint32_t,8>& g,HostFrame host,ShadowSphereCache::Caller caller) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const bool object=caller==ShadowSphereCache::Caller::Object;
        const auto entry=g[4];
        if(entry!=scope.root_stack_-(object?0xa4u:0x84u) || entry<0x6000000cu ||
           entry>0x600fffbfu || (entry&3u))return nullptr;
        const auto frame=scope.bank_.try_read_view(entry-12u,12u+0x41u);
        const auto view=scope.bank_.try_read_view(secondary_view+0x2a68u,24u);
        const auto center=scope.bank_.try_read_view(g[1],12u);
        if(!frame || !view || !center || host.aliases(*frame) || host.aliases(*view) || host.aliases(*center) ||
           overlaps(*view,frame->data(),frame->size()) || overlaps(*center,frame->data(),frame->size()))return nullptr;
        std::array<std::uint32_t,9> args;
        std::memcpy(args.data(),frame->data()+12u,sizeof args);
        std::uint32_t mode;
        std::memcpy(&mode,view->data()+20u,4u);
        if(mode!=1u)return nullptr;
        if(object) {
            if(args[0]!=0x135c07u || args[6]!=entry+0x36u || args[7]!=entry+0x40u ||
               args[8]!=entry+0x38u)return nullptr;
        } else if(args[0]!=0x1371b0u || args[6]!=entry+0x37u || args[7]!=entry+0x36u ||
                  args[8]!=entry+0x35u)return nullptr;
        const std::array<SourceRuntimeNativeWriteRange,2> ranges{{
            {entry-12u,12u},{entry+(object?0x36u:0x35u),object?11u:3u}}};
        for(const auto &range:ranges)
            if(scope.anchors_(scope.receipts_,range.address,range.bytes))return nullptr;
        SourceRuntimeNativeWriteWindow window(scope.bank_,ranges,scope.serial_,std::array{scope.receipts_});
        if(!window)return nullptr;
        ShadowSphereCache::Key key;
        std::memcpy(key.sphere.data(),center->data(),12u);
        key.sphere[3]=args[1];
        std::memcpy(key.volume.data(),view->data(),16u);
        key.mxcsr=_mm_getcsr();
        if((key.mxcsr&0x1f80u)!=0x1f80u)return nullptr;
        const auto *result=scope.spheres_->rejection(caller,key);
        if(!result)return nullptr;
        rejection_stores(window,host,entry,g[3],g[5],g[6],args[6],args[7],args[8]);
        g[0]=0;
        g[2]=args[8];
        g[4]=entry+36u;
        host.pc=0x135ad0u;
        if(result->mxcsr!=key.mxcsr)_mm_setcsr(result->mxcsr);
        return result;
#else
        (void)scope;(void)g;(void)host;(void)caller;
        return nullptr;
#endif
    }

    // Preflight both sphere choices and the optional auxiliary word, but
    // load them only after the initial stores in case mappings share backing.
    struct GeometrySources { const std::byte *mode,*spheres,*owner; };
    std::optional<GeometrySources> geometry_sources(std::uint32_t auxiliary,std::uint32_t data,
        const HostFrame *host=nullptr) const {
        const auto mode=bank_.try_read_view(secondary_view+0x2a78u,4u);
        const auto spheres=bank_.try_read_view(data+0x3cu,0x24u);
        if(!mode || !spheres)return std::nullopt;
        const auto owner=auxiliary?bank_.try_read_view(auxiliary+0x14u,4u):std::nullopt;
        if(auxiliary && !owner)return std::nullopt;
        if(host && (host->aliases(*mode) || host->aliases(*spheres) ||
                    (owner && host->aliases(*owner))))return std::nullopt;
        return GeometrySources{mode->data(),spheres->data(),owner?owner->data():nullptr};
    }

    // 135BA0..135C02 initializes four locals, prepares eight 135970 arguments
    // and spills the radius. Both callers release the window before 135970.
    template<class Stores>
    static void geometry_stores(Stores &window,std::uint32_t stack,
        const std::byte *base,const GeometrySources &source,std::uint32_t object_data,GeometryInputs &inputs) {
        const auto initial=window.writes();
        const auto store=[&](std::uint32_t address,auto word) {
            // All destinations are within the two admitted ranges.
            if(!window.store(address,std::as_bytes(std::span(&word,1))))std::terminate();
        };
        store(stack+0x1cu,std::uint8_t{1});
        store(stack+0x14u,std::uint8_t{1});
        store(stack+0x12u,std::uint8_t{1});
        store(stack+0x20u,object_data);
        std::uint32_t auxiliary{};
        if(source.owner)std::memcpy(&auxiliary,source.owner,4u);
        std::memcpy(&inputs.mode,source.mode,4u);
        std::memcpy(&inputs.radius,source.spheres+(inputs.mode?0x20u:0u),4u);
        std::uint32_t position;
        std::memcpy(&inputs.sky,base+0x34u,4u);
        std::memcpy(&position,base+0x2cu,4u);
        std::memcpy(&inputs.object,base+0x28u,4u);
        store(stack-4u,stack+0x14u);
        store(stack-8u,stack+0x1cu);
        store(stack-12u,stack+0x12u);
        store(stack-16u,inputs.sky);
        store(stack-20u,position);
        store(stack-24u,inputs.object);
        store(stack+24u,inputs.radius);
        store(stack-28u,auxiliary);
        store(stack-32u,inputs.radius);
        store(stack-36u,0x135c07u);
        record(8,window.writes()-initial-3u); // The other three writes are bytes.
    }

    static bool geometry_retained(const Scope &scope,std::uint32_t stack,std::uint32_t auxiliary,
        std::uint32_t object_data,GeometryInputs &inputs) {
        const auto frame=scope.bank_.try_read_view(stack-36u,36u+0x38u);
        const auto source=scope.geometry_sources(auxiliary,object_data);
        if(!frame || !source)return false;
        const std::array<SourceRuntimeNativeWriteRange,2> ranges{{{stack-36u,36u},{stack+18u,18u}}};
        std::span<const void *const> inert;
        if(scope.receipts_) {
            for(const auto &range:ranges)
                if(scope.anchors_(scope.receipts_,range.address,range.bytes))return false;
            inert={&scope.receipts_,1};
        }
        SourceRuntimeNativeWriteWindow window(scope.bank_,ranges,scope.serial_,inert);
        if(!window)return false;
        geometry_stores(window,stack,frame->data()+36u,*source,object_data,inputs);
        return true;
    }

    // 135B60's unforced rejection has no queue or stamp stores. Its parent
    // layout is independent of the current shadow volume. Resolve the live
    // handle, epoch and object data before testing the current sphere pair.
    // The side override at 135C39 still uses the current object's byte +6.
    static const ShadowSphereCache::Result *object_return_retained(const Scope& scope,
        std::array<std::uint32_t,8>& g,HostFrame host,const ObjectCall *call,ObjectRun *run) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        using Word=std::uint32_t;
        // At 134E2A/134EE0 the five parent words have not been pushed.
        // The complete alias check below includes all five destinations.
        const auto entry=g[4]-(call?20u:0u),stack=entry-36u;
        if(entry!=scope.root_stack_-0x5cu || entry<0x60000054u ||
           entry>0x600fffecu || (entry&3u))return nullptr;
        if(call && (entry<0x60000080u || (*call)[4]))return nullptr;
        constexpr auto bytes=48u+0x38u;
        const auto *fields=run && call && run==scope.run_ && run->bound_to(&scope,host.state,&host.pc)
            ? &run->fields_:nullptr;
        const auto frame=fields?std::optional{std::span(fields->frame,bytes)}
                               :scope.bank_.try_read_view(stack-48u,bytes);
        if(!frame || host.aliases(*frame))return nullptr;
        const auto read=[&](Word at,unsigned bytes) -> const std::byte* {
            const auto input=scope.bank_.try_read_view(at,bytes);
            if(!input || host.aliases(*input) || overlaps(*input,frame->data(),frame->size()))return nullptr;
            return input->data();
        };
        const auto word=[](const std::byte* p){Word value;std::memcpy(&value,p,4u);return value;};
        const auto *base=frame->data()+48u;
        const auto caller=call?(*call)[0]:word(base+36u);
        const auto index=(call?(*call)[1]:word(base+40u))&65535u;
        if(caller!=0x134e2fu && caller!=0x134ee5u)return nullptr;
        const auto *view=fields?fields->view:read(secondary_view+0x2a60u,0x74u);
        if(!view || (word(view)&0x80u) || !word(view+24u) || word(view+28u)!=1u)return nullptr;
        const auto *epoch=fields?fields->epoch:read(0x4eabccu,4u),*stamp=read(0x4eabd0u+index*4u,4u);
        if(!epoch || !stamp || word(epoch)==word(stamp))return nullptr;
        const auto *pool=fields?fields->pool:read(0x4ecbd0u,4u);
        if(!pool)return nullptr;
        const auto array=word(pool);
        const auto *rows=fields && fields->array==array?fields->rows:read(array+0x44u,4u);
        const auto *header=rows?read(word(rows)+index*12u+8u,4u):nullptr;
        if(!header)return nullptr;
        const auto data=word(header);
        const auto *body=read(data,0x60u);
        if(!body)return nullptr;
        const auto auxiliary=word(view+0x70u);
        const auto *owner=fields && fields->auxiliary==auxiliary?fields->owner:
            auxiliary?read(auxiliary+0x14u,4u):nullptr;
        if(auxiliary && !owner)return nullptr;
        const std::array<SourceRuntimeNativeWriteRange,2> ranges{{{stack-48u,64u},{stack+18u,call?38u:18u}}};
        for(const auto &range:ranges)
            if(scope.anchors_(scope.receipts_,range.address,range.bytes))return nullptr;
        // Test before opening a window, which marks dirty pages even if
        // abandoned. On an overlap the original parent and x87 child own
        // every effect. A denied write likewise resumes at the first load.
        ShadowSphereCache::Key key;
        std::memcpy(key.sphere.data(),body+0x50u,16u);
        std::memcpy(key.volume.data(),view+8u,16u);
        key.mxcsr=_mm_getcsr();
        const auto rejected=scope.spheres_->object_rejection(key);
        if(!rejected)return nullptr;
        if(run && (!call || run!=scope.run_))return nullptr;
        if(run && !run->live()) {
            const auto &cursor=scope.services_.instruction_cursor;
            // An unusual host alias can still take the ordinary one-call
            // path. Never keep its lease over the following list reads.
            if(overlaps(*frame,&scope,sizeof scope) || overlaps(*frame,&scope.serial_,sizeof scope.serial_) ||
               overlaps(*frame,run,sizeof *run) || overlaps(*frame,scope.spheres_,sizeof *scope.spheres_) ||
               overlaps(*frame,scope.receipts_,run->receipt_bytes_) ||
               overlaps(*frame,&scope.services_,sizeof scope.services_) ||
               overlaps(*frame,cursor.service_sites.data(),cursor.service_sites.size_bytes()) ||
               (cursor.first_trace && overlaps(*frame,cursor.first_trace,1)) ||
               (cursor.second_trace && overlaps(*frame,cursor.second_trace,1)))run=nullptr;
        }
        std::optional<SourceRuntimeNativeWriteWindow> single;
        auto &writes=run?run->writes_:single;
        if(!writes) {
            writes.emplace(scope.bank_,ranges,scope.serial_,std::array{scope.receipts_});
            if(!*writes){writes.reset();return nullptr;}
            if(run) {
                run->owner_=&scope;
                ++run->windows;
                static const bool single=std::getenv("HALO2_REFERENCE_SHADOW_OBJECT_FIELDS")!=nullptr;
                if(!single)run->fields_={frame->data(),host.state.data(),view,epoch,pool,rows,owner,
                                          &host.pc,host.state.size(),array,auxiliary};
            }
        } else {
            if(run->owner_!=&scope || !RejectionStack::accepts(*writes,stack,*frame))return nullptr;
            ++run->reused;
            if(fields)++run->field_uses;
        }
        auto &window=*writes;
        if(call) {
            if(!window.store_words(entry,*call))std::terminate();
            record(caller==0x134e2fu?6:7,call->size(),true);
            host.pc=caller-5u;
        }
        const auto publish=[&](auto &backing) {
            const auto store=[&](Word address,auto value) {
                if(!backing.store(address,std::as_bytes(std::span(&value,1))))std::terminate();
            };
            const auto initial=backing.writes();
            store(stack+12u,g[3]);store(stack+8u,g[5]);store(stack+4u,g[6]);store(stack,g[7]);
            record(11,backing.writes()-initial);
            GeometryInputs inputs;
            geometry_stores(backing,stack,base,{view+24u,body+0x3cu,owner},data,inputs);
            rejection_stores(backing,host,stack-36u,data+0x50u,inputs.sky,inputs.radius,
                stack+18u,stack+28u,stack+20u);
            const auto side=std::uint8_t((~std::to_integer<unsigned>(body[6]))&1u);
            host.pc=0x135c39u;
            store(stack+20u,side);
            return side;
        };
        std::uint8_t side;
        if(RejectionStack::accepts(window,stack,*frame)) {
            RejectionStack output{stack,window.blocks_[0].bytes};
            side=publish(output);
            output.commit(window);
        } else side=publish(window);
        g[0]=0;g[1]=data;g[2]=((stack+20u)&~255u)|side;
        host.pc=0x135db1u;
        const auto *result=scope.spheres_->record_object_return(key,*rejected);
        if(!call && detail::RenderVisibilityStats::active)
            detail::RenderVisibilityStats::active->outcome(word(base+40u),false);
        if(result->mxcsr!=key.mxcsr)_mm_setcsr(result->mxcsr);
        return result;
#else
        (void)scope;(void)g;(void)host;(void)call;(void)run;
        return nullptr;
#endif
    }

    // 135B60 has read the epoch and reserved its locals. Only the four
    // register saves are unconditional. A stamped object or a nonordinary
    // input resumes at the stamp lookup with exactly those four stores.
    static ObjectSaves object_saves_retained(const Scope &scope,std::array<std::uint32_t,8>& g,
        std::uint32_t &pc,std::span<const std::byte> state,ObjectInputs &inputs) {
        const auto stack=g[4]-16u;
        const auto frame=scope.bank_.try_read_view(stack-36u,36u+0x38u);
        const HostFrame host{pc,state};
        if(!frame || host.aliases(*frame))return ObjectSaves::Refused;
        const std::array<SourceRuntimeNativeWriteRange,2> ranges{{{stack-36u,52u},{stack+18u,18u}}};
        std::span<const void *const> inert;
        if(scope.receipts_) {
            for(const auto &range:ranges)
                if(scope.anchors_(scope.receipts_,range.address,range.bytes))return ObjectSaves::Refused;
            inert={&scope.receipts_,1};
        }
        SourceRuntimeNativeWriteWindow window(scope.bank_,ranges,scope.serial_,inert);
        if(!window)return ObjectSaves::Refused;
        const auto push=[&](std::uint32_t site,std::uint32_t value) {
            pc=site;
            if(!window.store(g[4]-4u,std::as_bytes(std::span(&value,1))))std::terminate();
            g[4]-=4u;
        };
        const auto *base=frame->data()+36u;
        push(0x135b69u,g[3]);
        push(0x135b6au,g[5]);
        pc=0x135b6bu;
        std::memcpy(&g[5],base+0x28u,4u);
        push(0x135b6fu,g[6]);
        push(0x135b70u,g[7]);
        record(11,window.writes());

        // Read the actual backing after the saves. A redirected cursor or a
        // host register alias must go through the ordinary ordered accesses.
        const auto load=[&](std::uint32_t address,std::uint32_t &value) {
            const std::byte *word;
            if(const auto *page=scope.bank_.direct_page(address,4u))
                word=page->bytes+(address&4095u);
            else {
                const auto view=scope.bank_.try_read_view(address,4u);
                if(!view)return false;
                word=view->data();
            }
            if(host.aliases({word,4u}))return false;
            std::memcpy(&value,word,4u);
            return true;
        };
        const auto index=g[5]&0xffffu;
        std::uint32_t pool,rows,auxiliary;
        if(!load(0x4eabd0u+index*4u,inputs.stamp) || inputs.stamp==g[2] ||
           !load(0x4ecbd0u,pool) || !load(pool+0x44u,rows) ||
           !load(secondary_view+0x2ad0u,auxiliary) || !load(rows+index*12u+8u,inputs.data))
            return ObjectSaves::Saved;
        const auto source=scope.geometry_sources(auxiliary,inputs.data,&host);
        if(!source)return ObjectSaves::Saved;
        geometry_stores(window,stack,base,*source,inputs.data,inputs.geometry);
        return ObjectSaves::Geometry;
    }

    // Only the unobserved shadow object caller of 135970 has this frame.
    // Prove the three output pointers and the complete path to the first
    // frustum call before the first write. The BSP and sky callers differ.
    static bool frustum_retained(const Scope &scope,std::array<std::uint32_t,8>& g,
        std::uint32_t& pc,std::uint32_t& radius) {
        const auto entry=g[4];
        if(entry<0x6000001cu || entry>0x600fffbfu || (entry&3u))return false;
        const auto block=scope.bank_.try_read_view(entry-28u,28u+0x41u);
        const auto mode=scope.bank_.try_read_view(secondary_view+0x2a7cu,4u);
        const auto camera=scope.bank_.try_read_view(secondary_view,4u);
        if(!block || !mode || !camera)return false;
        // A source alias or redirected PC must not change a preloaded word.
        const auto overlaps=[](const void *p,std::size_t n,const void *q,std::size_t m){
            const auto a=reinterpret_cast<std::uintptr_t>(p);
            const auto b=reinterpret_cast<std::uintptr_t>(q);
            return a<b?b-a<n:a-b<m;
        };
        for(const auto input:{*mode,*camera})
            if(overlaps(input.data(),4u,block->data(),block->size()) ||
               overlaps(input.data(),4u,&pc,sizeof pc))return false;
        if(overlaps(&pc,sizeof pc,block->data(),block->size()))return false;
        std::array<std::uint32_t,9> args;
        std::memcpy(args.data(),block->data()+28u,sizeof args);
        std::uint32_t kind,frustum;
        std::memcpy(&kind,mode->data(),4u);
        std::memcpy(&frustum,camera->data(),4u);
        if(kind || (args[5]&255u) || args[0]!=0x135c07u ||
           args[6]!=entry+0x36u || args[7]!=entry+0x40u || args[8]!=entry+0x38u)return false;
        const std::array<SourceRuntimeNativeWriteRange,2> ranges{{{entry-28u,28u},{entry+0x36u,11u}}};
        std::span<const void *const> inert;
        if(scope.receipts_){
            for(const auto &range:ranges)
                if(scope.anchors_(scope.receipts_,range.address,range.bytes))return false;
            inert={&scope.receipts_,1};
        }
        SourceRuntimeNativeWriteWindow window(scope.bank_,ranges,scope.serial_,inert);
        if(!window)return false;
        const auto store=[&](std::uint32_t site,std::uint32_t address,auto value){
            pc=site;
            if(!window.store(address,std::as_bytes(std::span(&value,1))))std::terminate();
        };
        const auto push=[&](std::uint32_t site,std::uint32_t word){
            store(site,g[4]-4u,word);
            g[4]-=4u;
        };
        g[2]=args[8];
        push(0x135974u,g[3]);
        push(0x135975u,g[5]);
        g[5]=args[6];
        push(0x13597au,g[6]);
        g[6]=g[0];
        g[0]=args[7];
        g[3]=(g[3]&0xffffff00u)|1u;
        store(0x135983u,g[0],std::uint8_t{1});
        store(0x135985u,g[2],std::uint8_t{1});
        store(0x135987u,g[5],std::uint8_t{0});
        g[0]=std::uint32_t(std::int32_t(std::int16_t(args[4])));
        radius=args[1];
        push(0x1359acu,g[7]);
        g[7]=frustum;
        push(0x1359afu,g[5]);
        push(0x1359b0u,g[1]);
        push(0x1359b1u,0x1359b6u);
        record(10,window.writes()-3u);
        return true;
    }

    // 136EA0 issues eight argument pushes and one return-address push.
    // Only inspect the backing before admission. Read both operands at their
    // actual instruction boundaries, including when the radius aliases a push.
    static bool instance_retained(const Scope &scope,std::array<std::uint32_t,8>& g,std::uint32_t& pc) {
        const auto stack=g[4];
        const auto position=scope.bank_.try_read_view(stack+0x14u,4u);
        const auto radius=scope.bank_.try_read_view(g[6]+0x48u,4u);
        if(!position || !radius)return false;
        const std::array ranges{SourceRuntimeNativeWriteRange{stack-36u,36u}};
        std::span<const void *const> inert;
        if(scope.receipts_) {
            if(scope.anchors_(scope.receipts_,stack-36u,36u))return false;
            inert={&scope.receipts_,1};
        }
        SourceRuntimeNativeWriteWindow window(scope.bank_,ranges,scope.serial_,inert);
        if(!window)return false;
        const auto push=[&](std::uint32_t site,std::uint32_t word) {
            pc=site;
            if(!window.store(g[4]-4u,std::as_bytes(std::span(&word,1))))std::terminate();
            g[4]-=4u;
        };
        g[0]=g[4]+0x11u;push(0x13718cu,g[0]);
        g[0]=g[4]+0x16u;push(0x137191u,g[0]);
        g[0]=g[4]+0x1bu;push(0x137196u,g[0]);
        pc=0x137197u;std::memcpy(&g[0],position->data(),4u);
        push(0x13719bu,0u);push(0x13719du,g[0]);push(0x13719eu,g[2]);push(0x13719fu,g[1]);
        pc=0x1371a0u;std::memcpy(&g[1],radius->data(),4u);
        g[7]=g[6]+0x3cu;push(0x1371a6u,g[1]);
        g[1]=g[7];g[0]=g[5];push(0x1371abu,0x1371b0u);
        record(9,window.writes());
        return true;
    }

    static bool fill_retained(const Scope &scope,std::uint32_t site,std::uint32_t address,
        std::uint32_t count,std::uint32_t value) {
        if(value==0 && count &&
           ((site==0x13741eu && address==secondary_view+0x21cu && count==16u) ||
            (site==0x137435u && address==secondary_view+0x25cu && count<=zeros_.size())))
            return scope.commit(site==0x13741eu?0:1,address,std::span(zeros_).first(count));
        if(site==0x137457u && address==secondary_view+0x1cu && count==none_.size() && value==0xffffffffu)
            return scope.commit(2,address,none_);
        if(site==0xc3e51u || site==0xc45d4u)
            return scope.commit(site==0xc3e51u?4:5,address,std::span(zeros_).first(camera_words));
        return false;
    }

    static bool copy_camera_retained(const Scope &scope,std::uint32_t source,std::uint32_t destination,std::uint32_t count) {
        constexpr std::size_t max_words=6*camera_words;
        if(!count || count>max_words || count%camera_words)return false;
        const auto bytes=std::size_t(count)*sizeof(std::uint32_t);
        const auto input=scope.bank_.try_read_view(source,bytes);
        const auto output=scope.bank_.try_write_extent(destination,bytes);
        if(!input || !output)return false;
        // Two source mappings may name overlapping host storage. Preserve
        // forward REP MOVSD semantics for either kind of overlap.
        const std::less<const std::byte *> before;
        if(before(output->data(),input->data()+bytes) && before(input->data(),output->data()+bytes))return false;
        std::array<std::uint32_t,max_words> words;
        std::memcpy(words.data(),input->data(),bytes);
        return scope.commit(3,destination,std::span(words).first(count));
    }

    inline static thread_local const Scope *active_{};
    inline static constexpr std::array<std::uint32_t,512> zeros_{};
    inline static constexpr auto none_=[] {
        std::array<std::uint32_t,128> words{};
        words.fill(0xffffffffu);
        return words;
    }();
    SourceRuntimeMemory &bank_;
    const SourceRuntimeWriteSerial &serial_;
    const SourcePhysicsContactRuntimeServices &services_;
    std::uint32_t root_stack_;
    Root root_;
    const Scope *previous_;
    const void *receipts_{};
    bool (*anchors_)(const void*,std::uint32_t,std::size_t) noexcept{};
    // Standalone original-instruction oracles exercise the adapters without
    // a retained bank. Link the commit operations only for a bound scope.
    decltype(&setup_retained) setup_;
    decltype(&fill_retained) fill_;
    decltype(&copy_camera_retained) copy_;
    decltype(&arguments_retained) arguments_;
    decltype(&geometry_retained) geometry_;
    decltype(&instance_retained) instance_;
    decltype(&frustum_retained) frustum_;
    decltype(&object_saves_retained) saves_;
    decltype(&reject_retained) reject_;
    decltype(&object_return_retained) rejected_object_;
    ShadowSphereCache *spheres_{};
    ObjectRun *run_{};
};

template<class State>
const Scope *current(const State &state) {
    const auto *scope=Scope::current(state.memory,state.services);
    if(!scope || state.observe)return nullptr;
    const auto *cursor=state.instruction_cursor;
    if(!state.literal_service_sites || !cursor || cursor!=&state.services.instruction_cursor || !cursor->position ||
       (cursor->first_trace && *cursor->first_trace) || (cursor->second_trace && *cursor->second_trace))return nullptr;
    return scope;
}

template<class State>
bool Scope::shadow_setup(State &state) {
    const auto *scope=native_receiver_transfers::current(state);
    if(!scope || scope->root_!=Root::Shadow || !scope->receipts_ || !scope->anchors_ ||
       state.image!=SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx || state.fp.count || state.fp.top ||
       !state.live_instruction_cursor() || !State::has_literal_service_sites(*state.instruction_cursor) ||
       !state.services.required_owner || !native_required_owner_policy_detail::preserves_instruction_policy(state.services) ||
       reference() || reference_shadow_setup())return false;
    HostFrame host{*state.instruction_cursor->position,std::as_bytes(std::span(&state,1))};
    if(overlaps(host.state,&host.pc,4u))return false;
    return scope->setup_(*scope,state,host);
}


template<class State>
bool Scope::reject_sphere(State& state,ShadowSphereCache::Caller caller) {
    const auto *scope=native_receiver_transfers::current(state);
    if(!scope || !scope->spheres_ || scope->root_!=Root::Shadow || state.gp[0]!=secondary_view ||
       state.image!=SourcePhysicsContactImage::TitleUpdate15 || state.fp.count || state.fp.top ||
       !state.live_instruction_cursor() || ShadowSphereCache::reference())return false;
    HostFrame host{*state.instruction_cursor->position,std::as_bytes(std::span(&state,1))};
    if(overlaps(host.state,&host.pc,4u))return false;
    const auto* result=scope->reject_(*scope,state.gp,host,caller);
    if(!result)return false;
    publish_rejection(state,*result);
    state.flags.logic(0,1);
    return true;
}

template<class State>
bool Scope::reuse_rejected_object(State& state,const ObjectCall *call,ObjectRun *run) {
    const auto *scope=native_receiver_transfers::current(state);
    if(!scope || !scope->spheres_ || scope->root_!=Root::Shadow || (!call && state.gp[0]!=secondary_view) ||
       state.image!=SourcePhysicsContactImage::TitleUpdate15 || state.fp.count || state.fp.top ||
       !state.live_instruction_cursor() || ShadowSphereCache::reference())return false;
    static const bool scalar=std::getenv("HALO2_REFERENCE_OBJECT_ADMISSION_SAVES") ||
        std::getenv("HALO2_REFERENCE_SHADOW_OBJECT_RETURNS");
    if(scalar)return false;
    HostFrame host{*state.instruction_cursor->position,std::as_bytes(std::span(&state,1))};
    if(overlaps(host.state,&host.pc,4u))return false;
    const auto *result=scope->rejected_object_(*scope,state.gp,host,call,run);
    if(!result)return false;
    publish_rejection(state,*result);
    auto& esp=state.gp[4];
    esp=state.flags.plus(esp-(call?20u:0u)-0x14u,0x14u,4)+20u;
    return true;
}

template<class State>
Scope::ObjectSaves Scope::object_saves(State &state,ObjectInputs &inputs) {
    const auto *scope=native_receiver_transfers::current(state);
    if(!scope || scope->root_!=Root::Shadow || state.gp[4]!=scope->root_stack_-0x70u ||
       state.gp[0]!=secondary_view || state.image!=SourcePhysicsContactImage::TitleUpdate15 ||
       state.fp.count || state.fp.top || !state.live_instruction_cursor())return ObjectSaves::Refused;
    static const bool scalar=std::getenv("HALO2_REFERENCE_OBJECT_ADMISSION_SAVES")!=nullptr;
    const auto bytes=std::as_bytes(std::span(&state,1));
    auto *pc=state.instruction_cursor->position;
    if(scalar || overlaps(bytes,pc,4u))return ObjectSaves::Refused;
    return scope->saves_(*scope,state.gp,*pc,bytes,inputs);
}

template<class State>
bool Scope::frustum_arguments(State& state,std::uint32_t& radius) {
    // 135B60 enters 135970 at the parent's ESP minus nine words.
    const auto *scope=native_receiver_transfers::current(state);
    if(!scope || scope->root_!=Root::Shadow || state.gp[4]!=scope->root_stack_-0xa4u ||
       state.gp[0]!=secondary_view || state.image!=SourcePhysicsContactImage::TitleUpdate15 ||
       state.fp.count || state.fp.top || !state.live_instruction_cursor())return false;
    auto *pc=state.instruction_cursor->position;
    const auto p=reinterpret_cast<std::uintptr_t>(pc),s=reinterpret_cast<std::uintptr_t>(&state);
    if(p<s?s-p<sizeof *pc:p-s<sizeof state)return false;
    static const bool scalar=std::getenv("HALO2_REFERENCE_SHADOW_FRUSTUM_ARGUMENTS")!=nullptr;
    return !scalar && scope->frustum_(*scope,state.gp,*pc,radius);
}

template<class State>
bool Scope::instance_arguments(State& state) {
    // 134C00 keeps three saved registers, the view and the return address.
    // 136EA0 reserves 0x3c bytes and saves four more registers.
    const auto* scope=native_receiver_transfers::current(state);
    if(!scope || scope->root_!=Root::Shadow || state.gp[4]!=scope->root_stack_-0x60u ||
       state.gp[5]!=secondary_view || state.image!=SourcePhysicsContactImage::TitleUpdate15 ||
       state.fp.count || state.fp.top || !state.live_instruction_cursor())return false;
    static const bool scalar=std::getenv("HALO2_REFERENCE_BSP_INSTANCE_ARGUMENTS")!=nullptr;
    return !scalar && scope->instance_(*scope,state.gp,*state.instruction_cursor->position);
}

template<class State>
bool clear_camera(State &state,std::uint32_t site) {
    const auto *scope=current(state);
    if(!scope || state.image!=SourcePhysicsContactImage::TitleUpdate15 || (state.other_flags&0x400u) ||
       *state.instruction_cursor->position!=site)return false;
    auto &g=state.gp;
    if(!scope->clear_camera(g[4],site,g[7],g[1],g[0]))return false;
    g[7]+=camera_bytes;
    g[1]=0;
    return true;
}
} // namespace halo2::native_receiver_transfers
