#pragma once

#include "gameplay/weapons/native_tu15_frame_effect_creation.hpp"

namespace halo2::native_frame_effect_requests {
using namespace native_frame_effect_reset;
namespace birth = native_frame_effect_creation;
using birth::invalid;
using birth::definitions;
using birth::Resume;
using birth::Owner;

struct Counts : birth::Counts {
    std::uint64_t directions{}, attached{}, sound{}, local{}, zoom{};
};
inline Counts* metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    struct Totals : Counts {
        ~Totals() {
            std::fprintf(stderr, "Native frame effect requests: directions=%llu attached=%llu sound=%llu "
                         "local=%llu zoom=%llu direct=%llu routed=%llu stores=%llu resumed=%llu refused=%llu\n",
                         (unsigned long long)directions, (unsigned long long)attached,
                         (unsigned long long)sound, (unsigned long long)local, (unsigned long long)zoom,
                         (unsigned long long)direct, (unsigned long long)routed, (unsigned long long)stores,
                         (unsigned long long)resumed, (unsigned long long)refused);
        }
    };
    thread_local Totals counts;
    return &counts;
}

// 18BE00 is called directly from both full-state and integer-only callers.
// Keep the borrowed integer register file in place. Neither path saves FP.
struct Local : birth::TypedFrame<Integer> {
    void execute() {
        prepare(invalid);
        low(eax, byte(0));
        if (!equal(edx, invalid)) {
            push(ebx);
            edx = logic(edx & 0xffff);
            push(esi);
            esi = field(0x18be0f, definitions);
            edx = logic(edx * 16);
            edx = field(0x18be18, edx + esi + 8);
            if (byte(octet(0x18be1c, edx) & 64) && !equal(ecx, invalid)) {
                edx = field(0x18be26, 0x4ecbd0);
                edx = field(0x18be2c, edx + 0x44);
                ecx = logic(ecx & 0xffff) * 3;
                low(ecx, octet(0x18be38, edx + ecx * 4 + 3));
                ebx = 1u << (ecx & 31);
                if (byte(ebx & 4)) low(eax, 1);
            }
            esi = pop(0x18be4a);
            ebx = pop(0x18be4b);
        }
        finish(0x18be4c);
    }
};

