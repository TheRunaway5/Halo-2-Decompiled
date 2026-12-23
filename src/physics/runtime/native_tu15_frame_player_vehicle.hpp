#pragma once

#include "physics/runtime/native_tu15_frame_player_boundary.hpp"

namespace halo2::native_frame_player {
// 153F20 is the vehicle candidate test under the action search at 153BA0.
// A normal seat query and a nearby overturned vehicle offer different
// interaction codes to the same candidate-selection service.
template<class State, class Services>
struct Vehicle : Frame<State, Services, 0x153f20, 0x1540c6> {
    using Base = Frame<State, Services, 0x153f20, 0x1540c6>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::byte;
    using Base::word;
    using Base::slot;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::write;
    using Base::call;
    using Base::result;

    struct Seat { Word handle; std::uint16_t index, reserved; };
    struct Sphere { Word x, y, z, radius; };
    static_assert(sizeof(Seat) == 8 && sizeof(Sphere) == 16);
    static constexpr Word center = offsetof(ObjectBounds, center);
    static constexpr Word radius = offsetof(ObjectBounds, radius);

    bool begin() {
        gp[ecx] = read(0x153f20, objects);
        gp[esp] = flags.minus(gp[esp], 16, 4);
        push(0x153f29, gp[ebx]);
        push(0x153f2a, gp[ebp]);
        push(0x153f2b, gp[esi]);
        gp[esi] = read(0x153f2c, slot(32));
        gp[esi] = flags.product(flags.logic(handle_index(gp[esi]), 4), sizeof(Player));
        push(0x153f3c, gp[edi]);
        gp[edi] = gp[eax];
        gp[eax] = read(0x153f3f, players);
        gp[ebp] = read(0x153f44, gp[eax] + offsetof(DataArray, data));
        gp[eax] = flags.logic(handle_index(gp[edi]), 4);
        gp[esi] = flags.plus(gp[esi], gp[ebp], 4);
        gp[ebp] = read(0x153f50, gp[ecx] + offsetof(DataArray, data));
        gp[edx] = gp[eax] * 3;
        gp[ebx] = read(0x153f56, gp[ebp] + gp[edx] * 4 + offsetof(ObjectHeader, object));
        const auto options = this->template ordinary<std::uint8_t>(gp[ebx] + 0x10a);
        byte(eax, options ? *options : read(0x153f5a, gp[ebx] + 0x10a, 1));
        byte(eax, flags.right(gp[eax], 2, 1, false));
        return !flags.logic(gp[eax] & 1, 1);
    }
    bool seat() {
        gp[ebx] = read(0x153f7a, gp[esi] + offsetof(Player, unit));
        gp[ecx] = gp[ebx];
        call(0x153f7f, 0xce5a0);
        if (result() || flags.logic(read(0x153f8c, gp[esi] + offsetof(Player, options), 1) & 8, 1))
            return false;
        gp[ecx] = slot(20);
        push(0x153f9a, gp[ecx]);
        gp[edx] = slot(20);
        push(0x153f9f, gp[edx]);
        gp[eax] = flags.logic(none, 4);
        push(0x153fa3, gp[edi]);
        push(0x153fa4, gp[ebx]);
        write(0x153fa5, slot(32), gp[eax]);
        write(0x153fa9, slot(36), gp[eax]);
        call(0x153fad, 0xcb3d0);
        if (!flags.logic(gp[eax], 2)) return false;
        gp[ecx] = flags.logic(0, 4);
        gp[eax] = flags.increment(widen16(gp[eax]), 4, true);
        write(0x153fc1, slot(24), gp[ecx]);
        write(0x153fc5, slot(28), gp[ecx]);
        if (flags.zf) write(0x153fe3, slot(24), 4, 2);
        else if (! (gp[eax] = flags.increment(gp[eax], 4, true))) write(0x153fda, slot(24), 5, 2);
        else if (! (gp[eax] = flags.increment(gp[eax], 4, true))) write(0x153fd1, slot(24), 6, 2);

        const auto selected = this->template ordinary<Seat>(slot(16));
        gp[edx] = selected ? selected->handle : read(0x153fea, slot(16));
        word(eax, selected ? selected->index : read(0x153fee, slot(20), 2));
        gp[ecx] = read(0x153ff3, slot(36));
        write(0x153ff7, slot(28), gp[edx]);
        write(0x153ffb, slot(26), gp[eax], 2);
        push(0x154000, gp[ecx]);
        return true;
    }

