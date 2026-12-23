#pragma once
#include "physics/runtime/native_tu15_frame_camera_inputs.hpp"
#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/native_tu15_affine_inverse_value.hpp"

namespace halo2::native_frame_camera_inputs {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using native_frame_gather::Product;
using native_frame_gather::Range;
using native_frame_gather::Window;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
struct Counts {
    unsigned long long calls{}, basis{}, inverse{}, cleared{}, policy{}, inputs{}, writes{}, stores{};
    ~Counts() {
        if (calls)
            std::fprintf(stderr,
                         "Native first person camera inputs: calls=%llu basis=%llu inverse=%llu "
                         "cleared=%llu policy=%llu inputs=%llu writes=%llu stores=%llu\n",
                         calls, basis, inverse, cleared, policy, inputs, writes, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled)
        return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool value = [] {
        for (const auto *key :
             {"HALO2_REFERENCE_FRAME_CAMERA_INPUTS", "HALO2_REFERENCE_FRAME_CAMERA_PRODUCT",
              "HALO2_REFERENCE_BASIS_MATRIX", "HALO2_VERIFY_BASIS_MATRIX", "HALO2_REFERENCE_AFFINE_INVERSE",
              "HALO2_REFERENCE_MATRIX_INPUTS", "HALO2_REFERENCE_FRAME_GATHER", "HALO2_REFERENCE_WRITE_DISPATCH",
              "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
              "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_SCALAR_STACK_POPS",
              "HALO2_REFERENCE_FIRST_PERSON_MODEL_PREPARATION", "HALO2_VERIFY_FIRST_PERSON_MODEL_PREPARATION",
              "HALO2_REFERENCE_FIRST_PERSON_UNIT", "HALO2_VERIFY_FIRST_PERSON_UNIT",
              "HALO2_REFERENCE_FRAME_FIRST_PERSON_MODELS", "HALO2_CENSUS_NATIVE_BRIDGES",
              "HALO2_LIVE_DISPATCH_STATS"})
            if (const auto *p = std::getenv(key); p && *p)
                return true;
        return native_motion_transfer::reference();
    }();
    return value;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// 144090 saves EDI, reads a 52-byte view, and can read back output
// columns before writing the final translation. Invert in that same order.
template <class Values> struct Adjustment : Values {
    State &state;
    Product &out;
    bool cleared{};
    bool zero_scale(const native_affine_inverse_detail::Progress &p) {
        cleared = Values::zero_scale(p);
        return cleared;
    }
    void begin(const native_affine_inverse_detail::Progress &) { out.word(state.gp[4] - 8, state.gp[7]); }
    bool unit_scale(const native_affine_inverse_detail::Progress &p) {
        const auto cmp = native_affine_inverse_detail::compare(p.retained_scale, p.one);
        state.flags.logic(cmp.flags & 0x44u, 1);
        return cmp.same();
    }
};

inline bool inverse(const Owner &owner, State &s, Request request, Bytes input, Bytes output, Word one,
                    Product &out) {
    namespace affine = native_affine_inverse_detail;
    auto read = [&](Word at) {
        if (at == 0x46a0d0u)
            return one;
        if (at - request.output < 52)
            return load<Word>(output, at - request.output);
        return load<Word>(input, at - request.source);
    };
    auto write = [&](Word, Word at, Word bits) { out.word(at, bits); };
    using Access = affine::Values<decltype(read), decltype(write)>;
    Adjustment<Access> fields{{read, write, request.source, request.output}, s, out};
    affine::Progress p{};
    p.source = request.source;
    p.destination = request.output;
    affine::invert(fields, p);
    // The zero-scale branch executes XOR EAX,EAX and REP STOSD.
    // DF requests are handled by the checked caller.
    if (fields.cleared) {
        s.gp[0] = s.flags.logic(0u, 4);
        s.gp[1] = 0;
        s.xmm[0] = affine::N::scalar(p.initial_scale);
        s.xmm[3] = _mm_setzero_ps();
        owner.cursor = 0x1441bau;
        return true;
    }
    s.gp[0] = p.fz;
    s.gp[1] = p.lz;
    s.gp[2] = p.fy;
    s.xmm[0] = affine::N::scalar(p.up_product);
    s.xmm[1] = affine::N::scalar(p.py);
    s.xmm[2] = affine::N::scalar(p.uy);
    s.xmm[3] = affine::N::scalar(p.pz);
    s.xmm[4] = affine::N::scalar(p.tz);
    s.xmm[5] = affine::N::scalar(p.final_y_term);
    owner.cursor = 0x1441afu;
    return false;
}

inline bool deliver(const Owner &owner, State &s, Request request, Counts *stats) {
    auto &g = s.gp;
    const Word sp = g[4];
    const bool basis = request.op == Operation::basis;
    const auto refuse = [&](auto counter) {
        if (stats)
            ++(stats->*counter);
        return false;
    };
    // EBP anchors both locals. Neither a preflight nor a pointer is
    // carried through the test of [EBX] or across a declined child.
    if ((sp & 3u) || sp < 16 || sp - 16 < owner.low || std::uint64_t(sp) + 0x90 > owner.high ||
        g[5] != sp + 0x90 || request.output != sp + (basis ? 0x40u : 12u))
        return refuse(&Counts::inputs);
    if (basis) {
        if (request.source != 0x4c65c0u || g[6] != request.source || g[1] != request.source + 12 ||
            g[0] != request.source + 24 || g[2] != request.output)
            return refuse(&Counts::inputs);
    } else if (g[0] != request.output || g[1] != request.source ||
               std::uint64_t(g[3]) + 0x2098u != request.source)
        return refuse(&Counts::inputs);
    const auto memory = owner.bank.try_write_extent(sp - 16, 0xa0);
    if (!memory)
        return refuse(&Counts::inputs);
    native_frame_object_updates::Fields fields{owner.bank, std::as_bytes(std::span(&owner.cursor, 1)), *memory};
    const auto vector = fields.get(request.source, basis ? 36 : 52);
    const auto one = fields.get(0x46a0d0, 4);
    if (vector.empty() || one.empty() || native_frame_gather::overlaps(fields.cursor, fields.stack))
        return refuse(&Counts::inputs);
    const Word saves = basis ? 16 : 8;
    const std::array stores{Range{sp - saves, saves}, Range{request.output, 52}};
    for (const auto &r : stores)
        if (!owner.unwatched(owner.receipts, r.address, r.bytes))
            return refuse(&Counts::writes);
    Window window(owner.bank, stores, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window)
        return refuse(&Counts::writes);
    Product out{window};
    out.word(sp - 4, basis ? 0x168f2cu : 0x168f42u);
    if (basis) {
        native_frame_object_updates::SavedBasis axes{
            {out, s, vector, load<Word>(one)}, sp - 4, g[3], g[5], g[7]};
        native_basis_matrix::basis_matrix::compose(axes, axes, 12, 24, 0, request.output);
        g[0] = request.output + 40;
        g[1] = load<Word>(vector, 8);
        g[2] = load<Word>(vector, 4);
        owner.cursor = 0x144ca1u;
        if (stats)
            ++stats->basis;
    } else {
        const auto result = fields.stack.subspan(16 + 12, 52);
        const bool cleared = inverse(owner, s, request, vector, result, load<Word>(one), out);
        if (stats) {
            ++stats->inverse;
            stats->cleared += cleared;
        }
    }
    s.fp.status = s.fp.word();
    if (stats)
        stats->stores += window.writes();
    return true;
}
#endif

template <class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider current_{this, [](const void *self, State &s, Word *cursor, Request request) {
                                return static_cast<const Scope *>(self)->invoke(s, cursor, request);
                            }};
    bool invoke(State &s, Word *cursor, Request request) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats)
            ++stats->calls;
        if (!native_motion_transfer::admit(world_, owner_, services_, s, cursor) || s.fp.top > 7 ||
            (s.other_flags & 0xcd5u)) {
            if (stats)
                ++stats->policy;
            return false;
        }
        return deliver(owner_, s, request, stats);
#else
        return false;
#endif
    }

  public:
    Scope(Owner owner, const Services &services, const World &world)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = previous_ || reference() ? nullptr : &current_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_camera_inputs
