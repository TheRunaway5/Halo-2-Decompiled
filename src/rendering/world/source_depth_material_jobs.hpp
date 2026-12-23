#pragma once
#include "halo2/native_parallel.hpp"
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <vector>

namespace halo2::detail {
inline bool use_depth_material_jobs(bool sealed,bool reusable,std::size_t count) {
    // A live camera borrow, a diagnostic reconstruction or an inline
    // reference keeps the original single-threaded material walk.
    return sealed && reusable && count>=96 &&
        !std::getenv("HALO2_REFERENCE_INLINE_DEPTH_MATERIALS") &&
        !std::getenv("HALO2_REFERENCE_INLINE_CAMERA_JOBS") &&
        !std::getenv("HALO2_REFERENCE_MAIN_THREAD_DEPTH_INPUT") &&
        !std::getenv("HALO2_REFERENCE_FULL_DEPTH_MATERIAL_LOADS") &&
        !std::getenv("HALO2_REFERENCE_AUTHORED_PASS_LOOKUP") &&
        !std::getenv("HALO2_VERIFY_ACTIVE_MATERIALS") &&
        !std::getenv("HALO2_VERIFY_DEPTH_MATERIAL_OWNERS") &&
        native_parallel_workers()!=0;
}

// Each slot reads only the selected material, including its immutable pass
// and bitmap banks. The display owner alone checks Cache metadata and
// appends identities. Only this caller can accept a prepared slot.
template<class Owner,class Admit,class Copy>
void prepare_depth_material_owners(std::vector<Owner>& output,std::size_t count,
    bool sealed,bool reusable,Admit&& admit,Copy&& copy) {
    if(!use_depth_material_jobs(sealed,reusable,count)) {
        output.reserve(count);
        for(std::size_t n=0;n<count;++n) {
            admit(n);
            output.push_back(copy(n));
        }
        return;
    }

    constexpr std::size_t bands=4;
    std::array<std::size_t,bands> prepared{};
    output.resize(count);
    const auto boundary=[count](std::size_t band) {return count*band/bands;};
    const auto accept=[&](std::size_t band) {
        for(auto n=boundary(band);n<boundary(band+1);++n) {
            admit(n);
            if(n>=prepared[band])output[n]=copy(n);
        }
    };
    native_parallel_for_owner_first(bands,[&](std::size_t band) {
        if(!band)return accept(band);
        // A projection only copies values. Even a failed allocation must
        // leave the caller's errno and the source diagnostic order intact.
        const int saved=errno;
        auto n=boundary(band);
        try {
            for(;n<boundary(band+1);++n)output[n]=copy(n);
        } catch(...) {
            // Retry this slot and the remainder of the band inline, after
            // each actual authored-pass check, if the owner reaches them.
        }
        errno=saved;
        prepared[band]=n;
    });
    // All workers have retired before a slot is consumed or its input
    // leaves scope, including when the first band's admission failed.
    for(std::size_t band=1;band<bands;++band)accept(band);
}
}
