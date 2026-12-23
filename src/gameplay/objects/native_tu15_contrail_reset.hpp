#pragma once

#include "gameplay/objects/native_tu15_factory_contrail.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"

namespace halo2::native_tu15_contrail_reset {
using namespace native_tu15_factory_contrail;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::ebx;
using physics_step_detail::f;
using physics_step_detail::u;
using physics_step_detail::spill;

template<class State,class Invoke>
struct Reset : Frame<State> {
    using Base = Frame<State>;
    using Base::at;
    using Base::child;
    using Base::finish;
    using Base::flags;
    using Base::gp;
    using Base::pop;
    using Base::push;
    using Base::read;
    using Base::state;
    using Base::store;
    Invoke& invoke;

    void call(std::uint32_t site,std::uint32_t resume,std::uint32_t target) {
        child(site,resume,[&](State& active) { invoke(active,target); });
    }
    __m128 scalar(std::uint32_t pc,std::uint32_t address) {
        return _mm_set_ss(f(read(pc,address)));
    }
    void save_scalar(std::uint32_t pc,std::uint32_t address,__m128 value) {
        store(pc,address,4,u(_mm_cvtss_f32(value)));
    }
    void exit(bool have_markers) {
        if (have_markers) pop(0x17f3bbu,ebx);
        pop(0x17f3bcu,edi); pop(0x17f3bdu,esi);
        at(0x17f3beu); gp[4] = flags.plus(gp[4],0x214u,4);
        finish(0x17f3c4u,8);
    }

    // Resolve the attachment marker and its emission parameters. The marker
    // service can supply the object's fallback transform when it has no model.
    bool prepare() {
        auto& [value, object, rows, markers, stack, old, trail, definition] = gp;
        auto& x = state.xmm;
        at(0x17ef70u); stack = flags.minus(stack,0x214u,4);
        object = read(0x17ef76u,0x4f7214u);
        rows = read(0x17ef7cu,object + object_rows);
        at(0x17ef7fu); value = flags.logic(value & 0xffffu,4);
        at(0x17ef84u); value *= 9u;
        push(0x17ef87u,trail);
        at(0x17ef88u); trail = rows + value * 8u;
        value = read(0x17ef8bu,trail + 4u);
        rows = read(0x17ef8eu,tag_pool);
        at(0x17ef94u); value = flags.logic(value & 0xffffu,4);
        at(0x17ef99u); value = flags.shift(value,4,4);
        flags.minus(read(0x17ef9cu,stack + 0x21cu,2),0,2);
        push(0x17efa5u,definition);
        definition = read(0x17efa6u,value + rows + row_body);
        store(0x17efaau,stack + 8u,4,trail);
        at(0x17efaeu);
        if (flags.zf) { exit(false); return false; }

        object = read(0x17efb4u,trail + 8u);
        push(0x17efb7u,markers);
        markers = read(0x17efb8u,object_pool);
        markers = read(0x17efbeu,markers + object_rows);
        at(0x17efc1u); value = object;
        at(0x17efc3u); value = flags.logic(value & 0xffffu,4);
        at(0x17efc8u); value *= object_stride / 4u;
        value = read(0x17efcbu,markers + value * 4u + row_body);
        value = read(0x17efcfu,value);
        at(0x17efd1u); value = flags.logic(value & 0xffffu,4);
        at(0x17efd6u); value = flags.shift(value,4,4);
        rows = read(0x17efd9u,value + rows + row_body);
        value = signed_short(read(0x17efddu,trail + 0xcu,2));
        rows = read(0x17efe1u,rows + 0x98u);
        at(0x17efe7u); value *= 3u;
        value = read(0x17efeau,rows + value * 8u + 8u);
        push(0x17efeeu,4); push(0x17eff0u,value); push(0x17eff1u,object);
        at(0x17eff2u); state.set(ecx,flags.logic(0,1),1);
        at(0x17eff4u); markers = stack + 0x6cu;
        call(0x17eff8u,0x17effdu,0xbad60u);
        at(0x17effdu); markers = value;
        at(0x17efffu); flags.logic(markers,2);
        at(0x17f002u);
        if (si(signed_short(markers)) <= 0) { exit(true); return false; }

        value = read(0x17f008u,definition + 0xcu);
        rows = read(0x17f00bu,definition + 2u,2);
        x[1] = scalar(0x17f00fu,definition + 8u);
        x[2] = scalar(0x17f014u,trail + 0x14u);
        push(0x17f019u,1); push(0x17f01bu,value);
        call(0x17f01cu,0x17f021u,0x17ed80u);
        at(0x17f021u);
        w(state.memory,state.observe,0x17f021u,stack + 0x44u,4,u(spill(state.fp.st(0))));
        state.fp.pop();
        state.set(eax,read(0x17f025u,definition + 2u,2),2);
        at(0x17f029u); flags.logic(value & 8u,1);
        x[0] = scalar(0x17f02bu,definition + 0x10u);
        save_scalar(0x17f030u,stack + 0x28u,x[0]);
        at(0x17f036u);
        if (!flags.zf) {
            x[1] = scalar(0x17f038u,trail + 0x14u);
            at(0x17f03du); x[1] = _mm_mul_ss(x[1],x[0]);
            save_scalar(0x17f041u,stack + 0x28u,x[1]);
        }
        at(0x17f047u); flags.logic(value & 0x10u,1);
        x[0] = scalar(0x17f049u,definition + 0x14u);
        save_scalar(0x17f04eu,stack + 0x30u,x[0]);
        at(0x17f054u);
        if (!flags.zf) {
            x[1] = scalar(0x17f056u,trail + 0x14u);
            at(0x17f05bu); x[1] = _mm_mul_ss(x[1],x[0]);
            save_scalar(0x17f05fu,stack + 0x30u,x[1]);
        }
        at(0x17f065u); flags.logic(markers,2);
        at(0x17f068u);
        if (si(signed_short(markers)) <= 0) { exit(true); return false; }
        at(0x17f06eu); value = markers & 0xffffu;
        at(0x17f071u); object = stack + 0x60u;
        at(0x17f075u); rows = trail + 0x38u;
        store(0x17f078u,stack + 0x24u,4,0);
        store(0x17f080u,stack + 0x10u,4,object);
        store(0x17f084u,stack + 0x14u,4,rows);
        store(0x17f088u,stack + 0x2cu,4,value);
        push(0x17f08cu,old);
        at(0x17f08du);
        return true;
    }

