#pragma once

// TU1.5 CombatAction sphere queries. BSP, instance and object tests share
// the feature arrays and visitation counters. Each child may mutate those
// records, the list cursors or the active observation policy.
#include "gameplay/units/native_tu15_backwash_update.hpp"
#include "physics/runtime/native_tu15_frame_affine_inverse.hpp"

namespace halo2::native_sphere_probe {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_move_unit::product;
using native_move_unit::sum;
namespace fp = physics_world_runtime_detail;

constexpr Word structure = 0x4ecc18, collision_bsp = 0x4ecc10, object_headers = 0x4ecbd0;
constexpr Word object_heads = 0x4eabb0, object_links = 0x4eabb4;
constexpr Word visit_clusters = 0x4f3ce4, visit_instances = 0x4f44ec, visit_objects = 0x4eabcc;
constexpr Word none = 0xffffffffu;
constexpr Word include_structure = 1, include_instances = 4, include_objects = 8;
constexpr Word object_types = 0x1fff0, ignore_children = 0x20000;

template<class Base>
struct Probe : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::load;
    using Base::slot;
    using Base::store;
    using Base::save;
    using Base::scalar;
    using Base::local;
    using Base::spill;
    using Base::push;
    using Base::pop;
    using Base::child;
    using Base::finish;
    using Base::less;
    using Base::low;
    using Base::positive;
    using Base::index_at;
    using Base::scale_test;
    using Base::as_short;
    using Base::signed_byte;

    // The instance visits z first, the object visits x first. Keep this
    // order for both the read boundary and the rounded squared distance.
    template<bool Instance>
    bool intersects() {
        auto &x = s.xmm;
        using Bounds = typename Base::template Fields<16>;
        using Center = typename Base::template Fields<12>;
        Bounds sphere(*this, Instance ? gp[edi] + 60 : gp[ebp] + 64);
        Center point(*this, Instance ? gp[ebp] : gp[edi]);
        // These reads alternate between two records. A foreign read of
        // either one can replace the page holding the other.
        if (!sphere.bytes || !point.bytes) sphere.bytes = point.bytes = nullptr;
        const auto delta_z = [&] {
            x[3] = sphere.template real<8>(Instance ? 0x16cf53 : 0x16d140);
            x[3] = _mm_sub_ss(x[3], point.template real<8>(Instance ? 0x16cf58 : 0x16d145));
        };
        if constexpr (Instance) delta_z();
        x[1] = sphere.template real<0>(Instance ? 0x16cf5d : 0x16d12d);
        x[1] = _mm_sub_ss(x[1], point.template real<0>(Instance ? 0x16cf62 : 0x16d132));
        x[2] = sphere.template real<4>(Instance ? 0x16cf67 : 0x16d136);
        x[2] = _mm_sub_ss(x[2], point.template real<4>(Instance ? 0x16cf6c : 0x16d13b));
        if constexpr (!Instance) delta_z();
        x[0] = sphere.template real<12>(Instance ? 0x16cf71 : 0x16d14a);
        if constexpr (Instance) {
            x[6] = local(0x16cf76, 0x106c);
            x[4] = product(x[3], x[3]);
            x[3] = product(x[1], x[1]);
            x[1] = product(x[2], x[2]);
            x[0] = sum(x[0], x[6]);
            x[4] = sum(x[4], x[3]);
        } else {
            x[0] = sum(x[0], local(0x16d14f, 68));
            x[4] = product(x[1], x[1]);
            x[1] = product(x[2], x[2]);
            x[4] = sum(x[4], x[1]);
            x[1] = product(x[3], x[3]);
        }
        x[4] = sum(x[4], x[1]);
        x[1] = product(x[0], x[0]);
        flags.scalar_compare(x[1], x[4], false);
        return !flags.cf;
    }

