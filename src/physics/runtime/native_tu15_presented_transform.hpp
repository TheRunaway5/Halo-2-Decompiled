#pragma once

#include "halo2/physics_contact_record.hpp"
#include <array>
#include <cstdint>

namespace halo2::native_presented_transform {
using Word=std::uint32_t;
struct Rows {
    std::array<Word,4> translation;
    Word component;
};

// Only the B95D0 placement owner can offer a private stack. The ordinary
// 1D8ED0 entry and its verification replay keep every ordered access.
struct Provider {
    inline static thread_local const Provider *current{};
    const SourcePhysicsContactMemory *bank;
    const Word *cursor;
    const void *context;
    bool (*pack)(const void *,Word,Word,Word,Rows&) noexcept;
};

inline bool prepare(const SourcePhysicsContactMemory& bank,const Word *cursor,
                    Word stack,Word frame,Word matrix,Rows& out) noexcept {
    const auto *p=Provider::current;
    return p && p->bank==&bank && p->cursor==cursor &&
           p->pack(p->context,stack,frame,matrix,out);
}
} // namespace halo2::native_presented_transform
