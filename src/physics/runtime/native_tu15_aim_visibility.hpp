#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"

#include <bit>

namespace halo2::native_aim_visibility {

// TU1.5 1AF3E0 casts a segment between two points, excluding the root
// objects of the two input datums. AL is set when the segment is clear.
template<class State, class Ray, bool LiteralCallbacks>
class Frame : native_object_tick_detail::boundary::Port<State, true, LiteralCallbacks> {
    using Port = native_object_tick_detail::boundary::Port<State, true, LiteralCallbacks>;
    using enum native_object_tick_detail::boundary::Register;

    static constexpr std::uint32_t object_table = 0x4ecbd0u;
    static constexpr std::uint32_t invalid_datum = 0xffffffffu;
    static constexpr std::uint32_t frame_size = 0x68u;
    static constexpr std::uint32_t ray_flags = 0x16808c2du;
    static constexpr std::uint32_t ray_entry = 0x16c620u;

    struct ParentWalkSites {
        std::uint32_t remember_datum;
        std::uint32_t datum_index;
        std::uint32_t header_index;
        std::uint32_t load_object;
        std::uint32_t load_parent;
        std::uint32_t compare_parent;
        std::uint32_t branch;
    };

    void find_root(const ParentWalkSites &sites, unsigned headers, unsigned root) {
        auto &gp = this->gp;
        do {
            this->at(sites.remember_datum);
            gp[root] = gp[eax];
            this->at(sites.datum_index);
            gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4u);
            this->at(sites.header_index);
            gp[eax] *= 3u;
            gp[eax] = this->read(sites.load_object, gp[headers] + gp[eax] * 4u + 8u, 4u);
            gp[eax] = this->read(sites.load_parent, gp[eax] + 0x14u, 4u);
            this->at(sites.compare_parent);
            this->compare32(gp[eax], invalid_datum);
            this->at(sites.branch);
        } while (!this->flags.zf);
    }

    void resolve_exclusions() {
        auto &gp = this->gp;
        auto &flags = this->flags;

        this->at(0x1af3e0u);
        gp[esp] = flags.minus(gp[esp], frame_size, 4u);
        this->push(0x1af3e3u, gp[ebp]);
        gp[ebp] = this->read(0x1af3e4u, object_table, 4u);
        this->at(0x1af3eau);
        gp[edx] = flags.logic(invalid_datum, 4u);
        this->at(0x1af3edu);
        this->compare32(gp[eax], gp[edx]);
        this->push(0x1af3efu, gp[esi]);
        this->at(0x1af3f0u);
        gp[esi] = gp[ecx];
        this->store(0x1af3f2u, gp[esp] + 0x38u, 2u, gp[edx] & 0xffffu);
        this->at(0x1af3f7u);
        if (!flags.zf) {
            gp[ecx] = this->read(0x1af3f9u, gp[ebp] + 0x44u, 4u);
            this->at(0x1af3fcu); // LEA ESP,[ESP]
            find_root({0x1af400u, 0x1af402u, 0x1af407u, 0x1af40au, 0x1af40eu, 0x1af411u, 0x1af414u}, ecx, edx);
        }

        this->at(0x1af416u);
        gp[ecx] = flags.logic(invalid_datum, 4u);
        this->at(0x1af419u);
        this->compare32(gp[esi], invalid_datum);
        this->at(0x1af41cu);
        gp[eax] = gp[esi];
        this->at(0x1af41eu);
        if (!flags.zf) {
            gp[esi] = this->read(0x1af420u, gp[ebp] + 0x44u, 4u);
            find_root({0x1af423u, 0x1af425u, 0x1af42au, 0x1af42du, 0x1af431u, 0x1af434u, 0x1af437u}, esi, ecx);
        }
    }

    void subtract_component(std::uint32_t load, std::uint32_t subtract, std::uint32_t offset) {
        auto &xmm0 = this->s.xmm[0];
        xmm0 = _mm_set_ss(std::bit_cast<float>(this->read(load, this->gp[ebx] + offset, 4u)));
        const auto start = std::bit_cast<float>(this->read(subtract, this->gp[edi] + offset, 4u));
        xmm0 = _mm_sub_ss(xmm0, _mm_set_ss(start));
    }

    void store_component(std::uint32_t pc, std::uint32_t stack_offset) {
        const auto bits = std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
        this->store(pc, this->gp[esp] + stack_offset, 4u, bits);
    }

    void cast_segment(Ray &ray) {
        auto &gp = this->gp;

        subtract_component(0x1af439u, 0x1af43du, 0u);
        this->at(0x1af441u);
        gp[eax] = gp[esp] + 0x14u; // Output buffer before pushing ray arguments.
        this->push(0x1af445u, gp[eax]);
        this->push(0x1af446u, gp[edx]);
        const auto ignore_first = gp[ecx]; // ECX becomes the delta address at 1AF458.
        this->push(0x1af447u, ignore_first);
        store_component(0x1af448u, 0x14u);

        subtract_component(0x1af44eu, 0x1af453u, 4u);
        this->at(0x1af458u);
        gp[ecx] = gp[esp] + 0x14u; // Delta vector below the output buffer.
        this->push(0x1af45cu, gp[ecx]);
        store_component(0x1af45du, 0x1cu);

        subtract_component(0x1af463u, 0x1af468u, 8u);
        this->push(0x1af46du, gp[edi]);
        this->push(0x1af46eu, ray_flags);
        store_component(0x1af473u, 0x28u);
        this->call(0x1af479u, 0x1af47eu, ray_entry, [&](State &state) {
            const auto &g = state.gp;
            const native_frame_collision_ray::Arguments args{
                g[esp], ray_flags, g[edi], g[ecx], ignore_first, g[edx], g[eax]};
            if (!native_frame_collision_ray::Scope::invoke(state, 0x1af479u, args, this->trace != nullptr))
                ray(state, ray_entry, 0x1af479u);
        });
    }

    void return_visibility() {
        using native_object_tick_detail::boundary::set_low_byte;
        auto &gp = this->gp;
        auto &flags = this->flags;

        this->at(0x1af47eu);
        set_low_byte(gp[eax], flags.minus(0u, gp[eax] & 0xffu, 1u));
        this->at(0x1af480u);
        const auto negated = gp[eax] & 0xffu;
        set_low_byte(gp[eax], flags.borrow(negated, negated, 1u));
        gp[esi] = this->pop(0x1af482u);
        this->at(0x1af483u);
        set_low_byte(gp[eax], flags.increment(gp[eax] & 0xffu, 1u, false));
        gp[ebp] = this->pop(0x1af485u);
        this->at(0x1af486u);
        gp[esp] = flags.plus(gp[esp], frame_size, 4u);
        this->ret(0x1af489u, 0u);
    }

public:
    explicit Frame(State &state) : Port(state, nullptr, nullptr, {}) {}

    void run(Ray &ray) {
        resolve_exclusions();
        cast_segment(ray);
        return_visibility();
    }
};

template<bool LiteralCallbacks, class State, class Ray>
void run(State &state, Ray ray) {
    Frame<State, Ray, LiteralCallbacks>(state).run(ray);
}

} // namespace halo2::native_aim_visibility
