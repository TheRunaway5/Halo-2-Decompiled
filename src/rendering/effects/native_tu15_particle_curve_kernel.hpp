#pragma once
#include "core/native_tu15_authored_function_systems.hpp"
#include "core/native_tu15_authored_cubic_systems.hpp"
#include "core/native_tu15_authored_linear_ramp_systems.hpp"
#include "physics/runtime/native_tu15_frame_stores_kernel.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "rendering/effects/native_tu15_particle_property.hpp"
#include <array>
#include <bit>
#include <cstring>
#include <span>

namespace halo2::native_particle_curve {
namespace function = native_authored_function;
namespace property = native_particle_property;
using Target = function::Target;
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    std::uint64_t calls{}, direct{}, cubic{}, linear{}, ramp{}, service{}, layout{}, complex{}, watched{}, writes{};
    std::uint64_t flock{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Particle curve fields calls=%llu direct=%llu cubic=%llu linear=%llu ramp=%llu service=%llu"
            " layout=%llu complex=%llu watched=%llu writes=%llu flock=%llu\n",
            (unsigned long long)calls, (unsigned long long)direct, (unsigned long long)cubic,
            (unsigned long long)linear, (unsigned long long)ramp, (unsigned long long)service,
            (unsigned long long)layout, (unsigned long long)complex, (unsigned long long)watched,
            (unsigned long long)writes, (unsigned long long)flock);
    }
};

inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts value;
    return &value;
}

// All source views expire before the first store. Different emulated
// addresses may still name the same backing, including through aliases.
struct Fields {
    const SourceRuntimeMemory &bank;
    std::span<const std::byte> scratch;

    std::span<const std::byte> input(Word address, Word size) const {
        const auto view = bank.try_read_view(address, size);
        if (!view || view->size() != size) return {};
        const auto a = reinterpret_cast<std::uintptr_t>(view->data());
        const auto b = reinterpret_cast<std::uintptr_t>(scratch.data());
        if (a <= b ? b - a < size : a - b < scratch.size()) return {};
        return *view;
    }

    bool word(Word address, Word &value) const {
        const auto bytes = input(address, sizeof(value));
        if (bytes.empty()) return false;
        std::memcpy(&value, bytes.data(), sizeof(value));
        return true;
    }
};

inline __m128 scalar(Word value) {
    return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(value)));
}

// Each layer is copied as one bounded range. Ramps have three thresholds,
// padding, three slopes, the offset and three coefficients. No unaligned
// load through a cast or address retained across a store is needed.
struct Coefficients {
    std::array<Word, 11> layer;
    bool read(const Fields &fields, Word at, Word words) {
        if (words > layer.size()) return false;
        const auto values = fields.input(at, words * sizeof(Word));
        if (values.empty()) return false;
        std::memcpy(layer.data(), values.data(), values.size());
        return true;
    }
};

