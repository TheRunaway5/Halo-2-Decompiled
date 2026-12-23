#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/vehicles/physics_vehicle_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_item_notice.hpp"
#include <cstdlib>

namespace halo2::native_vehicle_component_updates {
using namespace native_tu15_contact;
using physics_vehicle_runtime_detail::VehicleState;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_VEHICLE_COMPONENT_UPDATES") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// The vehicle provider observes map-pack instruction addresses even on
// TU1.5. Each group below has one verified relocation. Always write the
// real TU1.5 return PCs and call the existing child owners synchronously.
struct Vehicle : Frame<VehicleState, 0xf20> {
    void reset_rows() {
        at(0xf2c20); gp[ecx] = gp[eax] + 0xbc0;
        at(0xf2c26); gp[edx] = 16;
        at(0xf2c2b);
        do {
            store(0xf2c30, gp[ecx], 2, 0xffff);
            at(0xf2c35); gp[ecx] = flags.plus(gp[ecx], 0xd8, 4);
            at(0xf2c3b); gp[edx] = flags.increment(gp[edx], 4, true);
            at(0xf2c3c);
        } while (!flags.zf);
        finish(0xf2c3e, 0);
    }

    void check_primary() {
        flags.logic(read(0xe8d50, gp[eax] + 0x12, 1) & 1u, 1);
        at(0xe8d54);
        if (!flags.zf) {
            flags.logic(read(0xe8d56, gp[eax] + 0x11, 1) & 9u, 1);
            at(0xe8d5a);
            if (flags.zf) {
                at(0xe8d5c); gp[eax] = 1;
                at(0xe8d61); gp[ecx] = flags.logic(0, 4);
                at(0xe8d63); flags.logic(gp[eax] & 255u, 1);
                at(0xe8d65); s.set(ecx, flags.zf, 1, 0);
                at(0xe8d68); s.set(eax, gp[ecx], 1, 0);
                return finish(0xe8d6a, 0);
            }
        }
        at(0xe8d6b); gp[eax] = flags.logic(0, 4);
        at(0xe8d6d); gp[ecx] = flags.logic(0, 4);
        at(0xe8d6f); flags.logic(gp[eax] & 255u, 1);
        at(0xe8d71); s.set(ecx, flags.zf, 1, 0);
        at(0xe8d74); s.set(eax, gp[ecx], 1, 0);
        finish(0xe8d76, 0);
    }

    template<class Primary> void check_secondary(Primary primary) {
        s.set(eax, read(0x111500, gp[ecx] + 0x6c, 1), 1, 0);
        at(0x111503); s.set(eax, flags.logic(gp[eax] & 1u, 1), 1, 0);
        at(0x111505);
        if (!flags.zf) return finish(0x111538, 0);
        push(0x111507, gp[esi]);
        gp[esi] = read(0x111508, gp[ecx] + 0x40);
        at(0x11150b); gp[edx] = flags.logic(~0u, 4);
        at(0x11150e); flags.minus(gp[esi], gp[edx], 4);
        at(0x111510);
        if (!flags.zf) {
            flags.minus(read(0x111512, gp[ecx] + 0x46, 2), 0xffff, 2);
            at(0x111516);
        }
        if (flags.zf) {
            flags.minus(read(0x111539, gp[ecx]), gp[edx], 4);
            at(0x11153b);
            if (!flags.zf) {
                flags.minus(read(0x11153d, gp[ecx] + 6, 2), 0xffff, 2);
                at(0x111541);
                if (!flags.zf) {
                    at(0x111543); gp[eax] = gp[ecx];
                    pop(0x111545, esi);
                    at(0x111546); return primary(s);
                }
            }
        } else {
            flags.logic(read(0x111518, gp[ecx] + 0x52, 1) & 1u, 1);
            at(0x11151c);
            if (!flags.zf) {
                flags.logic(read(0x11151e, gp[ecx] + 0x51, 1) & 9u, 1);
                at(0x111522);
                if (flags.zf) {
                    at(0x111524); gp[eax] = 1;
                    at(0x111529); flags.logic(gp[eax] & 255u, 1);
                    at(0x11152b); s.set(eax, flags.zf, 1, 0);
                    pop(0x11152e, esi);
                    return finish(0x11152f, 0);
                }
            }
            at(0x111530); gp[eax] = flags.logic(0, 4);
            at(0x111532); flags.logic(gp[eax] & 255u, 1);
            at(0x111534); s.set(eax, flags.zf, 1, 0);
        }
        pop(0x111537, esi);
        finish(0x111538, 0);
    }

