#pragma once

#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "physics/runtime/native_tu15_scalar_sse.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_isotropic_motion {

// TU1.5 41E458 slot 3. Isotropic bodies have one inverse inertia for
// every axis. The solver gets an identity basis, not the body's rotation.
inline constexpr std::uint32_t accumulator_entry = 0x323f50u;
inline constexpr std::uint32_t integrate_entry = 0x324230u;

class MotionStep {
    using Word = std::uint32_t;
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    physics_world_runtime_detail::WorldState &s;

    void at(Word site) { s.instruction_literal(site); }
    void push(Word site, Word value) {
        at(site);
        s.push(site, value);
    }
    void call(Word site, Word target) {
        push(site, site + 5);
        s.required(site, target, false);
    }
    Word read(Word site, Word address) {
        at(site);
        return physics_step_detail::r(s.memory, address, 4);
    }
    void write(Word site, Word address, Word value, unsigned size = 4) {
        at(site);
        physics_step_detail::w(s.memory, s.observe, site, address, size, value);
    }
    __m128 load(Word site, Word address) {
        at(site);
        if (address & 15u) throw std::runtime_error("Isotropic motion requires aligned MOVAPS input");
        return physics_step_detail::v(s.memory, address);
    }
    void store(Word site, Word address, __m128 value) {
        at(site);
        if (address & 15u) throw std::runtime_error("Isotropic motion requires aligned MOVAPS output");
        physics_step_detail::vw(s.memory, s.observe, site, address, value);
    }
    __m128 scalar(Word site, Word address) {
        return _mm_set_ss(physics_step_detail::f(read(site, address)));
    }
    long double real(Word site, Word address) {
        return physics_step_detail::ext(physics_step_detail::f(read(site, address)));
    }
    void spill(Word site, Word address, bool pop = true) {
        at(site);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        // FST and FSTP expose single precision rounding through C1.
        float value;
        std::uint16_t status;
        const auto input = s.fp.st(0);
        asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                     : "=m"(value), "=m"(status) : "m"(input) : "st");
        s.fp.status = (s.fp.status & ~0x200u) | (status & 0x200u);
        physics_step_detail::w(s.memory, s.observe, site, address, 4, physics_step_detail::u(value));
        if (pop) s.fp.pop();
#else
        throw std::runtime_error("Isotropic motion requires x87 precision");
#endif
    }
    // The original compares zero against 1 - dt * damping before the
    // single-precision spill. Keep its unordered and signed-zero behavior.
    void clamp_damping(Word site) {
        auto &fp = s.fp;
        fp.st(0) = physics_step_detail::sub(real(site, 0x46a0d0u), fp.st(0));
        fp.push(real(site + 6, 0x46a0e8u));
        at(site + 12); fp.comparison(fp.st(1), 1);
        at(site + 14); s.set(eax, fp.word(), 2);
        at(site + 16); s.flags.logic((s.gp[eax] >> 8) & 0x41u, 1);
        at(site + 19);
        if (s.flags.zf) {
            at(site + 21); fp.pop();
            fp.push(real(site + 23, 0x46a0e8u));
        }
    }