struct Curve {
    using Layer = native_authored_linear_ramp::systems::Layer;
    using Segment = native_authored_linear_ramp::systems::Segment;
    State &s;
    const Coefficients &base, &second;
    bool blend;
    Word parameter, amount, one, result{}, first{};
    __m128 input() const { return scalar(parameter); }
    bool has_blend() const { return blend; }
    void advance_layer() const {} // ESI is preserved. The two layer views are already distinct.
    __m128 field(Layer layer, unsigned index) const {
        return scalar((layer == Layer::base ? base : second).layer[index]);
    }
    __m128 linear_slope(Layer layer) const { return field(layer, 0); }
    __m128 linear_offset(Layer layer) const { return field(layer, 1); }
    __m128 ramp_threshold(Layer layer, Segment segment) const { return field(layer, unsigned(segment)); }
    __m128 ramp_slope(Layer layer, Segment segment) const { return field(layer, 4 + unsigned(segment)); }
    __m128 ramp_offset(Layer layer) const { return field(layer, 7); }
    __m128 ramp_coefficient(Layer layer, Segment segment) const { return field(layer, 8 + unsigned(segment)); }
    __m128 bound_sample(__m128 sample, __m128 zero, __m128 limit) const {
        s.flags.scalar_compare(zero, sample, false);
        if (!s.flags.cf && !s.flags.zf) return zero;
        s.flags.scalar_compare(sample, limit, false);
        return !s.flags.cf && !s.flags.zf ? limit : sample;
    }
    __m128 base_quadratic() const { return scalar(base.layer[1]); }
    __m128 base_linear() const { return scalar(base.layer[2]); }
    __m128 base_cubic() const { return scalar(base.layer[0]); }
    __m128 base_offset() const { return scalar(base.layer[3]); }
    __m128 second_quadratic() const { return scalar(second.layer[1]); }
    __m128 second_linear() const { return scalar(second.layer[2]); }
    __m128 second_cubic() const { return scalar(second.layer[0]); }
    __m128 second_offset() const { return scalar(second.layer[3]); }
    __m128 unit(Layer = Layer::base) const { return scalar(one); }
    __m128 blend_amount() const { return scalar(amount); }
    __m128 base_result() const { return scalar(result); }
    bool open_base_layer() const { return blend; }
    void store_result(Layer layer, __m128 value) {
        result = Word(_mm_cvtsi128_si32(_mm_castps_si128(value)));
        if (layer == Layer::base) first = result;
    }
    void store_base(__m128 value) { store_result(Layer::base, value); }
    void store_blend(__m128 value) { store_result(Layer::blend, value); }

    void evaluate(Target target) {
        auto &x = s.xmm;
        if (target == Target::linear)
            native_authored_linear_ramp::systems::evaluate_linear(*this, {x[0], x[1], x[2]});
        else if (target == Target::ramp)
            native_authored_linear_ramp::systems::evaluate_ramp(*this, {x[0], x[1], x[2], x[3], x[4], x[5]});
        else {
            using namespace native_authored_cubic::systems;
            const Workspace work{x[0], x[1], x[2], x[3], x[4]};
            x[0] = input();
            if (evaluate_base(*this, work)) evaluate_blend(*this, work);
        }
    }
};

struct CurveReference {
    Word count, definition;
};
static_assert(sizeof(CurveReference) == 8 && offsetof(CurveReference, definition) == property::curve_definition);

struct Endpoints {
    Word lower{}, upper{}, one{}, kind{};
    Target target{Target::zero};
    bool has_kind{}, second_enabled{};
    Coefficients base, second;

    // Select the actual TU1.5 branch from the current image. Unsupported
    // cases (including calls into another math owner) keep the full route.
    bool read(const Fields &fields, const Request &args,
              const CurveReference *known = nullptr) {
        if (!fields.word(args.inputs + 4u * args.upper, upper) ||
            !fields.word(args.inputs + 4u * args.lower, lower)) return false;
        CurveReference ref;
        if (known) ref = *known;
        else {
            const auto bytes = fields.input(args.property + property::curve_reference, sizeof(ref));
            if (bytes.empty()) return false;
            std::memcpy(&ref, bytes.data(), sizeof(ref));
        }
        const Word definition = ref.definition;
        if (!definition || std::bit_cast<std::int32_t>(ref.count) <= 0) return true;
        const auto type = fields.input(definition, 2);
        if (type.empty()) return false;
        has_kind = true;
        kind = std::to_integer<Word>(type.front());
        if (kind >= function::kind_count) return true;
        Word destination;
        if (!fields.word(function::jump_table + 4u * kind, destination)) return false;
        target = static_cast<Target>(destination);
        second_enabled = (std::to_integer<Word>(type[1]) & 1u) != 0;
        const auto layers = [&](Word start, Word stride, Word words) {
            return base.read(fields, definition + start, words) &&
                   (!second_enabled || second.read(fields, definition + start + stride, words));
        };
        if (target == Target::cubic && kind != 10 && !layers(0x34u, 0x30u, 4)) return false;
        if (target == Target::linear && !layers(0x24u, 0x18u, 2)) return false;
        if (target == Target::ramp && !layers(0x38u, 0x50u, 11)) return false;
        return !clamp() || fields.word(function::one_address, one);
    }