    // A marker with the latest position already represented does not need a
    // new point unless the reset call requests one explicitly.
    bool start_marker() {
        auto& [value, position, pool, point, stack, previous, trail, recorded] = gp;
        position = read(0x17f090u,stack + 0x18u);
        previous = read(0x17f094u,position);
        at(0x17f096u); flags.minus(previous,none,4);
        at(0x17f099u);
        if (previous == none) {
            at(0x17f192u); value = 1;
            at(0x17f197u); previous = flags.logic(0,4);
            store(0x17f199u,stack + 0x1cu,4,value);
            at(0x17f19du);
        } else {
            pool = read(0x17f09fu,0x4f7210u);
            value = read(0x17f0a5u,pool + object_rows);
            at(0x17f0a8u); previous = flags.logic(previous & 0xffffu,4);
            at(0x17f0aeu); previous = flags.product(previous,0x38u);
            at(0x17f0b1u); previous = flags.plus(previous,value,4);
            at(0x17f0b3u); flags.logic(previous,4);
            value = read(0x17f0b5u,stack + 0x228u);
            store(0x17f0bcu,stack + 0x1cu,4,value);
            at(0x17f0c0u);
            if (!flags.zf) {
                trail = read(0x17f0c2u,stack + 0x14u);
                at(0x17f0c6u); trail = flags.plus(trail,0x60u,4);
                at(0x17f0c9u); position = 3;
                at(0x17f0ceu); recorded = previous + 0x1cu;
                at(0x17f0d1u); pool = flags.logic(0,4);
                at(0x17f0d3u);
                const auto stride = (state.other_flags & 0x400u) ? 0xfffffffcu : 4u;
                while (position) {
                    flags.minus(r(state.memory,trail,4),r(state.memory,recorded,4),4);
                    trail += stride; recorded += stride; --position;
                    if (!flags.zf) break;
                    at(0x17f0d3u);
                }
                at(0x17f0d5u);
                if (flags.zf) {
                    state.set(eax,read(0x17f0d7u,stack + 0x22cu,1),1);
                    at(0x17f0deu); flags.logic(value,1);
                    at(0x17f0e0u);
                    if (flags.zf) { trail = read(0x17f388u,stack + 0x10u); return false; }
                }
                trail = read(0x17f0e6u,stack + 0x10u);
            }
            at(0x17f0eau); value = 1;
        }
        flags.minus(read(0x17f0efu,stack + 0x1cu,2),value,2);
        store(0x17f0f4u,stack + 0x20u,4,value);
        at(0x17f0f8u);
        if (flags.sf != flags.of) return false;
        store(0x17f0feu,stack + 0x24u,4,value);
        return true;
    }

