#pragma once
#include "physics/runtime/native_tu15_frame_simplex.hpp"
#include "physics/runtime/native_tu15_frame_pair_cache_kernel.hpp"
#include "physics/runtime/native_tu15_collection_simplex.hpp"
#include "physics/runtime/native_tu15_mopp_aabb_traversal.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "physics/runtime/native_tu15_simplex_candidate_abi.hpp"
#endif
#include "halo2/native_tu15_contact_features_handoff.hpp"

namespace halo2::native_frame_simplex {
using native_frame_pair_cache::Word;
using native_frame_pair_cache::Owner;
using native_frame_pair_cache::Services;
using native_frame_pair_cache::Range;
using native_frame_pair_cache::Window;
using native_frame_pair_cache::Inputs;
using native_frame_pair_cache::Bytes;
using native_frame_pair_cache::load;
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using native_frame_pair_cache::Transform;
using native_frame_pair_cache::Output;
using native_frame_pair_cache::Vector;
using native_frame_pair_cache::support;
namespace geometry = native_frame_pair_cache::geometry;
#endif
using Features = NativeTu15ContactFeaturesHandoffBinding;
using Activity = NativeTu15ContactFeaturesHandoffActivity;
enum class Caller { pair, collection };

// The caller has already read both shape pointers. A successful transfer
// keeps these values until initialization finishes. Later solver stages
// reacquire their frame after any intervening World callbacks.
struct PairStats {
    std::uint64_t calls{}, faults{}, policy{}, inputs{}, stores{};
    ~PairStats() {
        if (calls || faults || policy || inputs)
            std::fprintf(stderr, "Native pair simplex: calls=%llu faults=%llu policy=%llu inputs=%llu stores=%llu\n",
                         (unsigned long long)calls, (unsigned long long)faults, (unsigned long long)policy,
                         (unsigned long long)inputs, (unsigned long long)stores);
    }
};
inline PairStats *pair_stats() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local PairStats counts;
    return &counts;
}

using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
struct PairOwner {
    const void *world{};
    Validate validates{};
    Continuation resume{};
};

