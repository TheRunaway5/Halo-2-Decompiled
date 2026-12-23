#pragma once
#include "halo2/source_runtime_memory.hpp"
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <utility>

namespace halo2::detail {
// A relocation may replace any body. Read the allocation and full row
// anew for each lookup. A refusal keeps the checked lookup and fault order.
inline std::pair<std::uint32_t,std::uint32_t> try_presented_body(
        const SourceRuntimeMemory& memory,std::uint32_t pool,std::uint32_t object) noexcept {
    if constexpr(std::endian::native!=std::endian::little)return {};
    const auto start=pool+0x24u;
    const auto *page=memory.direct_page(start,0x24u);
    if(!page || object==0xffffffffu)return {};
    const auto field=[&](unsigned offset) {
        std::uint32_t value;
        std::memcpy(&value,page->bytes+(start&4095u)+offset,4);
        return value;
    };
    const auto index=object&65535u;
    if(std::int32_t(index)>=std::bit_cast<std::int32_t>(field(0x14u)))return {};
    const auto row=field(0x20u)+field(0)*index;
    const auto *slot=memory.direct_page(row,12u);
    if(!row || !slot)return {};
    const auto *data=slot->bytes+(row&4095u);
    std::uint16_t salt;
    std::memcpy(&salt,data,2);
    if(!salt || salt!=object>>16u)return {};
    std::uint32_t body;
    std::memcpy(&body,data+8u,4);
    return body?std::pair{row,body}:std::pair{0u,0u};
}
// A read phase can span several fields of one ordinary allocation. Resolve
// the allocation once. Split extents use the original per-field view in
// source order, including 32-bit address wrapping and individual faults.
// A borrow ends before a guard callback, store or call back into the World.
class PresentedReadFields {
    const SourceRuntimeMemory &memory_;
    std::uint32_t base_;
    std::span<const std::byte> bytes_;
public:
    PresentedReadFields(const SourceRuntimeMemory &memory,std::uint32_t base,
                        std::size_t bytes,bool individual)
        :memory_(memory),base_(base) {
        if(!individual) {
            if(const auto *page=memory.direct_page(base,bytes))
                bytes_={page->bytes+(base&4095u),bytes};
            else if(const auto view=memory.try_read_view(base,bytes))bytes_=*view;
        }
    }
    const std::byte *field(std::uint32_t offset,std::size_t size)const {
        if(offset<=bytes_.size() && size<=bytes_.size()-offset)
            return bytes_.data()+offset;
        return memory_.view(base_+offset,size).data();
    }
    std::uint32_t operator()(std::uint32_t offset)const {
        const auto data=field(offset,4);
        if constexpr(std::endian::native==std::endian::little) {
            std::uint32_t result;
            std::memcpy(&result,data,sizeof(result));
            return result;
        }
        return std::to_integer<std::uint32_t>(data[0]) |
            (std::to_integer<std::uint32_t>(data[1])<<8) |
            (std::to_integer<std::uint32_t>(data[2])<<16) |
            (std::to_integer<std::uint32_t>(data[3])<<24);
    }
    std::uint16_t half(std::uint32_t offset)const {
        const auto data=field(offset,2);
        return std::uint16_t(std::to_integer<unsigned>(data[0]) |
            (std::to_integer<unsigned>(data[1])<<8));
    }
};
} // namespace halo2::detail
