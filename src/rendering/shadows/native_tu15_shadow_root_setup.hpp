#pragma once
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/source_shadow_frame_tu15.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "pstencil/native_tu15_shape_copy_systems.hpp"
#include "rendering/native_tu15_object_hierarchy_root_systems.hpp"
#include "rendering/shadows/source_shadow_collection_stats.hpp"

namespace halo2::detail {
inline bool reference_shadow_dispatch() {
    static const bool reference=[] {
        const auto* p=std::getenv("HALO2_REFERENCE_SHADOW_DISPATCH");
        return p && *p && *p!='0';
    }();
    return reference;
}

// The live shadow caller owns [ESP-100h, ESP) and supplies an ordinary
// top-level return slot. The caller checks the camera receipt range and
// diagnostic bindings. Decline *before* the first store on every fallback.
struct ShadowRootSetup {
    using Word=std::uint32_t;
    using Flags=physics_contact_runtime_detail::Flags;
    SourceRuntimeMemory& memory;
    SourcePhysicsContactRuntimeAbi& abi;
    const SourceRuntimeWriteSerial& serial;
    const void* receipts;
    Word& cursor;

    Word read(Word address,unsigned width=4) const {
        Word value{};
        std::memcpy(&value,memory.view(address,width).data(),width);
        return value;
    }
    template<class T>
    static void put(SourceRuntimeNativeWriteWindow& writes,Word address,T value) {
        if(!writes.store(address,std::as_bytes(std::span(&value,1))))
            throw std::logic_error("Shadow setup escaped its caller stack");
    }
    void flags(const Flags& f) const {abi.eflags=(abi.eflags&~0x8d5u)|f.bits();}

    // 3D7B0 calls BBD10. Keep the partial-register writes and the deliberate
    // overlap of the scratch byte with the high byte of saved ECX.
    bool eligible() const {
        static const bool reference=[] {
            const auto* p=std::getenv("HALO2_REFERENCE_OBJECT_HIERARCHY_ROOT");
            return p && *p;
        }();
        auto& g=abi.gp;
        const auto sp=g[4],owner=g[6];
        if(reference || g[7]!=sp-0xf8u)return false;
        const std::array ranges{SourceRuntimeNativeWriteRange{sp-16u,16},
                                SourceRuntimeNativeWriteRange{g[7],1}};
        SourceRuntimeNativeWriteWindow w(memory,ranges,serial,std::array{receipts});
        if(!w)return false;
        put(w,sp-4u,g[1]);put(w,sp-8u,g[3]);put(w,sp-1u,std::uint8_t{});
        put(w,sp-12u,0x3d7bfu);
        struct Walk {
            using Access=native_object_hierarchy_root::Access;
            const ShadowRootSetup& root;
            SourceRuntimeNativeWriteWindow& stores;
            Word pool{};
            bool blocked{};
            Word load32(Access kind,Word at) {
                const auto value=root.read(at);
                if(kind==Access::table_pointer) {
                    pool=value;
                    put(stores,root.abi.gp[4]-16u,root.abi.gp[6]);
                }
                return value;
            }
            std::uint8_t load8(Access,Word at) const {return std::uint8_t(root.read(at,1));}
            Word entry_handle() const {return root.abi.gp[6];}
            void step_header(Word,std::uint8_t,Word body) const {root.abi.gp[2]=body;}
            void begin_walk(Word) {}
            void begin_object() {}
            void inspect_object() {}
            void advance_parent() {}
            void finish(bool result) {blocked=result;}
        } walk{*this,w};
        native_object_hierarchy_root::object_hierarchy_root::check(walk,walk);
        put(w,g[7],std::uint8_t(!walk.blocked && owner==read(0x4ce3f0u)));
        g[0]=(walk.pool&~255u)|Word(!walk.blocked);
        g[1]&=0xffffffu;
        Flags f;f.logic(g[7],4);flags(f);
        g[4]+=4u;cursor=0x3d7deu;
        if(auto* stats=shadow_collection_stats())++stats->eligibility;
        return true;
    }