struct Totals {
    Caller caller = Caller::pair;
    std::uint64_t initialized{}, supports{}, vertices{}, stores{}, policy{}, layout{}, data{}, writes{};
    std::uint64_t first{}, last_first{}, blocked{}, transformed{}, candidates{}, scores{};
    // Completed bare-hull stages only. A swept shape can also call the hull
    // internally, but its outer feature and support entries are different.
    std::uint64_t hull_initialized{}, hull_first{}, hull_last_first{};
    ~Totals() {
        if (initialized || supports || policy || layout || data || writes || first || last_first || blocked || transformed || candidates)
            std::fprintf(stderr, "Native %ssimplex: initialized=%llu supports=%llu vertices=%llu stores=%llu "
                "policy=%llu layout=%llu data=%llu writes=%llu first=%llu last_first=%llu blocked=%llu transformed=%llu "
                "candidates=%llu scores=%llu hull_initialized=%llu hull_first=%llu hull_last_first=%llu\n",
                caller == Caller::collection ? "collection " : "",
                (unsigned long long)initialized, (unsigned long long)supports,
                (unsigned long long)vertices, (unsigned long long)stores,
                (unsigned long long)policy, (unsigned long long)layout,
                (unsigned long long)data, (unsigned long long)writes, (unsigned long long)first,
                (unsigned long long)last_first, (unsigned long long)blocked, (unsigned long long)transformed,
                (unsigned long long)candidates, (unsigned long long)scores,
                (unsigned long long)hull_initialized, (unsigned long long)hull_first,
                (unsigned long long)hull_last_first);
    }
};
inline Totals *totals(Caller caller = Caller::pair) {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (caller == Caller::collection) {
        static const bool diagnostic = std::getenv("HALO2_NATIVE_COLLECTION_STATS") != nullptr;
        if (!enabled && !diagnostic) return nullptr;
        thread_local Totals collection{Caller::collection};
        return &collection;
    }
    if (!enabled) return nullptr;
    thread_local Totals counts;
    return &counts;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// 2F898F has an inline cache. The 2F8630 query keeps that cache in the
// agent and uses a smaller frame. Revalidate the exact caller at each
// stage since a child can replace shapes or their backing.
struct Frame {
    Word local;
    Bytes bytes;
    Caller caller;
    Word cache;
    Word bp() const { return local + 0x84; }
    const PairInput *input{};
    Word matrix() const { return local + (caller == Caller::pair ? 0xc0 : 0xd0); }
    Word work() const { return local + (caller == Caller::pair ? 0x190 : 0x110); }
    Word axis() const { return work() + 0x120; }
    Bytes field(Word at, Word size) const { return bytes.subspan(at - local + 32, size); }
    Word word(Word at) const { return load<Word>(bytes, at - local + 32); }
    Word shape() const { return input ? input->first : word(bp() + 8); }
    Word polygon() const { return input ? input->second : word(bp() + 12); }
    Bytes swept_frame(const Owner &owner) const {
        if (local < 80 || local - 80 < owner.low) return {};
        const auto extent = owner.bank.try_read_view(local - 80, bytes.size() + 48);
        return extent ? *extent : Bytes{};
    }

    bool bind(const Owner &owner, const State &s, Stage stage, Caller source, const PairInput *pair = nullptr) {
        caller = source;
        input = pair;
        const auto &g = s.gp;
        const bool init = stage == Stage::features;
        if (pair) {
            if (!init || caller != Caller::pair || pair->top < 0xa0) return false;
            local = pair->top - 0xa0;
        } else {
            if (init && g[4] < 0x88) return false;
            local = g[4] - (init ? 0x88 : 0);
        }
        const Word extent_size = caller == Caller::pair ? 0x2e0 : 0x260;
        if ((local & 15) || local < 32 || local - 32 < owner.low ||
            std::uint64_t(local - 32) + extent_size > owner.high) return false;
        if (init ? (!pair && g[1] != work()) :
            (g[3] != axis() || g[5] != bp() || g[6] != work() || g[7] != work() + 4)) return false;
        const auto extent = owner.bank.try_read_view(local - 32, extent_size);
        if (!extent) return false;
        bytes = *extent;
        if (pair) {
            cache = local + 0xb4;
            return !(polygon() & 15u) &&
                   native_frame_pair_cache::disjoint(bytes, std::as_bytes(std::span(&owner.cursor, 1)));
        }
        cache = word(bp() + 20);
        if (word(bp() + 16) != matrix() || (polygon() & 15)) return false;
        return caller == Caller::pair ?
            word(bp() + 4) == 0x2f8994 && cache == local + 0xb4 :
            word(bp() + 4) == 0x2f876a && word(bp() + 24) == local + 0xc0;
    }
};

// Candidate inputs are in one admitted frame. Rows 1..3 bound every
// selected vector, including the extra candidate at index count. The
// three score spills do not overlap the count, threshold, axis or points.
struct Candidate {
    const Frame &frame;
    Output out;
    template<class T> T get(Word address) const {
        return load<T>(frame.field(address, sizeof(T)));
    }
    void put(Word address, Word value) { out.field(address, value); }
    bool test(State &s, NativeTu15SimplexCandidateSide side) {
        using namespace native_simplex_candidate_detail;
        const bool second = side == NativeTu15SimplexCandidateSide::second;
        // FCOMPS with an unordered score and a denormal threshold must
        // raise only the exceptions produced by that memory instruction.
        // Converting the threshold separately would raise a spurious DE.
        native_raw_x87_detail::Scope fp{s};
        Access<State,Noop,false,Candidate> memory{s,&fp};
        memory.resident = this;
        Data data;
        data.side = side;
        data.work = frame.work();
        data.count_address = data.work + (second ? 4 : 0);
        data.direction_address = second ? frame.local + 0x70 : frame.axis();
        return native_tu15_test_simplex_candidate(memory, data);
    }
};

// A rejected candidate still leaves the comparison registers, flags
// and its exact branch PC. No shape or feature row is read on this path.
inline bool unavailable(State &s, Frame f, Bytes cache, Stage stage, Word &cursor) {
    const bool second = stage == Stage::second, late = stage == Stage::last_first;
    const Word parity = late ? f.word(f.local + 0x4c) : 0;
    if (parity) {
        s.gp[0] = parity;
        s.flags.logic(parity, 4);
        cursor = 0x30f45e;
        return true;
    }
    const Word limit = Word(std::int32_t(load<std::int8_t>(cache, second ? 11 : 10)));
    const Word count = f.word(f.work() + (second ? 4 : 0));
    const Word stop = second ? ~0u : 1u;
    if (count != limit && f.word(f.work() + 16) != stop) return false;
    s.gp[0] = second ? f.cache : count;
    s.gp[1] = second ? limit : f.cache;
    s.gp[2] = second ? count : limit;
    if (count == limit) {
        s.flags.minus(count, limit, 4);
        cursor = second ? 0x30f27f : late ? 0x30f46f : 0x30ee8f;
    } else {
        s.flags.minus(stop, stop, 4);
        cursor = second ? 0x30f289 : late ? 0x30f479 : 0x30ee99;
    }
    return true;
}

struct Position : Transform {
    void computed(const geometry::Position &p) {
        result = geometry::words(p.result);
        zt = p.translated_z;
        y = p.y_term;
    }
    __m128 zt{}, y{};
};

struct FeatureRows {
    Word first{}, second{};
    bool swept_first{}, swept_second{}, hull_first{}, sphere_second{};
    Vector hull;
    native_collection_simplex::SweptFeatures swept;
    std::array<Vector, 3> points;
};

inline void initialize(State &s, Output out, Frame f, FeatureRows &rows) {
    const Word local = f.local, work = f.work();
    const auto basis = load<std::array<std::byte, 64>>(f.field(f.matrix(), 64));
    auto &g = s.gp;
    if (f.input) {
        const auto &q = *f.input;
        // Five caller pushes, two local assignments and the CALL. The
        // single byte at work+C must be cleared before entering 30E930.
        out.field(q.top - 4, q.top + 0xe0u);
        out.field(q.top - 8, f.cache);
        out.field(q.top - 12, f.matrix());
        out.field(q.top - 16, q.second);
        out.field(q.top - 20, q.first);
        out.field(q.top + 0x10, q.second);
        out.field(work + 0xc, std::uint8_t{});
        out.field(q.top - 24, 0x2f8994u);
        g[5] = q.saved_bp;
        g[6] = q.saved_si;
        g[7] = q.saved_di;
        g[3] = q.first;
    }
    out.field(f.bp(), g[5]);
    out.words(local, g[7], g[6], g[3]);
    out.words(work, rows.first, rows.second);
    // Both void RET 12 packets remain visible as stack residues. Shape
    // selection and transforms consume the admitted rows directly.
    out.words(local - 16, 0x30e970u, f.cache, rows.first, work + 0x20);
    out.field(local + 0x1c, 0u);
    out.field(local + 0x14, 0x2edbe6ffu);
    if (rows.swept_first) rows.swept.publish(out, work + 0x20, rows.first);
    else if (rows.hull_first) {
        // 3079C0 saves ECX, EBX, EBP, ESI and EDI, writes the shape
        // again and uses the output argument slot as the loop counter.
        out.words(local - 36, work + 4, work, f.bp(), f.cache, f.shape());
        out.field(local - 20, f.shape());
        out.field(local - 4, 1u);
        out.words(work + 0x20, rows.hull[0], rows.hull[1], rows.hull[2], rows.hull[3]);
        out.field(local - 4, 0u);
    }
    else out.field(work + 0x20, native_tu15_zero_shape_support_point());
    out.words(local - 16, 0x30e988u, f.cache + 2 * rows.first, rows.second, work + 0xe0);
    if (rows.swept_second) {
        rows.swept.publish(out, work + 0xe0, rows.second);
    } else {
        if (rows.sphere_second) {
            // 2E8D40 aligns ESP down after saving EBP. The four bytes
            // between these saves and the preceding hull remain untouched.
            out.field(local - 20, f.bp());
            out.words(local - 48, work + 4, work);
        }
        for (Word n = 0; n < rows.second; ++n)
            out.field(work + 0xe0 + 16 * n, rows.points[n]);
    }
    Position view{{basis, {}}};
    for (Word n = 0; n < rows.second; ++n) {
        view.source = rows.swept_second ? rows.swept.points[n] : rows.points[n];
        geometry::transformed_position(view);
        out.vector(work + 0xa0 + 16 * n, view.result);
    }
    out.field(local + 0x20, 0u);
    s.xmm[0] = view.zt;
    s.xmm[1] = geometry::lanes(view.result);
    s.xmm[2] = geometry::lanes(view.basis_column(3));
    s.xmm[3] = view.y;
    g[0] = f.matrix();
    g[1] = s.flags.plus(work + 0xe0 + (rows.second - 1) * 16, 16, 4);
    g[2] = 0xffffffc0;
    g[3] = s.flags.increment(1, 4, true);
    g[4] = local; g[5] = f.bp(); g[6] = work; g[7] = work + 4;
}

inline void project(State &s, Output out, Frame f, Word destination, Bytes vertices, Word initial, Vector mask,
                    const native_frame_swept_support::Shape *sweep) {
    // 30F274 inverts the relative matrix, then passes its negated axis
    // directly to the second shape's support search.
    Transform view{f.field(f.matrix(), 64), load<Vector>(f.field(f.axis(), 16))};
    geometry::transposed_direction(view);
    const auto direction = _mm_xor_ps(geometry::lanes(view.result), geometry::lanes(mask));
    const auto local = f.local, polygon = f.polygon();
    out.words(local - 32, f.work() + 4, f.work(), f.axis(), polygon,
              f.bp(), 0x30f315u, local + 0x70, destination);
    out.vector(local + 0x70, geometry::words(direction));
    s.xmm[5] = geometry::lanes(mask);
    s.xmm[6] = view.inverse.y_term;
    s.xmm[7] = view.inverse.z_high;
    if (sweep) {
        s.xmm[4] = view.inverse.z_low;
        const auto found = sweep->support(s, out, {local, local + 0x70, destination, direction}, local + 0x70);
        s.gp[0] = found.value;
        s.gp[1] = local - 20;
        s.gp[2] = found.extra;
        s.flags.logic((found.value >> 8) & 0x41u, 1);
        return;
    }
    const auto selected = support(s, out, local - 20, vertices, direction, initial);
    out.field(destination, selected.point);
    s.gp[0] = destination;
    s.gp[1] = polygon;
    s.gp[2] = Word(vertices.size() / 16);
    native_mopp_aabb_abi_detail::shifted_immediate<4>(s, s.flags.plus(selected.index, 2, 4));
}
#endif

class Scope {
    Owner owner_;
    const Services &live_;
    const Features &features_;
    Activity &activity_;
    Caller caller_;
    PairOwner pair_;
    const Provider *previous_ = Provider::current;
    Provider provider_{this, [](const void *self, State &s, Stage stage) {
        return static_cast<const Scope *>(self)->submit(s, stage);
    }, [](const void *self, State &s, Word *cursor, PairInput input) {
        return static_cast<const Scope *>(self)->start(s, cursor, input);
    }};

    bool start(State &s, Word *cursor, const PairInput &in) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_PAIR_SIMPLEX") ||
                                      std::getenv("HALO2_VERIFY_COLLISION_PAIR_2F88D0");
        if (reference || caller_ != Caller::pair || !pair_.resume) return false;
        auto *stats = pair_stats();
        if (!pair_.world || !pair_.validates || cursor != &owner_.cursor || s.active_mmx ||
            !s.services.reciprocal_sqrt || !pair_.validates(pair_.world, owner_, live_)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (submit(s, Stage::features, &in) != Result::completed) {
            if (stats) ++stats->inputs;
            return false;
        }
        // All leases have ended. A fault after this point is a real
        // solver fault. The same initialized prefix must never be replayed.
        if (stats) stats->stores += 8;
        try {
            pair_.resume(s);
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        if (stats) ++stats->calls;
        return true;
#else
        return false;
#endif
    }

    Result submit(State &s, Stage stage, const PairInput *input = nullptr) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = totals(caller_);
        const auto refuse = [&](std::uint64_t Totals::*reason) {
            if (stats) ++(stats->*reason);
            return Result::fallback;
        };
        const auto *pc = s.live_instruction_cursor();
        if (&s.memory != &owner_.bank || &s.services != &live_ || !live_.required_owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live_) ||
            !pc || pc->position != &owner_.cursor || !State::has_literal_service_sites(*pc) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            !owner_.receipts || !owner_.unwatched || s.observe || s.fp.count || s.fp.top ||
            (s.other_flags & 0x400) || !native_raw_x87_detail::supported(s) ||
            s.image != SourcePhysicsContactImage::TitleUpdate15)
            return refuse(&Totals::policy);
        Frame frame{};
        if (!frame.bind(owner_, s, stage, caller_, input)) return refuse(&Totals::layout);
        if (stage == Stage::candidate_first || stage == Stage::candidate_second || stage == Stage::candidate_last) {
            if (native_simplex_candidate_detail::reference_candidate_read_scope()) return refuse(&Totals::policy);
            using Side = NativeTu15SimplexCandidateSide;
            const bool second = stage == Stage::candidate_second, late = stage == Stage::candidate_last;
            const Word rows = frame.word(frame.work() + (second ? 4 : 0));
            if (!rows || rows > 3) return refuse(&Totals::layout);
            const Word scores = frame.local + (second ? 0x34 : late ? 0x40 : 0x28);
            const std::array ranges{Range{scores, 12}, Range{frame.work(), 4}};
            const auto active = std::span(ranges).first(second ? 1 : 2);
            for (auto range : active)
                if (!owner_.unwatched(owner_.receipts, range.address, range.bytes)) return refuse(&Totals::policy);
            Window window(owner_.bank, active, owner_.serial, std::array{owner_.receipts});
            if (!window) return refuse(&Totals::writes);
            Candidate candidate{frame, {window}};
            const bool accepted = candidate.test(s, second ? Side::second : late ? Side::first_late : Side::first_early);
            if (stats) {
                ++stats->candidates;
                stats->scores += window.writes() - unsigned(accepted && !second);
                stats->stores += window.writes();
            }
            return accepted ? Result::completed : Result::blocked;
        }
        if (stage == Stage::transform_second) {
            // 30F40B transforms the point accepted by the preceding
            // candidate test. Reprove that row after the candidate call.
            const Word rows = frame.word(frame.work() + 4);
            if (!rows || rows > 3 || s.gp[1] != rows || s.gp[2] != frame.work() + 0xe0 + rows * 16)
                return refuse(&Totals::layout);
            const Word destination = frame.work() + 0xa0 + rows * 16;
            const std::array ranges{Range{destination, 16}, Range{frame.work() + 4, 4}};
            for (auto range : ranges)
                if (!owner_.unwatched(owner_.receipts, range.address, range.bytes)) return refuse(&Totals::policy);
            Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
            if (!window) return refuse(&Totals::writes);
            Position view{{frame.field(frame.matrix(), 64), load<Vector>(frame.field(s.gp[2], 16))}};
            geometry::transformed_position(view);
            s.xmm[0] = geometry::lanes(view.result);
            s.xmm[1] = _mm_shuffle_ps(geometry::lanes(view.source), geometry::lanes(view.source), 0);
            s.xmm[2] = view.y;
            s.xmm[3] = view.zt;
            s.gp[0] = frame.matrix();
            s.gp[1] = s.flags.shift(s.flags.plus(rows, 10, 4), 4, 4);
            Output out{window};
            out.vector(destination, view.result);
            out.field(frame.work() + 4, s.flags.increment(rows, 4, false));
            owner_.cursor = 0x30f453;
            if (stats) { ++stats->transformed; stats->stores += window.writes(); }
            return Result::completed;
        }
        const Inputs in{owner_.bank, frame.bytes};
        const auto cache = caller_ == Caller::pair ? frame.field(frame.cache, 12) : in.view(frame.cache, 12);
        if (cache.empty()) return refuse(&Totals::data);
        if (stage != Stage::features && unavailable(s, frame, cache, stage, owner_.cursor)) {
            if (stats) ++stats->blocked;
            return Result::blocked;
        }
        if (stage == Stage::first || stage == Stage::last_first) {
            const auto extent = frame.swept_frame(owner_);
            if (extent.empty()) return refuse(&Totals::layout);
            const Inputs deep{owner_.bank, extent};
            const Word work = frame.work(), shape = frame.word(frame.bp() + 8), rows = frame.word(work);
            native_frame_swept_support::Shape sweep;
            const auto table = deep.view(shape, 4);
            if (!rows || rows > 3 || table.empty()) return refuse(&Totals::data);
            const Word extra = load<Word>(table);
            const bool hull = caller_ == Caller::pair && native_frame_swept_support::slot(deep, extra, 0x30, 0x3077f0);
            if (hull ? (native_frame_swept_support::reference() || !sweep.prepare_hull(deep, shape)) :
                       !sweep.prepare(deep, shape, false)) return refuse(&Totals::data);
            const Word destination = work + 0x20 + 16 * rows;
            const auto axis = geometry::lanes(load<Vector>(frame.field(frame.axis(), 16)));
            const Word depth = hull ? 48 : 80;
            const std::array ranges{Range{frame.local - depth, depth}, Range{destination, 16}};
            for (auto range : ranges)
                if (!owner_.unwatched(owner_.receipts, range.address, range.bytes)) return refuse(&Totals::policy);
            Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
            if (!window) return refuse(&Totals::writes);
            native_raw_x87_detail::Scope fp{s};
            Output out{window};
            const Word next = stage == Stage::first ? 0x30eeb1 : 0x30f491;
            const native_frame_swept_support::Request request{frame.local, frame.axis(), destination, axis};
            if (hull) {
                out.words(frame.local - 16, frame.bp(), next, frame.axis(), destination);
                const auto found = sweep.search<false>(s, out, request);
                s.gp[0] = s.flags.logic(found.value, 4);
                s.gp[1] = found.point[2];
                s.gp[2] = found.extra;
                owner_.cursor = 0x307983;
            } else {
                out.words(frame.local - 32, work + 4, work, frame.axis(), shape, frame.bp(), next,
                          frame.axis(), destination);
                const auto found = sweep.support(s, out, request, extra);
                s.gp[0] = found.value;
                s.gp[1] = frame.local - 20;
                s.gp[2] = found.extra;
                s.flags.logic((found.value >> 8) & 0x41u, 1);
                owner_.cursor = 0x2e5e1d;
            }
            if (stats) {
                ++(stage == Stage::first ? stats->first : stats->last_first);
                if (hull) ++(stage == Stage::first ? stats->hull_first : stats->hull_last_first);
                stats->vertices += sweep.groups.size() / 12;
                stats->stores += window.writes();
            }
            return Result::completed;
        }
        const auto method = [&](Word table, Word slot, Word target) {
            if (table > ~0u - slot) return false;
            const auto entry = in.view(table + slot, 4);
            return !entry.empty() && load<Word>(entry) == target;
        };
        const auto second = in.view(frame.polygon(), 4);
        if (second.empty()) return refuse(&Totals::data);
        const Word table = load<Word>(second), work = frame.work();
        const bool swept_b = caller_ == Caller::pair && (stage == Stage::features ?
            method(table, 0x34, 0x2e5e20) : method(table, 0x30, 0x2e5db0));
        const bool sphere_b = caller_ == Caller::pair && stage == Stage::features && method(table, 0x34, 0x2e8d40);
        Word count{};
        if (!swept_b && !sphere_b) {
            const auto polygon = in.view(frame.polygon(), 24);
            if (polygon.empty()) return refuse(&Totals::data);
            count = load<Word>(polygon, 0x14);
            if (!count || std::uint64_t(frame.polygon()) + 32 + std::uint64_t(count) * 16 > (std::uint64_t{1} << 32))
                return refuse(&Totals::data);
        }
        if (stage == Stage::features) {
            FeatureRows rows;
            auto features = in;
            const Word private_bytes = sphere_b ? 32u : 0u;
            if (sphere_b) {
                // Recheck the complete backing for both virtual calls. A
                // vertex coordinate can alias a private save below local-32.
                if (frame.local < 48 || frame.local - 48 < owner_.low)
                    return refuse(&Totals::layout);
                const auto extent = owner_.bank.try_read_view(frame.local - 48, frame.bytes.size() + 16);
                if (!extent || !native_frame_pair_cache::disjoint(*extent, std::as_bytes(std::span(&owner_.cursor, 1))))
                    return refuse(&Totals::layout);
                features.stack = *extent;
                if (features.view(frame.polygon(), 4).empty() || features.view(table + 0x34, 4).empty())
                    return refuse(&Totals::data);
            }
            rows.first = load<std::uint8_t>(cache, 8);
            rows.second = load<std::uint8_t>(cache, 9);
            const Word shape = frame.shape();
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            const native_frame_pair_cache::ShapeWord first{features, shape};
#else
            const auto first = features.view(shape, 4);
#endif
            if (!rows.first || !rows.second || rows.first + rows.second > 4 ||
                (caller_ == Caller::pair && (rows.first != 1 || rows.second != 1)) ||
                first.empty()) return refuse(&Totals::data);
            const Word first_table = load<Word>(first);
            if (sphere_b && (first_table > ~0u - 0x34u || features.view(first_table + 0x34, 4).empty()))
                return refuse(&Totals::data);
            rows.hull_first = sphere_b && method(first_table, 0x34, 0x3079c0);
            rows.sphere_second = sphere_b;
            rows.swept_first = caller_ == Caller::collection || (sphere_b && !rows.hull_first);
            rows.swept_second = swept_b;
            if (rows.hull_first) {
                if (native_frame_swept_support::reference() ||
                    !native_collection_simplex::hull_point(features, shape, load<std::uint16_t>(cache), rows.hull))
                    return refuse(&Totals::data);
            } else if (!method(first_table, 0x34, rows.swept_first ? 0x2e5e20 : 0x2e8d40))
                return refuse(&Totals::data);
            if (rows.swept_first && !rows.swept.prepare(features, shape, cache, rows.first))
                return refuse(&Totals::data);
            if (swept_b) {
                if (!rows.swept.prepare(in, frame.polygon(), cache.subspan(2 * rows.first), rows.second))
                    return refuse(&Totals::data);
            } else if (sphere_b) {
                rows.points[0] = native_tu15_zero_shape_support_point();
            } else {
                if (!method(table, 0x34, 0x1f6690)) return refuse(&Totals::data);
                for (Word i = 0; i < rows.second; ++i) {
                    const auto id = load<std::uint16_t>(cache, 2 * (rows.first + i));
                    if (id >= count) return refuse(&Totals::data);
                    const auto point = in.view(frame.polygon() + 32 + id * 16, 16);
                    if (point.empty()) return refuse(&Totals::data);
                    rows.points[i] = load<Vector>(point);
                }
            }
            if (!features_.permits_pair(owner_.bank, frame.local - 16, &owner_.cursor, activity_, private_bytes))
                return refuse(&Totals::policy);
            // Claim the caller's extra writes together with the feature
            // outputs. No caller byte changes if any input or policy fails.
            const std::array all_ranges{Range{frame.local - 16 - private_bytes, (input ? 0xb0u : 0x98u) + private_bytes},
                                        Range{work, 0xe0 + 16 * rows.second},
                                        Range{input ? input->top + 0x10 : 0, 4}};
            const auto ranges = std::span(all_ranges).first(input ? 3 : 2);
            for (auto range : ranges)
                if (!owner_.unwatched(owner_.receipts, range.address, range.bytes)) return refuse(&Totals::policy);
            Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
            if (!window) return refuse(&Totals::writes);
            native_raw_x87_detail::Scope fp{s};
            initialize(s, {window}, frame, rows);
            activity_.attempts += 2;
            activity_.completed += 2;
            ++activity_.first_shape_calls;
            ++activity_.second_shape_calls;
            if (rows.swept_first || swept_b) ++activity_.swept_calls;
            if (rows.hull_first) ++activity_.soa_calls;
            if (caller_ == Caller::pair) ++activity_.sphere_calls;
            if (!swept_b && !sphere_b) ++activity_.polygon_calls;
            owner_.cursor = 0x30e9fb;
            if (stats) {
                ++stats->initialized;
                if (rows.hull_first) ++stats->hull_initialized;
                stats->stores += window.writes();
            }
            return Result::completed;
        }

        const Word rows = frame.word(work + 4);
        if (rows < 1 || rows > 3 || (!swept_b && !method(table, 0x30, 0x1f6610)))
            return refuse(&Totals::data);
        const Word destination = work + 0xe0 + rows * 16;
        Word initial{};
        Vector mask;
        Bytes points;
        native_frame_swept_support::Shape sweep;
        const Word depth = swept_b ? 80 : 32;
        if (swept_b) {
            const auto extent = frame.swept_frame(owner_);
            if (extent.empty()) return refuse(&Totals::layout);
            const Inputs deep{owner_.bank, extent};
            const auto signs = deep.view(0x461960, 16);
            if (signs.empty() || !sweep.prepare(deep, frame.polygon(), false)) return refuse(&Totals::data);
            mask = load<Vector>(signs);
            count = Word(sweep.groups.size() / 12);
        } else {
            const auto vertices = in.view(frame.polygon() + 32, count * 16);
            const auto best = in.view(0x44aac8, 4), signs = in.view(0x461960, 16);
            if (vertices.empty() || best.empty() || signs.empty()) return refuse(&Totals::data);
            initial = load<Word>(best);
            mask = load<Vector>(signs);
            // The input proof ends at the first source write. Rebind the
            // non-aliasing span to the concrete bank for the point search.
            points = owner_.bank.view(frame.polygon() + 32, vertices.size());
        }
        const std::array ranges{Range{frame.local - depth, depth}, Range{frame.local + 0x70, 16},
                                Range{destination, 16}};
        for (auto range : ranges)
            if (!owner_.unwatched(owner_.receipts, range.address, range.bytes)) return refuse(&Totals::policy);
        Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
        if (!window) return refuse(&Totals::writes);
        native_raw_x87_detail::Scope fp{s};
        project(s, {window}, frame, destination, points, initial, mask, swept_b ? &sweep : nullptr);
        owner_.cursor = swept_b ? 0x2e5e1d : 0x1f6688;
        if (stats) { ++stats->supports; stats->vertices += count; stats->stores += window.writes(); }
        return Result::completed;
#else
        return Result::fallback;
#endif
    }

public:
    Scope(Owner owner, const Services &live, const Features &features, Activity &activity,
          Caller caller = Caller::pair, PairOwner pair = {})
        : owner_(owner), live_(live), features_(features), activity_(activity), caller_(caller), pair_(pair) {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_FRAME_SIMPLEX", "HALO2_REFERENCE_SIMPLEX_OWNER",
                    "HALO2_REFERENCE_POLYGON_SUPPORT", "HALO2_REFERENCE_SCOPED_ACCESS",
                    "HALO2_REFERENCE_EMPTY_FP_TRANSFER"})
                if (std::getenv(name)) return true;
            return false;
        }();
        static const bool collection_reference = std::getenv("HALO2_REFERENCE_COLLECTION_SIMPLEX") != nullptr;
        if (!reference && !(caller == Caller::collection && collection_reference)) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_simplex
