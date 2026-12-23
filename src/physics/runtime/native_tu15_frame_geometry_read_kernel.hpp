#pragma once
#include "physics/runtime/native_tu15_frame_geometry_read.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <utility>

namespace halo2::native_frame_geometry {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
struct Counts {
    unsigned long long calls{}, stores{}, fields{}, policy{}, layout{}, allocation{}, faults{};
    unsigned long long requests{}, resident{}, acquired{};
    ~Counts() {
        if (calls || policy || layout || allocation || faults || requests)
            std::fprintf(stderr, "Native geometry reads: calls=%llu stores=%llu fields=%llu policy=%llu "
                         "layout=%llu allocation=%llu faults=%llu requests=%llu resident=%llu acquired=%llu\n",
                         calls, stores, fields, policy, layout, allocation, faults, requests, resident, acquired);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// All fields of a cache row belong to a single live owner. The descriptor,
// tracking row and pool may have changed in 13FE50 or 16E770. Rebind them
// here. A source read that overlaps any pending store, including through a
// different mapping, stays ordered in the ordinary World service.
inline bool allocated(const Owner &owner, Bytes stack, const Request &q) {
    const native_frame_inputs::Inputs inputs{owner.bank, stack};
    const auto pc = std::as_bytes(std::span(&owner.cursor, 1));
    const auto row = [&](Word address, unsigned offset, unsigned length) -> Bytes {
        if (std::uint64_t(address) + offset + length > 0x100000000ull) return {};
        const auto view = inputs.view(address + offset, length);
        if (view.size() != length) return {};
        const std::less<const std::byte *> before;
        if (before(pc.data(), view.data() + view.size()) &&
            before(view.data(), pc.data() + pc.size())) return {};
        return view;
    };
    // TU1.5 loads three independent words. The live resource globals
    // can occupy separate backing rows, with unrelated words in the gaps.
    const auto pool_owner = row(0x4f2d5cu, 0, 4);
    const auto memory_base = row(0x4f2d64u, 0, 4);
    const auto cache_owner = row(0x4f2d6cu, 0, 4);
    if (pool_owner.empty() || memory_base.empty() || cache_owner.empty()) return false;
    const auto pool = row(load<Word>(pool_owner), 0x38, 16);
    const auto cache = row(load<Word>(cache_owner), 0x34, 52);
    const auto descriptor = row(q.descriptor, 0, 36);
    const auto tracking = row(q.tracking, 8, 4);
    if (pool.empty() || cache.empty() || descriptor.empty() || tracking.empty()) return false;
    const Word rows = load<Word>(pool, 12), token = load<Word>(descriptor, 32);
    if (q.tracking < rows || (q.tracking - rows) % 12u ||
        (q.tracking - rows) / 12u >= load<Word>(pool) ||
        load<Word>(tracking) != q.descriptor || token == 0xffffffffu ||
        q.encoded_offset != load<Word>(descriptor) ||
        q.bytes != ((load<Word>(descriptor, 4) + 511u) & ~511u)) return false;
    const Word index = token & 0xffffu;
    const auto pages = row(load<Word>(cache, 48), 0x38, 16);
    if (pages.empty() || index >= load<Word>(pages)) return false;
    const auto page = row(load<Word>(pages, 12), 24 * index + 8, 4);
    return !page.empty() &&
        q.destination == load<Word>(memory_base) + (load<Word>(page) << (load<Word>(cache) & 31u));
}

struct InputCounts : Received {
    unsigned long long attempts{}, posted{}, entered{};
    ~InputCounts() {
        if (attempts)
            std::fprintf(stderr, "Native geometry inputs: attempts=%llu posted=%llu entered=%llu "
                         "direct=%llu fields=%llu reloads=%llu stores=%llu\n",
                         attempts, posted, entered, direct, fields, reloads, 4 * posted + 2 * direct);
    }
};
inline InputCounts *input_counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local InputCounts counts;
    return &counts;
}
inline bool input_reference() {
    static const bool reference = [] {
        for (const char *key : {"HALO2_REFERENCE_FRAME_GEOMETRY_INPUTS", "HALO2_REFERENCE_FRAME_GEOMETRY_READ",
                                "HALO2_REFERENCE_GEOMETRY_RESOURCE", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                                "HALO2_REFERENCE_LITERAL_INSTRUCTIONS"})
            if (const char *p = std::getenv(key); p && *p) return true;
        return false;
    }();
    return reference;
}

// A single synchronous request. No write lease survives publication, and
// no borrowed memory is retained. Only the matching ABI and owner can
// deliver the request to the selected Shadow prologue. That prologue uses
// both real PUSHes and consumes the request before any child.
template<class World>
class Root {
    using Abi = SourcePhysicsWorldRuntimeAbi;
    inline static thread_local Root *pending{};
    World &world_;
    const Owner owner_;
    const Services &services_;
    const Abi &abi_;
    const Acquisition args_;
    const Word sp_;
    std::uintptr_t backing_{};
    std::uint64_t serial_{};
    InputCounts *stats_;
    Delivery delivery_{this, [](void *p, State &s, Acquisition &q) {
        return static_cast<Root *>(p)->consume(s, q);
    }};
    bool consume(State &s, Acquisition &q) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if (s.gp[4] != sp_ || owner_.cursor != 0x130eb0u ||
            owner_.serial.load() != serial_ || world_.body_pose_publication_active ||
            (s.other_flags & 0x400u) || !native_motion_transfer::admit(world_, owner_, services_, s, &owner_.cursor))
            return false;
        if (!owner_.unwatched(owner_.receipts, sp_ - 8, 24)) return false;
        const auto frame = owner_.bank.try_write_extent(sp_, 16);
        if (!frame || reinterpret_cast<std::uintptr_t>(frame->data()) != backing_) return false;
        q = args_;
        q.stats = stats_;
        return true;
#else
        return false;
#endif
    }
public:
    Root(World &world, Owner owner, const Services &services, const Abi &abi, Acquisition args,
         InputCounts *stats = input_counts())
        : world_(world), owner_(owner), services_(services), abi_(abi), args_(args), sp_(abi.gp[4]), stats_(stats) {}
    Root(const Root &) = delete;
    Root &operator=(const Root &) = delete;
    ~Root() {
        if (pending == this) pending = nullptr;
        if (Delivery::current == &delivery_) Delivery::current = nullptr;
    }
    bool publish() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if (stats_) ++stats_->attempts;
        if (input_reference() || pending || Delivery::current || std::endian::native != std::endian::little ||
            world_.execution_depth || world_.nested_caller_frame || world_.body_pose_publication_active ||
            !world_.vehicle_input_resets.empty() || !World::valid_frame_transfer(&world_, owner_, services_) ||
            !owner_.receipts || !owner_.unwatched || (sp_ & 3u) || sp_ < 8 || sp_ - 8 < owner_.low ||
            std::uint64_t(sp_) + 16 > owner_.high || !owner_.unwatched(owner_.receipts, sp_ - 8u, 24))
            return false;
        const auto frame = owner_.bank.try_write_extent(sp_, 16);
        const auto saves = owner_.bank.try_write_extent(sp_ - 8, 8);
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        const auto overlaps = [](Bytes a, Bytes b) {
            const std::less<const std::byte *> before;
            return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
        };
        if (!frame || !saves || overlaps(*frame, *saves) || overlaps(*frame, pc) || overlaps(*saves, pc))
            return false;
        // A cold first store leaves the complete frame to the checked caller.
        // After a successful prefix, finish any rejected suffix exactly once
        // with ordinary observed writes and run the checked service.
        bool clean = true;
        Word at = sp_;
        for (Word value : {0x60300000u, args_.descriptor, args_.selective, args_.priority}) {
            const auto bytes = std::as_bytes(std::span(&value, 1));
            if (!clean || !owner_.bank.try_callback_free_write(at, bytes)) {
                if (at == sp_) return false;
                clean = false;
                owner_.bank.write(at, bytes);
            }
            at += 4;
        }
        if (!clean) return true;
        backing_ = reinterpret_cast<std::uintptr_t>(frame->data());
        serial_ = owner_.serial.load();
        pending = this;
        if (stats_) ++stats_->posted;
        return true;
#else
        return false;
#endif
    }
    static bool enter(World &world, const Abi &a) {
        auto *p = pending;
        if (!p || &p->world_ != &world || &p->abi_ != &a) return false;
        pending = nullptr;
        if (!Provider::current || Delivery::current || world.execution_depth != 1 ||
            world.nested_caller_frame || world.body_pose_publication_active || a.gp[4] != p->sp_ ||
            p->owner_.serial.load() != p->serial_ ||
            !World::valid_frame_transfer(&world, p->owner_, p->services_)) return false;
        Delivery::current = &p->delivery_;
        if (p->stats_) ++p->stats_->entered;
        return true;
    }
};

