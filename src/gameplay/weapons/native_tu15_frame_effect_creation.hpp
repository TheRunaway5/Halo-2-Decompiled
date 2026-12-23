#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif

#include "gameplay/weapons/native_tu15_frame_effect_reset.hpp"
#include "halo2/native_weapon_effect_birth_color_observer.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_frame_effect_iterator.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <stdexcept>

namespace halo2::native_frame_effect_creation {
using namespace native_frame_effect_reset;
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
constexpr Word invalid = ~Word{}, pool = 0x4f720c, definitions = 0x4f0414, active_effect = 0x51df78;
constexpr Word record_size = 0x190, max_locations = 16;
struct Counts {
    std::uint64_t create{}, allocate{}, restart{}, placement{}, locations{}, handles{};
    std::uint64_t direct{}, routed{}, stores{}, resumed{}, refused{};
};
inline Counts* metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    struct Totals : Counts {
        ~Totals() {
            std::fprintf(stderr, "Native frame effect creation: create=%llu allocate=%llu restart=%llu "
                         "placement=%llu locations=%llu handles=%llu direct=%llu routed=%llu "
                         "stores=%llu resumed=%llu refused=%llu\n",
                         (unsigned long long)create, (unsigned long long)allocate, (unsigned long long)restart,
                         (unsigned long long)placement, (unsigned long long)locations, (unsigned long long)handles,
                         (unsigned long long)direct, (unsigned long long)routed, (unsigned long long)stores,
                         (unsigned long long)resumed, (unsigned long long)refused);
        }
    };
    thread_local Totals counts;
    return &counts;
}
inline bool eligible(const Owner& owner, const Services& services, const Observer& observer) {
    const auto& c = services.instruction_cursor;
    return owner.receipts && owner.unwatched && services.instruction && c.position == &owner.cursor &&
           c.callback_type && services.instruction.target_type() == *c.callback_type &&
           c.executor == std::this_thread::get_id() && c.literal_service_sites &&
           c.service_sites.size() == 3 && c.service_sites[0] == 0x38846e &&
           c.service_sites[1] == 0x21f590 && c.service_sites[2] == 0x33b595 &&
           !(c.first_trace && *c.first_trace) && !(c.second_trace && *c.second_trace) &&
           (!observer || NativeWeaponEffectBirthColorCollector::qualified(observer));
}
inline bool direct_children(const Services& services) {
    const auto& policy = services.required_owner_policy;
    return services.immutable_instruction_cursor.identifies(services) && policy.callback_type &&
           services.required_owner && services.required_owner.target_type() == *policy.callback_type &&
           policy.executor == std::this_thread::get_id() && policy.matches &&
           policy.matches(services.required_owner, policy.owner);
}