    void append_points() {
        auto& [value, position, pool, point, stack, previous, trail, _] = gp;
        do {
            pool = read(0x17f102u,0x4f7210u);
            call(0x17f108u,0x17f10du,0x16e6a0u);
            at(0x17f10du); flags.minus(value,none,4);
            store(0x17f110u,stack + 0x44u,4,value);
            at(0x17f114u);
            if (!flags.zf) {
                initialize_point();
                initialize_motion();
                if (flags.sf != flags.of) interpolate_point();
                publish_point();
            }
            value = read(0x17f369u,stack + 0x20u);
            pool = read(0x17f36du,stack + 0x24u);
            at(0x17f371u); value = flags.increment(value,4,false);
            at(0x17f372u); pool = flags.increment(pool,4,false);
            flags.minus(value,read(0x17f373u,stack + 0x1cu,2),2);
            store(0x17f378u,stack + 0x20u,4,value);
            store(0x17f37cu,stack + 0x24u,4,pool);
            at(0x17f380u);
        } while (flags.zf || flags.sf != flags.of);
        at(0x17f386u);
    }

    void initialize_point() {
        auto& [value, argument, pool, point, stack, previous, trail, data] = gp;
        at(0x17f11au); state.xmm[0] = _mm_setzero_ps();
        at(0x17f11du); point = value;
        at(0x17f11fu); point = flags.logic(point & 0xffffu,4);
        at(0x17f125u); point = flags.product(point,0x38u);
        at(0x17f128u); value = pool;
        data = read(0x17f12au,value + object_rows);
        pool = read(0x17f12du,stack + 0x2cu);
        at(0x17f131u); point = flags.plus(point,data,4);
        data = read(0x17f133u,0x4f3cd8u);
        store(0x17f139u,point + 2u,1,3u);
        store(0x17f13du,point + 3u,1,0xffu);
        store(0x17f141u,point + 4u,4,0);
        store(0x17f146u,point + 8u,4,0);
        argument = read(0x17f14bu,trail + 0x14u);
        trail = read(0x17f14eu,stack + 0x14u);
        push(0x17f152u,pool);
        store(0x17f153u,point + 0xcu,4,argument);
        push(0x17f156u,0);
        at(0x17f158u); argument = trail + 0x3cu;
        at(0x17f15bu); data = flags.plus(data,4,4);
        at(0x17f15eu); value = stack + 0x60u;
        call(0x17f162u,0x17f167u,0x148e20u);
        at(0x17f167u); trail = flags.plus(trail,0x60u,4);
        argument = read(0x17f16au,trail);
        at(0x17f16cu); data = point + 0x1cu;
        at(0x17f16fu); value = data;
        store(0x17f171u,value,4,argument);
        pool = read(0x17f173u,trail + 4u);
        store(0x17f176u,value + 4u,4,pool);
        argument = read(0x17f179u,trail + 8u);
        store(0x17f17cu,value + 8u,4,argument);
        at(0x17f17fu); value = flags.logic(none,4);
        flags.minus(read(0x17f182u,0x474c24u,2),value,2);
        at(0x17f189u); trail = point + 0x14u;
        at(0x17f18cu);
        if (flags.zf) {
            store(0x17f18eu,trail,4,value);
            at(0x17f190u);
        } else {
            argument = read(0x17f1a2u,0x4ecc0cu);
            at(0x17f1a8u); pool = data;
            at(0x17f1aau); value = flags.logic(0,4);
            call(0x17f1acu,0x17f1b1u,0x14cdb0u);
            at(0x17f1b1u); flags.minus(value,none,4);
            store(0x17f1b4u,trail,4,value);
            at(0x17f1b6u);
            if (value == none) {
                at(0x17f1c7u); value = flags.logic(none,4);
            } else {
                pool = read(0x17f1b8u,0x4ecc18u);
                argument = read(0x17f1beu,pool + 0x30u);
                value = signed_short(read(0x17f1c1u,argument + value * 8u,2));
                at(0x17f1c5u);
            }
        }
        state.set(edx,read(0x17f1cau,0x474c24u,2),2);
        store(0x17f1d1u,trail + 4u,2,value);
        value = read(0x17f1d5u,stack + 0x10u);
        store(0x17f1d9u,trail + 6u,2,pool);
        value = read(0x17f1ddu,value + 8u);
        push(0x17f1e0u,0);
        at(0x17f1e2u); argument = stack + 0x50u;
        if (!native_frame_object_velocity::transfer_live(state, 0x17f1e6u, 0x17f1ebu))
            call(0x17f1e6u,0x17f1ebu,0xbc200u);
    }