    bool near_vehicle() {
        auto &x = s.xmm;
        const auto vehicle = this->template ordinary<Sphere>(gp[ebx] + center);
        const auto player = this->template ordinary<Sphere>(gp[ebp] + center);
        if (vehicle && player) {
            x[3] = sub_ss(scalar(vehicle->z), scalar(player->z));
            x[1] = sub_ss(scalar(vehicle->x), scalar(player->x));
            x[2] = sub_ss(scalar(vehicle->y), scalar(player->y));
            x[0] = add_ss(scalar(player->radius), scalar(vehicle->radius));
        } else {
            x[3] = scalar(read(0x15403f, gp[ebx] + center + 8));
            x[3] = sub_ss(x[3], scalar(read(0x154044, gp[ebp] + center + 8)));
            x[1] = scalar(read(0x154049, gp[ebx] + center));
            x[1] = sub_ss(x[1], scalar(read(0x15404e, gp[ebp] + center)));
            x[2] = scalar(read(0x154053, gp[ebx] + center + 4));
            x[2] = sub_ss(x[2], scalar(read(0x154058, gp[ebp] + center + 4)));
            x[0] = scalar(read(0x15405d, gp[ebp] + radius));
            x[0] = add_ss(x[0], scalar(read(0x154062, gp[ebx] + radius)));
        }
        x[0] = add_ss(x[0], scalar(read(0x154067, 0x46a16c)));
        x[4] = mul_ss(x[3], x[3]);
        x[3] = mul_ss(x[1], x[1]);
        x[1] = mul_ss(x[2], x[2]);
        x[4] = add_ss(add_ss(x[4], x[3]), x[1]);
        x[1] = mul_ss(x[0], x[0]);
        return this->above(x[1], x[4]);
    }
    bool overturn() {
        gp[esi] = read(0x154006, gp[esi] + offsetof(Player, unit));
        gp[eax] = flags.logic(none, 4);
        if (this->equal(gp[esi], gp[eax])) return false;
        byte(ecx, read(0x154014, gp[ebx] + 0x348, 1));
        gp[esi] = flags.logic(handle_index(gp[esi]), 4);
        byte(ecx, flags.right(gp[ecx], 6, 1, false));
        flags.logic(gp[ecx] & 1, 1);
        gp[edx] = 3 * gp[esi];
        gp[ebp] = read(0x154029, gp[ebp] + 4 * gp[edx] + offsetof(ObjectHeader, object));
        if (!flags.zf || !this->equal(read(0x154033, gp[ebx] + 0x248), gp[eax]) || !near_vehicle())
            return false;
        gp[eax] = read(0x154098, slot(36));
        gp[edx] = flags.logic(0, 4);
        write(0x15409e, slot(24), gp[edx]);
        write(0x1540a2, slot(28), gp[edx]);
        write(0x1540a6, slot(24), 8, 2);
        write(0x1540ad, slot(28), gp[edi]);
        push(0x1540b1, gp[eax]);
        return true;
    }
    void run() {
        if (begin()) {
            gp[eax] = gp[edi];
            call(0x153f6d, 0xf8320);
            if (result() ? overturn() : seat()) {
                gp[edi] = read(0x1540b2, slot(44));
                gp[ebx] = slot(28);
                call(0x1540ba, 0x153e10);
            }
        }
        gp[edi] = pop(0x1540bf);
        gp[esi] = pop(0x1540c0);
        gp[ebp] = pop(0x1540c1);
        gp[ebx] = pop(0x1540c2);
        this->return_to(0x1540c6, 16, 8);
    }
};

template<class State, class Replay, class Services>
Word vehicle(State &s, Replay replay, Services services) {
    return run<Vehicle<State, Services>>(s, replay, services);
}
} // namespace halo2::native_frame_player
