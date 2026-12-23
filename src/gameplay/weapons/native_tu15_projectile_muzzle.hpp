#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"

namespace halo2::native_tu15_projectile_muzzle {
using namespace native_tu15_weapon_reload;

inline constexpr std::uint32_t up_vector = 0x474d10u, side_fallback = 0x474d0cu, epsilon = 0x46a0e8u;
inline constexpr unsigned parent_handle = 0x14u, unit_aim = 0x168u, local_bytes = 0x24u;
inline constexpr unsigned eye = 0x28u, side = 0x10u, up = 0x1cu;
inline constexpr unsigned local_offset_argument = 0x40u, eye_projection_argument = 0x44u;
inline constexpr unsigned use_unit_aim_argument = 0x48u, correct_origin_argument = 0x4cu;

template<class State, class Dispatch>
struct Muzzle : Frame<State> {
    Dispatch dispatch;
    std::uint32_t &accumulator = this->gp[eax], &query = this->gp[ecx], &scratch = this->gp[edx];
    std::uint32_t &offset = this->gp[ebx], &stack = this->gp[esp], &shooter = this->gp[ebp];
    std::uint32_t &forward = this->gp[esi], &origin = this->gp[edi];
    decltype(State::xmm) &x = this->state.xmm;

    auto scalar(std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(this->read(pc, address))); }
    void store_scalar(std::uint32_t pc, std::uint32_t address, unsigned lane) {
        this->store(pc, address, 4, u(_mm_cvtss_f32(x[lane])));
    }
    void copy(std::uint32_t pc, unsigned out, unsigned in) {
        this->at(pc);
        x[out] = x[in];
    }
    void add(std::uint32_t pc, unsigned out, unsigned in) {
        this->at(pc);
        x[out] = native_world_leaves_detail::ordered_add_ss(x[out], x[in]);
    }
    void subtract(std::uint32_t pc, unsigned out, unsigned in) {
        this->at(pc);
        x[out] = _mm_sub_ss(x[out], x[in]);
    }
    void multiply(std::uint32_t pc, unsigned out, unsigned in) {
        this->at(pc);
        x[out] = _mm_mul_ss(x[out], x[in]);
    }
    void read_argument(std::uint32_t pc, unsigned slot) {
        this->state.set(eax, this->read(pc, stack + slot, 1), 1);
    }
    void test_argument(std::uint32_t pc) {
        this->at(pc);
        this->flags.logic(accumulator & 0xffu, 1);
    }
    void call(std::uint32_t pc, std::uint32_t target) {
        this->child(pc, pc + 5u, [&](State &state) { dispatch(state, target, pc); });
    }

    void prepare_shooter() {
        auto &flags = this->flags;
        this->at(0xca770u);
        stack = flags.minus(stack, local_bytes, 4);
        this->push(0xca773u, offset);
        this->push(0xca774u, shooter);
        shooter = this->read(0xca775u, stack + 0x30u);
        this->push(0xca779u, forward);
        this->at(0xca77au);
        forward = accumulator;
        this->push(0xca77cu, origin);
        this->at(0xca77du);
        accumulator = shooter;
        this->at(0xca77fu);
        accumulator = flags.logic(accumulator & 0xffffu, 4);
        this->at(0xca784u);
        origin = query;
        query = this->read(0xca786u, object_pool);
        scratch = this->read(0xca78cu, query + object_rows);
        this->at(0xca78fu);
        accumulator *= object_stride / 4u;
        offset = this->read(0xca792u, scratch + accumulator * 4u + row_body);

        read_argument(0xca796u, eye_projection_argument);
        test_argument(0xca79au);
        this->at(0xca79cu);
        if (flags.zf) {
            read_argument(0xca79eu, correct_origin_argument);
            test_argument(0xca7a2u);
            this->at(0xca7a4u);
        }
        if (!flags.zf) {
            this->at(0xca7a6u);
            accumulator = stack + eye;
            this->at(0xca7aau);
            query = shooter;
            call(0xca7acu, 0xcd4a0u);
        }

        read_argument(0xca7b1u, use_unit_aim_argument);
        test_argument(0xca7b5u);
        this->at(0xca7b7u);
        if (!flags.zf) {
            this->at(0xca7b9u);
            offset = flags.plus(offset, unit_aim, 4);
            query = this->read(0xca7bfu, offset);
            this->at(0xca7c1u);
            accumulator = forward;
            this->store(0xca7c3u, accumulator, 4, query);
            scratch = this->read(0xca7c5u, offset + 4u);
            this->store(0xca7c8u, accumulator + 4u, 4, scratch);
            query = this->read(0xca7cbu, offset + 8u);
            this->store(0xca7ceu, accumulator + 8u, 4, query);
        }
    }