    void project_center() {
        auto &x = s.xmm;
        gp[eax] = gp[esp] + 28;
        gp[ecx] = gp[edi];
        if (!native_frame_affine_inverse::transfer_port(*this, 0x16cfb6u, 0x16cfbbu))
            child(0x16cfb6, 0x144090);
        x[0] = local(0x16cfbb, 28);
        flags.scalar_compare(x[0], scalar(0x16cfc1, native_collision_features::one), true);
        x[1] = scalar(0x16cfc8, gp[ebp]);
        x[2] = scalar(0x16cfcd, gp[ebp] + 4);
        x[3] = scalar(0x16cfd2, gp[ebp] + 8);
        if (scale_test()) {
            x[1] = product(x[1], x[0]);
            x[2] = product(x[2], x[0]);
            x[3] = product(x[3], x[0]);
        }

        // The second row's y coefficient is read before the x output.
        // Radius and z are stored amidst two pushes for the shape query.
        x[4] = local(0x16cfe9, 32);
        x[5] = local(0x16cfef, 44);
        x[4] = product(x[4], x[1]);
        x[5] = product(x[5], x[2]);
        x[4] = sum(x[4], x[5]);
        x[5] = product(local(0x16d001, 56), x[3]);
        x[4] = sum(x[4], x[5]);
        x[4] = sum(x[4], local(0x16d00f, 68));
        x[5] = local(0x16d015, 48);
        spill(0x16d01b, 16, x[4]);

        x[4] = product(local(0x16d021, 36), x[1]);
        x[5] = product(x[5], x[2]);
        x[4] = sum(x[4], x[5]);
        x[5] = product(local(0x16d033, 60), x[3]);
        x[4] = sum(x[4], x[5]);
        x[4] = sum(x[4], local(0x16d041, 72));
        spill(0x16d047, 20, x[4]);

        x[4] = product(local(0x16d04d, 40), x[1]);
        x[1] = product(local(0x16d057, 52), x[2]);
        x[4] = sum(x[4], x[1]);
        x[1] = local(0x16d065, 64);
        push(0x16d06b, gp[ecx]);
        gp[ecx] = gp[esp] + 20;
        x[1] = product(x[1], x[3]);
        x[0] = product(x[0], x[6]);
        spill(0x16d078, 0, x[0]);
        x[4] = sum(x[4], x[1]);
        x[4] = sum(x[4], local(0x16d081, 80));
        push(0x16d087, gp[ecx]);
        gp[eax] = gp[esi];
        spill(0x16d08a, 32, x[4]);
        gp[ebx] = flags.plus(gp[ebx], 112, 4);
        child(0x16d093, 0x186e30);
    }

    void instance_features() {
        project_center();
        gp[edx] = gp[eax];
        gp[esi] = gp[esp] + 88;
        gp[ecx] = 8;
        gp[eax] = gp[ebx];
        child(0x16d0a5, 0x1e60c0);
        if (!low()) return;
        gp[edx] = slot(0x16d0ae, 0x1074);
        gp[eax] = slot(0x16d0b5, 0x1070);
        push(0x16d0bc, none);
        push(0x16d0be, none);
        push(0x16d0c0, gp[edx]);
        push(0x16d0c1, gp[eax]);
        push(0x16d0c2, gp[ebx]);
        gp[ebx] = slot(0x16d0c3, 0x108c);
        gp[eax] = gp[edi];
        gp[edi] = gp[esi];
        child(0x16d0ce, 0x24edb0);
    }

    void instance() {
        gp[eax] = 0x1050;
        child(0x16cf05, 0x32a660);
        gp[eax] = load(0x16cf0a, structure);
        gp[edx] = load(0x16cf0f, gp[eax] + 0x144);
        push(0x16cf15, gp[ebx]);
        push(0x16cf16, gp[ebp]);
        push(0x16cf17, gp[esi]);
        push(0x16cf18, gp[edi]);
        gp[esi] = gp[ecx];
        gp[ecx] = load(0x16cf1b, gp[eax] + 0x13c);
        gp[eax] = slot(0x16cf21, 0x1064);
        gp[edi] = gp[esi];
        gp[ebp] = slot(0x16cf2a, 0x1068);
        gp[edi] = flags.product(gp[edi], 88);
        gp[ebx] = index_at(0x16cf34, gp[edi] + gp[edx] + 52);
        gp[edi] = flags.plus(gp[edi], gp[edx], 4);
        gp[ebx] = flags.plus(flags.product(gp[ebx], 200), gp[ecx], 4);
        push(0x16cf43, gp[eax]);
        gp[edx] = gp[ebx];
        child(0x16cf46, 0x16b810);
        if (low() && intersects<true>()) instance_features();
        gp[edi] = pop(0x16d0d3);
        gp[esi] = pop(0x16d0d4);
        gp[ebp] = pop(0x16d0d5);
        gp[ebx] = pop(0x16d0d6);
        gp[esp] = flags.plus(gp[esp], 0x1050, 4);
        finish(0x16d0dd, 24);
    }