struct RequestFrame : birth::Frame {
    void scratch(Word pc, Word below, Word above) {
        if (esp < below || esp - below < owner.low || std::uint64_t(esp) + above > owner.high)
            throw Resume{pc};
        prepare(pc, {esp - below, below + above}, false);
    }
    // Two authored direction records share the request position. Both
    // source and destination may be live stack-backed rows, including
    // overlap with saved registers. Re-read position for the second packet.
    void directions() {
        prepare(invalid, {eax, 0x38});
        push(esi);
        esi = field(0x1791c1, 0x474d1c);
        push(edi);
        edi = field(0x1791c8, esi);
        edx = eax + 12;
        write(edx, edi);
        edi = field(0x1791cf, esi + 4);
        write(edx + 4, edi);
        esi = field(0x1791d5, esi + 8);
        write(edx + 8, esi);
        edx = ecx;
        edi = field(0x1791dd, edx);
        esi = eax;
        write(esi, edi);
        edi = field(0x1791e3, edx + 4);
        write(esi + 4, edi);
        edx = field(0x1791e9, edx + 8);
        write(esi + 8, edx);
        esi = field(0x1791ef, 0x474d10);
        write(eax + 0x18, 0x070000c0);
        edi = field(0x1791fc, esi);
        edx = eax + 0x28;
        write(edx, edi);
        edi = field(0x179203, esi + 4);
        write(edx + 4, edi);
        esi = field(0x179209, esi + 8);
        write(edx + 8, esi);
        esi = field(0x17920f, ecx);
        edx = eax + 0x1c;
        write(edx, esi);
        esi = field(0x179216, ecx + 4);
        write(edx + 4, esi);
        ecx = field(0x17921c, ecx + 8);
        edi = pop(0x17921f);
        write(edx + 8, ecx);
        write(eax + 0x34, 0x020000ca);
        esi = pop(0x17922a);
        finish(0x17922b);
    }
    void attached() {
        // The first 24 DWORDs are a REP STOSD. A set direction bit
        // reverses the original stores, including the two saved registers.
        const bool backwards = abi.eflags & 0x400;
        scratch(invalid, backwards ? 0x100 : 0xb0, 0);
        esp = arithmetic(esp, 0xa4, true);
        eax = logic(0);
        push(esi);
        push(edi);
        ecx = 24;
        edi = esp + 8;
        do {
            write(edi, eax);
            edi += backwards ? 0u - 4 : 4;
        } while (--ecx);
        ecx = stack(0x179625, 8);
        eax = logic(invalid);
        write(esp + 0x20, eax, 2);
        write(esp + 0x18, eax);
        write(esp + 0x14, eax);
        write(esp + 0x1c, eax, 2);
        eax = 0xff808080;
        write(esp + 0x5c, eax);
        write(esp + 0x60, eax);
        eax = stack(0x17964b, 0xb0);
        write(esp + 12, eax);
        eax = stack(0x179656, 0xbc);
        ecx = logic(ecx | 5);
        edi = logic(0);
        write(esp + 8, ecx);
        ecx = stack(0x179666, 0xb8);
        write(esp + 0x48, abi.xmm[0][0]);
        abi.xmm[0] = {stack(0x179673, 0xb4), 0, 0, 0};
        write(esp + 0x54, eax);
        esi = esp + 0x68;
        eax = edx;
        write(esp + 0x3c, edi);
        write(esp + 0x40, edi);
        write(esp + 0x44, edi, 2);
        write(esp + 0x38, edi);
        write(esp + 0x64, edi);
        write(esp + 0x10, edx);
        write(esp + 0x4c, abi.xmm[0][0]);
        write(esp + 0x50, ecx);
        child<0x1796a9, 0xbbe00>();
        prepare(0x1796ae);
        eax = esp + 0x74;
        ecx = esi;
        child<0x1796b4, 0x1791c0>();
        scratch(0x1796b9, 8, 0x2c);
        const bool defaults = equal(ebx, edi);
        ecx = eax;
        edi = pop(0x1796bd);
        write(esp + 0x20, ecx);
        write(esp + 0x24, 2);
        esi = pop(0x1796ca);
        if (!defaults) {
            {
                const Row input(*this, ebx, 12);
                edx = input.get(0x1796cd, 0);
                eax = input.get(0x1796cf, 4);
                ecx = input.get(0x1796d2, 8);
            }
            write(esp + 12, edx);
            write(esp + 0x10, eax);
            write(esp + 0x14, ecx);
        }
        edx = esp;
        push(edx);
        // Leave the world in charge of the 1796E5 weapon request capture.
        child<0x1796e5, 0x178e30>();
        esp = add(esp, 0xa4);
        finish(0x1796f0, 16);
    }
    void sound() {
        scratch(invalid, 0x40, 0);
        esp = arithmetic(esp, 0x28, true);
        edx = stack(0x18be53, 0x30);
        push(ebp);
        ebp = stack(0x18be58, 0x30);
        push(esi);
        push(edi);
        push(ebp);
        push(ebx);
        esi = esp + 0x14;
        write(esp + 0x15, 0, 1);
        child<0x18be69, 0x18c090>();
        prepare(0x18be6e);
        ecx = ebp;
        edx = ebx;
        child<0x18be72, 0x18be00>();
        prepare(0x18be77);
        edi = byte(eax) ? 0x44ec14 : 0x44ebf4;
        eax = stack(0x18be85, 0x40);
        push(0);
        push(invalid);
        push(eax);
        ecx = esp + 0x18;
        push(ecx);
        push(1);
        push(ebx);
        esi = ebp;
        child<0x18be98, 0x18c130>();
        edi = pop(0x18be9d);
        esi = pop(0x18be9e);
        ebp = pop(0x18be9f);
        esp = add(esp, 0x28);
        finish(0x18bea3, 12);
    }