// A writable span never crosses a callback, even a nested native owner.
// On a policy change, the unchanged source continues at the first operation
// in the next block. The caller retains every preceding store and ABI change.
struct Resume { Word pc; };
template<class Registers> struct TypedFrame {
    const Owner& owner;
    Registers& abi;
    const Services& services;
    const Observer& observer;
    Direct direct;
    Counts* stats;
    std::optional<Window> window{};
    Word &eax = abi.gp[0], &ecx = abi.gp[1], &edx = abi.gp[2], &ebx = abi.gp[3];
    Word &esp = abi.gp[4], &ebp = abi.gp[5], &esi = abi.gp[6], &edi = abi.gp[7];

    ~TypedFrame() { close(); }
    void close() {
        if (!window) return;
        if (stats) stats->stores += window->writes();
        window.reset();
    }
    void prepare(Word resume, Range output = {}, bool stack = true) {
        close();
        std::array<Range, 2> blocks{};
        unsigned count{};
        if (stack) {
            if (esp < 32 || esp - 32 < owner.low || std::uint64_t(esp) + 24 > owner.high)
                throw Resume{resume};
            blocks[count++] = Range{esp - 32, 56};
        }
        if (output.bytes) blocks[count++] = output;
        const auto ranges = std::span(blocks).first(count);
        for (const auto& [at, bytes] : ranges)
            if (std::uint64_t(at) + bytes > (1ull << 32) ||
                !owner.unwatched(owner.receipts, at, bytes)) throw Resume{resume};
        window.emplace(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
        if (!*window) throw Resume{resume};
    }
    template<class T = Word> Word field(Word pc, Word at) {
        T value{};
        if (const auto* page = owner.bank.direct_page(at, sizeof(T))) {
            std::memcpy(&value, page->bytes + (at & 4095u), sizeof(T));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            execution_accounting::RequiredCall::copied(owner.bank, at, sizeof(T));
#endif
        } else {
            owner.cursor = pc;
            owner.bank.read(at, std::as_writable_bytes(std::span(&value, 1)));
        }
        return Word(value);
    }
    // A row borrow ends at the next source store or call. Split rows and
    // page-crossing fields still fault at their own original instruction.
    struct Row {
        TypedFrame& frame;
        Word base;
        const std::byte* bytes{};
        Row(TypedFrame& f, Word at, unsigned size) : frame(f), base(at) {
            if (const auto view = f.owner.bank.try_read_view(at, size)) bytes = view->data();
        }
        template<class T = Word> Word get(Word pc, Word offset) const {
            if (!bytes) return frame.field<T>(pc, base + offset);
            T value;
            std::memcpy(&value, bytes + offset, sizeof(T));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            execution_accounting::RequiredCall::copied(frame.owner.bank, base + offset, sizeof(T));
#endif
            return Word(value);
        }
    };
    Word octet(Word pc, Word at) { return field<std::uint8_t>(pc, at); }
    Word half(Word pc, Word at) { return field<std::uint16_t>(pc, at); }
    Word stack(Word pc, Word displacement) { return field(pc, esp + displacement); }
    void write(Word at, Word value, unsigned bytes = 4) {
        if (!window || !window->store(at, std::as_bytes(std::span(&value, 1)).first(bytes)))
            throw std::logic_error("TU1.5 effect store escaped its admitted range");
    }
    void push(Word value) {
        write(esp - 4, value);
        esp -= 4;
    }
    Word pop(Word pc) {
        const auto value = field(pc, esp);
        esp += 4;
        return value;
    }
    void finish(Word pc, Word arguments = 0) {
        (void)pop(pc);
        esp += arguments;
        owner.cursor = pc;
    }
    template<Word Pc, Word Target> void child() {
        constexpr bool internal = (Pc == 0x178e61 && Target == 0x17afb0) ||
                                  (Pc == 0x178fc9 && Target == 0x17e5e0) ||
                                  (Pc == 0x178f9f && Target == 0x17b0d0) ||
                                  (Pc == 0x17902a && Target == 0x17a1a0) ||
                                  (Pc == 0x17b078 && Target == 0x17b960) ||
                                  (Pc == 0x1796b4 && Target == 0x1791c0) ||
                                  (Pc == 0x18be72 && Target == 0x18be00) ||
                                  ((Pc == 0x17a1df || Pc == 0x17b0c1) && Target == 0x17b130);
        owner.cursor = Pc;
        push(Pc + 5);
        close();
        if (Pc == 0x17a20f && Target == 0x17dce0 &&
            native_frame_effect_transfer::Iterator::sound(owner.bank, abi, services, observer, &owner)) {
            if (stats) ++stats->direct;
        } else if (internal && direct) {
            if (stats) ++stats->direct;
            direct(owner.bank, Target, abi, services, observer);
        } else {
            if (stats) ++stats->routed;
            if (!services.required_owner)
                throw std::runtime_error("Native weapon effect requires its actual callee owner");
            services.required_owner(owner.bank, {Pc, Target, false}, abi, observer);
        }
        if (!eligible(owner, services, observer) || abi.active_mmx) throw Resume{Pc + 5};
    }

    // Preserve the original integer status bits at calls, reads and exits.
    Word arithmetic(Word lhs, Word rhs, bool subtract, Word mask = invalid) {
        const Word sign = (mask >> 1) + 1;
        lhs &= mask;
        rhs &= mask;
        const Word result = (subtract ? lhs - rhs : lhs + rhs) & mask;
        const bool carry = subtract ? lhs < rhs : std::uint64_t(lhs) + rhs > mask;
        const bool overflow = ((subtract ? (lhs ^ rhs) : ~(lhs ^ rhs)) & (lhs ^ result) & sign) != 0;
        abi.eflags = (abi.eflags & ~0x8d5u) | Word(carry) | (std::popcount(result & 255u) % 2 ? 0u : 4u) |
                     ((lhs ^ rhs ^ result) & 16u) | (!result ? 64u : 0u) |
                     (result & sign ? 128u : 0u) | (overflow ? 2048u : 0u);
        return result;
    }
    Word add(Word lhs, Word rhs) { return arithmetic(lhs, rhs, false); }
    bool equal(Word lhs, Word rhs, Word mask = invalid) { return !arithmetic(lhs, rhs, true, mask); }
    Word logic(Word value, Word sign = 0x80000000u) {
        abi.eflags = (abi.eflags & ~0x8d5u) | (std::popcount(value & 255u) % 2 ? 0u : 4u) |
                     (!value ? 64u : 0u) | (value & sign ? 128u : 0u);
        return value;
    }
    Word byte(Word value) { return logic(value & 255u, 128); }
    Word shift(Word value, unsigned count, Word sign = 0x80000000u) {
        const Word result = logic(value >> count, sign);
        abi.eflags |= ((value >> (count - 1)) & 1u) | (count == 1 && (value & sign) ? 0x800u : 0u);
        return result;
    }
    Word definition(Word handle) { return logic((handle & 0xffffu) * 16); }
    Word offset(Word handle) { return logic(handle & 0xffffu) * record_size; }
    static void low(Word& target, Word value) { target = (target & 0xffffff00u) | (value & 255u); }
    void set_bits(Word pc, Word at, Word bits) { write(at, byte(octet(pc, at) | bits), 1); }

    void handles() {
        prepare(invalid, {ecx, 32 * sizeof(Word)}, false);
        for (Word i = 0; i < 32; ++i) write(ecx + 4 * i, eax);
        finish(0x17e63f);
    }
    void locations() {
        const auto first = eax + 0x110;
        prepare(invalid, {first, max_locations * 8}, false);
        for (Word i = 0; i < max_locations; ++i) {
            write(first + 8 * i, 0);
            write(first + 8 * i + 4, invalid);
        }
        eax = add(first + 8 * (max_locations - 1), 8);
        const Word carry = abi.eflags & 1u;
        ecx = arithmetic(1, 1, true);
        abi.eflags |= carry;
        edx = invalid;
        finish(0x17b97f);
    }
    void placement() {
        prepare(invalid, {eax, 0x74});
        push(ebx);
        write(eax + 0x6c, abi.xmm[0][0]);
        abi.xmm[0] = {stack(0x17b0d6, 8), 0, 0, 0};
        logic(ecx);
        // CMOV reads its memory operand even when a vector was supplied.
        const Word fallback = field(0x17b0de, 0x474c70);
        if (!ecx) ecx = fallback;
        logic(edx);
        push(edi);
        write(eax + 0x70, abi.xmm[0][0]);
        // Inputs may overlap either output. Keep scalar load/store order.
        ebx = field(0x17b0ed, ecx);
        edi = eax + 0x24;
        write(edi, ebx);
        ebx = field(0x17b0f4, ecx + 4);
        write(edi + 4, ebx);
        ecx = field(0x17b0fa, ecx + 8);
        write(edi + 8, ecx);
        edi = pop(0x17b100);
        ebx = pop(0x17b101);
        if (!edx) {
            write(eax + 0x40, 0);
            write(eax + 0x44, 0);
            return finish(0x17b128, 4);
        }
        ecx = field(0x17b104, edx);
        eax = add(eax, 0x3c);
        write(eax, ecx);
        ecx = field(0x17b10b, edx + 4);
        write(eax + 4, ecx);
        edx = field(0x17b111, edx + 8);
        write(eax + 8, edx);
        finish(0x17b117, 4);
    }

    void restart() {
        prepare(invalid);
        eax = field(0x17a1a0, pool);
        push(ebx);
        edx = field(0x17a1a6, definitions);
        push(ebp);
        ebp = stack(0x17a1ad, 12);
        ebx = offset(ebp);
        push(esi);
        push(edi);
        edi = field(0x17a1c1, eax + 0x44);
        ecx = field(0x17a1c4, ebx + edi + 4);
        ebx = add(ebx, edi);
        ecx = definition(ecx);
        esi = field(0x17a1d3, ecx + edx + 8);
        prepare(0x17a1d7, {ebx + 2, 1});
        write(ebx + 2, byte(octet(0x17a1d7, ebx + 2) & 0xfb), 1);
        edi = logic(0);
        edx = ebp;
        child<0x17a1df, 0x17b130>();
        prepare(0x17a1e4);
        looping_sound();
        edi = pop(0x17a224);
        esi = pop(0x17a225);
        ebp = pop(0x17a226);
        ebx = pop(0x17a227);
        finish(0x17a228, 4);
    }
    void looping_sound() {
        {
            const Row sound(*this, esi + 0x20, 6);
            eax = sound.get(0x17a1e4, 0);
            ecx = logic(invalid);
            if (equal(eax, ecx)) return;
            eax = (eax & 0xffff0000) | sound.template get<std::uint16_t>(0x17a1ee, 4);
        }
        if (equal(eax, ecx, 0xffff) || !equal(field(0x17a1f7, ebx + 8), ecx)) return;
        eax = Word(std::bit_cast<std::int16_t>(std::uint16_t(eax)));
        ecx = field(0x17a1ff, ebx + 4 * eax + 0x7c);
        push(3);
        edx = esp + 0x18;
        push(edx);
        push(ebx);
        write(esp + 0x20, ecx);
        child<0x17a20f, 0x17dce0>();
        prepare(0x17a214);
        if (!logic(eax)) return;
        esi = field(0x17a218, esi + 0x20);
        push(ebp);
        child<0x17a21c, 0x18d540>();
        prepare(0x17a221, {ebx + 8, 4}, false);
        write(ebx + 8, eax);
    }

    void allocate() {
        prepare(invalid);
        push(edi);
        edi = eax;
        eax = logic(invalid);
        if (!equal(edi, invalid)) {
            edx = field(0x17afbf, definitions);
            ecx = definition(edi);
            push(esi);
            esi = field(0x17afd1, ecx + edx + 8);
            if (admits_allocation()) {
                push(ebx);
                push(ebp);
                ebp = field(0x17aff8, pool);
                edx = ebp;
                child<0x17b000, 0x16e6a0>();
                prepare(0x17b005);
                if (allocated()) initialize_record();
                ebp = pop(0x17b0c6);
                eax = ebx;
                ebx = pop(0x17b0c9);
            }
            esi = pop(0x17b0ca);
        }
        edi = pop(0x17b0cb);
        finish(0x17b0cc, 8);
    }
    bool admits_allocation() {
        low(ecx, octet(0x17afd5, esp + 0x10));
        if (!byte(ecx)) {
            ecx = shift(field(0x17afdd, esi), 2);
            if (byte(ecx & 1)) return false;
        }
        ecx = logic(field(0x17afeb, esi + 0x14));
        return std::bit_cast<std::int32_t>(ecx) > 0;
    }
    bool allocated() {
        ebx = eax;
        ecx = logic(invalid);
        if (!equal(ebx, ecx)) return true;
        edx = shift(field(0x17b00e, esi), 2);
        if (byte(edx & 1)) {
            child<0x17b018, 0x17aef0>();
            prepare(0x17b01d);
            if (byte(eax)) {
                edx = ebp;
                child<0x17b023, 0x16e6a0>();
                ebx = eax;
            }
        }
        ecx = logic(invalid);
        return !equal(ebx, ecx);
    }
    void initialize_record() {
        eax = field(0x17b035, ebp + 0x44);
        esi = offset(ebx);
        esi = add(esi, eax);
        eax = logic(stack(0x17b048, 0x14));
        prepare(0x17b04e, {esi, 0x58});
        write(esi + 4, edi);
        if (eax) {
            edx = field(0x17b053, eax);
            ecx = esi + 0x4c;
            write(ecx, edx);
            edx = field(0x17b05a, eax + 4);
            write(ecx + 4, edx);
            eax = field(0x17b060, eax + 8);
            write(ecx + 8, eax);
        } else {
            set_bits(0x17b068, esi + 3, 1);
            write(esi + 0x50, ecx);
            write(esi + 0x4c, ecx);
            write(esi + 0x54, ecx, 2);
        }
        eax = esi;
        child<0x17b078, 0x17b960>();
        prepare(0x17b07d, {esi, 0x10c});
        abi.xmm[0] = {};
        eax = logic(invalid);
        ecx = 0xff808080;
        write(esi + 8, eax);
        write(esi + 0x48, eax);
        write(esi + 0x58, eax);
        write(esi + 2, 0, 2);
        write(esi + 0xfc, eax);
        write(esi + 0x100, eax);
        color(0x17b0a3, esi + 0x104, 0x17b0a9);
        color(0x17b0a9, esi + 0x108, 0x17b0af);
        write(esi + 0x5e, eax, 2);
        edi = logic(0);
        edx = ebx;
        write(esi + 0x74, abi.xmm[0][0]);
        write(esi + 0x78, abi.xmm[0][0]);
        child<0x17b0c1, 0x17b130>();
    }
    void color(Word pc, Word address, Word next) {
        if (!observer) return write(address, ecx);
        // Only a borrowed birth-color collector can reach this point. Its
        // two color events remain ordered, including after nested creation.
        owner.cursor = pc;
        SourcePhysicsContactRecordStore event{pc, address, std::vector<std::byte>(4), std::vector<std::byte>(4)};
        owner.bank.read(address, event.before);
        std::memcpy(event.written.data(), &ecx, 4);
        write(address, ecx);
        close();
        observer(event);
        if (!eligible(owner, services, observer)) throw Resume{next};
        prepare(next, {esi, 0x10c});
    }

    void create() {
        prepare(invalid);
        push(ecx);
        push(esi);
        push(edi);
        edi = stack(0x178e33, 0x10);
        eax = shift(field(0x178e37, edi), 2);
        esi = logic(invalid);
        low(eax, byte(eax & 1));
        write(esp + 0x10, eax, 1);
        if (!(eax & 1)) {
            child<0x178e47, 0x1790a0>();
            prepare(0x178e4c);
            if (!byte(eax)) {
                edi = pop(0x17908d);
                eax = esi;
                esi = pop(0x179090);
                ecx = pop(0x179091);
                return finish(0x179092, 4);
            }
        }
        ecx = stack(0x178e54, 0x10);
        eax = field(0x178e58, edi + 4);
        push(ebp);
        push(ecx);
        edx = edi + 12;
        push(edx);
        child<0x178e61, 0x17afb0>();
        prepare(0x178e66);
        ebp = eax;
        const bool failed = equal(ebp, invalid);
        write(esp + 0x14, ebp);
        if (!failed) {
            instance();
            if (!logic(eax)) {
                ebp = pop(0x179083);
                edi = pop(0x179084);
                eax = logic(invalid);
                esi = pop(0x179088);
                ecx = pop(0x179089);
                return finish(0x17908a, 4);
            }
        }
        eax = ebp;
        ebp = pop(0x179097);
        edi = pop(0x179098);
        esi = pop(0x179099);
        ecx = pop(0x17909a);
        finish(0x17909b, 4);
    }
    void record(Word resume) { prepare(resume, {esi, 0x7c}); }
    void instance() {
        eax = field(0x178e75, pool);
        ecx = field(0x178e7a, eax + 0x44);
        eax = field(0x178e7d, edi + 0x30);
        esi = add(offset(ebp), ecx);
        ecx = definition(field(0x178e90, esi + 4));
        push(ebx);
        ebx = field(0x178e9d, definitions);
        edx = field(0x178ea3, ecx + ebx + 8);
        ecx = field(0x178ea7, 0x4f3218);
        record(0x178ead);
        write(esi + 12, eax);
        const bool multiplayer = equal(field(0x178eb0, ecx + 8), 2);
        write(esp + 0x10, edx);
        if (multiplayer) multiplayer_flags();
        attachment();
        place();
        bind_locations();
        first_update();
    }
    void multiplayer_flags() {
        child<0x178eba, 0x165b00>();
        record(0x178ebf);
        if (!byte(eax)) return;
        eax = field(0x178ec3, edi + 8);
        if (equal(eax, invalid)) return;
        eax = logic(eax & 0xffff);
        edx = 3 * eax;
        eax = field(0x178ed3, 0x4ecbd0);
        ecx = field(0x178ed8, eax + 0x44);
        edx = field(0x178edb, ecx + 4 * edx + 8);
        eax = definition(field(0x178edf, edx));
        ecx = field(0x178ee9, eax + ebx + 8);
        edx = logic(0);
        edx = shift(half(0x178eef, ecx + 2), 13);
        if (byte(edx & 1)) set_bits(0x178efb, esi + 3, 4);
        else write(esi + 3, byte(octet(0x178f01, esi + 3) & 0xfb), 1);
    }
    void attachment() {
        if (!byte(octet(0x178f05, edi) & 1)) {
            write(esi + 0x48, invalid);
            ecx = edi + 0x24;
            eax = field(0x178f50, ecx);
            edx = esi + 0x30;
            write(edx, eax);
            eax = field(0x178f57, ecx + 4);
            write(edx + 4, eax);
            ecx = field(0x178f5d, ecx + 8);
            write(edx + 8, ecx);
            return;
        }
        ebx = field(0x178f0a, edi + 8);
        push(ebx);
        child<0x178f0e, 0x169112>();
        record(0x178f13);
        ebp = eax;
        push(invalid);
        eax = ebx;
        child<0x178f19, 0xbcdf0>();
        record(0x178f1e);
        if (logic(eax)) write(esi + 0x48, ebx);
        if (!equal(ebp, invalid)) {
            eax = field(0x178f2a, edi + 8);
            push(eax);
            ecx = ebp;
            child<0x178f30, 0x169151>();
            record(0x178f35);
            if (byte(eax)) write(esi + 0x58, ebp);
        }
        set_bits(0x178f3c, esi + 2, 0x80);
        ebp = stack(0x178f40, 0x18);
    }
    void place() {
        edx = shift(field(0x178f63, edi), 1);
        if (byte(edx & 1)) {
            set_bits(0x178f6c, esi + 2, 2);
            eax = field(0x178f70, edi + 0x34);
            write(esi + 0x10, eax);
            ecx = field(0x178f76, edi + 0x38);
            write(esi + 0x14, ecx);
            edx = (edx & 0xffff0000) | half(0x178f7c, edi + 0x3c);
            eax = logic(0);
            write(esi + 0x18, edx, 2);
            write(esi + 0x40, eax);
            write(esi + 0x44, eax);
        } else {
            {
                const Row vectors(*this, edi + 0x40, 16);
                eax = vectors.get(0x178f8e, 4);
                edx = vectors.get(0x178f91, 12);
                ecx = vectors.get(0x178f94, 8);
                abi.xmm[0] = {vectors.get(0x178f97, 0), 0, 0, 0};
            }
            push(eax);
            eax = esi;
            child<0x178f9f, 0x17b0d0>();
            record(0x178fa4);
        }
        eax = field(0x178fa4, esi + 0x48);
        if (!equal(eax, invalid)) {
            low(ecx, octet(0x178fac, 0x51df7c));
            if (byte(ecx)) {
                child<0x178fb6, 0x178de0>();
                record(0x178fbb);
                if (byte(eax)) set_bits(0x178fbf, esi + 2, 0x20);
            }
        }
    }
    void bind_locations() {
        ecx = esi + 0x7c;
        eax = logic(invalid);
        child<0x178fc9, 0x17e5e0>();
        record(0x178fce);
        {
            const Row input(*this, edi + 0x18, 12);
            edx = input.get(0x178fce, 8);
            eax = input.get(0x178fd1, 4);
            ecx = input.template get<std::int16_t>(0x178fd4, 0);
        }
        push(edx);
        edx = field(0x178fd9, esi + 0x58);
        push(eax);
        eax = field(0x178fdd, esi + 0x48);
        push(edx);
        push(eax);
        eax = ebp;
        child<0x178fe4, 0x17b1f0>();
        record(0x178fe9);
        if (!byte(octet(0x178fe9, edi) & 1)) {
            child<0x178fee, 0x17b880>();
            record(0x178ff3);
        }
        ebx = stack(0x178ff3, 0x10);
        eax = field(0x178ff7, ebx);
        ecx = shift(eax, 3);
        bool colorize = byte(ecx & 1);
        if (!colorize) {
            eax = shift(eax, 4);
            colorize = byte(eax & 1);
        }
        if (colorize) {
            eax = field(0x17900a, edi + 8);
            push(1);
            push(edi);
            ecx = esi;
            child<0x179012, 0x17e460>();
            record(0x179017);
        }
        eax = logic(field(0x179017, edi + 0x50));
        if (eax) {
            edx = field(0x17901e, eax);
            write(esi + 0x74, edx);
            eax = field(0x179023, eax + 4);
            write(esi + 0x78, eax);
        }
        push(ebp);
        child<0x17902a, 0x17a1a0>();
    }
    bool blend() {
        eax = logic(0);
        eax = half(0x179044, esi + 2);
        low(ecx, shift(eax & 255u, 1, 128));
        if (byte(ecx & 1)) return false;
        eax = shift(eax, 9);
        return !byte(eax & 1);
    }
    void first_update() {
        prepare(0x17902f, {active_effect, 4});
        edx = field(0x17902f, ebx);
        ecx = field(0x179031, edi + 0x5c);
        edx = shift(edx, 1);
        const bool enabled = byte(edx & 1);
        write(active_effect, ecx);
        ebx = pop(0x17903f);
        push(enabled && blend() ? 0x3f800000 : 0);
        eax = ebp;
        // The world captures birth locations/colors here. A finite effect
        // may be retired by this first update before validation below.
        child<0x179063, 0x17c6e0>();
        prepare(0x179068, {active_effect, 4});
        esi = field(0x179068, pool);
        eax = ebp;
        write(active_effect, 0);
        child<0x17907a, 0x16e940>();
    }
};

using Frame = TypedFrame<Abi>;
inline Word execute(const Owner& owner, Creation which, Abi& abi, const Services& services,
                    const Observer& observer, Direct direct, Counts* stats) {
    const auto refuse = [&] { if (stats) ++stats->refused; return invalid; };
    if (std::endian::native != std::endian::little || abi.active_mmx ||
        !eligible(owner, services, observer) || abi.gp[4] < owner.low ||
        std::uint64_t(abi.gp[4]) + 4 > owner.high) return refuse();
    Frame frame{owner, abi, services, observer, direct, stats};
    try {
        switch (which) {
        case Creation::create: frame.create(); if (stats) ++stats->create; break;
        case Creation::allocate: frame.allocate(); if (stats) ++stats->allocate; break;
        case Creation::restart: frame.restart(); if (stats) ++stats->restart; break;
        case Creation::placement: frame.placement(); if (stats) ++stats->placement; break;
        case Creation::handles: frame.handles(); if (stats) ++stats->handles; break;
        case Creation::locations: frame.locations(); if (stats) ++stats->locations; break;
        }
    } catch (Resume resume) {
        if (resume.pc == invalid) return refuse();
        if (stats) ++stats->resumed;
        return resume.pc;
    }
    return 0;
}
} // namespace halo2::native_frame_effect_creation
