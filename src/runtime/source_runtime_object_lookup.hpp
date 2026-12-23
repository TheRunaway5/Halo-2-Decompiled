#pragma once

#include "halo2/raw_datum_pool.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <bit>
#include <cstring>

namespace halo2::detail {
// Same signed high-water bound, wrapping element address and nonzero salt
// as source_raw_datum_lookup. Only the ordinary reads of one retained World
// may use this path. No pool, row or address survives a call into the World.
inline std::uint32_t source_runtime_object_header(const SourceRuntimeMemory& memory,
    std::uint32_t pool,std::uint32_t datum) {
    if(datum==0xffffffffu)return 0;
    if constexpr(std::endian::native==std::endian::little) {
        if(const auto layout=memory.try_read_view(pool+0x24u,0x24u)) {
            const auto field=[&](unsigned at) {
                std::uint32_t word;
                std::memcpy(&word,layout->data()+(at-0x24u),sizeof(word));
                return word;
            };
            const auto index=datum&0xffffu;
            if(std::int32_t(index)>=std::bit_cast<std::int32_t>(field(0x38)))return 0;
            const auto row=field(0x44)+field(0x24)*index;
            if(const auto id=memory.try_read_view(row,2)) {
                std::uint16_t salt;
                std::memcpy(&salt,id->data(),sizeof(salt));
                return salt && salt==datum>>16?row:0;
            }
        }
    }
    // Split or unavailable fields retain the scalar read and fault order.
    const SourceRawDatumPoolServices storage{.read=[&](auto at,auto n){return memory.view(at,n);}};
    return source_raw_datum_lookup(pool,datum,storage);
}
} // namespace halo2::detail
