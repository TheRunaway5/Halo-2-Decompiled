#pragma once
#include "physics/runtime/native_tu15_frame_resource_query.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_live_support_systems.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/native_tu15_resource_busy_kernel.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_resource_query {
using native_frame_inputs::Inputs;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;

struct Counts {
    std::uint64_t direct{}, parent{}, counter{}, cleared{}, declined{};
    ~Counts() {
        if (direct || declined) std::fprintf(stderr,
            "Native resource query: direct=%llu parent=%llu counter=%llu cleared=%llu declined=%llu\n",
            (unsigned long long)direct, (unsigned long long)parent, (unsigned long long)counter,
            (unsigned long long)cleared, (unsigned long long)declined);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// The shared 4057F0 decision keeps the CPU-resource parent selection,
// secondary header test, and unsigned fence wraparound in one place.
// Take a checked view of each selected header and its fence when possible.
// No view is retained across publication or a fallback to the real child.
template<class Views> struct Probe {
    using Phase = NativeTu15ResourceBusyPhase;
    const Views &inputs;
    Answer &out;
    Bytes header{}, timeline{};
    Word reference{}, clear{};
    bool valid{true}, counter{};

    Word read(Phase phase, const NativeTu15ResourceBusy &, Word address) {
        if (!valid) return 0;
        Bytes field;
        switch (phase) {
        case Phase::initial_header:
        case Phase::initial_parent_header:
            reference = address;
            header = inputs.view(address, 12);
            field = header;
            break;
        case Phase::selected_header:
            if (address == reference) field = header;
            break;
        case Phase::fence:
            if (address == reference + 8 && !header.empty()) field = header.subspan(8);
            break;
        case Phase::counter_owner:
            timeline = inputs.view(address - 4, 8);
            if (!timeline.empty()) field = timeline.subspan(4);
            break;
        case Phase::submitted: field = timeline; break;
        default: break;
        }
        if (field.empty()) field = inputs.view(address, 4);
        if (field.empty()) { valid = false; return 0; }
        const Word value = load<Word>(field);
        if (phase == Phase::initial_header) out.fence_or_parent = value & 0x70000;
        if (phase == Phase::initial_parent || phase == Phase::fence) out.fence_or_parent = value;
        return value;
    }
    void prepare(Phase phase, const NativeTu15ResourceBusy &) {
        if (phase == Phase::save_counter) counter = true;
    }
    void write(Phase, const NativeTu15ResourceBusy &, Word address, Word) { clear = address; }
    void complete(Phase, const NativeTu15ResourceBusy &) {}
};

// The resource scan at 130D92 can keep its block, index, saved
// registers and answers in native values when the only external
// writes are zeroes to already clear fences. An earlier zero is still
// visible to a repeated reference. A live counter or changing fence
// takes the ordinary path before any store.
struct ScanCounts {
    std::uint64_t calls{}, empty{}, rows{}, queries{}, stores{}, policy{}, inputs{}, capacity{}, fences{}, writes{};
    ~ScanCounts() {
        if (calls || policy || inputs || capacity || fences || writes)
            std::fprintf(stderr, "Native resource scans: calls=%llu empty=%llu rows=%llu queries=%llu stores=%llu "
                         "policy=%llu inputs=%llu capacity=%llu fences=%llu writes=%llu\n",
                         (unsigned long long)calls, (unsigned long long)empty, (unsigned long long)rows,
                         (unsigned long long)queries, (unsigned long long)stores,
                         (unsigned long long)policy, (unsigned long long)inputs, (unsigned long long)capacity,
                         (unsigned long long)fences, (unsigned long long)writes);
    }
};
inline ScanCounts *scan_metrics() {
    if (!metrics()) return nullptr;
    thread_local ScanCounts counts;
    return &counts;
}

namespace references = native_live_support::resource_references;
struct ScanInputs {
    Inputs source;
    Bytes cursor;
    Bytes view(Word address, std::size_t width) const {
        if (std::uint64_t(address) + width > 0x100000000ull) return {};
        const auto value = source.view(address, width);
        if (value.empty()) return {};
        std::less<const std::byte *> before;
        if (before(value.data(), cursor.data() + cursor.size()) &&
            before(cursor.data(), value.data() + value.size())) return {};
        return value;
    }
};

struct Clear {
    Word row, address;
    bool parent;
    std::uint16_t range{};
};
struct Scan {
    using Access = references::Access;
    const ScanInputs &inputs;
    Word block_address, count, base;
    Bytes rows;
    ScanResult &out;
    std::array<Clear, 16> &clear;
    Word row{};
    std::size_t queries{};
    bool invalid{}, changing{};

    Word block() const { return block_address; }
    void begin_scan() const {}
    // The owner and its reference array cannot change during an admitted
    // scan. The holder and selected resource still depend on each row.
    Word load32(Access role, Word address) {
        if (invalid) return 0;
        switch (role) {
        case Access::count: return count;
        case Access::recount: row += references::reference::size; return count;
        case Access::references: return base;
        case Access::id: return out.ecx = load<Word>(rows, address - base);
        case Access::holders:
        case Access::resource: {
            const auto field = inputs.view(address, 4);
            if (field.empty()) { invalid = true; return 0; }
            const auto value = load<Word>(field);
            if (role == Access::holders) out.ecx = value;
            return value;
        }
        default: std::terminate();
        }
    }
    Word load16(Access role, Word address) {
        const auto value = load<std::uint16_t>(rows, address - base);
        if (role == Access::element) out.ecx = (out.ecx & 0xffff0000u) | value;
        if (role == Access::element_offset) out.edx = value;
        return value;
    }
    Word load8(Access, Word address) const { return load<std::uint8_t>(rows, address - base); }
    Word busy(Word resource) {
        Answer answer;
        Probe probe{inputs, answer};
        NativeTu15ResourceBusy value;
        value.resource = resource;
        const bool busy_now = native_tu15_resource_is_busy(probe, value);
        if (!probe.valid) { invalid = true; return 1; }
        if (busy_now || probe.counter || value.fence || !probe.clear) {
            changing = true;
            return 1;
        }
        out.ecx = value.resource;
        out.edx = answer.fence_or_parent;
        clear[queries++] = {row, probe.clear, resource != value.resource};
        return 0;
    }
};

struct Binding {
    native_frame_tick::Owner owner;
    const SourcePhysicsContactRuntimeServices &services;
    using Validate = bool (*)(const void *, const native_frame_tick::Owner &, const SourcePhysicsContactRuntimeServices &) noexcept;
    const void *context{};
    Validate validate{};

    bool scan(State &s, Word *cursor, const Registers &g, Word block, ScanResult &result) const {
        static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_RESOURCE_SCAN") ||
                                      std::getenv("HALO2_REFERENCE_MATRIX_LEAVES") ||
                                      std::getenv("HALO2_VERIFY_MATRIX_LEAVES") ||
                                      std::getenv("HALO2_VERIFY_RESOURCE_BUSY");
        if (reference) return false;
        auto *stats = scan_metrics();
        const auto refuse = [&](std::uint64_t ScanCounts::*why) {
            if (stats) ++(stats->*why);
            return false;
        };
        const auto *pc = s.live_instruction_cursor();
        const Word top = g[4];
        if (std::endian::native != std::endian::little || !context || !validate ||
            &s.memory != &owner.bank || &s.services != &services || !services.required_owner ||
            !validate(context, owner, services) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services) ||
            !pc || !State::has_literal_service_sites(*pc) || pc->position != &owner.cursor ||
            cursor != pc->position || (pc->first_trace && *pc->first_trace) ||
            (pc->second_trace && *pc->second_trace) || s.observe || s.active_mmx || s.fp.count ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || !owner.receipts || !owner.unwatched ||
            (top & 3) || top < 28 || top - 28 < owner.low || top > owner.high)
            return refuse(&ScanCounts::policy);

        using Range = SourceRuntimeNativeWriteRange;
        std::array<Range, 17> ranges;
        std::size_t used = 1;
        std::array<Clear, 16> clears;
        std::size_t queries = 0;
        Word length = 0;
        {
            const auto stack = owner.bank.try_write_extent(top - 28, 28);
            const auto current = std::as_bytes(std::span(cursor, 1));
            if (!stack || g[6] > ~0u - 23u) return refuse(&ScanCounts::inputs);
            const ScanInputs inputs{{owner.bank, *stack}, current};
            // The cursor must not share any caller or child stack bytes.
            if (Inputs{owner.bank, current}.view(top - 28, 28).empty())
                return refuse(&ScanCounts::inputs);
            const auto fields = inputs.view(g[6] + references::owner::count, 8);
            if (fields.empty()) return refuse(&ScanCounts::inputs);
            const auto count = load<Word>(fields);
            const auto base = load<Word>(fields, 4);
            const bool empty = std::bit_cast<std::int32_t>(count) <= 0;
            if (!empty && count > clears.size()) return refuse(&ScanCounts::capacity);
            length = empty ? 0 : count;
            const auto rows = empty ? Bytes{} : inputs.view(base, length * references::reference::size);
            if (!empty && rows.empty()) return refuse(&ScanCounts::inputs);
            result = {(empty ? block : count) & 0xffffff00u, count, g[2], empty};
            Scan scan{inputs, block, count, base, rows, result, clears};
            const auto exit = references::any_busy(scan, scan, g[6]);
            if (scan.invalid) return refuse(&ScanCounts::inputs);
            if (scan.changing || exit == references::Exit::busy) return refuse(&ScanCounts::fences);
            queries = scan.queries;
            for (std::size_t i = 0; i < queries; ++i) {
                std::size_t j = 1;
                while (j < used && ranges[j].address != clears[i].address) ++j;
                // Duplicate zeroes still count as separate ordered stores.
                clears[i].range = static_cast<std::uint16_t>(j);
                if (j == used) ranges[used++] = {clears[i].address, 4};
            }
        }
        const Word depth = queries ? 28u : length ? 20u : 16u;
        ranges[0] = {top - depth, depth};
        const auto touched = std::span(ranges).first(used);
        for (auto range : touched)
            if (!owner.unwatched(owner.receipts, range.address, range.bytes))
                return refuse(&ScanCounts::policy);
        using Window = SourceRuntimeNativeWriteWindow;
        std::array<Window::IndexedWord, 5 + 3 * 16> stores;
        std::size_t writes = 0;
        const auto save = [&](Word distance, Word value) {
            stores[writes++] = {0, static_cast<std::uint16_t>(depth - distance), value};
        };
        save(4, block);
        save(8, 0x130d97u);
        save(12, g[3]);
        save(16, g[5]);
        if (length) save(20, g[7]);
        for (std::size_t i = 0; i < queries; ++i) {
            save(24, 0x22a7ebu);
            save(28, clears[i].row);
            stores[writes++] = {clears[i].range, 0, 0};
        }
        if (!Window::store_scan_words(owner.bank, touched, owner.serial, std::array{owner.receipts},
                                      std::span(stores).first(writes))) return refuse(&ScanCounts::writes);
        if (stats) {
            ++stats->calls;
            stats->empty += !length;
            stats->rows += length;
            stats->queries += queries;
            stats->stores += writes;
            auto &busy = *metrics();
            busy.direct += queries;
            busy.cleared += queries;
            for (std::size_t i = 0; i < queries; ++i) busy.parent += clears[i].parent;
        }
        return true;
    }
    bool submit(State &s, const Registers &g, Word resource, Answer &out) const {
        auto *stats = metrics();
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        const auto *pc = s.live_instruction_cursor();
        const auto top = g[4];
        if (std::endian::native != std::endian::little || &s.services != &services ||
            !pc || pc->position != &owner.cursor || !State::has_literal_service_sites(*pc) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
            &s.memory != &owner.bank || !owner.receipts || !owner.unwatched ||
            (top & 3) || top < 12 || top - 12 < owner.low || top > owner.high) return decline();
        bool counter{};
        Word clear{};
        {
            const auto stack = owner.bank.try_write_extent(top - 12, 12);
            if (!stack) return decline();
            const Inputs inputs{owner.bank, *stack};
            Probe probe{inputs, out};
            NativeTu15ResourceBusy value;
            value.resource = resource;
            out.busy = native_tu15_resource_is_busy(probe, value);
            if (!probe.valid) return decline();
            out.resource = value.resource;
            counter = probe.counter;
            clear = probe.clear;
        }
        // Busy resources retain only the caller's return and saved registers.
        // Idle resources must publish zero even when the fence was already zero.
        const Word low = top - (counter ? 12 : 8);
        if (!owner.unwatched(owner.receipts, low, top - low)) return decline();
        if (out.busy) {
            const std::array residue{g[6], g[7], 0x22a7ebu};
            if (!source_runtime_try_write_words(owner.bank, low, std::span(residue).subspan(counter ? 0 : 1),
                                                owner.serial, std::array{owner.receipts})) return decline();
        } else {
            if (!owner.unwatched(owner.receipts, clear, 4)) return decline();
            using Range = SourceRuntimeNativeWriteRange;
            const std::array ranges{Range{low, top - low}, Range{clear, 4}};
            SourceRuntimeNativeWriteWindow output(owner.bank, ranges, owner.serial, std::array{owner.receipts},
                                                  SourceRuntimeNativeWriteWindow::PinPhysicalPages{});
            if (!output) return decline();
            const auto store = [&](Word at, Word value) {
                if (!output.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
            };
            store(top - 4, 0x22a7eb);
            store(top - 8, g[7]);
            if (counter) store(top - 12, g[6]);
            store(clear, 0);
        }
        owner.cursor = 0x22a7f0;
        if (stats) {
            ++stats->direct;
            stats->parent += out.resource != resource;
            stats->counter += counter;
            stats->cleared += !out.busy;
        }
        return true;
    }
};

class Scope {
    Binding binding_;
    const Provider *previous_ = Provider::current;
    Provider provider_{&binding_,
        [](const void *ctx, State &s, const Registers &g, Word resource, Answer &out) {
            return static_cast<const Binding *>(ctx)->submit(s, g, resource, out);
        },
        [](const void *ctx, State &s, Word *cursor, const Registers &g, Word block, ScanResult &out) {
            return static_cast<const Binding *>(ctx)->scan(s, cursor, g, block, out);
        }};
public:
    Scope(native_frame_tick::Owner owner, const SourcePhysicsContactRuntimeServices &services,
          const void *context = nullptr, Binding::Validate validate = nullptr)
        : binding_{owner, services, context, validate} {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_FRAME_RESOURCE_QUERY", "HALO2_REFERENCE_RESOURCE_BUSY"})
                if (const char *v = std::getenv(name); v && *v) return true;
            return false;
        }();
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_resource_query