    // Transform point motion from the attachment frame using the authored
    // speed and the retained angular motion of the parent object.
    void initialize_motion() {
        auto& [total, position, pool, point, stack, previous, trail, data] = gp;
        auto& x = state.xmm;
        x[1] = scalar(0x17f1ebu,stack + 0x34u);
        x[0] = scalar(0x17f1f1u,stack + 0x48u);
        x[3] = scalar(0x17f1f7u,stack + 0x58u);
        total = read(0x17f1fdu,stack + 0x1cu);
        flags.minus(read(0x17f201u,stack + 0x20u,2),total,2);
        at(0x17f206u); x[2] = x[1];
        x[2] = _mm_mul_ss(x[2],scalar(0x17f209u,stack + 0x4cu));
        at(0x17f20fu); x[3] = _mm_mul_ss(x[3],x[0]);
        at(0x17f213u); x[2] = _mm_add_ss(x[2],x[3]);
        x[3] = scalar(0x17f217u,stack + 0x5cu);
        save_scalar(0x17f21du,point + 0x28u,x[2]);
        at(0x17f222u); x[2] = x[1];
        x[2] = _mm_mul_ss(x[2],scalar(0x17f225u,stack + 0x50u));
        x[1] = _mm_mul_ss(x[1],scalar(0x17f22bu,stack + 0x54u));
        at(0x17f231u); x[3] = _mm_mul_ss(x[3],x[0]);
        at(0x17f235u); x[2] = _mm_add_ss(x[2],x[3]);
        save_scalar(0x17f239u,point + 0x2cu,x[2]);
        x[2] = scalar(0x17f23eu,stack + 0x60u);
        at(0x17f244u); x[2] = _mm_mul_ss(x[2],x[0]);
        at(0x17f248u); x[1] = _mm_add_ss(x[1],x[2]);
        save_scalar(0x17f24cu,point + 0x30u,x[1]);
        at(0x17f251u);
    }