    bool supported() const {
        return target == Target::zero || target == Target::first_parameter ||
               target == Target::second_parameter || layered();
    }

    bool layered() const {
        return target == Target::linear || target == Target::ramp || (target == Target::cubic && kind != 10);
    }

    bool clamp() const {
        return target == Target::first_parameter || (target == Target::second_parameter && second_enabled) ||
               layered();
    }

    static Word convert(State &s, Word value) {
        using namespace native_particle_property_detail;
        s.fp.push(load_operand(value));
        const auto bits = spill_word(s.fp.st(0), s.fp.status);
        s.fp.pop();
        return bits;
    }

    void sample(State &s, const Request &args, Result &out, SourceRuntimeNativeWriteWindow &window,
                Word saved_ebp) const {
        // Preserve the two x87 conversions, including signaling NaNs,
        // C1 and sticky exceptions. No input is obtained from the stack.
        out.upper = convert(s, upper);
        const Word lower_bits = convert(s, lower);
        out.accumulator = has_kind ? (lower_bits & 0xffffff00u) | kind : lower_bits;
        out.index = has_kind ? kind : args.lower;
        auto &x = s.xmm;
        x[5] = _mm_setzero_ps();
        x[0] = x[5];
        const Word frame = args.scratch - 44u;
        // Preserve the observable residue and serial of the ten original
        // stores, including both FSTP slots. The three locals between the
        // saves and return address were never written by this path.
        const std::array arguments{0x250009u, lower_bits, out.upper, args.saved_edi, out.upper, lower_bits};
        const std::array saved{args.property, saved_ebp, args.inputs, 0u};
        if (!window.store_words(frame + 28u, arguments) || !window.store_words(frame, saved)) std::terminate();
        if (target != Target::zero) {
            Word selected = target == Target::first_parameter ? lower_bits : second_enabled ? out.upper : 0u;
            const auto store_result = [&](Word value) {
                if (!window.store_words(frame + 12u, std::span(&value, 1))) std::terminate();
            };
            if (layered()) {
                Curve curve{s, base, second, second_enabled, lower_bits, out.upper, one};
                curve.evaluate(target);
                store_result(curve.first);
                if (second_enabled) store_result(curve.result);
                selected = curve.result;
            } else store_result(selected);
            if (clamp()) {
                // Compare with COMISS in the original order. Signed zero
                // and unordered operands retain the authored value.
                x[1] = scalar(selected);
                s.flags.scalar_compare(x[5], x[1], false);
                if (!s.flags.cf && !s.flags.zf) x[0] = x[5];
                else {
                    x[0] = scalar(one);
                    s.flags.scalar_compare(x[1], x[0], false);
                    if (s.flags.cf || s.flags.zf) x[0] = x[1];
                }
            }
        }
        s.fp.status = s.fp.word();
    }
};

// Layout of a TU1.5 particle property. The four indices are signed shorts.
// Copy everything the fast path may consume before the first source write,
// including inputs that alias the caller's scratch page at another address.
struct FlockInputs {
    struct Header {
        std::uint16_t lower, upper, mode, modifier;
        CurveReference reference;
    } header{};
    static_assert(sizeof(Header) == 16 && offsetof(Header, reference) == property::curve_reference);
    Endpoints curve;
    Word first{}, last{}, one{}, extra{};
    bool expand{};