    template<class Secondary> void check_object(Secondary secondary) {
        gp[ecx] = read(0x116520, 0x4ecbd0);
        gp[edx] = read(0x116526, gp[ecx] + 0x44);
        at(0x116529); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0x11652e); gp[eax] *= 3;
        gp[eax] = read(0x116531, gp[edx] + gp[eax] * 4 + 8);
        gp[ecx] = Word(std::int32_t(std::int16_t(read(0x116535, gp[eax] + 0x12a, 2))));
        at(0x11653c); gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        at(0x11653e);
        if (!flags.zf) {
            gp[edx] = read(0x116540, gp[ecx] + 0x68);
            at(0x116543); gp[eax] = flags.logic(~0u, 4);
            at(0x116546); flags.minus(gp[edx], gp[eax], 4);
            at(0x116548);
            if (!flags.zf) {
                flags.minus(read(0x11654a, gp[ecx]), gp[eax], 4);
                at(0x11654c);
            }
            if (!flags.zf) {
                flags.minus(read(0x11654e, gp[ecx] + 6, 2), 0xffff, 2);
                at(0x116552);
            }
            if (!flags.zf) {
                flags.logic(read(0x116554, gp[ecx] + 0x6c, 1) & 1u, 1);
                at(0x116558);
                if (flags.zf) {
                    push(0x11655a, 0x11655f); secondary(s);
                    at(0x11655f); flags.logic(gp[eax] & 255u, 1);
                    at(0x116561);
                    if (flags.zf) {
                        at(0x116563); gp[eax] = 1;
                        return finish(0x116568, 0);
                    }
                }
            }
        }
        at(0x116569); gp[eax] = flags.logic(0, 4);
        finish(0x11656b, 0);
    }

    void driving_mode() {
        gp[ecx] = read(0xf3880, 0x4ecbd0);
        gp[edx] = read(0xf3886, gp[ecx] + 0x44);
        at(0xf3889); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0xf388e); gp[eax] *= 3;
        gp[ecx] = read(0xf3891, gp[edx] + gp[eax] * 4 + 8);
        gp[eax] = read(0xf3895, gp[ecx]);
        gp[edx] = read(0xf3897, 0x4f0414);
        s.set(ecx, read(0xf389d, gp[ecx] + 0x10a, 1), 1, 0);
        at(0xf38a3); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0xf38a8); gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[edx] = read(0xf38ab, gp[eax] + gp[edx] + 8);
        at(0xf38af); s.set(ecx, flags.right(gp[ecx] & 255u, 2, 1, false), 1, 0);
        at(0xf38b2); s.set(eax, flags.logic(0, 1), 1, 0);
        at(0xf38b4); flags.logic(gp[ecx] & 1u, 1);
        at(0xf38b7);
        if (!flags.zf) {
            s.set(ecx, read(0xf38b9, gp[edx] + 0x1f0, 2), 2, 0);
            at(0xf38c0); flags.minus(gp[ecx] & 0xffffu, 4, 2);
            at(0xf38c4);
            if (flags.zf) {
                flags.minus(read(0xf38c6, gp[edx] + 0x218, 2), 1, 2);
                at(0xf38ce);
            }
            if (!flags.zf) {
                at(0xf38d0); flags.minus(gp[ecx] & 0xffffu, 5, 2);
                at(0xf38d4);
            }
            if (flags.zf) {
                at(0xf38d6); s.set(eax, 1, 1, 0);
            }
        }
        finish(0xf38d8, 0);
    }

    // UCOMISS followed by LAHF and the parity of AH & 0x44. Keep unordered
    // and signed zero behavior, including the MXCSR status at each site.
    bool active_scalar(Word site, Word offset) {
        s.xmm[1] = _mm_set_ss(f(read(site, gp[ecx] + offset)));
        at(site + 8); flags.scalar_compare(s.xmm[1], s.xmm[0], true);
        at(site + 11); s.set(eax, flags.bits() | 2u, 1, 8);
        at(site + 12); flags.logic((gp[eax] >> 8) & 0x44u, 1);
        at(site + 15);
        return flags.pf;
    }
    bool active_channel(Word site, Word shift, Word offset) {
        at(site); gp[eax] = gp[edx];
        at(site + 2); gp[eax] = flags.right(gp[eax], shift, 4, false);
        const auto test = site + (shift == 1 ? 4 : 5);
        at(test); flags.logic(gp[eax] & 1u, 1);
        at(test + 2);
        return !flags.zf && active_scalar(test + 4, offset);
    }
    bool any_channel() {
        flags.logic(read(0xf20ec, gp[edx] + 0x1ec, 1) & 1u, 1);
        at(0xf20f3);
        if (!flags.zf) {
            if (active_scalar(0xf20f5, 0x354)) return true;
            flags.minus(read(0xf2106, gp[ecx] + 0x38b, 1), 0xff, 1);
            at(0xf210d);
            if (!flags.zf) return true;
        }
        gp[edx] = read(0xf210f, gp[edx] + 0x1ec);
        if (active_channel(0xf2115, 1, 0x35c) || active_channel(0xf212e, 2, 0x25c) ||
            active_channel(0xf2148, 3, 0x260)) return true;
        at(0xf2162); gp[edx] = flags.right(gp[edx], 5, 4, false);
        at(0xf2165); flags.logic(gp[edx] & 1u, 1);
        at(0xf2168);
        return !flags.zf && active_scalar(0xf216a, 0x358);
    }
    void check_inputs() {
        gp[ecx] = read(0xf20c0, 0x4ecbd0);
        gp[edx] = read(0xf20c6, gp[ecx] + 0x44);
        at(0xf20c9); s.xmm[0] = _mm_setzero_ps();
        at(0xf20cc); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0xf20d1); gp[eax] *= 3;
        gp[ecx] = read(0xf20d4, gp[edx] + gp[eax] * 4 + 8);
        gp[eax] = read(0xf20d8, gp[ecx]);
        gp[edx] = read(0xf20da, 0x4f0414);
        at(0xf20e0); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0xf20e5); gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[edx] = read(0xf20e8, gp[eax] + gp[edx] + 8);
        if (any_channel()) {
            at(0xf217b); gp[eax] = 1;
            return finish(0xf2180, 0);
        }
        at(0xf2181); gp[eax] = flags.logic(0, 4);
        finish(0xf2183, 0);
    }
};

