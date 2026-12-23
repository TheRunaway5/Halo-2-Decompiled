#pragma once
#include "halo2/cache.hpp"
#include "halo2/physics_contact_record.hpp"
#include <cstring>
#include <optional>
#include <span>
#include <vector>

namespace halo2::native_frame_contrail {

// A draw gets its own camera, vertex bank and stack. The source contributes
// read-only rows. A scalar crossing either overlay follows the original
// whole-operand read and cannot be combined into an ordinary native view.
class DrawMemory final : public SourcePhysicsContactMemory {
    const SourcePhysicsContactMemory &source;
    Vec3 eye;
    std::vector<std::byte> scratch = std::vector<std::byte>(0x100000);
    static constexpr std::uint32_t camera = 0x4c65c0u;

public:
    static constexpr std::uint32_t base = 0x6ff00000u;
    DrawMemory(const SourcePhysicsContactMemory &m, Vec3 e) : source(m), eye(e) {}
    DrawMemory(const DrawMemory &) = delete;
    DrawMemory &operator=(const DrawMemory &) = delete;

    std::byte *private_bytes(std::uint32_t at, std::size_t size) noexcept {
        if (at < base || size > scratch.size() || at - base > scratch.size() - size) return nullptr;
        return scratch.data() + (at - base);
    }

    std::optional<std::span<const std::byte>> try_read_view(std::uint32_t at, std::size_t size) const noexcept override {
        if (!size || size > (std::uint64_t{1} << 32) - at) return {};
        const auto end = std::uint64_t(at) + size;
        if (at < base + scratch.size() && end > base) {
            if (at < base || end > base + scratch.size()) return {};
            return std::span(scratch).subspan(at - base, size);
        }
        if (at < camera + 12u && end > camera) {
            if (at < camera || end > camera + 12u) return {};
            return std::as_bytes(std::span(&eye, 1)).subspan(at - camera, size);
        }
        return source.try_read_view(at, size);
    }

    void read(std::uint32_t at, std::span<std::byte> out) const override {
        if (at >= base && std::uint64_t(at) + out.size() <= base + scratch.size())
            std::memcpy(out.data(), scratch.data() + (at - base), out.size());
        else if (at >= camera && std::uint64_t(at) + out.size() <= camera + 12u)
            std::memcpy(out.data(), reinterpret_cast<const std::byte *>(&eye) + (at - camera), out.size());
        else source.read(at, out);
    }
    void write(std::uint32_t at, std::span<const std::byte> in) override {
        auto *p = private_bytes(at, in.size());
        if (!p) throw FormatError("Contrail presentation attempted to mutate source state");
        std::memcpy(p, in.data(), in.size());
    }
    void word(std::uint32_t p, std::uint32_t value) { write(p, std::as_bytes(std::span(&value, 1))); }
};
} // namespace halo2::native_frame_contrail
