#pragma once

#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_hull_support {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
inline constexpr Word first = 0x3133abu, second = 0x313425u, box = 0x2e5dc9u;
struct Arguments {
    Word site, top, direction, output;
};
struct Ticket;
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    void (*begin)(const void *, State &, Ticket &, Arguments);
    bool (*call)(const void *, State &, Ticket &, Word, Word);
    void (*release)(const void *);
};

// Keep writes on the real stack. Protect the arguments from before the
// first push, including 313418's output pushed before the direction store.
struct Ticket {
    const Provider *provider{};
    Arguments args{};
    Ticket() = default;
    Ticket(const Ticket &) = delete;
    Ticket &operator=(const Ticket &) = delete;
    ~Ticket() { release(); }
    void release() {
        if (provider) provider->release(provider->context);
        provider = nullptr;
    }

    template<class S> void begin(S &s, Arguments arguments) {
        if constexpr (std::is_convertible_v<S *, State *>) {
            if (const auto *p = Provider::current) p->begin(p->context,s,*this,arguments);
        }
    }
    template<class S> bool consume(S &s, Word target, Word site) {
        if constexpr (std::is_convertible_v<S *, State *>) {
            const auto *p = provider;
            const bool handled = p && p == Provider::current && p->call(p->context,s,*this,target,site);
            release();
            return handled;
        }
        return false;
    }
};
using Entry = bool (*)(State &, Ticket &);
bool enter_world(State &, Ticket &);
} // namespace halo2::native_frame_hull_support