    void zoom(Zoom& publication) {
        prepare(invalid);
        push(ebx);
        push(ebp);
        push(esi);
        push(edi);
        edi = eax;
        eax = logic(eax & 0xffff);
        esi = eax * 3;
        eax = field(0xcabce, 0x4ecbd0);
        ecx = field(0xcabd3, eax + 0x44);
        esi = logic(esi * 4);
        ebp = field(0xcabd9, ecx + esi + 8);
        push(3);
        eax = edi;
        child<0xcabe1, 0xbcdf0>();
        prepare(0xcabe6);
        if (!logic(eax) || equal(field(0xcabea, eax + 0x13c), invalid)) ebx = logic(invalid);
        else {
            push(3);
            eax = edi;
            child<0xcabfc, 0xbcdf0>();
            prepare(0xcac01);
            ecx = logic(invalid);
            if (logic(eax)) ecx = field(0xcac08, eax + 0x13c);
            edx = field(0xcac0e, 0x4f54f4);
            eax = field(0xcac14, edx + 0x44);
            publication.player = ecx;
            ecx = logic(ecx & 0xffff) * 0x21c;
            ebx = field<std::int16_t>(0xcac23, eax + ecx + 0x28);
        }
        ecx = field(0xcac28, 0x4ecbd0);
        edx = field(0xcac2e, ecx + 0x44);
        esi = field(0xcac31, edx + esi + 8);
        eax = (eax & 0xffff0000u) | std::uint16_t(field<std::int8_t>(0xcac35, esi + 0x212));
        edi = logic(invalid);
        if (!equal(eax, 0xffff, 0xffff)) {
            eax = Word(std::bit_cast<std::int16_t>(std::uint16_t(eax)));
            edi = field(0xcac49, esi + 4 * eax + 0x218);
            equal(edi, invalid);
        }
        if (edi == invalid) low(eax, byte(0));
        else {
            eax = edi;
            child<0xcac5b, 0x106040>();
            prepare(0xcac60);
        }
        publication.scoped = (eax & 255) != 0;
        low(ecx, octet(0xcac60, esp + 0x14));
        publication.request = std::uint8_t(ecx);
        low(edx, byte(0));
        if (!byte(ecx) || !byte(eax)) {
            if (!reset(publication)) return done();
        }
        if (equal(ebx, invalid) || !byte(edx)) return done();
        bool scoped = byte(eax);
        if (scoped) {
            low(eax, octet(0xcacc8, esp + 0x14));
            scoped = !byte(eax);
        }
        if (scoped) {
            if (equal(edi, invalid)) return done();
            eax = field(0xcacd5, 0x4ecbd0);
            ecx = field(0xcacda, eax + 0x44);
            edi = logic(edi & 0xffff);
            edx = edi * 3;
            edx = field(0xcace6, ecx + 4 * edx + 8);
            eax = field(0xcacea, edx);
            ecx = field(0xcacec, definitions);
            eax = definition(eax);
            edx = field(0xcacfa, eax + ecx + 8);
            eax = field(0xcacfe, edx + 0x278);
        } else {
            eax = field(0xcad06, 0x4ecc1c);
            ecx = field(0xcad0b, eax + 0x134);
            eax = field(0xcad11, ecx + 0xd0);
        }
        if (equal(eax, invalid)) return done();
        edi = pop(0xcad1c);
        esi = pop(0xcad1d);
        ebp = pop(0xcad1e);
        ebx = pop(0xcad1f);
        write(esp + 4, eax);
        abi.xmm[0] = {field(0xcad24, 0x46a0d0), 0, 0, 0};
        close();
        owner.cursor = 0xcad2c;
        if (!services.required_owner) throw std::runtime_error("Native zoom reset requires its actual sound owner");
        if (stats) ++stats->routed;
        services.required_owner(owner.bank, {0xcad2c, 0x18c4b0, true}, abi, observer);
    }
    bool reset(Zoom& publication) {
        low(edx, octet(0xcac6e, ebp + 0x240));
        publication.previous = std::uint8_t(edx);
        abi.xmm[0] = {};
        low(edx, !equal(edx, 255, 255));
        equal(ebx, invalid);
        prepare(0xcac80, {ebp + 0x240, 0x30});
        write(ebp + 0x240, 255, 1);
        write(ebp + 0x241, 255, 1);
        write(ebp + 0x26c, 0);
        close();
        // The observer sees the committed unit before camera fields change.
        // No policy lease or view spans the callback.
        owner.cursor = 0xcac96;
        if (publication.notify && publication.previous != 255) {
            publication.notify({publication.unit, publication.player, edi, publication.previous,
                                publication.request, publication.scoped,
                                std::bit_cast<std::int16_t>(std::uint16_t(ebx))});
            if (!birth::eligible(owner, services, observer) || abi.active_mmx)
                throw Resume{abi.eflags & 64 ? 0xcad31u : 0xcac9cu};
        }
        if (abi.eflags & 64) return false;
        esi = field(0xcac9c, 0x4f9b54);
        const auto product = std::int64_t(std::bit_cast<std::int32_t>(ebx)) * 0x94;
        ecx = Word(product);
        const bool overflow = product != std::int64_t(std::bit_cast<std::int32_t>(ecx));
        abi.eflags = (abi.eflags & ~0x801u) | (overflow ? 0x801u : 0u);
        ecx += esi + 0x14;
        prepare(0xcacae, {ecx + 0x2e, 0x5c});
        write(ecx + 0x2e, 0xffff, 2);
        write(ecx + 0x89, 0, 1);
        return true;
    }
    void done() {
        edi = pop(0xcad31);
        esi = pop(0xcad32);
        ebp = pop(0xcad33);
        ebx = pop(0xcad34);
        finish(0xcad35, 4);
    }
};

