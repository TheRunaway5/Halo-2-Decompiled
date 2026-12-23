#pragma once
#include "physics/runtime/native_tu15_frame_aim_targets.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_aim_search_systems.hpp"
#include "physics/runtime/native_tu15_aim_targets_systems.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_aim_targets {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
using Window = SourceRuntimeNativeWriteWindow;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
namespace target = native_aim_targets;

inline bool reference() {
    static const bool enabled =
        std::getenv("HALO2_REFERENCE_FRAME_AIM_TARGETS") ||
        std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_AIM_CHOICE") || std::getenv("HALO2_VERIFY_AIM_CHOICE") ||
        std::getenv("HALO2_REFERENCE_AIM_SEARCH") || std::getenv("HALO2_VERIFY_AIM_SEARCH") ||
        std::getenv("HALO2_REFERENCE_AIM_TARGETS") || std::getenv("HALO2_VERIFY_AIM_TARGETS") ||
        std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
        std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") ||
        std::getenv("HALO2_REFERENCE_SCALAR_STACK_POPS") ||
        std::getenv("HALO2_REFERENCE_DIRECT_WRITE_FUSION") ||
        std::getenv("HALO2_REFERENCE_WRITE_DISPATCH") ||
        std::getenv("HALO2_REFERENCE_WARM_SCALAR_STORE") ||
        std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") ||
        std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") ||
        std::getenv("HALO2_INSTRUCTION_CENSUS");
    return enabled;
}

