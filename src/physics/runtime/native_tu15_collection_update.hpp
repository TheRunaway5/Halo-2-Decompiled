#pragma once
#include "halo2/native_tu15_collection_inputs.hpp"
#include "halo2/physics_contact_record.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "physics/runtime/native_tu15_world_leaves_systems.hpp"
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <cstring>
#include <optional>
#include <span>

namespace halo2::native_collection_exchange {
inline bool overlap(const void *left,unsigned n,const void *right,unsigned m) noexcept {
    const auto x=reinterpret_cast<std::uintptr_t>(left),y=reinterpret_cast<std::uintptr_t>(right);
    return x<=y ? y-x<n : x-y<m;
}

namespace setup {
using Word = std::uint32_t;
using namespace native_world_leaves::collection_agent;
using Range = SourceRuntimeNativeWriteRange;
struct Update {
    CdBody wrapper;
    std::array<Range, 2> ranges;

    // 3043B1 through the CALL at 3043DB. No child runs with the window open.
    template<class Window>
    void write(Window &window, const NativeTu15CollectionInputs &a) const {
        const auto push = ranges[0].address, body = ranges[1].address;
        const auto put = [&](Word at, Word value) {
            if (!window.store(at, std::as_bytes(std::span(&value, 1))))
                throw std::logic_error("304350 child setup escaped its two admitted ranges");
        };
        put(body + offsetof(CdBody, motion), wrapper.motion);
        put(body + offsetof(CdBody, parent), wrapper.parent);
        put(push + 16, globals::candidate_filter);
        put(body + offsetof(CdBody, shape), wrapper.shape);
        put(push + 12, a.input);
        put(body + offsetof(CdBody, shape_key), wrapper.shape_key);
        put(push + 8, body);
        put(push + 4, a.body_a);
        put(push, 0x3043e0u);
    }
};

// The timer can publish stores before gather. Check the caller's four words
// here, after that phase. Only fully committed side-effect-free pages allow
// us to read shape and key before the wrapper stores. A physical alias of
// either output must preserve the interleaved source loads.
inline std::optional<Update> prepare(const SourcePhysicsContactMemory &bank,
                                     const NativeTu15CollectionInputs &a,
                                     Word frame, const Locals &local) noexcept {
    if (std::endian::native != std::endian::little || frame < 20 ||
        std::uint64_t(frame) + 0x330u != ((a.stack - 4u) & ~15u) ||
        a.stack < 4u || std::uint64_t(a.stack) + 20 > 0x100000000ull ||
        a.stack + 4 != local.body_a || a.stack + 8 != local.body_b ||
        a.stack + 12 != local.input || a.stack + 16 != local.output ||
        local.wrapper_body != frame + 0x30u) return {};
    const auto page = [&](Word at, unsigned bytes, bool write = false) -> const std::byte * {
        const auto *p = bank.direct_page(at, bytes);
        return p && (!write || p->writable) ? p->bytes + (at & 4095u) : nullptr;
    };
    const auto *args = page(local.body_a, 16);
    const std::array original{a.body_a, a.body_b, a.input, a.output};
    if (!args || std::memcmp(args, original.data(), 16)) return {};
    const auto *body = page(a.body_b, 12);
    if (!body) return {};
    Word shape, key, motion;
    std::memcpy(&shape, body + offsetof(CdBody, shape), 4);
    std::memcpy(&key, body + offsetof(CdBody, shape_key), 4);
    std::memcpy(&motion, body + offsetof(CdBody, motion), 4);
    if (std::uint64_t(shape) + sizeof(ShapeHeader) > 0x100000000ull) return {};
    const auto *inner = page(shape + offsetof(ShapeHeader, inner), 4);
    const auto *push = page(frame - 20, 20, true);
    const auto *wrapper = page(local.wrapper_body, sizeof(CdBody), true);
    if (!inner || !push || !wrapper) return {};
    const auto touches = [&](const std::byte *read, unsigned size) {
        return overlap(push, 20, read, size) || overlap(wrapper, sizeof(CdBody), read, size);
    };
    if (overlap(push, 20, wrapper, sizeof(CdBody)) || touches(args, 16) ||
        touches(body, 12) || touches(inner, 4)) return {};
    Word collection;
    std::memcpy(&collection, inner, 4);
    return Update{{collection, key, motion, a.body_b},
                  {Range{frame - 20, 20}, Range{local.wrapper_body, sizeof(CdBody)}}};
}
} // namespace setup
} // namespace halo2::native_collection_exchange
