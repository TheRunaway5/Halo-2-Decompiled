#include "halo2/native_tu15_render_prepare.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/source_physics_entry_observation.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "native_tu15_empty_attachments.hpp"
#include "physics/runtime/native_tu15_attachment_schedule_systems.hpp"
#include <atomic>
#include <bit>
#include <cstring>
#include <cstdlib>
#include <iostream>

namespace halo2 {
bool detail::EmptyRenderAttachments::submit(std::uint32_t object,std::uint32_t mode,std::uint32_t flags,Work* work) const {
    return EmptyRenderAttachmentBatch(*this).submit(object,mode,flags,work);
}
bool detail::EmptyRenderAttachmentBatch::submit(std::uint32_t object,std::uint32_t mode,std::uint32_t flags,Work* work) {
    try {
        if(attempt(object,mode,flags,work))return true;
    } catch(...) {
        window_.reset();
        throw;
    }
    window_.reset();
    return false;
}
bool detail::EmptyRenderAttachmentBatch::attempt(std::uint32_t object,std::uint32_t mode,std::uint32_t flags,Work* work) {
    const auto& [memory,camera_receipts,sp,cursor,serial]=pair_;
    constexpr auto below_sp=EmptyRenderAttachments::below_sp;
    // The top-level World caller discards both integer ABIs. Neither empty
    // branch performs arithmetic on x87/SSE. Keep their full stack effects,
    // including overwritten arguments, the probe and the saved registers.
    namespace attachments=native_object_attachments;
    using Locals=attachments::Locals;
    constexpr auto frame=std::uint32_t(sizeof(Locals));
    static_assert(frame+16u==below_sp);
    static const bool reference=[] {
        const auto* v=std::getenv("HALO2_REFERENCE_INACTIVE_RENDER_ATTACHMENTS");return v && *v;
    }();
    const auto depth=reference?frame+8u:below_sp;
    if(std::endian::native!=std::endian::little || sp<depth || sp>0xfffffff4u ||
       source_physics_entry_observers().contains(&memory))return false;
    const auto locals=sp-frame;
    const auto stack=memory.try_write_extent(sp-depth,depth+12u);
    if(!stack)return false;
    // Re-resolve both pools on each object. Reject even a backing alias of
    // the caller stack before looking through a pointer that could change
    // on one of the argument, save or local stores.
    const auto read=[&](std::uint32_t at,std::uint32_t& value) {
        const auto view=memory.try_read_view(at,4);
        if(!view)return false;
        const auto p=reinterpret_cast<std::uintptr_t>(view->data());
        const auto base=reinterpret_cast<std::uintptr_t>(stack->data());
        if(p<base+stack->size() && base<p+4u)return false;
        std::memcpy(&value,view->data(),4);return true;
    };
    const auto index=object&65535u;
    std::uint32_t pool,rows,body,head,definition{};
    if(!read(0x4ecbd0u,pool) || !read(pool+0x44u,rows) || !read(rows+12u*index+8u,body) ||
       !read(body+0xdcu,head) || head!=0xffffffffu)return false;
    const bool schedule=(mode&65535u)==0;
    std::uint32_t inactive{};
    constexpr auto stride=std::uint32_t(sizeof(attachments::ObjectAttachment));
    if(schedule) {
        std::uint32_t tag,table,count;
        if(!read(body,tag) || !read(0x4f0414u,table) || !read(table+16u*(tag&65535u)+8u,definition) ||
           !read(definition+0x94u,count))return false;
        if(std::bit_cast<std::int32_t>(count)>0) {
            // A sound, effect or light row does no marker work here. A real
            // marker tag can call BAD60 and mutate the list, so prove the
            // entire short walk is call-free before the first stack write.
            std::uint32_t list;
            if(reference || count>32u || !read(definition+0x98u,list))return false;
            for(std::uint32_t i=0;i<count;++i) {
                const auto row=list+i*stride;
                std::uint32_t group,datum;
                if(!read(row,group) || (attachments::placed_at_markers(group) &&
                   (!read(row+4u,datum) || datum!=attachments::none)))return false;
            }
            inactive=count;
        }
    }
    const auto publish=[&](auto put) {
        constexpr auto caller_return=0x60300000u;
        put(sp,caller_return);put(sp+4u,flags);put(sp-4u,0); // D7241 saves EBP.
        put(sp,caller_return);put(sp+4u,mode);put(sp+8u,object);
        put(sp-4u,0x4197au);
        put(sp-8u,0); // 32A679 saves ECX. Full writable extent proves both page reads.
        put(locals-4u,0x4197au); // 32A69F moves the return word.
        put(locals-4u,0); // 4197A saves EDI in the same slot.
        if(schedule) {
            put(locals-8u,0); // 41994 saves ESI.
            put(locals+offsetof(Locals,object_index),index);
            put(locals+offsetof(Locals,definition),definition);
            put(locals+offsetof(Locals,lens_flares),0);
            put(locals+offsetof(Locals,attachment_index),0);
            if(inactive) {
                // 419DB..419E0 saves EBX, clears the byte offset and saves
                // EBP. 41BEA and 41BEE update both locals on every iteration.
                put(locals-12u,0);put(locals+offsetof(Locals,attachment_offset),0);put(locals-16u,0);
                for(std::uint32_t i=1;i<=inactive;++i) {
                    put(locals+offsetof(Locals,attachment_index),i);
                    put(locals+offsetof(Locals,attachment_offset),i*stride);
                }
            }
        }
        cursor=0x41c02u;
    };
    const std::array ranges{SourceRuntimeNativeWriteRange{sp-depth,depth+12u}};
    const std::array allowed{camera_receipts};
    if(serial && !reference) {
        const bool reused=window_.has_value();
        if(!reused)window_.emplace(memory,ranges,*serial,allowed);
        if(*window_) {
            publish([&](std::uint32_t at,std::uint32_t value) {
                if(!window_->store(at,std::as_bytes(std::span(&value,1))))
                    throw FormatError("Attachment schedule write escaped its admitted caller frame");
            });
            if(work)*work={inactive,true,reused};
            return true;
        }
        window_.reset();
    }
    // Subscribers requiring every store still see the separate writes.
    SourceRuntimeNativeWriteLease lease(memory,ranges,allowed);
    if(!lease)return false;
    publish([&](std::uint32_t at,std::uint32_t value) {
        memory.write(at,std::as_bytes(std::span(&value,1)));
    });
    if(work)*work={inactive,false};
    return true;
}
namespace {
struct Stats {
    std::atomic<std::uint64_t> queues{},objects{},geometry{},requests{},empty_pairs{},inactive_pairs{},inactive_rows{},windows{},reused{};
    ~Stats(){if(const auto* v=std::getenv("HALO2_NATIVE_RENDER_PREPARE_STATS");v&&*v)
        std::cerr<<"Native render prepare stats: queues="<<queues<<" objects="<<objects<<
            " geometry="<<geometry<<" resource_calls="<<requests<<" empty_pairs="<<empty_pairs<<
            " inactive_pairs="<<inactive_pairs<<" inactive_rows="<<inactive_rows<<" stack_windows="<<windows<<
            " reused_windows="<<reused<<'\n';}
};
Stats& stats(){static Stats s;return s;}
void invoke(PhysicsLiveWorldTu15& world,std::uint32_t entry,SourcePhysicsWorldRuntimeAbi& abi,NativeTu15PhysicsFrameFp& fp) {
    abi.x87_status=fp.status;abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};
    world.run_actual(entry,abi);fp={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
}
NativeTu15RenderPrepareServices services(PhysicsLiveWorldTu15& world) {
    NativeTu15RenderPrepareServices s;
    s.update_d7230=[&](auto object,auto mode,auto flags,auto& fp) {
        ++stats().objects;auto abi=world.prepare_source_call(std::array{flags});
        abi.gp[0]=object;abi.gp[3]=mode;invoke(world,0xd7230u,abi,fp);
    };
    s.attached_41970=[&](auto mode,auto object,auto& fp) {
        if(world.try_run_native_render_attachment_tu15(mode,object,fp))return;
        auto abi=world.prepare_source_call(std::array{mode,object});
        invoke(world,0x41970u,abi,fp);
    };
    return s;
}
}
void source_native_render_prepare_tu15(PhysicsLiveWorldTu15& world,std::uint32_t context,std::uint32_t mode,
    NativeTu15PhysicsFrameFp& fp,const detail::EmptyRenderAttachments* empty) {
    auto callbacks=services(world);
    std::uint64_t hits{},inactive{},rows{},windows{},reused{};
    static const bool individual=std::getenv("HALO2_REFERENCE_INDIVIDUAL_ATTACHMENT_WINDOWS")!=nullptr;
    std::optional<detail::EmptyRenderAttachmentBatch> batch;
    if(empty && !individual)batch.emplace(*empty);
    if(empty)callbacks.try_empty_pair=[&](auto object,auto pass,auto flags) {
        detail::EmptyRenderAttachments::Work work;
        if(!(batch?batch->submit(object,pass,flags,&work):empty->submit(object,pass,flags,&work)))return false;
        if(work.inactive_rows){++inactive;rows+=work.inactive_rows;}
        windows+=work.window;reused+=work.reused;
        ++hits;return true;
    };
    ++stats().queues;native_tu15_render_prepare_41c70(world.memory(),context,mode,fp,callbacks);
    batch.reset();
    if(hits){stats().objects+=hits;stats().empty_pairs+=hits-inactive;stats().windows+=windows;stats().reused+=reused;}
    if(inactive){stats().inactive_pairs+=inactive;stats().inactive_rows+=rows;}
}
void source_native_render_object_prepare_tu15(PhysicsLiveWorldTu15& world,std::uint32_t mode,std::uint32_t object,
    std::uint32_t flags,NativeTu15PhysicsFrameFp& fp) {
    native_tu15_render_object_prepare_41c10(world.memory(),mode,object,flags,fp,services(world));
}
std::uint32_t source_native_render_geometry_tu15(PhysicsLiveWorldTu15& world,std::uint32_t unit,
    std::uint8_t request,std::uint8_t owner,NativeTu15PhysicsFrameFp& fp) {
    ++stats().geometry;
    return native_tu15_render_geometry_449d0(world.memory(),unit,request,owner,fp,[&](auto header,auto& arithmetic) {
        ++stats().requests;return world.request_render_geometry_tu15(3u,header,arithmetic);
    });
}
}