    void vertex_feature() {
        auto &x = s.xmm;
        gp[eax] = gp[esp] + 16;
        push(0x16d1a4, gp[eax]);
        gp[ecx] = gp[esp] + 60;
        push(0x16d1a9, gp[ecx]);
        gp[ecx] = gp[esp] + 28;
        gp[eax] = gp[ebx];
        child(0x16d1b0, 0xe1b40);
        x[0] = local(0x16d1b5, 28);
        x[3] = local(0x16d1bb, 56);
        x[4] = local(0x16d1c1, 16);
        gp[ecx] = slot(0x16d1c7, 88);
        x[4] = sum(x[4], local(0x16d1cb, 76));
        push(0x16d1d1, 0xff);
        push(0x16d1d6, 0);
        push(0x16d1d8, none);
        push(0x16d1da, none);
        x[0] = sum(x[0], x[3]);
        x[3] = sum(x[3], local(0x16d1e0, 88));
        push(0x16d1e6, gp[ebx]);
        gp[edi] = flags.logic(none, 4);
        gp[esi] = gp[esp] + 40;
        spill(0x16d1ee, 48, x[0]);
        child(0x16d1f4, 0x24dfb0);
        gp[edi] = slot(0x16d1f9, 64);
    }

    void model_features() {
        push(0x16d1ff, gp[ebx]);
        gp[esi] = gp[esp] + 36;
        child(0x16d204, 0x1f7e00);
        if (!low()) return;
        gp[edx] = slot(0x16d20d, 88);
        gp[eax] = slot(0x16d211, 76);
        gp[ecx] = slot(0x16d215, 72);
        push(0x16d219, gp[edx]);
        gp[edx] = slot(0x16d21a, 72);
        push(0x16d21e, gp[eax]);
        push(0x16d21f, gp[ecx]);
        push(0x16d220, gp[edx]);
        push(0x16d221, gp[edi]);
        gp[eax] = gp[esi];
        push(0x16d224, gp[eax]);
        child(0x16d225, 0x1f84f0);
    }

    void object_features() {
        gp[eax] = signed_byte(read(0x16d182, gp[ebp] + 0xaa, 1));
        flags.minus(gp[eax], 11, 4);
        if (flags.cf || flags.zf) {
            gp[edx] = read(0x16d192, 0x16d288 + gp[eax], 1);
            const Word destination = load(0x16d199, 0x16d27c + gp[edx] * 4);
            switch (this->resolve(destination, s.image)) {
            case 0x16d1a0: vertex_feature(); break;
            case 0x16d1ff: model_features(); break;
            case 0x16d22a: break;
            default: throw std::runtime_error("Required original solver dispatch target unavailable");
            }
        }
        gp[ecx] = slot(0x16d22a, 60);
        if (flags.logic(gp[ecx] & ignore_children, 4)) return;
        gp[eax] = load(0x16d236, gp[ebp] + 16);
        flags.minus(gp[eax], none, 4);
        if (flags.zf) return;
        // Pushing an argument changes which incoming slot is at +88.
        for (const Word pc : {0x16d23eu, 0x16d243u, 0x16d248u, 0x16d24du, 0x16d252u, 0x16d257u}) {
            gp[edx] = slot(pc, 88);
            push(pc + 4, gp[edx]);
        }
        push(0x16d25c, gp[edi]);
        push(0x16d25d, gp[ecx]);
        push(0x16d25e, gp[eax]);
        child(0x16d25f, 0x16d0e0);
    }

    void siblings() {
        gp[esp] = flags.minus(gp[esp], 36, 4);
        push(0x16d0e3, gp[ebx]);
        gp[ebx] = slot(0x16d0e4, 44);
        push(0x16d0e8, gp[ebp]);
        push(0x16d0e9, gp[esi]);
        push(0x16d0ea, gp[edi]);
        do {
            gp[ecx] = load(0x16d0f0, object_headers);
            gp[edx] = load(0x16d0f6, gp[ecx] + 68);
            gp[ecx] = slot(0x16d0f9, 80);
            gp[edi] = slot(0x16d0fd, 60);
            gp[eax] = this->object_index(gp[ebx]);
            gp[ebp] = load(0x16d10b, gp[edx] + gp[eax] * 4 + 8);
            gp[edx] += gp[eax] * 4;
            gp[eax] = slot(0x16d112, 84);
            push(0x16d116, gp[eax]);
            push(0x16d117, gp[ecx]);
            gp[esi] = gp[ebp];
            gp[ecx] = gp[ebx];
            child(0x16d11c, 0x16b870);
            if (low()) {
                gp[edi] = slot(0x16d129, 64);
                if (intersects<false>()) object_features();
            }
            gp[ebx] = load(0x16d264, gp[ebp] + 12);
            flags.minus(gp[ebx], none, 4);
        } while (!flags.zf);
        gp[edi] = pop(0x16d270);
        gp[esi] = pop(0x16d271);
        gp[ebp] = pop(0x16d272);
        gp[ebx] = pop(0x16d273);
        gp[esp] = flags.plus(gp[esp], 36, 4);
        finish(0x16d277, 36);
    }

