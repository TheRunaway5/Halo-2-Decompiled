#pragma once
#include <array>
#include <cstdint>

namespace halo2::physics_contact_runtime_detail { struct Flags; }
namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_tick { struct Owner; }

namespace halo2::native_frame_collection {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Flags = physics_contact_runtime_detail::Flags;
using Registers = std::array<Word, 8>;
using Owner = native_frame_tick::Owner;

// 2F4990 reaches these methods through their current virtual slots. The
// shapes, body pointers and key may change between filter and submission.
enum class Method { filter, shape, mopp_shape, query_aabb };
struct Arguments {
    Method method;
    Word top, key, output;
    Word collection{}, second_body{}, first_body{}, query{}, parent{};
    bool filtering() const { return method == Method::filter; }
    bool querying() const { return method == Method::query_aabb; }
    Word site() const {
        if (querying()) return 0x2f4a56u;
        return filtering() ? 0x2f4adcu : method == Method::mopp_shape ? 0x30b634u : 0x2f4af4u;
    }
    Word depth() const { return filtering() ? 28u : 12u; }
};

using Entry = bool (*)(State &, const Owner &, const Registers &, const Flags &, const Arguments &);
bool enter(State &, const Owner &, const Registers &, const Flags &, const Arguments &);
} // namespace halo2::native_frame_collection