    bool read(const Fields &fields, Request &args) {
        using native_object_tick_detail::sx16;
        const auto property_bytes = fields.input(args.property, sizeof(header));
        if (property_bytes.empty()) return false;
        std::memcpy(&header, property_bytes.data(), sizeof(header));
        args.lower = sx16(header.lower);
        args.upper = sx16(header.upper);
        if (!curve.read(fields, args, &header.reference) || !curve.supported()) return false;
        const auto definition = fields.input(header.reference.definition, 12);
        if (definition.empty()) return false;
        expand = !(std::to_integer<Word>(definition[property::curve_flags]) & property::curve_type_mask);
        if (expand) {
            std::memcpy(&first, definition.data() + property::minimum, sizeof(first));
            std::memcpy(&last, definition.data() + property::maximum, sizeof(last));
            if (curve.clamp()) one = curve.one;
            else if (!fields.word(property::one, one)) return false;
        }
        return header.modifier >= 0x8000u || (header.mode != 1 && header.mode != 2) ||
               fields.word(args.inputs + 4u * header.modifier, extra);
    }

    // Keep operand order, the high lanes of each scalar operation and both
    // possible return PCs. The last ADD defines flags on every exit.
    void finish(State &s, const ParticleProperty &call, PropertyResult &result) const {
        using native_tu15_leaves::ordered_mul_ss;
        using native_world_leaves_detail::ordered_add_ss;
        auto &x = s.xmm;
        if (expand) {
            x[3] = _mm_setzero_ps();
            s.flags.scalar_compare(x[3], x[0], false);
            x[2] = scalar(first);
            x[1] = scalar(last);
            if (!s.flags.cf && !s.flags.zf) x[0] = x[3];
            else {
                x[3] = scalar(one);
                s.flags.scalar_compare(x[0], x[3], false);
                if (!s.flags.cf && !s.flags.zf) x[0] = x[3];
            }
            x[1] = ordered_mul_ss(_mm_sub_ss(x[1], x[2]), x[0]);
            x[0] = x[1] = ordered_add_ss(x[1], x[2]);
        }
        result.accumulator = (result.accumulator & 0xffff0000u) | header.modifier;
        result.exit_pc = 0x250082u;
        if (header.modifier < 0x8000u) {
            if (header.mode == 1) {
                result.index = 0;
                result.upper = header.modifier;
                x[0] = x[1] = ordered_add_ss(scalar(extra), x[0]);
            } else if (header.mode == 2) {
                result.index = header.modifier;
                x[0] = x[1] = ordered_mul_ss(scalar(extra), x[0]);
                result.exit_pc = 0x25006fu;
            } else result.index = Word(header.mode) - 2u;
        }
        s.flags.plus(call.frame - 12u, 8u, 4);
    }
};

class Scope {
    const Owner owner;
    const Services &expected;
    const Provider *previous = Provider::current;
    Provider provider{this, [](const void *self, State &s, const Request &args, Result &out) {
        return static_cast<const Scope *>(self)->sample(s, args, out);
    }, [](const void *self, State &s, const ParticleProperty &call, PropertyResult &out, const Word *cursor) {
        return static_cast<const Scope *>(self)->property_call(s, call, out, cursor);
    }};

    bool admitted(State &s) const {
        if (&s.services != &expected || !native_frame_stores::unobserved(owner, s) ||
            !expected.required_owner || !native_required_owner_policy_detail::preserves_instruction_policy(expected) ||
            s.fp.count >= 8 || s.observe) return false;
        for (Word pc : s.instruction_cursor->service_sites)
            if ((pc >= 0x24ffe0u && pc <= 0x250082u) || (pc >= 0x13de70u && pc <= 0x13e5eeu))
                return false;
        return true;
    }