    void project_origin() {
        read_argument(0xca7d1u, eye_projection_argument);
        test_argument(0xca7d5u);
        this->at(0xca7d7u);
        if (this->flags.zf) return;
        x[0] = scalar(0xca7ddu, forward);
        x[1] = scalar(0xca7e1u, origin);
        x[4] = scalar(0xca7e5u, stack + eye);
        x[3] = scalar(0xca7ebu, origin + 8u);
        x[6] = scalar(0xca7f0u, stack + eye + 8u);
        x[2] = scalar(0xca7f6u, origin + 4u);
        x[5] = scalar(0xca7fbu, stack + eye + 4u);
        subtract(0xca801u, 1, 4);
        multiply(0xca805u, 0, 1);
        x[1] = scalar(0xca809u, forward + 8u);
        subtract(0xca80eu, 3, 6);
        multiply(0xca812u, 1, 3);
        add(0xca816u, 0, 1);
        x[1] = scalar(0xca81au, forward + 4u);
        subtract(0xca81fu, 2, 5);
        multiply(0xca823u, 1, 2);
        add(0xca827u, 0, 1);

        constexpr std::array<std::array<std::uint32_t,4>,3> projection{{
            {0xca82bu,0xca82fu,0xca833u,0xca837u},
            {0xca83bu,0xca840u,0xca844u,0xca848u},
            {0xca84du,0xca852u,0xca856u,0xca85au},
        }};
        for (unsigned axis = 0; axis < projection.size(); ++axis) {
            const auto [load, product, sum, publish] = projection[axis];
            x[1] = scalar(load, forward + axis * 4u);
            multiply(product, 1, 0);
            add(sum, 1, 4u + axis);
            store_scalar(publish, origin + axis * 4u, 1);
        }
    }

    void make_side_vector() {
        accumulator = this->read(0xca86bu, up_vector);
        x[1] = scalar(0xca870u, accumulator + 8u);
        x[1] = _mm_mul_ss(x[1], scalar(0xca875u, forward + 4u));
        x[0] = scalar(0xca87au, forward + 8u);
        x[0] = _mm_mul_ss(x[0], scalar(0xca87fu, accumulator + 4u));
        subtract(0xca884u, 0, 1);
        x[1] = scalar(0xca888u, forward + 8u);
        x[1] = _mm_mul_ss(x[1], scalar(0xca88du, accumulator));
        store_scalar(0xca891u, stack + side, 0);
        x[0] = scalar(0xca897u, accumulator + 8u);
        x[0] = _mm_mul_ss(x[0], scalar(0xca89cu, forward));
        subtract(0xca8a0u, 0, 1);
        x[1] = scalar(0xca8a4u, forward);
        x[1] = _mm_mul_ss(x[1], scalar(0xca8a8u, accumulator + 4u));
        store_scalar(0xca8adu, stack + side + 4u, 0);
        x[0] = scalar(0xca8b3u, forward + 4u);
        x[0] = _mm_mul_ss(x[0], scalar(0xca8b8u, accumulator));
        subtract(0xca8bcu, 0, 1);
        this->at(0xca8c0u);
        accumulator = stack + side;
        store_scalar(0xca8c4u, accumulator + 8u, 0);
        call(0xca8cau, 0x30bd0u);

        auto &flags = this->flags;
        flags.scalar_compare(x[0], scalar(0xca8cfu, epsilon), true);
        this->at(0xca8d6u);
        this->state.set(eax, flags.bits() | 2u, 1, 8);
        this->at(0xca8d7u);
        flags.logic(this->state.reg(eax, 1, 8) & 0x44u, 1);
        this->at(0xca8dau);
        if (!flags.pf) {
            scratch = this->read(0xca8dcu, side_fallback);
            accumulator = this->read(0xca8e2u, scratch);
            query = this->read(0xca8e4u, scratch + 4u);
            scratch = this->read(0xca8e7u, scratch + 8u);
            this->store(0xca8eau, stack + side, 4, accumulator);
            this->store(0xca8eeu, stack + side + 4u, 4, query);
            this->store(0xca8f2u, stack + side + 8u, 4, scratch);
        }
    }