struct VectorPair : Frame<VehicleState, 0x4900> {
    void copy() {
        push(0x20d7d0, gp[esi]);
        gp[esi] = read(0x20d7d1, gp[edx] + 0x4c);
        at(0x20d7d4); s.set(eax, flags.logic(0, 1), 1, 0);
        at(0x20d7d6); flags.logic(gp[esi], 4);
        pop(0x20d7d8, esi);
        at(0x20d7d9);
        if (!flags.zf) {
            gp[edx] = read(0x20d7db, gp[edx] + 0x50);
            flags.logic(read(0x20d7de, gp[edx] + 0x3c, 1) & 1u, 1);
            at(0x20d7e2);
            if (!flags.zf) {
                at(0x20d7e4); gp[edx] = flags.plus(gp[edx], 0x48, 4);
                // The destination can overlap the source. Interleave the
                // six reads and writes, including the last register change.
                constexpr Word sites[]{0x20d7e7, 0x20d7eb, 0x20d7f1, 0x20d7f7, 0x20d7fd, 0x20d803};
                for (unsigned i = 0; i < 6; ++i) {
                    auto& value = gp[i == 5 ? edx : eax];
                    value = read(sites[i], gp[edx] + 4 * i);
                    store(sites[i] + (i ? 3 : 2), gp[ecx] + 4 * i, 4, value);
                }
                at(0x20d809); s.set(eax, 1, 1, 0);
            }
        }
        finish(0x20d80b, 0);
    }
};

struct Object : Frame<VehicleState, 0x1140> {
    using Child = void (*)(VehicleState&);

