#pragma once
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif

namespace halo2 {
// A reused model pose must leave the same arithmetic state as recomputing
// it on this thread. Other architectures and diagnostic modes always rebuild.
class ModelPoseEffects {
public:
    struct Effects {
        unsigned mxcsr{};
        std::uint16_t control{},status{};
        int error{};
        bool normal{},available{};
    };
    static Effects capture() {
        Effects out;
        const auto *scalar=std::getenv("HALO2_REFERENCE_SCALAR_SKINNING");
        const auto *verify=std::getenv("HALO2_VERIFY_SIMD_SKINNING");
        out.normal=!(scalar && *scalar) && !(verify && *verify);
        out.error=errno;
#if defined(__x86_64__) && !defined(_MSC_VER)
        out.mxcsr=_mm_getcsr();
        asm volatile("fnstcw %0\n\tfnstsw %1":"=m"(out.control),"=m"(out.status)::"memory");
        out.available=true;
#endif
        return out;
    }
    void record(const Effects &before) {
        const auto after=capture();
        effects_=after;
        effects_ready_=before.available && after.available && before.normal && after.normal &&
            (before.mxcsr&0x1f80u)==0x1f80u && (before.control&0x3fu)==0x3fu &&
            (before.mxcsr&~0x3fu)==(after.mxcsr&~0x3fu) &&
            before.control==after.control && before.status==after.status && before.error==after.error;
    }
    bool covered_by(const Effects &now)const {
        // This x64 pose calculation uses SSE arithmetic. Only borrow when its
        // recorded sticky effects are already present; never replay exceptions.
        return effects_ready_ && now.available && now.normal &&
            (now.mxcsr&~0x3fu)==(effects_.mxcsr&~0x3fu) &&
            (now.mxcsr&effects_.mxcsr&0x3fu)==(effects_.mxcsr&0x3fu) &&
            now.control==effects_.control && now.status==effects_.status && now.error==effects_.error;
    }
private:
    Effects effects_{};
    bool effects_ready_{};
};
}