template<class World>
class Scope {
    World &world_;
    const Owner owner_;
    const Services &services_;
    const Provider *prior_ = Provider::current;
    Provider provider_{this, [](const void *p, State &s, const Request &read, Word link) {
        return static_cast<const Scope *>(p)->submit(s, read, link);
    }};

    // 235E0 has already published the CALL. Resident 130980 reads its
    // cache row, stamps its age and returns without entering any resource
    // service. A miss still owns allocation, completion, promotion and yield.
    bool resident(State &s, Word header) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto &g = s.gp;
        if (g[0] != 3 || g[1] != header || s.fp.top > 7 || (s.other_flags & 0xcd5u) ||
            world_.body_pose_publication_active || std::endian::native != std::endian::little ||
            !native_motion_transfer::admit(world_, owner_, services_, s, &owner_.cursor)) return false;
        const Word sp = g[4];
        if (sp < 16 || sp - 16 < owner_.low || std::uint64_t(sp) + 4 > owner_.high ||
            !owner_.unwatched(owner_.receipts, sp - 16, 4)) return false;
        // Prove both POPs readable. Disallow input and output aliases
        // with the saved EDI, including through a second physical mapping.
        const auto view = [&](Word at, unsigned size) -> Bytes {
            if (const auto *page = s.memory.direct_page(at, size))
                return {page->bytes + (at & 4095u), size};
            return owner_.bank.try_read_view(at, size).value_or(Bytes{});
        };
        const auto stack = view(sp - 16, 20);
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        const auto separate = [](Bytes pc, Bytes bytes) {
            const std::less<const std::byte *> before;
            return !before(pc.data(), bytes.data() + bytes.size()) ||
                   !before(bytes.data(), pc.data() + pc.size());
        };
        if (stack.empty() || !separate(pc, stack)) return false;
        const auto field = [&](Word base, Word offset, Word size) -> Bytes {
            if (std::uint64_t(base) + offset + size > 0x100000000ull) return {};
            const auto bytes = view(base + offset, size);
            if (bytes.empty() || !separate(pc, bytes) || !separate(stack, bytes)) return {};
            return bytes;
        };
        const auto ready = field(header, 30, 6);
        if (ready.empty() || ready.front() == std::byte{}) return false;
        const Word index = load<Word>(ready, 2) & 65535u;
        const auto cache = field(0x4f2d6cu, 0, 4);
        if (cache.empty()) return false;
        const auto generation = field(load<Word>(cache), 0x38, 0x30);
        if (generation.empty()) return false;
        const auto records = field(load<Word>(generation, 0x2c), 0x44, 4);
        if (records.empty()) return false;
        const Word rows = load<Word>(records), offset = index * 24u + 20u;
        if (field(rows, offset, 4).empty() || !owner_.unwatched(owner_.receipts, rows + offset, 4)) return false;
        const Word age = load<Word>(generation);
        using Range = SourceRuntimeNativeWriteRange;
        const std::array ranges{Range{sp - 16, 4}, Range{rows + offset, 4}};
        SourceRuntimeNativeWriteWindow writes(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
        if (!writes) return false;
        owner_.cursor = 0x130983;
        if (!writes.store(sp - 16, std::as_bytes(std::span(&g[7], 1)))) std::terminate();
        owner_.cursor = 0x1309a8;
        if (!writes.store(rows + offset, std::as_bytes(std::span(&age, 1)))) std::terminate();
        g[0] = (age & 0xffffff00u) | 1;
        g[1] = index * 3u;
        g[2] = rows;
        g[4] = s.flags.plus(sp - 12u, 12u, 4) + 4u;
        s.fp.status = s.fp.word();
        owner_.cursor = 0x1309b2;
        return true;
#else
        return false;
#endif
    }