    // C3960 initializes 31 words, then copies the selected light parameters.
    // Each REP iteration is still one logical store, including overwritten zeros.
    bool project() const {
        static const bool diagnostic=[] {
            const auto* ref=std::getenv("HALO2_REFERENCE_SHAPE_COPY");
            const auto* verify=std::getenv("HALO2_VERIFY_SHAPE_COPY");
            return (ref && *ref) || (verify && *verify);
        }();
        auto& g=abi.gp;
        const auto sp=g[4],source=g[0],out=g[2];
        if(diagnostic || source!=0x48c5b8u || out!=sp-0x100u || (abi.eflags&1024u))return false;
        const std::array ranges{SourceRuntimeNativeWriteRange{sp-8u,8},
                                SourceRuntimeNativeWriteRange{out,124}};
        SourceRuntimeNativeWriteWindow w(memory,ranges,serial,std::array{receipts});
        if(!w)return false;
        put(w,sp-4u,g[6]);put(w,sp-8u,g[7]);
        struct Projection {
            using Access=native_shape_copy::shape_copy::Access;
            const ShadowRootSetup& root;
            SourceRuntimeNativeWriteWindow& stores;
            void clear_started() {}
            Word step() const {return 4;}
            void leaving() {}
            std::uint16_t load16(Access,Word at) const {return std::uint16_t(root.read(at,2));}
            Word load32(Access,Word at) const {return root.read(at);}
            void store32(Access kind,Word at,Word value) const {
                put(stores,at,value);
                if(kind!=Access::clear && kind!=Access::kind_store)
                    root.abi.gp[((at-root.abi.gp[2])>>2u)&1u]=value;
            }
        } shape{*this,w};
        const auto result=native_shape_copy::shape_copy::copy(shape,shape,source,out);
        Flags f;
        if(result==native_shape_copy::shape_copy::Outcome::simple) {
            f.logic(0,2);
            cursor=0xc3988u;
        } else {
            g[2]=f.plus(out,4u,4);
            cursor=0xc39adu;
        }
        flags(f);g[4]+=4u;
        if(auto* stats=shadow_collection_stats())++stats->projection;
        return true;
    }

    // 3DC80. Only the parentless caller and global-light override are
    // admitted here. Keep the actual 3DDC0 cache owner, its frame validation,
    // and all mutations on a miss. Release the write lease before entering it.
    bool lighting(const SourcePhysicsContactRuntimeServices& services) const {
        auto& g=abi.gp;
        const auto sp=g[4],owner=read(sp+4u);
        const auto rows=read(read(0x4ecbd0u)+0x44u);
        const auto body=read(rows+(owner&65535u)*12u+8u),mode=read(body+7u,1);
        const bool global=mode&1u;
        if(!global) {
            // 3DC9E saves ESI before the parent read. Reject even host-side
            // aliases of this store before testing the parent early.
            auto parent=memory.try_read_view(body+0x14u,4);
            auto save=memory.try_write_extent(sp-4u,4);
            if(!parent || !save)return false;
            const auto p=reinterpret_cast<std::uintptr_t>(parent->data());
            const auto q=reinterpret_cast<std::uintptr_t>(save->data());
            if((p<q?q-p:p-q)<4u || read(body+0x14u)!=0xffffffffu)return false;
        }
        {
            const auto bytes=global?4u:12u;
            const std::array ranges{SourceRuntimeNativeWriteRange{sp-bytes,bytes}};
            SourceRuntimeNativeWriteWindow w(memory,ranges,serial,std::array{receipts});
            if(!w)return false;
            put(w,sp-4u,g[6]);
            if(!global) {put(w,sp-8u,owner);put(w,sp-12u,0x3dccdu);}
        }
        Flags f;
        g[1]=owner;g[2]=(rows&~255u)|mode;
        if(global) {
            g[0]=f.plus(read(0x4eabc4u),0x1cu,4);
            cursor=0x3dcafu;
        } else {
            g[0]=body;g[4]=sp-12u;g[6]=0;
            f.minus(0xffffffffu,0xffffffffu,4);flags(f);
            source_run_shadow_frame_tu15(memory,0x3ddc0u,abi,*abi.floating_point,services,{});
            if(g[4]!=sp-4u)throw std::logic_error("Shadow light cache returned to a different frame");
            f.minus(g[0],0xffffffffu,4);
            bool active=false;
            if(!f.zf) {
                const auto pool=read(0x515f14u);
                g[2]=read(pool+0x44u);
                g[0]=g[2]+((g[0]&65535u)<<8u);
                g[1]=(pool&~255u)|read(g[0]+3u,1);
                active=f.logic(g[1],1)!=0;
            }
            g[0]=active?f.plus(g[0],0x54u,4):g[6];
            cursor=active?0x3dcf1u:0x3dcf7u;
        }
        g[6]=read(sp-4u);g[4]=sp+8u;flags(f);
        if(auto* stats=shadow_collection_stats())++stats->lighting;
        return true;
    }
};
} // namespace halo2::detail