struct Counts {
    unsigned long long calls{}, batches{}, direct{}, finished{}, policy{}, frame{}, writes{}, input{}, candidate{}, sibling{};
    unsigned long long type{}, header{}, object{};
    ~Counts() {
        const auto entered = candidate + sibling;
        if (calls) std::fprintf(stderr, "Native aim targets: calls=%llu batches=%llu direct=%llu "
            "shared=%llu stores=%llu entered=%llu finished=%llu policy=%llu frame=%llu writes=%llu input=%llu "
            "candidate=%llu sibling=%llu type=%llu header=%llu object=%llu\n",
            calls, batches, direct, (direct + entered - batches) * 7, direct * 20 + entered * 12,
            entered, finished, policy, frame, writes, input,
            candidate, sibling, type, header, object);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

class Scope {
    Owner owner_;
    const Services &live_;
    const void *world_;
    Validate validate_;
    Word entry_;
    const Provider *previous_{Provider::current};
    Provider provider_{this, prepare};

    // ESP upon return from the player iterator. Include the 1ADF60
    // frame and saves, 7 arguments + CALL and the 1AE090 frame and saves.
    static constexpr Word depth = 0x1808u + 16u + 32u + 0x2410u + 16u;
    static constexpr Word scratch = 17u * 4u;
    static constexpr Word arguments_end = 0x2440u;

    bool accepts(const State &s) const {
        const auto *pc = s.live_instruction_cursor();
        return std::endian::native == std::endian::little && world_ && validate_ &&
            validate_(world_, owner_, live_) && &s.memory == &owner_.bank && &s.services == &live_ &&
            s.image == SourcePhysicsContactImage::TitleUpdate15 && !s.observe &&
            !s.active_mmx && !s.fp.count && !s.fp.top && !(s.other_flags & 0x400u) &&
            live_.required_owner && native_required_owner_policy_detail::preserves_instruction_policy(live_) &&
            live_.immutable_instruction_cursor.identifies(live_) && pc == s.immutable_cursor.cursor &&
            pc == &live_.instruction_cursor && pc->position == &owner_.cursor && live_.instruction &&
            pc->executor == std::this_thread::get_id() && pc->callback_type &&
            live_.instruction.target_type() == *pc->callback_type &&
            s.literal_service_sites && State::has_literal_service_sites(*pc) &&
            !(pc->first_trace && *pc->first_trace) && !(pc->second_trace && *pc->second_trace) &&
            (owner_.cursor == 0x1ae23au || owner_.cursor == 0x1ae290u) &&
            owner_.receipts && owner_.unwatched;
    }

    // A platform allocation can be published at a different guest
    // address. Compare the backing bytes, even for a one-byte alias.
    static bool overlaps(Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return !a.empty() && !b.empty() &&
            before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    }
    struct Inputs {
        native_frame_inputs::Inputs fields;
        Bytes state, cursor;
        bool safe(Bytes bytes) const {
            return !overlaps(state, bytes) && !overlaps(cursor, bytes);
        }
        Bytes view(Word address, std::size_t size) const {
            const auto bytes = fields.view(address, size);
            return safe(bytes) ? bytes : Bytes{};
        }
    };

    enum class Reason { type, header, object, candidate, sibling };
    struct Root {
        Word handle, bit, object;
        Reason reason;
        bool checked() const { return reason == Reason::candidate || reason == Reason::sibling; }
    };
    // Before even the first push, check the reads that could fault. The
    // two original header/data loads agree only if no preceding push or
    // count-byte clear can overwrite the source.
    static bool classify(const Inputs &inputs, Word rows, Word handle, Root &out, Counts *stats) {
        const auto missing = [&] { if (stats) ++stats->input; return false; };
        using Header = target::ObjectHeader;
        const Word offset = (handle & 0xffffu) * sizeof(Header);
        if (rows > target::none - offset) return missing();
        const auto header = inputs.view(rows + offset, sizeof(Header));
        if (header.empty()) return missing();
        const auto type = load<std::uint8_t>(header, offsetof(Header, type));
        const Word bit = 1u << (type & 31u);
        const Word object = load<Word>(header, offsetof(Header, data));
        constexpr Word sibling = offsetof(target::ObjectData, next_sibling);
        if (object > target::none - sibling) return missing();

        // 1AE2FA, 1AE304 and 1AE312 all rejoin at 1AE477. Stop before
        // the first unit threshold or cone comparison, including NaNs.
        auto reason = Reason::type;
        if (bit & target::object_type::candidates) {
            reason = Reason::header;
            if (!(load<std::uint8_t>(header, offsetof(Header, flags)) & 0x10u)) {
                const auto flags = inputs.view(object + offsetof(target::ObjectData, flags), 1);
                if (flags.empty()) return missing();
                if (!(load<std::uint8_t>(flags) & 1u)) {
                    out = {handle, bit, object, Reason::candidate};
                    return true;
                }
                reason = Reason::object;
            }
        }
        // 1AE47B still follows siblings on an ineligible root.
        const auto next = inputs.view(object + sibling, sizeof(Word));
        if (next.empty()) return missing();
        if (load<Word>(next) != target::none) reason = Reason::sibling;
        out = {handle, bit, object, reason};
        return true;
    }

    static Action prepare(const void *context, State &s) {
        const auto &self = *static_cast<const Scope *>(context);
        const auto &owner = self.owner_;
        auto *stats = metrics();
        if (stats) ++stats->calls;
        if (!self.accepts(s)) {
            if (stats) ++stats->policy;
            return Action::scalar;
        }

        auto &g = s.gp;
        const Word top = g[4], base = top - scratch, count = g[0];
        if (top < scratch || (top & 3u) || base < owner.low || self.entry_ > owner.high ||
            top > self.entry_ || self.entry_ - top != depth ||
            count > native_aim_search::object_capacity || g[6] >= count || g[7] >= target::target_limit ||
            !owner.unwatched(owner.receipts, base, scratch)) {
            if (stats) ++stats->frame;
            return Action::scalar;
        }
        // One ordinary region proves that these live parent fields and
        // the descending push slots occupy physically distinct storage.
        const auto frame = owner.bank.try_read_view(base, scratch + arguments_end);
        if (!frame || load<Word>(*frame, scratch + 0x10u) != count) {
            if (stats) ++stats->frame;
            return Action::scalar;
        }
        const Bytes parent = frame->subspan(scratch);
        const Inputs inputs{{owner.bank, frame->first(scratch)}, std::as_bytes(std::span(&s, 1)),
                            std::as_bytes(std::span(&owner.cursor, 1))};
        const auto &pc = self.live_.instruction_cursor;
        const auto aliases = [&](const auto *p) {
            return p && overlaps(inputs.fields.stack, std::as_bytes(std::span(p, 1)));
        };
        if (!inputs.safe(*frame) || aliases(&self.live_) || aliases(pc.first_trace) ||
            aliases(pc.second_trace) || overlaps(inputs.fields.stack, std::as_bytes(pc.service_sites))) {
            if (stats) ++stats->frame;
            return Action::scalar;
        }
        const auto headers = inputs.view(target::globals::object_headers, sizeof(Word));
        if (headers.empty() || load<Word>(headers) > target::none - target::data_array_data) {
            if (stats) ++stats->input;
            return Action::scalar;
        }
        const auto table = inputs.view(load<Word>(headers) + target::data_array_data, sizeof(Word));
        if (table.empty()) {
            if (stats) ++stats->input;
            return Action::scalar;
        }
        const Word rows = load<Word>(table);
        Root root{};
        const auto ready = [&] {
            return classify(inputs, rows, load<Word>(parent, 0x420u + 4u * g[6]), root, stats);
        };
        if (!ready()) return Action::scalar;

        constexpr Word caller = 12u * 4u;
        // Keep the seven common search words until the next real call.
        // Distinct unobserved PUSH slots have no interdependencies. Their
        // ascending memory order is the reverse of the 1AE255..27D caller
        // and 1AE2B0..2BE callee sequences. store_words preserves the
        // full per-word serial. The overlapping local stores follow it.
        const Word point = load<Word>(parent, 0x242cu), direction = load<Word>(parent, 0x2430u);
        std::array<Word, 17> slots{
            g[7], 0, g[5], g[3], 0, 0x1ae282u, g[5], 0, point, direction,
            load<Word>(parent, 0x14u), load<Word>(parent, 0x1cu), g[3], load<Word>(parent, 0x2434u),
            load<Word>(parent, 0x2438u), g[7], load<Word>(parent, 0x243cu)};
        const auto enter = [&] {
            g[0] = point;
            g[1] = root.handle;
            g[2] = direction;
            g[4] = top - caller;
            owner.cursor = 0x1ae27du;
            if (stats) {
                if (root.reason == Reason::candidate) ++stats->candidate;
                else ++stats->sibling;
            }
            return Action::entered;
        };
        const auto declined = [&] {
            if (stats) ++stats->writes;
            return Action::scalar;
        };
        const auto inert = std::span(&owner.receipts, 1);
        if (root.checked()) {
            slots[7] = root.handle;
            if (!source_runtime_try_write_words(owner.bank, top - caller, std::span(slots).last<12>(),
                                                owner.serial, inert)) return declined();
            if (stats) ++stats->batches;
            return enter();
        }
        Window window(owner.bank, SourceRuntimeNativeWriteRange{base, scratch}, owner.serial,
                      inert, Window::PinPhysicalPages{});
        if (!window) return declined();
        if (stats) ++stats->batches;
        const auto put = [&](Word address, Word value, unsigned width = 4u) {
            if (!window.store(address, std::as_bytes(std::span(&value, 1)).first(width))) std::terminate();
        };
        do {
            slots[7] = root.handle;
            // The original callee still owns every sibling, comparison,
            // target callback and fault. End the lease before entering it.
            if (root.checked()) {
                if (!window.store_words(top - caller, std::span(slots).last<12>())) std::terminate();
                return enter();
            }
            slots[1] = g[6];
            slots[4] = root.handle;
            if (!window.store_words(base, slots)) std::terminate();
            put(base + 0x3cu, 0u, 1u);   // 1AE2D7
            put(base + 0x10u, root.object); // 1AE2E5
            put(base + 0x1cu, root.object); // 1AE2E9

            // 1AE489..1AE48E restore EDI..ECX. EDI remains below 64.
            // CMP ESI,EAX overrides all intermediate arithmetic flags.
            g[1] = root.object; // ECX pops the 1AE2E5 local.
            g[2] = root.bit;
            ++g[6];
            s.flags.minus(g[6], count, 4u);
            owner.cursor = 0x1ae290u;
            if (stats) {
                ++stats->direct;
                switch (root.reason) {
                case Reason::type: ++stats->type; break;
                case Reason::header: ++stats->header; break;
                case Reason::object: ++stats->object; break;
                default: std::terminate();
                }
            }
            if (g[6] == count) {
                if (stats) ++stats->finished;
                return Action::finished;
            }
        } while (ready());
        // The window publishes the serial before re-entering 1AE240.
        return Action::scalar;
    }

public:
    Scope(Owner owner, const Services &live, const void *world, Validate validate, Word entry)
        : owner_(owner), live_(live), world_(world), validate_(validate), entry_(entry) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_aim_targets