public:
    explicit MotionStep(physics_world_runtime_detail::WorldState &state) : s(state) {}

    void build_accumulator() {
        using namespace native_packed_sse;
        using physics_step_detail::mul;
        auto &g = s.gp;
        auto &x = s.xmm;
        auto &fp = s.fp;
        const Word motion = g[ecx];
        at(accumulator_entry); s.push(accumulator_entry, g[ebp]);
        at(0x323f51); g[ebp] = g[esp];
        at(0x323f53); g[esp] = s.flags.logic(g[esp] & ~15u, 4);
        at(0x323f56); g[esp] = s.flags.minus(g[esp], 16, 4);
        const Word temp = g[esp] + 12;

        // Integrate the accumulated force, then the external acceleration.
        // Store between them because the second argument can alias motion.
        g[eax] = read(0x323f59, g[ebp] + 8);
        s.require_x87();
        fp.push(real(0x323f5c, g[eax]));
        x[1] = load(0x323f5e, motion + 0xc0);
        g[edx] = read(0x323f65, g[ebp] + 12);
        at(0x323f68); fp.push(fp.st(0));
        fp.st(0) = mul(fp.st(0), real(0x323f6a, motion + 0x2c));
        spill(0x323f6d, temp);
        x[0] = scalar(0x323f71, temp);
        at(0x323f77); x[2] = x[0];
        spill(0x323f7a, temp, false);
        at(0x323f7e); x[2] = broadcast<0>(x[0]);
        at(0x323f82); fp.push(fp.st(0));
        x[0] = load(0x323f84, motion + 0x40);
        at(0x323f88); x[2] = multiply(x[2], x[1]);
        at(0x323f8b); x[0] = add(x[0], x[2]);
        store(0x323f8e, motion + 0x40, x[0]);
        x[0] = scalar(0x323f92, temp);
        x[1] = load(0x323f98, g[edx]);
        at(0x323f9b); x[2] = x[0];
        at(0x323f9e); x[2] = broadcast<0>(x[0]);
        x[0] = load(0x323fa2, motion + 0x40);
        at(0x323fa6); x[2] = multiply(x[2], x[1]);
        at(0x323fa9); x[0] = add(x[0], x[2]);
        store(0x323fac, motion + 0x40, x[0]);
        fp.st(0) = mul(fp.st(0), real(0x323fb0, motion + 0x14));
        clamp_damping(0x323fb3);
        x[1] = load(0x323fd0, motion + 0x40);
        spill(0x323fd4, temp);
        x[0] = scalar(0x323fd8, temp);
        at(0x323fde); fp.push(fp.st(0));
        at(0x323fe0); x[2] = x[0];
        at(0x323fe3); x[2] = broadcast<0>(x[0]);
        at(0x323fe7); x[2] = multiply(x[2], x[1]);
        store(0x323fea, motion + 0x40, x[2]);

        // Integrate torque with the scalar inverse inertia. Both force
        // accumulators are consumed by this step.
        fp.st(0) = mul(fp.st(0), real(0x323fee, motion + 0x10));
        x[2] = load(0x323ff1, motion + 0xd0);
        at(0x323ff8); x[0] = _mm_setzero_ps();
        spill(0x323ffb, temp);
        store(0x323fff, motion + 0xc0, x[0]);
        x[1] = scalar(0x324006, temp);
        at(0x32400c); x[3] = x[1];
        at(0x32400f); x[3] = broadcast<0>(x[1]);
        x[1] = load(0x324013, motion + 0x50);
        at(0x324017); x[3] = multiply(x[3], x[2]);
        at(0x32401a); x[1] = add(x[1], x[3]);
        store(0x32401d, motion + 0x50, x[1]);
        fp.st(0) = mul(fp.st(0), real(0x324021, motion + 0x18));
        store(0x324024, motion + 0xd0, x[0]);
        clamp_damping(0x32402b);
        x[2] = load(0x324048, motion + 0x50);
        spill(0x32404c, temp);
        g[eax] = read(0x324050, g[ebp] + 16);
        x[1] = scalar(0x324053, temp);
        at(0x324059); x[3] = x[1];
        at(0x32405c); x[3] = broadcast<0>(x[1]);
        at(0x324060); x[3] = multiply(x[3], x[2]);
        store(0x324063, motion + 0x50, x[3]);

        const Word out = g[eax];
        write(0x324067, out, 2, 1);
        g[edx] = read(0x32406a, motion + 0x10);
        write(0x32406d, temp, g[edx]);
        x[1] = scalar(0x324071, temp);
        at(0x324077); x[1] = broadcast<0>(x[1]);
        store(0x32407b, out + 0x30, x[1]);
        g[edx] = read(0x32407f, motion + 0x2c);
        write(0x324082, out + 0x3c, g[edx]);
        x[1] = load(0x324085, motion + 0x70);
        store(0x324089, out + 0x40, x[1]);
        x[1] = load(0x32408d, motion + 0x50);
        store(0x324091, out + 0x20, x[1]);
        x[1] = load(0x324095, motion + 0x40);
        store(0x324099, out + 0x10, x[1]);
        store(0x32409d, out + 0x50, x[0]);
        store(0x3240a1, out + 0x60, x[0]);
        store(0x3240a5, out + 0x70, x[0]);
        at(0x3240a9); g[ecx] = 0x3f800000;
        write(0x3240ae, out + 0x50, g[ecx]);
        write(0x3240b1, out + 0x64, g[ecx]);
        write(0x3240b4, out + 0x78, g[ecx]);
        write(0x3240b7, out + 12, 1, 1);
        at(0x3240bb); g[eax] = s.flags.plus(out, 0x80, 4);
        at(0x3240c0); g[esp] = g[ebp];
        at(0x3240c2); g[ebp] = s.pop();
        at(0x3240c3); s.pop(); g[esp] += 12;
    }

    // 41E458 slot 4. The solver stores summed velocities at +40/+50,
    // and the final velocities to resume after integration at +10/+20.
    void integrate() {
        using namespace native_packed_sse;
        using native_scalar_sse::add_scalar;
        using physics_step_detail::mul;
        using physics_step_detail::u;
        auto &g = s.gp;
        auto &x = s.xmm;
        auto &fp = s.fp;
        push(integrate_entry, g[ebp]);
        at(0x324231); g[ebp] = g[esp];
        at(0x324233); g[esp] = s.flags.logic(g[esp] & ~15u, 4);
        at(0x324236); g[esp] = s.flags.minus(g[esp], 0x24, 4);
        g[eax] = read(0x324239, g[ebp] + 12);
        push(0x32423c, g[ebx]);
        g[ebx] = read(0x32423d, g[ebp] + 16);
        x[1] = load(0x324240, g[ebx] + 0x40);
        write(0x324244, g[esp] + 4, g[eax]);
        x[0] = scalar(0x324248, g[esp] + 4);
        g[eax] = read(0x32424e, g[ebp] + 8);
        at(0x324251); x[2] = x[0];
        at(0x324254); x[2] = broadcast<0>(x[0]);
        at(0x324258); x[2] = multiply(x[2], x[1]);
        push(0x32425b, g[esi]);
        at(0x32425c); g[esi] = g[ecx];
        store(0x32425e, g[esi] + 0x40, x[2]);
        x[1] = load(0x324262, g[ebx] + 0x50);
        at(0x324266); x[2] = x[0];
        at(0x324269); x[2] = broadcast<0>(x[0]);
        x[0] = load(0x32426d, g[esi] + 0x40);
        at(0x324271); x[2] = multiply(x[2], x[1]);
        store(0x324274, g[esi] + 0x50, x[2]);
        x[1] = load(0x324278, g[esi] + 0x50);
        store(0x32427c, g[esi] + 0xe0, x[0]);
        store(0x324283, g[esi] + 0xf0, x[1]);

        // Save the previous center, advance position and bound the angular
        // displacement. The fourth lane of the old center holds this bound.
        x[1] = load(0x32428a, g[esi] + 0x70);
        store(0x32428e, g[esi] + 0x60, x[1]);
        g[ecx] = read(0x324292, g[eax]);
        write(0x324294, g[esp] + 8, g[ecx]);
        x[1] = scalar(0x324298, g[esp] + 8);
        at(0x32429e); x[2] = x[1];
        at(0x3242a1); x[2] = broadcast<0>(x[1]);
        at(0x3242a5); x[2] = multiply(x[2], x[0]);
        x[0] = load(0x3242a8, g[esi] + 0x70);
        at(0x3242ac); x[0] = add(x[0], x[2]);
        store(0x3242af, g[esi] + 0x70, x[0]);
        s.require_x87();
        fp.push(real(0x3242b3, g[esi] + 12));
        x[0] = load(0x3242b6, g[esi] + 0x50);
        fp.st(0) = mul(fp.st(0), real(0x3242ba, g[eax]));
        at(0x3242bc); x[0] = multiply(x[0], x[0]);
        at(0x3242bf); x[1] = x[0];
        at(0x3242c2); x[1] = broadcast<1>(x[0]);
        at(0x3242c6); x[2] = x[0];
        at(0x3242c9); x[1] = add_scalar(x[1], x[0]);
        at(0x3242cd); x[2] = broadcast<2>(x[0]);
        at(0x3242d1); x[0] = x[2];
        at(0x3242d4); x[0] = add_scalar(x[0], x[1]);
        store(0x3242d8, g[esp] + 12, x[0]);
        at(0x3242dd); x[0] = _mm_sqrt_ss(x[0]);
        write(0x3242e1, g[esp] + 12, u(_mm_cvtss_f32(x[0])));
        x[0] = load(0x3242e7, g[esp] + 12);
        at(0x3242ec); g[edx] = g[esp] + 8;
        write(0x3242f0, g[edx], u(_mm_cvtss_f32(x[0])));
        fp.st(0) = mul(fp.st(0), real(0x3242f4, g[esp] + 8));
        push(0x3242f8, g[edi]);
        write(0x3242f9, g[esp] + 12, 0x3f000000);
        x[0] = scalar(0x324301, g[esp] + 12);
        spill(0x324307, g[esi] + 0x6c);

        // Apply half the angular velocity to the quaternion, then delegate
        // normalization and conversion to the existing TU1.5 math owners.
        x[2] = load(0x32430a, g[esi] + 0x50);
        x[1] = load(0x32430e, 0x41f1d0);
        at(0x324315); x[3] = x[0];
        at(0x324318); x[3] = broadcast<0>(x[0]);
        at(0x32431c); g[edi] = g[esi] + 0x30;
        push(0x32431f, g[edi]);
        at(0x324320); g[eax] = g[esp] + 0x14;
        at(0x324324); x[3] = multiply(x[3], x[2]);
        at(0x324327); x[3] = _mm_and_ps(x[3], x[1]);
        push(0x32432a, g[eax]);
        at(0x32432b); g[ecx] = g[esp] + 0x28;
        store(0x32432f, g[esp] + 0x18, x[3]);
        call(0x324334, 0x323430);
        g[ecx] = read(0x324339, g[ebp] + 8);
        g[edx] = read(0x32433c, g[ecx]);
        x[1] = load(0x32433e, g[esp] + 0x20);
        write(0x324343, g[esp] + 12, g[edx]);
        x[0] = scalar(0x324347, g[esp] + 12);
        at(0x32434d); x[2] = x[0];
        at(0x324350); x[2] = broadcast<0>(x[0]);
        x[0] = load(0x324354, g[edi]);
        at(0x324357); x[2] = multiply(x[2], x[1]);
        at(0x32435a); x[0] = add(x[0], x[2]);
        at(0x32435d); g[ecx] = g[edi];
        store(0x32435f, g[edi], x[0]);
        call(0x324362, 0x1e1010);
        at(0x324367); g[ecx] = g[esi] + 0x80;
        push(0x32436d, g[edi]);
        call(0x32436e, 0x37c5d0);

        // Translate the center of mass back to the shape pivot.
        x[0] = load(0x324373, g[esi] + 0x20);
        x[2] = load(0x324377, g[esi] + 0xa0);
        x[3] = load(0x32437e, g[esi] + 0x90);
        at(0x324385); x[1] = x[0];
        at(0x324388); x[1] = broadcast<2>(x[0]);
        at(0x32438c); x[2] = multiply(x[2], x[1]);
        at(0x32438f); x[1] = x[0];
        at(0x324392); x[1] = broadcast<1>(x[0]);
        at(0x324396); x[3] = multiply(x[3], x[1]);
        at(0x324399); x[1] = x[0];
        at(0x32439c); x[1] = broadcast<0>(x[0]);
        x[0] = load(0x3243a0, g[esi] + 0x80);
        at(0x3243a7); x[0] = multiply(x[0], x[1]);
        x[1] = load(0x3243aa, g[esi] + 0x70);
        at(0x3243ae); x[0] = add(x[0], x[3]);
        at(0x3243b1); x[0] = add(x[0], x[2]);
        at(0x3243b4); x[1] = subtract(x[1], x[0]);
        store(0x3243b7, g[esi] + 0xb0, x[1]);
        write(0x3243be, g[esi] + 0x7c, 0x3f800000);
        x[0] = load(0x3243c5, g[ebx] + 0x10);
        store(0x3243c9, g[esi] + 0x40, x[0]);
        x[0] = load(0x3243cd, g[ebx] + 0x20);
        store(0x3243d1, g[esi] + 0x50, x[0]);
        x[0] = load(0x3243d5, 0x41f1d0);
        x[1] = load(0x3243dc, g[esi] + 0x40);
        at(0x3243e0); x[1] = _mm_and_ps(x[1], x[0]);
        store(0x3243e3, g[esi] + 0x40, x[1]);
        x[1] = load(0x3243e7, g[esi] + 0x50);
        x[0] = load(0x3243eb, 0x41f1d0);
        at(0x3243f2); g[edi] = s.pop();
        at(0x3243f3); x[1] = _mm_and_ps(x[1], x[0]);
        store(0x3243f6, g[esi] + 0x50, x[1]);
        at(0x3243fa); g[esi] = s.pop();
        at(0x3243fb); g[eax] = g[ebx] + 0x80;
        at(0x324401); g[ebx] = s.pop();
        at(0x324402); g[esp] = g[ebp];
        at(0x324404); g[ebp] = s.pop();
        at(0x324405); s.pop(); g[esp] += 12;
    }
};
} // namespace halo2::native_tu15_isotropic_motion
