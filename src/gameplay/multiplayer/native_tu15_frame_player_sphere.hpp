#pragma once
#include "halo2/physics_world_runtime.hpp"
#include <cstdint>
#include <functional>
#include <span>

namespace halo2::physics_world_runtime_detail {struct WorldState;}

namespace halo2::native_frame_player_sphere {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Bank = SourcePhysicsContactMemory;
using Services = SourcePhysicsWorldRuntimeServices;
struct Inputs {
    Word lists, types, location, center, radius, output, capacity;
};
static_assert(sizeof(Inputs) == 28);
struct Counts {
    unsigned long long calls{}, direct{}, declined{}, faults{}, claims{}, resumes{}, invalidated{}, reads{}, returns{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*stage)(const void *, const State &, Word *, Word, const Inputs &, Word, Word);
    void (*enter)(const void *, State &, Word, const Inputs &);
};

// The player and Combat translation units use different LiveState types.
// Bind one invocation on the current World and release before unwinding.
struct Pending {
    inline static thread_local Pending *current{};
    const Provider *provider;
    Bank *bank;
    const Services *services;
    Word *cursor;
    Word entry;
    Inputs words;
    Counts *stats;
    bool (*validate)(const void *, Word, const Inputs &) noexcept;
    bool claimed{};

    template<class S>
    static Pending *claim(S &s, Word *pc) {
        auto *p=current;
        if (!p || p->claimed || Provider::current!=p->provider || p->cursor!=pc || s.observe ||
            p->bank!=&s.memory || p->services!=&s.services || p->entry!=s.gp[4] ||
            p->words.location!=s.gp[0] || p->words.output!=s.gp[1] || p->words.center!=s.gp[2])
            return nullptr;
        p->claimed=true;
        if (p->stats) ++p->stats->claims;
        return p;
    }
    Pending *invalidate() {
        if (stats) ++stats->invalidated;
        return nullptr;
    }
    // No grant survives the flood. A child can replace an argument, change
    // the mapping or enable a write observer. A changed input resumes at
    // BD11D with the child's exact state and the ordinary individual loads.
    Pending *resume() {
        if (Provider::current!=provider || !validate(provider->context,entry,words))
            return invalidate();
        if (stats) ++stats->resumes;
        return this;
    }
    // Only the named argument instructions read from this record. Data
    // loads through an aliased payload always use the live bank.
    bool read(Word pc,Word &result) const {
        switch (pc) {
        case 0xbd086u: case 0xbd1ceu: case 0xbd319u: result=words.types; break;
        case 0xbd0a6u: case 0xbd15fu: result=words.lists; break;
        case 0xbd2d0u: result=words.lists&255u; break;
        case 0xbd0bau: result=words.location; break;
        case 0xbd0c9u: case 0xbd2afu: case 0xbd3fau: result=words.center; break;
        case 0xbd0d6u: case 0xbd0f2u: case 0xbd131u: result=words.radius; break;
        case 0xbd252u: case 0xbd39du: result=words.capacity&65535u; break;
        case 0xbd260u: case 0xbd3abu: result=words.output; break;
        case 0xbd440u: case 0xbd457u:
            if (stats) ++stats->returns;
            result=0x1533d9u;
            return true;
        default: return false;
        }
        if (stats) ++stats->reads;
        return true;
    }
    // The stack, list output and BD080 scratch occupy one checked extent.
    // A non-stack destination can alias it through another backing. Stop
    // using typed inputs before that store, or before any possible callback.
    bool store(Word pc,Word address,Word n,Word value) {
        const bool normalize=pc==0xbd0afu && address==entry+4 && n==4;
        if (address>=entry-0x448u && std::uint64_t(address)+n<=entry+0x6cu) {
            if (!normalize && address<entry+32 && address+n>entry) return false;
        } else {
            const auto dst=bank->try_write_extent(address,n);
            const auto slots=bank->try_write_extent(entry,32);
            const std::less<const std::byte *> before;
            if (!dst || !slots || (before(dst->data(),slots->data()+32) && before(slots->data(),dst->data()+n))) return false;
        }
        if (!bank->try_callback_free_write(address,std::as_bytes(std::span(&value,1)).first(n))) return false;
        if (normalize) words.lists=value;
        return true;
    }
};
} // namespace halo2::native_frame_player_sphere