    // Additional points interpolate their age, position and motion against
    // the previous point, with the source's normalization of position.
    void interpolate_point() {
        auto& [total, count, position, point, stack, previous, trail, point_position] = gp;
        auto& x = state.xmm;
        x[3] = _mm_cvtsi32_ss(x[3],si(read(0x17f257u,stack + 0x24u)));
        x[4] = scalar(0x17f25du,0x46a0d0u);
        at(0x17f265u); count = signed_short(total);
        at(0x17f268u); x[0] = _mm_cvtsi32_ss(x[0],si(count));
        at(0x17f26cu); x[3] = _mm_div_ss(x[3],x[0]);
        x[0] = scalar(0x17f270u,previous + 0xcu);
        at(0x17f275u); x[4] = _mm_sub_ss(x[4],x[3]);
        at(0x17f279u); x[0] = _mm_mul_ss(x[0],x[4]);
        at(0x17f27du); x[1] = x[3];
        x[1] = _mm_mul_ss(x[1],scalar(0x17f280u,point + 0xcu));
        at(0x17f285u); x[0] = _mm_add_ss(x[0],x[1]);
        x[1] = scalar(0x17f289u,point_position);
        save_scalar(0x17f28du,point + 0xcu,x[0]);

        x[0] = scalar(0x17f292u,previous + 0x1cu);
        at(0x17f297u); x[0] = _mm_mul_ss(x[0],x[4]);
        at(0x17f29bu); x[1] = _mm_mul_ss(x[1],x[3]);
        at(0x17f29fu); x[0] = _mm_add_ss(x[0],x[1]);
        x[1] = scalar(0x17f2a3u,point + 0x20u);
        save_scalar(0x17f2a8u,stack + 0x38u,x[0]);
        x[0] = scalar(0x17f2aeu,previous + 0x20u);
        at(0x17f2b3u); x[0] = _mm_mul_ss(x[0],x[4]);
        at(0x17f2b7u); x[1] = _mm_mul_ss(x[1],x[3]);
        at(0x17f2bbu); x[0] = _mm_add_ss(x[0],x[1]);
        x[1] = scalar(0x17f2bfu,point + 0x24u);
        save_scalar(0x17f2c4u,stack + 0x3cu,x[0]);
        x[0] = scalar(0x17f2cau,previous + 0x24u);
        at(0x17f2cfu); x[0] = _mm_mul_ss(x[0],x[4]);
        at(0x17f2d3u); x[1] = _mm_mul_ss(x[1],x[3]);
        at(0x17f2d7u); x[0] = _mm_add_ss(x[0],x[1]);
        at(0x17f2dbu); position = stack + 0x38u;
        save_scalar(0x17f2dfu,stack + 0x40u,x[0]);
        call(0x17f2e5u,0x17f2eau,0x11e600u);
        position = read(0x17f2eau,stack + 0x38u);
        total = read(0x17f2eeu,stack + 0x3cu);
        count = read(0x17f2f2u,stack + 0x40u);
        x[1] = scalar(0x17f2f6u,point + 0x28u);
        store(0x17f2fbu,point_position,4,position);
        store(0x17f2fdu,point_position + 4u,4,total);
        store(0x17f300u,point_position + 8u,4,count);

        x[0] = scalar(0x17f303u,previous + 0x28u);
        at(0x17f308u); x[0] = _mm_mul_ss(x[0],x[4]);
        at(0x17f30cu); x[1] = _mm_mul_ss(x[1],x[3]);
        at(0x17f310u); x[0] = _mm_add_ss(x[0],x[1]);
        x[1] = scalar(0x17f314u,point + 0x2cu);
        save_scalar(0x17f319u,point + 0x28u,x[0]);
        x[0] = scalar(0x17f31eu,previous + 0x2cu);
        at(0x17f323u); x[0] = _mm_mul_ss(x[0],x[4]);
        at(0x17f327u); x[1] = _mm_mul_ss(x[1],x[3]);
        x[3] = _mm_mul_ss(x[3],scalar(0x17f32bu,point + 0x30u));
        at(0x17f330u); x[0] = _mm_add_ss(x[0],x[1]);
        save_scalar(0x17f334u,point + 0x2cu,x[0]);
        x[0] = scalar(0x17f339u,previous + 0x30u);
        at(0x17f33eu); x[0] = _mm_mul_ss(x[0],x[4]);
        at(0x17f342u); x[0] = _mm_add_ss(x[0],x[3]);
        save_scalar(0x17f346u,point + 0x30u,x[0]);
    }

    void publish_point() {
        auto& [index, head, trail, point, stack, previous, active, end] = gp;
        head = read(0x17f34bu,stack + 0x18u);
        trail = read(0x17f34fu,head);
        index = read(0x17f351u,stack + 0x28u);
        store(0x17f355u,point + 0x34u,4,trail);
        trail = read(0x17f358u,stack + 0x10u);
        at(0x17f35cu);
        const auto count = trail + index * 2u + 0x30u;
        const auto updated = flags.increment(r(state.memory,count,2),2,false);
        w(state.memory,state.observe,0x17f35cu,count,2,updated);
        index = read(0x17f361u,stack + 0x44u);
        store(0x17f365u,head,4,index);
        at(0x17f367u); active = trail;
    }

    void run() {
        if (!prepare()) return;
        auto& [remaining, marker, head, point, stack, previous, trail, index] = gp;
        do {
            if (start_marker()) append_points();
            index = read(0x17f38cu,stack + 0x28u);
            head = read(0x17f390u,stack + 0x18u);
            marker = read(0x17f394u,stack + 0x14u);
            remaining = read(0x17f398u,stack + 0x30u);
            at(0x17f39cu); index = flags.increment(index,4,false);
            at(0x17f39du); head = flags.plus(head,4,4);
            at(0x17f3a0u); marker = flags.plus(marker,0x70u,4);
            at(0x17f3a3u); remaining = flags.increment(remaining,4,true);
            store(0x17f3a4u,stack + 0x28u,4,index);
            store(0x17f3a8u,stack + 0x18u,4,head);
            store(0x17f3acu,stack + 0x14u,4,marker);
            store(0x17f3b0u,stack + 0x30u,4,remaining);
            at(0x17f3b4u);
        } while (remaining);
        pop(0x17f3bau,ebp);
        exit(true);
    }
};

template<class State,class Invoke>
void reset(State& state,Invoke&& invoke) {
    Reset<State,Invoke>{Frame<State>{state},invoke}.run();
}

}
