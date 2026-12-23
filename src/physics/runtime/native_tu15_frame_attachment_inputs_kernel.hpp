#pragma once
#include "gameplay/objects/native_tu15_frame_attachment_inputs.hpp"
#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_object_animation_delivery_abi.hpp"
#include "physics/runtime/native_tu15_transition_fraction.hpp"
#include "physics/runtime/native_tu15_smoothstep.hpp"
#include "physics/runtime/native_tu15_smootherstep.hpp"
#include <cstdio>

namespace halo2::native_frame_attachment_inputs {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
using native_frame_gather::Product;
using native_frame_gather::Range;
using native_frame_gather::Window;

struct Counts {
    unsigned long long calls{}, managers{}, weights{}, policy{}, inputs{}, writes{}, curves{}, nested{}, stores{};
    ~Counts() {
        if (calls)
            std::fprintf(stderr, "Native first person attachment inputs: calls=%llu managers=%llu weights=%llu "
                         "policy=%llu inputs=%llu writes=%llu curves=%llu nested=%llu stores=%llu\n",
                         calls, managers, weights, policy, inputs, writes, curves, nested, stores);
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
        for (const auto *key : {"HALO2_REFERENCE_FRAME_ATTACHMENT_INPUTS",
             "HALO2_REFERENCE_FIRST_PERSON_MODEL_PREPARATION", "HALO2_VERIFY_FIRST_PERSON_MODEL_PREPARATION",
             "HALO2_REFERENCE_FIRST_PERSON_UNIT", "HALO2_VERIFY_FIRST_PERSON_UNIT", "HALO2_LIVE_DISPATCH_STATS",
             "HALO2_REFERENCE_FRAME_FIRST_PERSON_MODELS",
             "HALO2_REFERENCE_SANDBOX_OBJECT_ATTACHMENT", "HALO2_VERIFY_SANDBOX_OBJECT_ATTACHMENT",
             "HALO2_REFERENCE_OBJECT_ANIMATION", "HALO2_REFERENCE_TRANSITION_FRACTION",
             "HALO2_VERIFY_TRANSITION_FRACTION", "HALO2_REFERENCE_FRAME_GATHER",
             "HALO2_REFERENCE_SMOOTH_CURVES", "HALO2_VERIFY_SMOOTH_CURVES",
             "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
             "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
             "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
             "HALO2_REFERENCE_LITERAL_INSTRUCTIONS", "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return value;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// One manager view for the three conditional reads in B87B0. The
// final CMP supplies the successful flags. XOR EAX,EAX owns failure.
struct AnimationFields {
    Bytes fields;
    Word read(NativeTu15ObjectAnimationPhase, const NativeTu15ObjectAnimation &data,
              Word address, Word width) const {
        const auto offset = address - data.manager;
        return width == 2 ? load<std::uint16_t>(fields, offset) : load<Word>(fields, offset);
    }
};
inline Word present(State &s, Word &cursor, Manager manager, Bytes input) {
    NativeTu15ObjectAnimation animation{};
    animation.manager = manager.address;
    AnimationFields memory{input};
    const bool active = native_tu15_object_animation_present(memory, animation);
    s.gp[1] = 0xffffffffu;
    s.gp[2] = animation.selection;
    if (active) {
        s.flags.minus(animation.animation_index, 0xffffu, 2);
        s.gp[0] = 1;
        cursor = 0xb87c9;
    } else {
        s.gp[0] = s.flags.logic(0u, 4);
        cursor = 0xb87cc;
    }
    ++native_object_animation_detail::activity().presence;
    return active;
}

namespace fraction = native_transition_fraction::fraction;
namespace transition = native_transition_fraction_detail;
struct FractionInputs {
    Word duration, elapsed, curve, one, branch;
    Word first{}, second{}, six{};
    template<class Frame> struct Reader {
        const FractionInputs &values;
        Frame &frame;
        Word load8(fraction::Access a, Word address) {
            const auto v = a == fraction::Access::duration ? values.duration :
                a == fraction::Access::elapsed ? values.elapsed : values.curve;
            frame.loaded(a, address, v);
            return v;
        }
        Word load32(fraction::Access a, Word address) {
            const auto v = a == fraction::Access::curve_case ? values.branch : values.one;
            frame.loaded(a, address, v);
            return v;
        }
    };
    // These two curve calls are local to LiveSupport. Carry the fraction
    // in a C++ argument and keep each original return store in order.
    struct Frame : transition::Steps<State> {
        Product &out;
        const FractionInputs &inputs;
        Frame(State &s, Word &cursor, Product &out, const FractionInputs &inputs)
            : Steps(s, &cursor, nullptr), out(out), inputs(inputs) {}

        template<class Curve> struct Constants {
            const FractionInputs &values;
            Curve &curve;
            Word load32(typename Curve::Access a, Word address) {
                using namespace native_smooth_curves::globals;
                const Word value = address == native_smooth_curves::globals::one ? values.one :
                    (address == three || address == ten) ? values.first :
                    (address == two || address == fifteen) ? values.second : values.six;
                curve.loaded(a, address, value);
                return value;
            }
        };
        template<bool cubic>
        Word ease(Word fraction_value) {
            namespace low = native_smoothstep_detail;
            namespace high = native_smootherstep_detail;
            namespace curves = native_smooth_curves;
            using Curve = std::conditional_t<cubic, low::Curve<State>, high::Curve<State>>;
            const Word resume = cubic ? 0x1e1669u : 0x1e167bu;
            s.xmm[cubic ? 2 : 3] = s.xmm[0];
            out.word(gp[4] - 8, resume);
            Curve curve{s, cursor, nullptr};
            curve.flags = flags;
            Constants<Curve> constants{inputs, curve};
            const auto result = [&] {
                if constexpr (cubic)
                    return curves::smoothstep::of(constants, curve, fraction_value);
                else
                    return curves::smootherstep::of(constants, curve, fraction_value);
            }();
            curve.finish(result);
            using Branch = std::conditional_t<cubic, low::Branch, high::Branch>;
            curve.reached(result.clamp == curves::Clamp::low ? Branch::low :
                          result.clamp == curves::Clamp::high ? Branch::high : Branch::within);
            auto &coverage = cubic ? low::coverage() : high::coverage();
            coverage.fetch_or(curve.hit, std::memory_order_relaxed);
            flags = curve.flags;
            one_after_pc = resume;
            reached(cubic ? transition::Branch::smoothstep : transition::Branch::smootherstep);
            return result.value;
        }
        Word smoothstep(Word x) { return ease<true>(x); }
        Word smootherstep(Word x) { return ease<false>(x); }
    };
    Word run(State &s, Word &cursor, Transition query, Product &out) const {
        Frame frame{s, cursor, out, *this};
        frame.load();
        Reader<Frame> reader{*this, frame};
        const auto result = fraction::of(reader, frame, query.address);
        if (frame.timed_in && !frame.low_exit && !frame.high_exit)
            frame.reached(transition::Branch::within);
        frame.publish(frame.low_exit ? 0x1e16c0u : 0x1e16c9u);
        transition::coverage().fetch_or(frame.hit, std::memory_order_relaxed);
        return result;
    }
};

template<class Query>
std::optional<Word> deliver(const Owner &owner, State &s, Registers &gp, Flags &flags, Query query, Counts *stats) {
    constexpr bool manager = std::is_same_v<Query, Manager>;
    auto refuse = [&](auto member) -> std::optional<Word> {
        if (stats) ++(stats->*member);
        return {};
    };
    const Word sp = gp[4];
    // The caller has not yet written the CALL word. A failed proof must
    // leave its registers, frame, cursor, serial and branch tests intact.
    if (owner.cursor != (manager ? 0x16b564u : 0x16b574u) ||
        (sp & 3u) || sp < 4 || sp - 4 < owner.low || std::uint64_t(sp) + 0xb0u > owner.high ||
        gp[5] != sp + 0xa0u || gp[0] != query.address ||
        std::uint64_t(manager ? gp[6] : gp[3]) + (manager ? 0x14u : 0x80u) != query.address)
        return refuse(&Counts::inputs);
    // The second return word, when used, must be disjoint from all
    // input fields too. A lone manager query needs only its own slot.
    constexpr Word reserve = manager ? 4 : 8;
    if (sp < reserve || sp - reserve < owner.low) return refuse(&Counts::inputs);
    const auto slot = owner.bank.try_write_extent(sp - reserve, reserve);
    if (!slot) return refuse(&Counts::inputs);
    native_frame_object_updates::Fields fields{owner.bank, std::as_bytes(std::span(&owner.cursor, 1)), *slot};
    const auto input = fields.get(query.address, manager ? 0x6c : 3);
    if (input.empty() || native_frame_gather::overlaps(fields.cursor, fields.stack)) return refuse(&Counts::inputs);
    Word saved = 4;
    FractionInputs values{};
    if constexpr (!manager) {
        // 16B574 is the last operation on memory. No call, observer or
        // alias of the return word can change the byte before 1E1620.
        if (!query.duration || query.duration > 255) return refuse(&Counts::inputs);
        const auto one = fields.get(native_transition_fraction::globals::one, 4);
        if (one.empty()) return refuse(&Counts::inputs);
        values = {query.duration, load<std::uint8_t>(input), load<std::uint8_t>(input, 2), load<Word>(one), 0};
        const auto index = Word(std::int32_t(std::int8_t(values.curve))) - 1;
        if (index < native_transition_fraction::curve_cases) {
            const auto row = fields.get(native_transition_fraction::globals::curve_table + index * 4u, 4);
            if (row.empty()) return refuse(&Counts::inputs);
            values.branch = load<Word>(row);
            const bool cubic = values.branch == native_transition_fraction::smoothstep_case;
            if (cubic || values.branch == native_transition_fraction::smootherstep_case) {
                namespace constants = native_smooth_curves::globals;
                const auto first = fields.get(cubic ? constants::three : constants::ten, 4);
                const auto second = fields.get(cubic ? constants::two : constants::fifteen, 4);
                if (first.empty() || second.empty()) return refuse(&Counts::inputs);
                values.first = load<Word>(first);
                values.second = load<Word>(second);
                if (!cubic) {
                    const auto six = fields.get(constants::six, 4);
                    if (six.empty()) return refuse(&Counts::inputs);
                    values.six = load<Word>(six);
                }
                saved = 8;
            } else if (values.branch != native_transition_fraction::ease_out_square_case &&
                       values.branch != native_transition_fraction::ease_out_cube_case)
                return refuse(&Counts::curves);
        }
    }
    const std::array stores{Range{sp - saved, saved}};
    if (!owner.unwatched(owner.receipts, sp - saved, saved)) return refuse(&Counts::writes);
    Window window(owner.bank, stores, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return refuse(&Counts::writes);
    Product out{window};
    out.word(sp - 4, manager ? 0x16b56cu : 0x16b58cu);
    s.gp = gp;
    s.flags = flags;
    s.fp.status = s.fp.word();
    Word result;
    if constexpr (manager) {
        result = present(s, owner.cursor, query, input);
        if (stats) ++stats->managers;
    } else {
        result = values.run(s, owner.cursor, query, out);
        if (stats) {
            ++stats->weights;
            stats->nested += saved == 8;
        }
    }
    gp = s.gp;
    flags = s.flags;
    s.fp.status = s.fp.word();
    if (stats) stats->stores += window.writes();
    return result;
}
#endif

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    template<class Query> static std::optional<Word> invoke(
            const void *self, State &s, Word *cursor, Registers &gp, Flags &flags, Query query) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto &scope = *static_cast<const Scope *>(self);
        auto *stats = metrics();
        if (stats) ++stats->calls;
        if (!native_motion_transfer::admit(scope.world_, scope.owner_, scope.services_, s, cursor) ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return {};
        }
        return deliver(scope.owner_, s, gp, flags, query, stats);
#else
        return {};
#endif
    }
    const Provider current_{this, invoke<Manager>, invoke<Transition>};
public:
    Scope(Owner owner, const Services &services, const World &world)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = previous_ || reference() ? nullptr : &current_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_attachment_inputs