inline bool local(const Owner& owner, Integer registers, const Services& services, const Observer& observer) {
    if (std::endian::native != std::endian::little || !birth::eligible(owner, services, observer)) return false;
    auto* stats = metrics();
    Local frame{{owner, registers, services, observer, nullptr, stats}};
    try { frame.execute(); }
    catch (Resume) {
        if (stats) ++stats->refused;
        return false;
    }
    if (stats) ++stats->local;
    return true;
}
inline Word execute(const Owner& owner, Request which, Abi& abi, const Services& services,
                    const Observer& observer, Direct direct, Zoom* zoom, Counts* stats) {
    const auto refuse = [&] { if (stats) ++stats->refused; return invalid; };
    if (std::endian::native != std::endian::little || abi.active_mmx || !birth::eligible(owner, services, observer) ||
        abi.gp[4] < owner.low || std::uint64_t(abi.gp[4]) + 4 > owner.high) return refuse();
    RequestFrame frame{{owner, abi, services, observer, direct, stats}};
    try {
        switch (which) {
        case Request::directions: frame.directions(); if (stats) ++stats->directions; break;
        case Request::attached: frame.attached(); if (stats) ++stats->attached; break;
        case Request::sound: frame.sound(); if (stats) ++stats->sound; break;
        case Request::zoom:
            if (!zoom) return refuse();
            frame.zoom(*zoom);
            if (stats) ++stats->zoom;
            break;
        }
    } catch (Resume resume) {
        if (resume.pc == invalid) return refuse();
        if (stats) ++stats->resumed;
        return resume.pc;
    }
    return 0;
}
} // namespace halo2::native_frame_effect_requests