    void collect_instances() {
        gp[edx] = load(0x16d417, structure);
        gp[eax] = flags.product(gp[eax], 176);
        gp[eax] = flags.plus(gp[eax], load(0x16d423, gp[edx] + 160), 4);
        gp[esi] = gp[eax];
        gp[eax] = load(0x16d42b, gp[esi] + 152);
        gp[edi] = flags.logic(0, 4);
        if (!positive(gp[eax])) return;
        gp[edx] = load(0x16d437, visit_instances);
        do {
            gp[eax] = load(0x16d440, gp[esi] + 156);
            gp[ecx] = index_at(0x16d446, gp[eax] + gp[edi] * 2);
            gp[eax] = gp[ecx];
            const Word stamp = visit_instances + 4 + gp[eax] * 4;
            flags.minus(load(0x16d44d, stamp), gp[edx], 4);
            if (!flags.zf) {
                store(0x16d456, stamp, 4, gp[edx]);
                gp[edx] = slot(0x16d45d, 0x1048);
                gp[eax] = slot(0x16d464, 0x103c);
                push(0x16d46b, gp[edx]);
                gp[edx] = slot(0x16d46c, 0x103c);
                push(0x16d473, gp[eax]);
                gp[eax] = slot(0x16d474, 0x103c);
                push(0x16d47b, gp[edx]);
                gp[edx] = slot(0x16d47c, 0x103c);
                push(0x16d483, gp[eax]);
                push(0x16d484, gp[edx]);
                push(0x16d485, gp[ebx]);
                child(0x16d486, 0x16cf00);
                gp[edx] = load(0x16d48b, visit_instances);
                gp[ebp] = load(0x16d491, object_links);
            }
            gp[eax] = load(0x16d497, gp[esi] + 152);
            gp[edi] = flags.increment(gp[edi], 4, false);
            flags.minus(gp[edi], gp[eax], 4);
        } while (less());
        gp[ecx] = slot(0x16d4a2, 20);
    }

    // A link bears two handles. Resolve the next link before visiting the
    // current object. The object callback can replace the table itself.
    template<bool First>
    bool next_object() {
        flags.minus(gp[esi], none, 4);
        if (flags.zf) {
            gp[ecx] = flags.logic(none, 4);
        } else {
            gp[ecx] = load(First ? 0x16d4bc : 0x16d567, gp[ebp] + 36);
            gp[edx] = load(First ? 0x16d4bf : 0x16d56a, gp[ebp] + 68);
            gp[esi] = this->offset(gp[esi], gp[ecx]);
            gp[edi] = gp[esi] = flags.plus(gp[esi], gp[edx], 4);
            gp[esi] = load(First ? 0x16d4cf : 0x16d57a, gp[edi] + 8);
            flags.minus(gp[esi], none, 4);
            if (!flags.zf) {
                gp[eax] = this->offset(gp[esi], gp[ecx]);
                gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            }
            gp[ecx] = load(First ? 0x16d4e7 : 0x16d592, gp[edi] + 4);
        }
        flags.minus(gp[ecx], none, 4);
        return !flags.zf;
    }

