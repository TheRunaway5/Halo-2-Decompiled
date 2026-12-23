#pragma once
#include "physics/runtime/native_tu15_frame_item_detach.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_item_detach {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;

struct Counts {
    std::uint64_t calls{}, direct{}, detached{}, empty{}, absent{}, members{}, secondary{}, refused{}, stores{};
    ~Counts() {
        if (calls)
            std::fprintf(stderr, "Native item detach: calls=%llu direct=%llu detached=%llu empty=%llu "
                         "absent=%llu members=%llu secondary=%llu refused=%llu stores=%llu\n",
                         (unsigned long long)calls, (unsigned long long)direct, (unsigned long long)detached,
                         (unsigned long long)empty, (unsigned long long)absent, (unsigned long long)members,
                         (unsigned long long)secondary, (unsigned long long)refused, (unsigned long long)stores);
    }
};

inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts result;
    return &result;
}

enum class Result { refused, detached, empty, absent, member, secondary };

#if defined(__x86_64__) && !defined(_MSC_VER)
// 315CB0 calls 3165D0 with a body, then checks a second registration.
// The scan is read-only through its first hit. Only a complete miss lets
// us use the original secondary pointer without first running a release.
inline Result detach(State &s, const Owner &owner, Word body) {
    const Word sp = s.gp[4];
    if (sp < 24 || sp - 24 < owner.low || std::uint64_t(sp) + 4 > owner.high) return Result::refused;
    const auto frame = owner.bank.try_read_view(sp - 24, 28);
    if (!frame) return Result::refused;
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    const auto separate = [&](Bytes region) {
        const std::less<const std::byte *> before;
        return !before(cursor.data(), region.data() + region.size()) ||
               !before(region.data(), cursor.data() + cursor.size());
    };
    if (!separate(*frame)) return Result::refused;
    const native_frame_inputs::Inputs inputs{owner.bank, *frame};
    const auto view = [&](Word base, Word offset, std::uint64_t bytes) -> Bytes {
        if (std::uint64_t(base) + offset + bytes > 0x100000000ull) return {};
        const auto region = inputs.view(base + offset, bytes);
        if (region.empty() || !separate(region)) return {};
        return region;
    };
    const auto world_field = view(body, 8, 4);
    if (world_field.empty()) return Result::refused;
    const Word world = load<Word>(world_field);
    Result result = Result::detached;
    Word island = 0, active = 0, bytes = 4;
    if (world) {
        const auto count_field = view(world, 0x10c, 4);
        if (count_field.empty()) return Result::refused;
        const auto count = load<std::int32_t>(count_field);
        result = Result::empty;
        bytes = 20;
        if (count > 0) {
            const auto table = view(world, 0x108, 4);
            if (table.empty()) return Result::refused;
            const auto rows = view(load<Word>(table), 0, std::uint64_t(count) * 4);
            if (rows.empty()) return Result::refused;
            for (std::size_t i = 0; i < rows.size(); i += 4)
                if (load<Word>(rows, i) == body) return Result::member;
            result = Result::absent;
            bytes = 24;
        }
        const auto link = view(body, 0x44, 4);
        if (link.empty()) return Result::refused;
        island = load<Word>(link);
        const auto flag = view(island, 0x29, 1);
        if (flag.empty()) return Result::refused;
        active = std::to_integer<Word>(flag.front());
        if (!active) {
            const auto index = view(island, 0x24, 4);
            if (index.empty()) return Result::refused;
            if (load<Word>(index) != 0xffffffffu) return Result::secondary;
        }
    }
    if (!owner.unwatched(owner.receipts, sp - bytes, bytes)) return Result::refused;
    const SourceRuntimeNativeWriteRange outputs{sp - bytes, bytes};
    SourceRuntimeNativeWriteWindow stack(owner.bank, {&outputs, 1}, owner.serial, {&owner.receipts, 1});
    if (!stack) return Result::refused;
    const auto save = [&](Word pc, Word offset, Word value) {
        owner.cursor = pc;
        if (!stack.store(sp - offset, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    save(0x315cb0, 4, s.gp[6]);
    s.gp[1] = world;
    if (world) {
        save(0x315cba, 8, body);
        save(0x315cbb, 12, 0x315cc0);
        save(0x3165d0, 16, s.gp[3]);
        save(0x3165d1, 20, body);
        if (result == Result::absent) save(0x3165e4, 24, s.gp[7]);
        s.gp[0] = island;
        s.gp[1] = (world & 0xffffff00u) | active;
        if (active) s.flags.logic(active, 1);
        else s.flags.minus(0xffffffffu, 0xffffffffu, 4);
    } else s.flags.logic(0, 4);
    s.gp[4] = sp + 4;
    s.fp.status = s.fp.word();
    owner.cursor = 0x315cda;
    return result;
}
#endif

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider binding_{this, [](const void *self, State &s, Word *cursor, Word body) {
        return static_cast<const Scope *>(self)->invoke(s, cursor, body);
    }};
    bool invoke(State &s, Word *cursor, Word body) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = counts();
        if (stats) ++stats->calls;
        Result result = Result::refused;
        if (s.gp[1] == body && cursor == &owner_.cursor && *cursor == 0x1d9f37 &&
            s.fp.top <= 7 && !(s.other_flags & 0xcd5u) && !world_.body_pose_publication_active &&
            native_motion_transfer::admit(world_, owner_, services_, s, cursor))
            result = detach(s, owner_, body);
        if (stats) {
            switch (result) {
            case Result::detached: ++stats->detached; ++stats->direct; ++stats->stores; break;
            case Result::empty: ++stats->empty; ++stats->direct; stats->stores += 5; break;
            case Result::absent: ++stats->absent; ++stats->direct; stats->stores += 6; break;
            case Result::member: ++stats->members; break;
            case Result::secondary: ++stats->secondary; break;
            case Result::refused: ++stats->refused; break;
            }
        }
        return result == Result::detached || result == Result::empty || result == Result::absent;
#else
        return false;
#endif
    }
public:
    Scope(const Owner &owner, const Services &services, const World &world, SourcePhysicsFactoryFloatingPoint fp)
        : owner_(owner), services_(services), world_(world) {
        static const bool reference = [] {
            for (const auto *key : {"HALO2_REFERENCE_FRAME_ITEM_DETACH", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                    "HALO2_REFERENCE_ITEM_NOTICE", "HALO2_VERIFY_ITEM_NOTICE", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                    "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                    "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_WRITE_DISPATCH",
                    "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
                if (const auto *p = std::getenv(key); p && *p) return true;
            return false;
        }();
        Provider::current = !reference && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &binding_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_item_detach