    void make_up_vector() {
        x[0] = scalar(0xca8f6u, stack + side + 8u);
        x[1] = scalar(0xca8fcu, stack + side + 4u);
        x[2] = scalar(0xca902u, forward + 4u);
        x[3] = scalar(0xca907u, forward + 8u);
        x[4] = scalar(0xca90cu, forward);
        multiply(0xca910u, 3, 1);
        multiply(0xca914u, 2, 0);
        subtract(0xca918u, 2, 3);
        x[3] = scalar(0xca91cu, forward + 8u);
        multiply(0xca921u, 4, 0);
        x[0] = scalar(0xca925u, forward);
        multiply(0xca929u, 0, 1);
        x[1] = scalar(0xca92du, forward + 4u);
        store_scalar(0xca932u, stack + up, 2);
        x[2] = scalar(0xca938u, stack + side);
        multiply(0xca93eu, 3, 2);
        multiply(0xca942u, 1, 2);
        subtract(0xca946u, 3, 4);
        subtract(0xca94au, 0, 1);
        this->at(0xca94eu);
        accumulator = stack + up;
        store_scalar(0xca952u, accumulator + 4u, 3);
        store_scalar(0xca958u, accumulator + 8u, 0);
        call(0xca95eu, 0x30bd0u);
    }

