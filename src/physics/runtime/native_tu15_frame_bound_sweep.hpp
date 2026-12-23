#pragma once

#include <cstdint>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_bound_sweep {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

struct Reads {
    unsigned long long arguments{}, locals{}, lanes{};
};

// 31FBEF always passes one set of bounds. These values expire at the
// first endpoint write, before any possible allocation or next iteration.
struct Inputs {
    Word owner, bounds, count, source, removed;
    Reads *reads{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &);
    bool (*reserve)(const void *, State &, Word);
    bool (*compose)(const void *, State &);
    bool (*release)(const void *, State &, Word){};
};
inline bool transfer(State &s) {
    const auto *provider = Provider::current;
    return provider && provider->invoke(provider->context, s);
}
inline bool reserve(State &s, Word site) {
    const auto *provider = Provider::current;
    return provider && provider->reserve && provider->reserve(provider->context, s, site);
}
inline bool compose(State &s) {
    const auto *provider = Provider::current;
    return provider && provider->compose && provider->compose(provider->context, s);
}
inline bool release(State &s, Word site) {
    const auto *provider = Provider::current;
    return provider && provider->release && provider->release(provider->context, s, site);
}
} // namespace halo2::native_frame_bound_sweep
