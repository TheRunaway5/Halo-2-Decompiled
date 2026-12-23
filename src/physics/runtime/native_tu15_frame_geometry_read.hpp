#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_geometry {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
// The World publishes a physical frame for its selected Shadow call. Only
// the two reads before the first allocation can use those same values.
struct Received { unsigned long long direct{}, fields{}, reloads{}; };
struct Acquisition { Word descriptor, selective, priority; Received *stats{}; };
struct Delivery {
    inline static thread_local Delivery *current{};
    void *context;
    bool (*take)(void *, State &, Acquisition &);
};
template<class Caller>
bool initial(Caller &s, Acquisition &q) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        if (auto *p = Delivery::current) {
            Delivery::current = nullptr;
            return p->take(p->context, s, q);
        }
    }
    return false;
}
struct Request {
    Word descriptor, tracking, encoded_offset, bytes, destination, priority;
};
enum class Caller { acquisition, prt };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*submit)(const void *, State &, const Request &, Word);
    bool (*resident)(const void *, State &, Word){};
};

inline bool try_prt(State &s, Word header) {
    const auto *p = Provider::current;
    return p && p->resident && p->resident(p->context, s, header);
}

// 130EB0 has both a LiveSupport caller and a shadow-frame caller. The
// read at 130F56 completes their inputs. A decline precedes every PUSH.
template<class Caller>
bool try_submit(Caller &s, const Request &request, Word saved_link) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        if (const auto *p = Provider::current)
            return p->submit(p->context, s, request, saved_link);
    }
    return false;
}
} // namespace halo2::native_frame_geometry