    void collect_objects() {
        gp[eax] = load(0x16d4af, object_heads);
        gp[esi] = load(0x16d4b4, gp[ecx] + gp[eax]);
        if (!next_object<true>()) return;
        do {
            gp[edx] = load(0x16d500, visit_objects);
            gp[eax] = this->index(gp[ecx]);
            const Word stamp = visit_objects + 4 + gp[eax] * 4;
            flags.minus(load(0x16d50d, stamp), gp[edx], 4);
            if (!flags.zf) {
                store(0x16d516, stamp, 4, gp[edx]);
                gp[edx] = slot(0x16d51d, 0x1048);
                gp[eax] = slot(0x16d524, 0x1044);
                push(0x16d52b, gp[edx]);
                gp[edx] = slot(0x16d52c, 0x1044);
                push(0x16d533, gp[eax]);
                gp[eax] = slot(0x16d534, 0x1044);
                push(0x16d53b, gp[edx]);
                gp[edx] = slot(0x16d53c, 0x1044);
                push(0x16d543, gp[eax]);
                gp[eax] = slot(0x16d544, 0x1044);
                push(0x16d54b, gp[edx]);
                gp[edx] = slot(0x16d54c, 0x1044);
                push(0x16d553, gp[eax]);
                push(0x16d554, gp[edx]);
                push(0x16d555, gp[ebx]);
                push(0x16d556, gp[ecx]);
                child(0x16d557, 0x16d0e0);
                gp[ebp] = load(0x16d55c, object_links);
            }
        } while (next_object<false>());
    }

    void visit() {
        gp[eax] = load(0x16d3d4, gp[esp] + 0xc28 + gp[eax] * 4);
        flags.minus(gp[eax], none, 4);
        if (!flags.zf) {
            gp[ecx] = load(0x16d3e0, structure);
            gp[ecx] = load(0x16d3e6, gp[ecx] + 48);
            gp[eax] = index_at(0x16d3e9, gp[ecx] + gp[eax] * 8);
        } else gp[eax] = flags.logic(none, 4);
        // The -1 cluster deliberately uses the preceding counter word.
        gp[ecx] = flags.shift(as_short(gp[eax]), 2, 4);
        const Word stamp = visit_clusters + 4 + gp[ecx];
        flags.minus(load(0x16d3f8, stamp), gp[edx], 4);
        save(0x16d3fe, 20, gp[ecx]);
        if (flags.zf) return;
        flags.logic(gp[ebx] & include_instances, 1);
        store(0x16d40b, stamp, 4, gp[edx]);
        if (!flags.zf) collect_instances();
        if (flags.logic(gp[ebx] & include_objects, 1)) collect_objects();
    }

    void clusters() {
        gp[ecx] = slot(0x16d34b, 0xc24);
        const bool any = positive(gp[ecx]);
        gp[ebx] = slot(0x16d354, 0x102c);
        if (!(any && flags.logic(gp[ebx] & include_instances, 1))
                && !flags.logic(gp[ebx] & include_objects, 1)) return;
        gp[edx] = flags.increment(load(0x16d36b, visit_clusters), 4, false);
        flags.logic(gp[ebx] & include_instances, 1);
        store(0x16d375, visit_clusters, 4, gp[edx]);
        store(0x16d37b, 0x4f3ce1, 1, 1);
        if (!flags.zf) {
            store(0x16d384, visit_instances, 4, flags.increment(load(0x16d384, visit_instances), 4, false));
            store(0x16d38a, 0x4f44e8, 1, 1);
        }
        if (flags.logic(gp[ebx] & include_objects, 1)) {
            gp[esi] = flags.increment(load(0x16d396, visit_objects), 4, false);
            flags.logic(gp[ebx] & object_types, 4);
            store(0x16d3a3, visit_objects, 4, gp[esi]);
            store(0x16d3a9, 0x4eabc8, 1, 1);
            if (flags.zf) gp[ebx] = flags.logic(gp[ebx] | object_types, 4);
        }
        gp[eax] = flags.logic(0, 4);
        const bool has_clusters = positive(gp[ecx]);
        save(0x16d3bc, 16, gp[eax]);
        if (has_clusters) {
            gp[ebp] = load(0x16d3c6, object_links);
            for (;;) {
                visit();
                gp[eax] = slot(0x16d5a3, 16);
                gp[ecx] = slot(0x16d5a7, 0xc24);
                gp[eax] = flags.increment(gp[eax], 4, false);
                flags.minus(gp[eax], gp[ecx], 4);
                save(0x16d5b1, 16, gp[eax]);
                if (!less()) break;
                gp[edx] = load(0x16d3ce, visit_clusters);
            }
            gp[ebp] = slot(0x16d5bb, 0x1048);
        }
        if (flags.logic(gp[ebx] & include_objects, 1)) store(0x16d5c7, 0x4eabc8, 1, 0);
        if (flags.logic(gp[ebx] & include_instances, 1)) store(0x16d5d3, 0x4f44e8, 1, 0);
        store(0x16d5da, 0x4f3ce1, 1, 0);
    }

