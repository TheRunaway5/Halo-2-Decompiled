#pragma once
#include "physics/runtime/native_tu15_frame_curve_remainder.hpp"
#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include "physics/vehicles/native_tu15_frame_vehicle_contact.hpp"
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_curve_remainder {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using native_frame_inputs::load;
using native_frame_gather::Product;
using native_frame_gather::Range;
using native_frame_gather::Window;

struct Counts {
    unsigned long long calls{}, periodic{}, transition{}, wheel{}, zero{}, policy{}, inputs{}, writes{}, stores{};
    ~Counts() {
        if (calls)
            std::fprintf(stderr, "Native curve remainder: calls=%llu periodic=%llu transition=%llu "
                         "wheel=%llu zero=%llu policy=%llu inputs=%llu writes=%llu stores=%llu\n",
                         calls, periodic, transition, wheel, zero, policy, inputs, writes, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_CURVE_REMAINDER", "HALO2_REFERENCE_UPDATE_QUERIES",
             "HALO2_VERIFY_UPDATE_QUERIES", "HALO2_REFERENCE_LIVE_SUPPORT_CURVE_17F8A0",
             "HALO2_REFERENCE_VEHICLE_X87_DISPATCH_331ECB", "HALO2_REFERENCE_FRAME_GATHER",
             "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
             "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
             "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_LIVE_DISPATCH_STATS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return value;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// Both samplers put a scaled binary32 value below the binary64 divisor.
// Read their x87 encodings without converting a possible signaling NaN.
// Only normal extended representations of finite singles and signed zero
// are eligible. Every accepted result is exactly representable in binary64.
struct Arguments {
    bool zero{}, negative{};
    bool decode(const State &state) {
        std::uint64_t divisor, numerator;
        std::uint16_t exponent, unit;
        const auto &lanes = state.fp.lanes;
        std::memcpy(&divisor, &lanes[0], 8);
        std::memcpy(&unit, reinterpret_cast<const std::byte *>(&lanes[0]) + 8, 2);
        std::memcpy(&numerator, &lanes[1], 8);
        std::memcpy(&exponent, reinterpret_cast<const std::byte *>(&lanes[1]) + 8, 2);
        if (divisor != (1ull << 63) || unit != 0x3fff) return false;
        negative = (exponent & 0x8000) != 0;
        exponent &= 0x7fff;
        zero = !numerator && !exponent;
        if (zero) return true;
        if (exponent < 0x3fff - 149 || exponent > 0x3fff + 127 || !(numerator >> 63))
            return false;
        const auto extra = exponent < 0x3fff - 126 ? 0x3fff - 126 - exponent : 0;
        return (numerator & ((1ull << (40 + extra)) - 1)) == 0;
    }
};

// 331ECB selects a method using the actual class bytes and method table.
// Admit only the original finite/unit FPREM and zero/unit FLDZ methods.
inline bool permitted(const native_frame_object_updates::Fields &fields, Arguments args) {
    const auto mode = fields.get(0x46ecd0, 4);
    const auto errors = fields.get(0x48d4f4, 4);
    const auto kind = fields.get(0x48c8da, 1);
    const Word index = (args.zero ? 1u : 8u) + (args.negative ? 4u : 0u);
    const auto numerator = fields.get(0x46ecb4 + index, 1);
    const auto denominator = fields.get(0x46ecb4 + 8, 1);
    if (mode.empty() || !load<Word>(mode) || errors.empty() || load<Word>(errors) ||
        kind.empty() || load<std::uint8_t>(kind) == 5 ||
        numerator.empty() || load<std::uint8_t>(numerator) != (args.zero ? 4 : 0) ||
        denominator.empty() || load<std::uint8_t>(denominator) != 0)
        return false;
    const auto method = fields.get(args.zero ? 0x48c8ec : 0x48c8dc, 4);
    return !method.empty() && load<Word>(method) == (args.zero ? 0x331f68u : 0x37dc14u);
}

// 37DC14 can require multiple FPREM reductions for a large scaled input.
// The later FSTP ST(1) and exact FST m64 both clear C1. Only C0,
// C2 and C3 survive until 37D49A.
inline long double fractional(const long double &value, std::uint16_t &status) {
    long double result;
    asm volatile("fld1\n\tfldt %2\n"
                 "1: fprem\n\tfnstsw %%ax\n\ttestw $0x400, %%ax\n\tjnz 1b\n\t"
                 "fstpt %0\n\tfstp %%st(0)"
                 : "=m"(result), "=&a"(status) : "m"(value) : "cc", "st", "st(1)");
    return result;
}

// 37D46C still leaves twelve writes in the original order. Only the
// option byte depends on preexisting local storage. EBX and EBP are
// preserved directly, and neither RET fetches an argument from memory.
inline void apply(State &s, Product output, Word frame, Word options, Arguments args, std::uint16_t cw) {
    constexpr Word descriptor = 0x48c8cc;
    const auto saved_status = s.fp.word() & ~0x4700u;
    const Word numerator = saved_status | (args.zero ? 0x4000u : 0x400u) | (args.negative ? 0x200u : 0u);
    output.word(frame, s.gp[5]);
    output.word(frame - 0x2d4, s.gp[3]);
    output.st(0, frame - 0xa4, 2, cw);
    output.word(frame - 0x2d8, 0x37d48c);
    output.st(0, frame - 0xa2, 2, 0x133f);
    output.word(frame - 0x94, descriptor);
    output.st(0, frame - 0xa0, 2, saved_status | 0x400u);
    output.st(0, frame - 0x90, 1, 0);
    output.st(0, frame - 0xa0, 2, numerator);

    auto &fp = s.fp;
    if (args.zero) {
        // 331F68 pops both arguments and loads positive zero, including
        // for an originally negative zero numerator.
        fp.status = std::uint16_t(numerator);
        fp.pop();
        fp.pop();
        fp.push(0.L);
    } else {
        // FPREM does not round according to PC or RC. Reducing a binary32
        // value by +1 and storing this remainder as binary64 are exact.
        std::uint16_t quotient;
        const auto result = fractional(fp.st(1), quotient);
        fp.status = std::uint16_t(saved_status | (quotient & 0x4500u));
        fp.st(1) = result;
        fp.pop();
    }
    output.st(0, frame - 0x2c8, 1, options | 3u);
    output.word(frame - 0x2d8, 0x37d498);
    output.st(0, frame - 0x2d0, 8, std::bit_cast<std::uint64_t>(static_cast<double>(fp.st(0))));
    // 331F48 retains the two signs. 37D570 tests the saved masked
    // precision exception, leaving all but AX and the logic flags dead.
    s.gp[0] = s.flags.logic(cw & 0x20u, 2);
    s.gp[1] = args.negative ? 0x400u : 0u;
    s.gp[2] = descriptor;
    s.gp[4] += 4;
    fp.status = fp.word();
}

inline bool deliver(const Owner &owner, State &s, Sample sample, std::uint16_t cw, Counts *stats) {
    auto refuse = [stats](auto field) {
        if (stats) ++(stats->*field);
        return false;
    };
    constexpr Word reserve = 0x2dc;
    const Word sp = s.gp[4];
    Arguments args;
    if ((sample != Sample::periodic && sample != Sample::transition) ||
        owner.cursor != Word(sample) || (sp & 3u) || sp < reserve || sp - reserve < owner.low ||
        std::uint64_t(sp) + 4 > owner.high || s.fp.count != 2 || s.fp.top > 7 ||
        (cw & 63) != 63 || !args.decode(s)) return refuse(&Counts::inputs);
    const Word low = sp - reserve;
    const auto input = owner.bank.try_read_view(low, reserve + 4);
    const auto stack = owner.bank.try_write_extent(low, reserve);
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    if (!input || !stack || input->data() != stack->data() ||
        native_frame_gather::overlaps(cursor, *input) || load<Word>(*input, reserve) != Word(sample) + 5 ||
        !permitted({owner.bank, cursor, *input}, args)) return refuse(&Counts::inputs);
    const auto options = load<std::uint8_t>(*input, 0x2d8 - 0x2c8);
    if (!owner.unwatched(owner.receipts, low, reserve)) return refuse(&Counts::writes);
    const std::array stores{Range{low, reserve}};
    Window window(owner.bank, stores, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return refuse(&Counts::writes);
    apply(s, Product{window}, sp - 4, options, args, cw);
    owner.cursor = 0x37d49a;
    if (stats) {
        if (sample == Sample::periodic) ++stats->periodic;
        else ++stats->transition;
        stats->zero += args.zero;
        stats->stores += window.writes();
    }
    return true;
}

// Only 20E88C reaches 17F790 here. Its type is the literal 8 from
// 20E85B. That selects response eight and never takes the seam branch.
// The phase reads can use native temporaries once
// the entire active frame and the real CRT policy have been checked.
inline bool wheel_sample(const Owner &owner, State &s, Word phase, std::uint16_t cw, Counts *stats) {
    auto refuse = [stats](auto field) {
        if (stats) ++(stats->*field);
        return false;
    };
    const Word top = s.gp[4];
    constexpr Word extent = 0x2f0;
    const Word magnitude = phase & 0x7fffffffu;
    if (owner.cursor != 0x20e88c || s.gp[0] != 8 || s.gp[2] != phase ||
        (top & 3u) || top < extent || top - extent < owner.low || top > owner.high ||
        (magnitude && (magnitude < 0x00800000u || magnitude >= 0x7c800000u)) ||
        s.fp.count || s.fp.top > 7 || (cw & 63) != 63) return refuse(&Counts::inputs);
    const Word low = top - extent;
    const auto stack = owner.bank.try_write_extent(low, extent);
    const auto input = owner.bank.try_read_view(low, extent);
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    if (!stack || !input || input->data() != stack->data() ||
        native_frame_gather::overlaps(cursor, *input)) return refuse(&Counts::inputs);
    const native_frame_object_updates::Fields fields{owner.bank, cursor, *input};
    const Arguments args{!magnitude, bool(phase >> 31)};
    const auto scale = fields.get(0x46a590, 4);
    const auto divisor = fields.get(0x46a1d0, 8);
    const auto normalize = fields.get(0x46a0c4, 4);
    const auto one = fields.get(0x46a0d0, 4);
    const auto table = fields.get(0x4772a8, 1024);
    if (scale.empty() || load<Word>(scale) != 0x42124925u ||
        divisor.empty() || load<std::uint64_t>(divisor) != 0x3ff0000000000000ull ||
        normalize.empty() || load<Word>(normalize) != 0x3b808081u ||
        one.empty() || load<Word>(one) != 0x3f800000u || table.empty() || !permitted(fields, args))
        return refuse(&Counts::inputs);
    const auto options = load<std::uint8_t>(*input, 0x10);
    if (!owner.unwatched(owner.receipts, low, extent)) return refuse(&Counts::writes);
    const std::array stores{Range{low, extent}};
    Window window(owner.bank, stores, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return refuse(&Counts::writes);

    Product out{window};
    out.word(top - 4, phase);
    out.word(top - 8, 0x20e892);
    out.word(top - 12, s.gp[1]);
    out.word(top - 16, s.gp[6]);
    const auto scaled = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(phase)), _mm_set_ss(load<float>(scale)));
    out.word(top - 4, std::bit_cast<Word>(_mm_cvtss_f32(scaled)));
    s.fp.push(static_cast<long double>(_mm_cvtss_f32(scaled)));
    s.fp.push(1.L);
    out.word(top - 20, 0x17f7ca);
    s.gp[4] = top - 20;
    apply(s, out, top - 24, options, args, cw);

    auto &x = s.xmm;
    const float fraction = static_cast<float>(s.fp.st(0));
    out.word(top - 12, std::bit_cast<Word>(fraction));
    s.fp.pop();
    x[3] = _mm_set_ss(fraction);
    const auto integral = _mm_cvtss_f32(_mm_sub_ss(scaled, x[3]));
    out.word(top - 4, std::bit_cast<Word>(integral));
    s.fp.push(static_cast<long double>(integral));
    const Word index = physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status);
    out.word(top - 12, index);
    s.fp.pop();
    const auto first = load<std::uint8_t>(table, index & 1023u);
    const auto second = load<std::uint8_t>(table, (index + 1) & 1023u);
    const auto unit = _mm_set_ss(load<float>(normalize));
    x[2] = _mm_mul_ss(_mm_cvtsi32_ss(x[2], first), unit);
    x[1] = _mm_mul_ss(_mm_cvtsi32_ss(x[1], second), unit);
    x[0] = _mm_mul_ss(_mm_sub_ss(_mm_set_ss(1.f), x[3]), x[2]);
    x[1] = _mm_mul_ss(x[1], x[3]);
    x[0] = _mm_add_ss(x[0], x[1]);
    s.flags.logic(0, 1);
    s.gp[0] = second;
    s.gp[1] = index;
    s.gp[2] = 1u << 8;
    s.gp[4] = top;
    s.fp.status = s.fp.word();
    owner.cursor = 0x17f893;
    if (stats) {
        ++stats->wheel;
        stats->zero += args.zero;
        stats->stores += window.writes();
    }
    return true;
}
#endif

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    static bool invoke(const void *self, State &s, Sample sample, Word *cursor) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto &scope = *static_cast<const Scope *>(self);
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto entry = native_motion_transfer::admit<World, 1, 2>(
            scope.world_, scope.owner_, scope.services_, s, cursor);
        if (!entry || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        return deliver(scope.owner_, s, sample, entry->x87_control_word, stats);
#else
        return false;
#endif
    }
    static bool wheel_step(const void *self, State &s, Word phase) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        static const bool reference_vehicle = [] {
            for (const auto *key : {"HALO2_REFERENCE_FRAME_WHEEL_CURVE", "HALO2_REFERENCE_VEHICLE_EXPLICIT_CALLS",
                  "HALO2_REFERENCE_PHANTOM_REMAP", "HALO2_REFERENCE_VEHICLE_WHEEL_CURVE_20E84A",
                  "HALO2_REFERENCE_VEHICLE_CONTROLLER", "HALO2_REFERENCE_FRAME_VEHICLE_CONTACT"})
                if (std::getenv(key)) return true;
            return false;
        }();
        if (reference_vehicle) return false;
        const auto &scope = *static_cast<const Scope *>(self);
        const auto &world = scope.world_;
        const auto &live = scope.services_;
        const auto &owner = scope.owner_;
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto *map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
        const auto *pc = map && map->source == &live ? map->live_cursor() : nullptr;
        constexpr std::array sites{0x209f8cu, 0x209f8du};
        const auto fp = native_motion_transfer::controls();
        if (!native_frame_vehicle_contact::Motion::bound_to(s) ||
            !pc || pc->position != &owner.cursor || !map->covers(sites, 0x4900u) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            &s.memory != &owner.bank || s.observe || s.active_mmx || (s.other_flags & 0xcd5u) ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || (fp.mxcsr & 0x1f80u) != 0x1f80u ||
            !s.services.required_owner || !live.required_owner || !owner.receipts || !owner.unwatched ||
            world.execution_depth != 1 || world.nested_caller_frame || !world.vehicle_input_resets.empty() ||
            !World::valid_frame_transfer(&world, owner, live) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live)) {
            if (stats) ++stats->policy;
            return false;
        }
        return wheel_sample(owner, s, phase, fp.x87_control_word, stats);
#else
        return false;
#endif
    }
    const Provider current_{this, invoke, wheel_step};
public:
    Scope(Owner owner, const Services &services, const World &world)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = previous_ || reference() ? nullptr : &current_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_curve_remainder