    // Keep the caller's physical residue, including the replacement link
    // between the second and third pushes. Nothing can invoke the I/O
    // service until this borrow has ended.
    bool publish(Word top, const Request &q, Word link, Counts *stats) const {
        using Range = SourceRuntimeNativeWriteRange;
        if (top < 28 || top - 28 < owner_.low || std::uint64_t(top) + 28 > owner_.high ||
            !owner_.unwatched(owner_.receipts, top - 28, 28) ||
            !owner_.unwatched(owner_.receipts, top + 24, 4)) return false;
        const auto stack = owner_.bank.try_write_extent(top - 28, 56);
        if (!stack || stack->size() != 56) return false;
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        const std::less<const std::byte *> before;
        if (before(pc.data(), stack->data() + stack->size()) &&
            before(stack->data(), pc.data() + pc.size())) return false;
        const std::array ranges{Range{top - 28, 28}, Range{top + 24, 4}};
        SourceRuntimeNativeWriteWindow window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
        if (!window) return false;
        if (!allocated(owner_, *stack, q)) {
            if (stats) ++stats->allocation;
            return false;
        }
        const auto put = [&](Word site, Word address, Word value) {
            owner_.cursor = site;
            if (!window.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
        };
        put(0x130f59, top - 4, q.priority);
        put(0x130f5a, top - 8, 4);
        put(0x130f5c, top + 24, link);
        put(0x130f63, top - 12, q.tracking + 2);
        put(0x130f64, top - 16, 0);
        put(0x130f66, top - 20, q.destination);
        put(0x130f67, top - 24, q.bytes);
        put(0x130f68, top - 28, 0x130f6d);
        return true;
    }
    bool submit(State &s, const Request &q, Word link) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = metrics();
        auto &g = s.gp;
        const auto controls = native_motion_transfer::admit(world_, owner_, services_, s, &owner_.cursor);
        if (!controls || world_.body_pose_publication_active || owner_.cursor != 0x130f56 ||
            std::endian::native != std::endian::little || (s.other_flags & 0x400u) ||
            g[0] != q.bytes || g[1] != q.encoded_offset || g[2] != link || g[3] != q.priority ||
            g[5] != q.descriptor || g[6] != q.tracking || g[7] != q.destination) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto top = g[4];
        const auto allocation = stats ? stats->allocation : 0;
        if (!publish(top, q, link, stats)) {
            if (stats && stats->allocation == allocation) ++stats->layout;
            return false;
        }
        if (stats) {
            ++stats->calls; stats->stores += 8; stats->fields += 14;
            if (provider_.resident) ++stats->acquired;
        }
        g[2] = q.tracking + 2;
        g[4] = top - 28;
        // The ordinary call restores the incoming controls and exception
        // flags even when resource loading or job retention throws.
        const auto status = s.fp.word();
        const auto restore = [&] {
            asm volatile("fldcw %0" :: "m"(controls->x87_control_word) : "memory");
            _mm_setcsr(controls->mxcsr);
            std::uint16_t now;
            asm volatile("fnstsw %0" : "=m"(now) :: "memory");
            if ((now & 0xbfu) != (status & 63u))
                physics_contact_runtime_detail::source_load_x87_exception_flags(status);
        };
        try {
            g[0] = world_.submit_geometry_read(q.descriptor, q.tracking, q.encoded_offset, q.destination, q.bytes);
        } catch (...) {
            restore();
            if (stats) ++stats->faults;
            throw;
        }
        g[4] = top;
        restore();
        return true;
#else
        return false;
#endif
    }
public:
    Scope(World &world, Owner owner, const Services &services, Caller caller = Caller::acquisition)
        : world_(world), owner_(owner), services_(services) {
        static const bool reference = [] {
            for (const char *key : {"HALO2_REFERENCE_FRAME_GEOMETRY_READ", "HALO2_REFERENCE_GEOMETRY_RESOURCE",
                                    "HALO2_REFERENCE_NATIVE_FRAME_TICK", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                                    "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS"})
                if (const char *p = std::getenv(key); p && *p) return true;
            return false;
        }();
        if (caller == Caller::prt) {
            provider_.resident = [](const void *context, State &s, Word header) {
                const bool done = static_cast<const Scope *>(context)->resident(s, header);
                if (auto *stats = metrics()) { ++stats->requests; stats->resident += done; }
                return done;
            };
        }
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = prior_; }
};
} // namespace halo2::native_frame_geometry