    bool property_call(State &s, const ParticleProperty &call, PropertyResult &out, const Word *cursor) const {
        using native_small_queries_detail::flag;
        static const bool reference = flag("HALO2_REFERENCE_FLOCK_PROPERTIES") ||
            flag("HALO2_REFERENCE_PARTICLE_PROPERTY") || flag("HALO2_VERIFY_PARTICLE_PROPERTY") ||
            flag("HALO2_REFERENCE_EFFECT_RUNTIME");
        if (reference || cursor != &owner.cursor || !admitted(s)) return false;
        constexpr Word size = 56;
        if ((call.frame & 3u) || call.frame < size || call.frame - size < owner.low ||
            call.frame > owner.high) return false;
        const Word base = call.frame - size;
        Request args{call.property, call.inputs, 0, 0, call.frame - 12u, call.saved_edi};
        FlockInputs values;
        {
            const auto frame = owner.bank.try_write_extent(base, size);
            if (!frame || frame->size() != size || !values.read({owner.bank, *frame}, args)) return false;
        }
        if (!owner.unwatched(owner.receipts, base, size)) return false;
        SourceRuntimeNativeWriteWindow window(owner.bank, SourceRuntimeNativeWriteRange{base, size},
            owner.serial, std::array{owner.receipts}, SourceRuntimeNativeWriteWindow::PinPhysicalPages{});
        if (!window) return false;
        // Both CALL return words survive in the bank. Neither word is
        // reloaded to transfer control or to recover an input operand.
        if (!window.store_words(call.frame - 4u, std::span(&call.return_pc, 1))) std::terminate();
        values.curve.sample(s, args, out, window, call.saved_ebp);
        values.finish(s, call, out);
        if (auto *stats = counts()) {
            ++stats->calls;
            ++stats->flock;
            record(*stats, values.curve, window.writes() - 1u);
        }
        return true;
    }

    static void record(Counts &stats, const Endpoints &inputs, std::uint64_t writes) {
        ++stats.direct;
        stats.cubic += inputs.target == Target::cubic;
        stats.linear += inputs.target == Target::linear;
        stats.ramp += inputs.target == Target::ramp;
        stats.writes += writes;
    }

    bool sample(State &s, const Request &args, Result &out) const {
        auto *stats = counts();
        if (stats) ++stats->calls;
        if (!admitted(s)) {
            if (stats) ++stats->service;
            return false;
        }
        const Word base = args.scratch - 44u;
        constexpr Word length = 52u;
        if (base < owner.low || std::uint64_t(base) + length > owner.high || (base & 3u)) {
            if (stats) ++stats->layout;
            return false;
        }
        Endpoints inputs;
        {
            const auto frame = owner.bank.try_write_extent(base, length);
            if (!frame || frame->size() != length || !inputs.read({owner.bank, *frame}, args)) {
                if (stats) ++stats->layout;
                return false;
            }
        }
        if (!inputs.supported()) {
            if (stats) ++stats->complex;
            return false;
        }
        if (!owner.unwatched(owner.receipts, base, length)) {
            if (stats) ++stats->watched;
            return false;
        }
        SourceRuntimeNativeWriteWindow window(owner.bank, SourceRuntimeNativeWriteRange{base, length},
            owner.serial, std::array{owner.receipts}, SourceRuntimeNativeWriteWindow::PinPhysicalPages{});
        if (!window) {
            if (stats) ++stats->watched;
            return false;
        }
        inputs.sample(s, args, out, window, s.gp[5]);
        if (stats) record(*stats, inputs, window.writes());
        return true;
    }

public:
    Scope(Owner live, const Services &services) : owner(live), expected(services) {
        using native_small_queries_detail::flag;
        static const bool reference = flag("HALO2_REFERENCE_PARTICLE_CURVE_FIELDS") ||
            flag("HALO2_REFERENCE_FRAME_STORES") || flag("HALO2_REFERENCE_AUTHORED_FUNCTION_BOUNDED") ||
            flag("HALO2_VERIFY_AUTHORED_FUNCTION_BOUNDED") || flag("HALO2_REFERENCE_AUTHORED_CLAMP") ||
            flag("HALO2_VERIFY_AUTHORED_CLAMP") || flag("HALO2_REFERENCE_AUTHORED_CUBIC") ||
            flag("HALO2_VERIFY_AUTHORED_CUBIC") || flag("HALO2_REFERENCE_AUTHORED_LINEAR_RAMP") ||
            flag("HALO2_VERIFY_AUTHORED_LINEAR_RAMP");
        Provider::current = reference ? nullptr : &provider;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous; }
};
} // namespace halo2::native_particle_curve