    void mark(Child resolve, Child update, Child publish) {
        push(0xbda50, gp[ebx]);
        push(0xbda51, gp[esi]);
        at(0xbda52); gp[esi] = gp[eax];
        gp[eax] = read(0xbda54, 0x4ecbd0);
        gp[ebx] = read(0xbda59, gp[eax] + 0x44);
        at(0xbda5c); gp[eax] = gp[esi];
        at(0xbda5e); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0xbda63); gp[ecx] = gp[eax] * 3;
        s.set(eax, read(0xbda66, gp[ebx] + gp[ecx] * 4 + 2, 1), 1, 0);
        at(0xbda6a); flags.logic(gp[eax] & 255u, 1);
        push(0xbda6c, gp[edi]);
        at(0xbda6d); gp[edi] = gp[ebx] + gp[ecx] * 4;
        at(0xbda70);
        if (flags.sf) {
            at(0xbda72); gp[ecx] = gp[esi];
            push(0xbda74, 0xbda79); resolve(s);
            at(0xbda79); gp[esi] = gp[eax];
            at(0xbda7b); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
            at(0xbda80); gp[edx] = gp[eax] * 3;
            at(0xbda83); gp[edi] = gp[ebx] + gp[edx] * 4;
        }
        flags.logic(read(0xbda86, gp[edi] + 2, 1) & 1u, 1);
        at(0xbda8a);
        if (!flags.zf) {
            at(0xbda8c); gp[eax] = gp[esi];
            push(0xbda8e, 0xbda93); update(s);
            const auto bits = read(0xbda93, gp[edi] + 2, 1);
            w(s.memory, s.observe, pc(0xbda93), gp[edi] + 2, 1, flags.logic(bits | 4u, 1));
        }
        push(0xbda97, gp[esi]);
        push(0xbda98, 0xbda9d); publish(s);
        pop(0xbda9d, edi);
        pop(0xbda9e, esi);
        pop(0xbda9f, ebx);
        finish(0xbdaa0, 0);
    }

    bool linked() {
        at(0xbbbee); flags.logic(gp[ebx] & 0x1883, 4);
        at(0xbbbf4);
        if (flags.zf) return false;
        s.set(ecx, read(0xbbbf6, gp[ebp] + 0xc0, 1), 1, 0);
        at(0xbbbfc); s.set(ecx, flags.right(gp[ecx] & 255u, 6, 1, false), 1, 0);
        at(0xbbbff); flags.logic(gp[ecx] & 1u, 1);
        at(0xbbc02);
        if (flags.zf) return false;
        gp[eax] = read(0xbbc04, gp[ebp] + 0xb4);
        at(0xbbc0a); flags.minus(gp[eax], ~0u, 4);
        at(0xbbc0d);
        return !flags.zf;
    }

    template<class Dispatch> void set_active(Child update, Dispatch dispatch) {
        gp[eax] = read(0xbbbc0, gp[esp] + 4);
        push(0xbbbc4, gp[ebx]);
        push(0xbbbc5, gp[ebp]);
        at(0xbbbc6); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        push(0xbbbcb, gp[esi]);
        gp[esi] = read(0xbbbcc, 0x4ecbd0);
        push(0xbbbd2, gp[edi]);
        at(0xbbbd3); gp[edi] = gp[eax] * 3;
        gp[eax] = read(0xbbbd6, gp[esi] + 0x44);
        at(0xbbbd9); gp[edi] = flags.shift(gp[edi], 2, 4);
        gp[ecx] = read(0xbbbdc, gp[eax] + gp[edi] + 3, 1);
        gp[ebp] = read(0xbbbe1, gp[eax] + gp[edi] + 8);
        at(0xbbbe5); gp[eax] = flags.plus(gp[eax], gp[edi], 4);
        at(0xbbbe7); gp[ebx] = 1;
        at(0xbbbec); gp[ebx] = flags.shift(gp[ebx], gp[ecx] & 255u, 4);
        const bool has_link = linked();
        at(has_link ? 0xbbc0f : 0xbbc52); flags.logic(gp[edx] & 255u, 1);
        at(has_link ? 0xbbc11 : 0xbbc54);
        if (flags.zf) {
            if (has_link) {
                gp[edx] = read(0xbbc13, 0x52be5c);
                gp[ecx] = read(0xbbc19, gp[edx] + 0x44);
                at(0xbbc1c); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                at(0xbbc21); gp[esi] = gp[eax] * 5;
                at(0xbbc24); gp[esi] = flags.shift(gp[esi], 5, 4);
                at(0xbbc27); gp[esi] = flags.plus(gp[esi], gp[ecx], 4);
                if (!native_frame_item_notice::transfer_live(s, 0xbbc29u, pc(0xbbc29u), 0xbbc2eu, gp[esi]))
                    call(0xbbc29, 0xbbc2e, 0x1d9f10, dispatch);
                gp[esi] = read(0xbbc2e, 0x4ecbd0);
            }
            gp[eax] = read(0xbbc34, gp[esp] + 0x14);
            const auto bits = read(0xbbc38, gp[ebp] + 0xc1, 1);
            w(s.memory, s.observe, pc(0xbbc38), gp[ebp] + 0xc1, 1, flags.logic(bits & 0xfeu, 1));
            push(0xbbc3f, 0xbbc44); update(s);
        } else if (!has_link) {
            const auto bits = read(0xbbc56, gp[ebp] + 0xc1, 1);
            w(s.memory, s.observe, pc(0xbbc56), gp[ebp] + 0xc1, 1, flags.logic(bits | 1u, 1));
            at(0xbbc5d);
        }

        // Reload the slot's current object after the original callbacks.
        at(0xbbc44); flags.logic(gp[ebx] & 0x1cu, 1);
        at(0xbbc47);
        if (!flags.zf) {
            gp[eax] = read(0xbbc49, gp[esi] + 0x44);
            gp[edi] = read(0xbbc4c, gp[eax] + gp[edi] + 8);
            at(0xbbc50);
        } else {
            at(0xbbc5f); flags.logic(gp[ebx] & 0x20u, 1);
            at(0xbbc62);
            if (!flags.zf) {
                gp[ecx] = read(0xbbc64, gp[esi] + 0x44);
                gp[edi] = read(0xbbc67, gp[ecx] + gp[edi] + 8);
            }
        }
        if (!flags.zf) {
            gp[eax] = read(0xbbc6b, gp[edi] + 0xd4);
            at(0xbbc71); flags.minus(gp[eax], ~0u, 4);
            at(0xbbc74);
            if (!flags.zf) {
                push(0xbbc76, 0x400);
                push(0xbbc7b, gp[eax]);
                call(0xbbc7c, 0xbbc81, 0xb7e50, dispatch);
            }
        }
        pop(0xbbc81, edi);
        pop(0xbbc82, esi);
        pop(0xbbc83, ebp);
        pop(0xbbc84, ebx);
        finish(0xbbc85, 4);
    }

    // The two squared-length tests differ in their branch direction. In
    // both cases only an ordered, strictly greater result wakes the object.
    bool exceeds(Word site, Register source) {
        auto& x = s.xmm;
        x[2] = _mm_set_ss(f(read(site, gp[source])));
        x[1] = _mm_set_ss(f(read(site + 4, gp[source] + 4)));
        x[0] = _mm_set_ss(f(read(site + 9, gp[source] + 8)));
        at(site + 14); x[4] = x[2];
        at(site + 17); x[4] = _mm_mul_ss(x[4], x[2]);
        at(site + 21); x[2] = x[1];
        at(site + 24); x[2] = _mm_mul_ss(x[2], x[1]);
        at(site + 28); x[1] = x[0];
        at(site + 31); x[4] = _mm_add_ss(x[4], x[2]);
        at(site + 35); x[1] = _mm_mul_ss(x[1], x[0]);
        at(site + 39); x[4] = _mm_add_ss(x[4], x[1]);
        at(site + 43); flags.scalar_compare(x[4], x[3], false);
        at(site + 46);
        return !flags.cf && !flags.zf;
    }
    void velocities(Child linear, Child angular, Child activate, Child update, Child mark_object) {
        push(0xb9800, gp[ebx]);
        gp[ebx] = read(0xb9801, gp[esp] + 8);
        push(0xb9805, gp[edi]);
        at(0xb9806); gp[edi] = gp[eax];
        push(0xb9808, 0);
        at(0xb980a); gp[ecx] = gp[ebx];
        at(0xb980c); gp[eax] = gp[esi];
        push(0xb980e, 0xb9813); linear(s);
        push(0xb9813, 1);
        push(0xb9815, gp[edi]);
        at(0xb9816); gp[eax] = gp[esi];
        push(0xb9818, 0xb981d); angular(s);
        at(0xb981d); flags.logic(gp[ebx], 4);
        s.xmm[3] = _mm_set_ss(f(read(0xb981f, 0x46a0ec)));
        at(0xb9827);
        bool wake = !flags.zf && exceeds(0xb9829, ebx);
        if (!wake) {
            at(0xb9859); flags.logic(gp[edi], 4);
            at(0xb985b);
            wake = !flags.zf && exceeds(0xb985d, edi);
        }
        if (wake) {
            push(0xb988d, gp[esi]);
            at(0xb988e); s.set(edx, flags.logic(0, 1), 1, 0);
            push(0xb9890, 0xb9895); activate(s);
            at(0xb9895); gp[eax] = gp[esi];
            push(0xb9897, 0xb989c); update(s);
            at(0xb989c); gp[eax] = gp[esi];
            push(0xb989e, 0xb98a3); mark_object(s);
        }
        pop(0xb98a3, edi);
        pop(0xb98a4, ebx);
        finish(0xb98a5, 4);
    }
};
} // namespace halo2::native_vehicle_component_updates
