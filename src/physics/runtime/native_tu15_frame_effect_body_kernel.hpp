#pragma once

#include "physics/runtime/native_tu15_frame_effect_body.hpp"
#include "physics/runtime/native_tu15_frame_effect_transfer_kernel.hpp"
#include "gameplay/objects/native_tu15_object_body_source_owner.hpp"
#include "gameplay/objects/native_tu15_object_scalar_transfer_kernel.hpp"

namespace halo2::native_frame_effect_transfer {
struct BodyCounts {
    unsigned long long calls{}, direct{}, declined{}, roots{}, lights{}, masks{}, hits{}, stores{};
    ~BodyCounts() {
        if (calls) std::fprintf(stderr,
            "Native effect body transfer: calls=%llu direct=%llu declined=%llu roots=%llu lights=%llu "
            "masks=%llu hits=%llu stores=%llu\n",
            calls, direct, declined, roots, lights, masks, hits, stores);
    }
};
inline BodyCounts *body_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local BodyCounts counts;
    return &counts;
}

// BCDF0 is read-only after its saves. Use its original lazy lookup with a
// private register result. Every field actually needed must be ordinary
// and disjoint from the stack writes and cursor, including physical aliases.
struct BodyView {
    native_object_scalar_transfer::Inputs fields;
    BodyQuery &q;
    Word selected{};
    Word begin() const { return q.handle; }
    bool present(Word datum) const { return datum != 0xffffffffu; }
    Word objects() { return q.edx = fields.read(0x4ecbd0u); }
    Word limit(Word pool) { return fields.read(pool + 0x38u); }
    bool in_bounds(Word datum, Word count) {
        q.ecx = datum & 65535u;
        return std::int32_t(q.ecx) < std::bit_cast<std::int32_t>(count);
    }
    Word record(Word pool) {
        const Word stride = fields.read(pool + 0x24u);
        return stride * q.ecx + fields.read(pool + 0x44u);
    }
    std::uint16_t salt(Word row) {
        q.ecx = fields.read<2>(row);
        return std::uint16_t(q.ecx);
    }
    bool live(std::uint16_t value) const { return value != 0; }
    bool matches(Word datum, std::uint16_t value) {
        q.ecx = Word(std::int32_t(std::bit_cast<std::int16_t>(value)));
        return (datum >> 16u) == value;
    }
    void admit(Word row) { selected = row; }
    Word finish() {
        if (!selected) return 0;
        q.ecx = (q.ecx & ~255u) | fields.read<1>(selected + 3u);
        q.edx = 1u << (q.ecx & 31u);
        q.tested = q.edx & q.mask;
        return q.tested ? fields.read(selected + 8u) : 0;
    }
};

class BodyScope : private Stack {
    using Provider = BodyQuery::Provider;
public:
    BodyScope(Owner owner, const Services &services, const void *world, Validate validate, Word stack)
        : Stack(owner, services, world, validate, stack) {
        static const bool disabled = reference("HALO2_REFERENCE_FRAME_EFFECT_TRANSFER") ||
            reference("HALO2_REFERENCE_FRAME_EFFECT_BODY_TRANSFER") ||
            reference("HALO2_REFERENCE_EFFECT_FOLLOW") || reference("HALO2_VERIFY_EFFECT_FOLLOW") ||
            native_object_body_owner_detail::reference();
        Provider::current = previous_ || disabled ? nullptr : &provider_;
    }
    ~BodyScope() { Provider::current = previous_; }
    BodyScope(const BodyScope &) = delete;
    BodyScope &operator=(const BodyScope &) = delete;
private:
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,
        [](const void *context, Memory &m, Word flags, const Observer &o, const Services &s, BodyQuery &q) {
            return static_cast<const BodyScope *>(context)->transfer(m, flags, o, s, q);
        }};
    bool transfer(Memory &m, Word flags, const Observer &o, const Services &s, BodyQuery &q) const {
        auto *stats = body_metrics();
        if (stats) ++stats->calls;
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        // 179CD0: five words, argument and return. 17C370: five saves.
        const Word top = q.gp[4];
        if (std::endian::native != std::endian::little || !permitted(m, flags, o, s) ||
            stack_ < 64u || top != stack_ - 48u) return decline();
        const auto *scratch = frame(top - 16u, 68u, q.gp);
        if (!scratch || word(scratch + 36) != 0x179d1du || word(scratch + 64) != 0x60300000u)
            return decline();
        BodyView view{{owner_.bank, {scratch, 16u}, std::as_bytes(std::span(&q.gp, 1)),
                       std::as_bytes(std::span(&owner_.cursor, 1))}, q};
        const Word body = native_object_body_detail::lookup(view);
        if (!view.fields.valid) return decline();

        const Word site = q.light ? 0x17c55cu : 0x17c3b7u;
        const std::array<Lease::CallWord, 4> pushes{{
            {q.light ? 0x17c558u : 0x17c3b6u, q.mask}, {site, site + 5u},
            {0xbcdf0u, q.gp[6]}, {0xbcdf1u, q.gp[7]}}};
        if (!Lease::try_push_call_four(owner_.bank, top, owner_.cursor, pushes, owner_.serial)) return decline();
        ++native_object_body_owner_detail::activity();
        q.body = body;
        owner_.cursor = 0xbce48u;
        if (stats) {
            ++stats->direct;
            stats->lights += q.light;
            stats->roots += !q.light;
            stats->masks += view.selected != 0;
            stats->hits += body != 0;
            stats->stores += 4;
        }
        return true;
    }
};
} // namespace halo2::native_frame_effect_transfer
