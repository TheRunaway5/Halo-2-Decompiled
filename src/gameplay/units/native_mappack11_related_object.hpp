#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_mappack11_related_object {

// MapPack11 106160 follows an object's parent. Certain definitions permit
// resolving the parent's own parent through object types 0 and 1. The
// ordinary fallback is the parent's linked object or the parent itself.
// The incoming object handle and the returned object handle both use EAX.
template<class State, class Lookup>
class Frame : native_object_tick_detail::boundary::Port<State, true, false> {
    using Port = native_object_tick_detail::boundary::Port<State, true, false>;
    using enum native_object_tick_detail::boundary::Register;

    static constexpr std::uint32_t object_table = 0x4e78d0u;
    static constexpr std::uint32_t tag_table = 0x4eb114u;
    static constexpr std::uint32_t invalid_handle = 0xffffffffu;
    static constexpr std::uint32_t datum_index_mask = 0xffffu;
    static constexpr std::uint32_t datum_storage = 0x44u;
    static constexpr std::uint32_t header_stride = 12u;
    static constexpr std::uint32_t header_object = 8u;
    static constexpr std::uint32_t header_type = 3u;
    static constexpr std::uint32_t parent_handle = 0x14u;
    static constexpr std::uint32_t linked_object = 0x24cu;
    static constexpr std::uint32_t definition_data = 8u;
    static constexpr std::uint32_t definition_flags = 0xbcu;
    static constexpr unsigned follow_ancestor_bit = 26u;
    static constexpr std::uint32_t ancestor_types = 3u;

    Lookup &lookup;

    void read_register(std::uint32_t pc, unsigned reg, std::uint32_t address) {
        this->gp[reg] = this->read(pc, address, 4u);
    }

    void load_parent() {
        auto &gp = this->gp;
        read_register(0x106160u, ecx, object_table);
        this->push(0x106166u, gp[ebx]);
        this->at(0x106167u);
        gp[eax] = this->flags.logic(gp[eax] & datum_index_mask, 4u);
        this->push(0x10616cu, gp[esi]);
        read_register(0x10616du, esi, gp[ecx] + datum_storage);
        this->at(0x106170u);
        gp[edx] = gp[eax] * (header_stride / 4u);
        read_register(0x106173u, eax, gp[esi] + gp[edx] * 4u + header_object);
        this->push(0x106177u, gp[edi]);
        read_register(0x106178u, edi, gp[eax] + parent_handle);
        this->at(0x10617bu);
        gp[ebx] = this->flags.logic(invalid_handle, 4u);
    }

    bool find_parent() {
        auto &gp = this->gp;
        this->at(0x10617eu);
        this->compare32(gp[edi], invalid_handle);
        this->at(0x106181u);
        if (this->flags.zf) return false;
        this->push(0x106187u, ancestor_types);
        this->at(0x106189u);
        gp[eax] = gp[edi];
        this->call_routed(lookup, 0x10618bu, 0x106190u, 0xbbcb0u);
        this->at(0x106190u);
        this->test32(gp[eax]);
        this->at(0x106192u);
        return !this->flags.zf;
    }

    bool follow_ancestor() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        read_register(0x106194u, ecx, gp[eax]);
        read_register(0x106196u, edx, tag_table);
        this->at(0x10619cu);
        gp[ecx] = flags.logic(gp[ecx] & datum_index_mask, 4u);
        this->at(0x1061a2u);
        gp[ecx] = flags.shift(gp[ecx], 4u, 4u);
        read_register(0x1061a5u, ecx, gp[ecx] + gp[edx] + definition_data);
        read_register(0x1061a9u, edx, gp[ecx] + definition_flags);
        this->at(0x1061afu);
        gp[edx] = flags.right(gp[edx], follow_ancestor_bit, 4u, false);
        this->at(0x1061b2u);
        this->test8(gp[edx] & 1u);
        this->at(0x1061b5u);
        if (flags.zf) return false;

        read_register(0x1061b7u, ecx, gp[eax] + parent_handle);
        this->at(0x1061bau);
        this->compare32(gp[ecx], invalid_handle);
        this->at(0x1061bdu);
        if (flags.zf) return false;
        this->at(0x1061bfu);
        gp[ecx] = flags.logic(gp[ecx] & datum_index_mask, 4u);
        this->at(0x1061c5u);
        gp[ecx] *= header_stride / 4u;
        const auto type = this->read(0x1061c8u, gp[esi] + gp[ecx] * 4u + header_type, 1u);
        native_object_tick_detail::boundary::set_low_byte(gp[ecx], type);
        this->at(0x1061ccu);
        gp[edx] = 1u;
        this->at(0x1061d1u);
        gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4u);
        this->at(0x1061d3u);
        this->test8(gp[edx] & ancestor_types);
        this->at(0x1061d6u);
        return !flags.zf;
    }

    void ancestor_link() {
        auto &gp = this->gp;
        read_register(0x1061d8u, eax, gp[eax] + parent_handle);
        this->at(0x1061dbu);
        gp[ecx] = gp[eax];
        this->at(0x1061ddu);
        gp[ecx] = this->flags.logic(gp[ecx] & datum_index_mask, 4u);
        this->at(0x1061e3u);
        gp[ecx] *= header_stride / 4u;
        read_register(0x1061e6u, esi, gp[esi] + gp[ecx] * 4u + header_object);
        read_register(0x1061eau, ecx, gp[esi] + linked_object);
        this->at(0x1061f0u);
        this->compare32(gp[ecx], invalid_handle);
        this->at(0x1061f3u);
        if (this->flags.zf) {
            finish();
            return;
        }
        gp[edi] = this->pop(0x1061f5u);
        gp[esi] = this->pop(0x1061f6u);
        this->at(0x1061f7u);
        gp[eax] = gp[ecx];
        gp[ebx] = this->pop(0x1061f9u);
        this->ret(0x1061fau, 0u);
    }

    void parent_link() {
        auto &gp = this->gp;
        read_register(0x1061fbu, eax, gp[eax] + linked_object);
        this->at(0x106201u);
        this->compare32(gp[eax], invalid_handle);
        this->at(0x106204u);
        if (!this->flags.zf) {
            finish();
            return;
        }
        this->at(0x106206u);
        gp[eax] = gp[edi];
        gp[edi] = this->pop(0x106208u);
        gp[esi] = this->pop(0x106209u);
        gp[ebx] = this->pop(0x10620au);
        this->ret(0x10620bu, 0u);
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x10620eu);
        gp[esi] = this->pop(0x10620fu);
        gp[ebx] = this->pop(0x106210u);
        this->ret(0x106211u, 0u);
    }

public:
    Frame(State &state, Lookup &route) : Port(state, nullptr, nullptr, {}), lookup(route) {}

    void run() {
        load_parent();
        if (!find_parent()) {
            this->at(0x10620cu);
            this->gp[eax] = this->gp[ebx];
            finish();
        } else if (follow_ancestor()) {
            ancestor_link();
        } else {
            parent_link();
        }
    }
};

template<class State, class Lookup>
void run(State &state, Lookup lookup) {
    Frame<State, Lookup>{state, lookup}.run();
}

} // namespace halo2::native_mappack11_related_object