    void apply_local_offset() {
        offset = this->read(0xca85fu, stack + local_offset_argument);
        this->at(0xca863u);
        this->flags.logic(offset, 4);
        this->at(0xca865u);
        if (this->flags.zf) return;
        make_side_vector();
        make_up_vector();

        x[0] = scalar(0xca963u, offset);
        x[1] = scalar(0xca967u, forward);
        multiply(0xca96bu, 1, 0);
        x[1] = native_world_leaves_detail::ordered_add_ss(x[1], scalar(0xca96fu, origin));
        x[4] = scalar(0xca973u, stack + up);
        store_scalar(0xca979u, origin, 1);
        x[1] = scalar(0xca97du, forward + 4u);
        multiply(0xca982u, 1, 0);
        x[1] = native_world_leaves_detail::ordered_add_ss(x[1], scalar(0xca986u, origin + 4u));
        store_scalar(0xca98bu, origin + 4u, 1);
        x[1] = scalar(0xca990u, forward + 8u);
        multiply(0xca995u, 1, 0);
        x[1] = native_world_leaves_detail::ordered_add_ss(x[1], scalar(0xca999u, origin + 8u));
        x[0] = scalar(0xca99eu, stack + side);
        store_scalar(0xca9a4u, origin + 8u, 1);

        x[1] = scalar(0xca9a9u, offset + 4u);
        multiply(0xca9aeu, 0, 1);
        x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0xca9b2u, origin));
        copy(0xca9b6u, 2, 0);
        x[0] = scalar(0xca9b9u, stack + side + 4u);
        multiply(0xca9bfu, 0, 1);
        x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0xca9c3u, origin + 4u));
        copy(0xca9c8u, 3, 0);
        x[0] = scalar(0xca9cbu, stack + side + 8u);
        store_scalar(0xca9d1u, origin, 2);
        multiply(0xca9d5u, 0, 1);
        x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0xca9d9u, origin + 8u));
        store_scalar(0xca9deu, origin + 4u, 3);
        store_scalar(0xca9e3u, origin + 8u, 0);

        x[1] = scalar(0xca9e8u, offset + 8u);
        multiply(0xca9edu, 4, 1);
        add(0xca9f1u, 4, 2);
        x[2] = scalar(0xca9f5u, stack + up + 4u);
        multiply(0xca9fbu, 2, 1);
        add(0xca9ffu, 2, 3);
        store_scalar(0xcaa03u, origin + 4u, 2);
        x[2] = scalar(0xcaa08u, stack + up + 8u);
        multiply(0xcaa0eu, 2, 1);
        add(0xcaa12u, 2, 0);
        store_scalar(0xcaa16u, origin, 4);
        store_scalar(0xcaa1au, origin + 8u, 2);
    }

    void correct_origin() {
        auto &flags = this->flags;
        read_argument(0xcaa1fu, correct_origin_argument);
        test_argument(0xcaa23u);
        this->at(0xcaa25u);
        if (flags.zf) return;
        this->at(0xcaa27u);
        accumulator = shooter;
        call(0xcaa29u, 0xbcf70u);
        this->at(0xcaa2eu);
        query = stack + up;
        this->push(0xcaa32u, query);
        this->at(0xcaa33u);
        query = flags.logic(0xffffffffu, 4);
        this->at(0xcaa36u);
        scratch = accumulator;
        this->at(0xcaa38u);
        forward = stack + 0x2cu;
        call(0xcaa3cu, 0x16d620u);
        test_argument(0xcaa41u);
        this->at(0xcaa43u);
        if (flags.zf) return;
        scratch = this->read(0xcaa45u, stack + up);
        accumulator = this->read(0xcaa49u, stack + up + 4u);
        query = this->read(0xcaa4du, stack + up + 8u);
        this->store(0xcaa51u, origin, 4, scratch);
        this->store(0xcaa53u, origin + 4u, 4, accumulator);
        this->store(0xcaa56u, origin + 8u, 4, query);
    }

    void publish_shooter_motion() {
        auto &flags = this->flags;
        this->pop(0xcaa59u, edi);
        this->pop(0xcaa5au, esi);
        this->at(0xcaa5bu);
        accumulator = flags.logic(0xffffffffu, 4);
        this->at(0xcaa5eu);
        query = shooter;
        this->at(0xcaa60u);
        flags.minus(shooter, accumulator, 4);
        this->pop(0xcaa63u, ebp);
        this->pop(0xcaa64u, ebx);
        this->at(0xcaa65u);
        if (!flags.zf) {
            scratch = this->read(0xcaa67u, object_pool);
            scratch = this->read(0xcaa6du, scratch + object_rows);
            do {
                this->at(0xcaa70u);
                accumulator = query;
                this->at(0xcaa72u);
                query = flags.logic(query & 0xffffu, 4);
                this->at(0xcaa78u);
                query *= object_stride / 4u;
                query = this->read(0xcaa7bu, scratch + query * 4u + row_body);
                query = this->read(0xcaa7fu, query + parent_handle);
                this->at(0xcaa82u);
                flags.minus(query, 0xffffffffu, 4);
                this->at(0xcaa85u);
            } while (!flags.zf);
        }
        query = this->read(0xcaa87u, stack + 0x2cu);
        this->push(0xcaa8bu, 0u);
        if (!native_frame_object_velocity::transfer_live(this->state, 0xcaa8du, 0xcaa92u))
            call(0xcaa8du, 0xbc200u);
        this->at(0xcaa92u);
        stack = flags.plus(stack, local_bytes, 4);
        this->finish(0xcaa95u, 24u);
    }

    void resolve() {
        prepare_shooter();
        project_origin();
        apply_local_offset();
        correct_origin();
        publish_shooter_motion();
    }
};

template<class State, class Dispatch>
void resolve(State &state, Dispatch dispatch) {
    Muzzle<State, Dispatch>{{state},dispatch}.resolve();
}

} // namespace halo2::native_tu15_projectile_muzzle