    void query_structure() {
        // Inflate the original radius using the source x87 precision and
        // spill it into the caller's argument before dispatching the BSP.
        s.fp.push(this->extended(0x16d2d3, gp[esp] + 0x102c));
        gp[ecx] = index_at(0x16d2da, 0x474c24);
        s.fp.st(0) = fp::add(s.fp.st(0), this->extended(0x16d2e1, 0x46a4b0));
        gp[eax] = slot(0x16d2e7, 0x1028);
        push(0x16d2ee, gp[esi]);
        push(0x16d2ef, gp[edi]);
        gp[edi] = load(0x16d2f0, collision_bsp);
        this->single(0x16d2f6, gp[esp] + 0x1034);
        gp[edx] = slot(0x16d2fd, 0x1034);
        push(0x16d304, gp[edx]);
        gp[edx] = load(0x16d305, 0x4f9b50);
        gp[ecx] = flags.shift(gp[ecx], 5, 4);
        push(0x16d30e, gp[eax]);
        gp[edx] += gp[ecx] + 1;
        gp[esi] = gp[esp] + 32;
        gp[ecx] = 256;
        gp[eax] = gp[edi];
        child(0x16d31e, 0x1e60c0);
        if (low() && flags.logic(gp[ebx], 4)) {
            gp[eax] = slot(0x16d32b, 0x103c);
            gp[ecx] = slot(0x16d332, 0x1038);
            push(0x16d339, none);
            push(0x16d33b, none);
            push(0x16d33d, gp[eax]);
            push(0x16d33e, gp[ecx]);
            push(0x16d33f, gp[edi]);
            gp[ebx] = gp[ebp];
            gp[eax] = flags.logic(0, 4);
            gp[edi] = gp[esi];
            child(0x16d346, 0x24edb0);
        }
        clusters();
        gp[edi] = pop(0x16d5e1);
        gp[esi] = pop(0x16d5e2);
    }

    void query() {
        gp[eax] = 0x1018;
        child(0x16d2a5, 0x32a660);
        push(0x16d2aa, gp[ebx]);
        push(0x16d2ab, gp[ebp]);
        gp[ebp] = slot(0x16d2ac, 0x1040);
        gp[eax] = flags.logic(0, 4);
        gp[ecx] = gp[ebp];
        store(0x16d2b7, gp[ecx], 4, 0);
        store(0x16d2b9, gp[ecx] + 4, 2, 0);
        gp[eax] = slot(0x16d2bd, 0x1024);
        gp[ebx] = flags.logic(gp[eax] & include_structure, 4);
        if (gp[ebx] || flags.logic(gp[eax] & (include_instances | include_objects), 1))
            query_structure();

        // Stop at the first populated vertex, edge or surface count.
        flags.minus(read(0x16d5e3, gp[ebp], 2), 0, 2);
        if (flags.zf) flags.minus(read(0x16d5ea, gp[ebp] + 2, 2), 0, 2);
        if (flags.zf) flags.minus(read(0x16d5f1, gp[ebp] + 4, 2), 0, 2);
        const bool hit = !flags.zf;
        gp[ebp] = pop(hit ? 0x16d605 : 0x16d5f8);
        gp[eax] = hit ? 1 : flags.logic(0, 4);
        gp[ebx] = pop(hit ? 0x16d60b : 0x16d5fb);
        gp[esp] = flags.plus(gp[esp], 0x1018, 4);
        finish(hit ? 0x16d612 : 0x16d602, 32);
    }
};

template<Word Entry, Word End, class State, class Route>
Word bridge(State &s, Route route, native_effect_runtime::Spill spill, native_effect_runtime::Resolve resolve) {
    using Call = native_effect_runtime::Call<Entry, End, State, Route>;
    Probe<native_collision_features::Geometry<Call>> owner(s, spill, resolve, route);
    return owner.run([&] {
        if constexpr (Entry == 0x16cf00) owner.instance();
        else if constexpr (Entry == 0x16d0e0) owner.siblings();
        else {
            static_assert(Entry == 0x16d2a0);
            owner.query();
        }
    });
}
} // namespace halo2::native_sphere_probe
