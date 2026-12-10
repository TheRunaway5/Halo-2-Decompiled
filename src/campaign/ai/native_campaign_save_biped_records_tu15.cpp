#include "halo2/native_campaign_save_biped_records_tu15.hpp"

#include "halo2/native_tu15_data_array_iteration.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word player_pool = 0x4f54f4u;
constexpr Word object_pool = 0x4ecbd0u;
constexpr Word range_squared = 0x4500b8u;
constexpr Word diagnostic = 0x47c914u;
constexpr Word guard_return = 0x22cc5du;
constexpr Word none = 0xffffffffu;
constexpr Word biped_mask = 2u;

std::int32_t signed_word(Word word) {
    return std::bit_cast<std::int32_t>(word);
}

Word signed_half(Word word) {
    return std::bit_cast<std::int16_t>(std::uint16_t(word));
}

__m128 scalar(Word bits) {
    return _mm_castsi128_ps(_mm_cvtsi32_si128(signed_word(bits)));
}

__m128 add(__m128 left, __m128 right) {
    asm volatile("addss %1,%0" : "+x"(left) : "x"(right));
    return left;
}

__m128 subtract(__m128 left, __m128 right) {
    asm volatile("subss %1,%0" : "+x"(left) : "x"(right));
    return left;
}

__m128 multiply(__m128 left, __m128 right) {
    asm volatile("mulss %1,%0" : "+x"(left) : "x"(right));
    return left;
}

bool above(__m128 left, __m128 right) {
    unsigned char result;
    asm volatile("comiss %2,%1; seta %0" : "=qm"(result) : "x"(left), "x"(right) : "cc");
    return result != 0;
}

struct Query {
    const SourcePhysicsContactMemory &memory;
    Frame *frame{};

    void at(Word site) const {
        if (frame)
            frame->at(site);
    }

    Word read(Word site, Word address, unsigned size = 4) const {
        at(site);
        return r(memory, address, size);
    }

    template<class Position>
    bool close(Word biped, Position position, __m128 *lanes) const {
        auto &x = lanes[0];
        auto &y = lanes[1];
        auto &z = lanes[2];
        const auto &range = lanes[3];
        auto &square = lanes[4];
        z = scalar(read(0xfa2e0u, biped + 0x38u));
        y = scalar(read(0xfa2e5u, biped + 0x34u));
        x = scalar(read(0xfa2eau, biped + 0x30u));
        at(0xfa2efu);
        if (frame)
            frame->gp[1] = frame->gp[2] * 3u;
        at(0xfa2f2u);
        z = subtract(z, scalar(position(2)));
        at(0xfa2f8u);
        y = subtract(y, scalar(position(1)));
        at(0xfa2feu);
        x = subtract(x, scalar(position(0)));
        at(0xfa304u);
        if (frame)
            frame->gp[1] = frame->gp[4] + frame->gp[1] * 4u + 0x68u;
        at(0xfa308u);
        square = z;
        at(0xfa30bu);
        square = multiply(square, z);
        at(0xfa30fu);
        z = y;
        at(0xfa312u);
        z = multiply(z, y);
        at(0xfa316u);
        y = x;
        at(0xfa319u);
        square = add(square, z);
        at(0xfa31du);
        y = multiply(y, x);
        at(0xfa321u);
        square = add(square, y);
        at(0xfa325u);
        const auto in_range = above(range, square);
        at(0xfa328u);
        return in_range;
    }

    bool has_record(Word biped) const {
        // These register references are only live for the source-ABI caller.
        std::array<Word, 8> locals{};
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame ? frame->gp : locals;
        physics_contact_runtime_detail::Flags local_flags{};
        auto &flags = frame ? frame->flags : local_flags;
        const auto mode = read(0xfa32au, biped + 0x10au, 1u);
        edx = (edx & 0xffffff00u) | mode;
        at(0xfa330u);
        edx = (edx & 0xffffff00u) | flags.right(mode, 2u, 1u, false);
        at(0xfa333u);
        flags.logic(edx & 1u, 1u);
        at(0xfa336u);
        if (flags.zf)
            return false;
        ecx = signed_half(read(0xfa338u, biped + 0x120u, 2u));
        esi = signed_half(read(0xfa33fu, biped + 0x122u, 2u));
        at(0xfa346u);
        ecx = flags.right(ecx, 3u, 4u, false);
        at(0xfa349u);
        esi = flags.plus(esi, biped, 4u);
        at(0xfa34bu);
        edx = flags.logic(0u, 4u);
        at(0xfa34du);
        flags.logic(ecx, 4u);
        at(0xfa34fu);
        if (!ecx)
            return false;
        at(0xfa351u);
        esi = flags.plus(esi, 4u, 4u);
        for (;;) {
            at(0xfa354u);
            ebp = flags.logic(0u, 4u);
            ebp = read(0xfa356u, esi, 2u);
            at(0xfa359u);
            flags.logic(ebp & 0xfff8u, 4u);
            at(0xfa35fu);
            if (!flags.zf)
                return true;
            at(0xfa365u);
            edx = flags.increment(edx, 4u, false);
            at(0xfa366u);
            esi = flags.plus(esi, 8u, 4u);
            at(0xfa369u);
            flags.minus(edx, ecx, 4u);
            at(0xfa36bu);
            if (flags.sf == flags.of)
                return false;
        }
    }
};

void collect_players(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    for (;;) {
        s.store(0xfa219u, esp + 0x10u, ebx);
        s.at(0xfa21du);
        for (;;) {
            s.at(0xfa220u);
            eax = edx + 1u;
            s.at(0xfa223u);
            flags.logic(eax, 4u);
            s.at(0xfa225u);
            if (flags.sf)
                return;
            edi = s.read(0xfa227u, ebp + 0x38u);
            s.at(0xfa22au);
            flags.minus(eax, edi, 4u);
            s.at(0xfa22cu);
            if (flags.sf == flags.of)
                return;
            edx = s.read(0xfa22eu, ebp + 0x48u);
            for (;;) {
                s.at(0xfa231u);
                ecx = eax;
                s.at(0xfa233u);
                ecx = flags.logic(ecx & 31u, 4u);
                s.at(0xfa236u);
                ebx = 1u;
                s.at(0xfa23bu);
                ebx = flags.shift(ebx, ecx, 4u);
                s.at(0xfa23du);
                ecx = eax;
                s.at(0xfa23fu);
                ecx = flags.right(ecx, 5u, 4u, true);
                flags.logic(s.read(0xfa242u, edx + ecx * 4u) & ebx, 4u);
                s.at(0xfa245u);
                if (!flags.zf)
                    break;
                s.at(0xfa24bu);
                eax = flags.increment(eax, 4u, false);
                s.at(0xfa24cu);
                flags.minus(eax, edi, 4u);
                s.at(0xfa24eu);
                if (flags.sf == flags.of) {
                    ebx = s.read(0xfa250u, esp + 0x10u);
                    return;
                }
            }
            s.at(0xfa3a6u);
            flags.minus(eax, none, 4u);
            s.at(0xfa3a9u);
            if (flags.zf) {
                ebx = s.read(0xfa250u, esp + 0x10u);
                return;
            }
            ecx = s.read(0xfa3afu, ebp + 0x24u);
            edx = s.read(0xfa3b2u, ebp + 0x44u);
            s.at(0xfa3b5u);
            ecx = flags.product(ecx, eax);
            s.at(0xfa3b8u);
            ecx = flags.plus(ecx, edx, 4u);
            s.at(0xfa3bau);
            edx = eax;
            s.at(0xfa3bcu);
            if (flags.zf) {
                ebx = s.read(0xfa250u, esp + 0x10u);
                return;
            }
            eax = s.read(0xfa3c2u, ecx + 0x2cu);
            s.at(0xfa3c5u);
            flags.minus(eax, none, 4u);
            ebx = s.read(0xfa3c8u, esp + 0x10u);
            s.at(0xfa3ccu);
            if (!flags.zf)
                break;
        }
        ecx = s.read(0xfa3d2u, object_pool);
        ecx = s.read(0xfa3d8u, ecx + 0x44u);
        s.store(0xfa3dbu, esp + ebx * 4u + 0x28u, eax);
        s.at(0xfa3dfu);
        eax = flags.logic(eax & 0xffffu, 4u);
        s.at(0xfa3e4u);
        eax *= 3u;
        eax = s.read(0xfa3e7u, ecx + eax * 4u + 8u);
        s.at(0xfa3ebu);
        eax = flags.plus(eax, 0x30u, 4u);
        edi = s.read(0xfa3eeu, eax);
        s.at(0xfa3f0u);
        ecx = esi;
        s.store(0xfa3f2u, ecx, edi);
        edi = s.read(0xfa3f4u, eax + 4u);
        eax = s.read(0xfa3f7u, eax + 8u);
        s.store(0xfa3fau, ecx + 4u, edi);
        s.at(0xfa3fdu);
        ebx = flags.increment(ebx, 4u, false);
        s.store(0xfa3feu, ecx + 8u, eax);
        s.at(0xfa401u);
        esi = flags.plus(esi, 0xcu, 4u);
        s.at(0xfa404u);
    }
}

bool scan_bipeds(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0xfa254u);
    flags.logic(ebx, 4u);
    s.at(0xfa256u);
    if (signed_word(ebx) <= 0)
        return false;

    s.at(0xfa25cu);
    const auto scan = ecx = esp + 0x18u;
    s.push_word(0xfa260u, scan);
    s.store(0xfa261u, scan + 0xcu, 0x86868686u);
    s.store(0xfa269u, scan, biped_mask);
    s.at(0xfa271u);
    w(s.memory, s.observe, 0xfa271u, scan + 4u, 1u, 0u);
    s.at(0xfa276u);
    w(s.memory, s.observe, 0xfa276u, scan + 6u, 2u, 0u);
    s.store(0xfa27du, scan + 8u, none);
    s.push_word(0xfa285u, 0xfa28au);
    native_object_scan_detail::run_source_abi(s);
    s.at(0xfa28au);
    flags.logic(eax, 4u);
    s.store(0xfa28cu, esp + 0x14u, eax);
    s.at(0xfa290u);
    if (!eax)
        return false;
    const Query query{s.memory, &s};
    s.xmm[3] = scalar(query.read(0xfa296u, range_squared));
    s.at(0xfa29eu);
    for (;;) {
        s.at(0xfa2a0u);
        flags.logic(ebx, 4u);
        s.store(0xfa2a2u, esp + 0x10u, 0u);
        s.at(0xfa2aau);
        if (signed_word(ebx) > 0) {
            edx = s.read(0xfa2b0u, object_pool);
            edi = s.read(0xfa2b6u, edx + 0x44u);
            s.at(0xfa2b9u);
            edx = flags.logic(0u, 4u);
            s.at(0xfa2bbu);
            for (;;) {
                ecx = s.read(0xfa2c0u, esp + edx * 4u + 0x28u);
                esi = s.read(0xfa2c4u, esp + 0x20u);
                s.at(0xfa2c8u);
                ecx = flags.logic(ecx & 0xffffu, 4u);
                s.at(0xfa2ceu);
                ecx *= 3u;
                ecx = s.read(0xfa2d1u, edi + ecx * 4u + 8u);
                ecx = s.read(0xfa2d5u, ecx + 0x14u);
                s.at(0xfa2d8u);
                flags.minus(ecx, esi, 4u);
                s.at(0xfa2dau);
                const auto point = [&](unsigned axis) { return r(s.memory, esp + ecx * 4u + 0x68u + axis * 4u); };
                if (ecx != esi && query.close(eax, point, s.xmm) && query.has_record(eax))
                    return true;
                ecx = s.read(0xfa36du, esp + 0x10u);
                s.at(0xfa371u);
                ecx = flags.increment(ecx, 4u, false);
                s.at(0xfa372u);
                edx = signed_half(ecx);
                s.at(0xfa375u);
                flags.minus(edx, ebx, 4u);
                s.store(0xfa377u, esp + 0x10u, ecx);
                s.at(0xfa37bu);
                if (flags.sf == flags.of)
                    break;
            }
        }
        s.at(0xfa381u);
        eax = esp + 0x18u;
        s.push_word(0xfa385u, eax);
        s.push_word(0xfa386u, 0xfa38bu);
        native_object_scan_detail::run_source_abi(s);
        s.at(0xfa38bu);
        flags.logic(eax, 4u);
        s.store(0xfa38du, esp + 0x14u, eax);
        s.at(0xfa391u);
        if (!eax)
            return false;
    }
}

bool biped_record_veto(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0xfa200u);
    esp = flags.minus(esp, 0x118u, 4u);
    s.push_word(0xfa206u, ebx);
    s.push_word(0xfa207u, ebp);
    ebp = s.read(0xfa208u, player_pool);
    s.push_word(0xfa20eu, esi);
    s.at(0xfa20fu);
    ebx = flags.logic(0u, 4u);
    s.push_word(0xfa211u, edi);
    s.at(0xfa212u);
    edx = flags.logic(none, 4u);
    s.at(0xfa215u);
    esi = esp + 0x68u;
    collect_players(s);
    const auto veto = scan_bipeds(s);
    if (veto) {
        ecx = s.read(0xfa409u, esp + 0x12cu);
        edx = s.read(0xfa410u, esp + 0x20u);
        edi = s.pop_word(0xfa414u);
        esi = s.pop_word(0xfa415u);
        ebp = s.pop_word(0xfa416u);
        s.store(0xfa417u, ecx, edx);
        s.at(0xfa419u);
        s.set(0, 1u, 1u);
        ebx = s.pop_word(0xfa41bu);
        s.at(0xfa41cu);
        esp = flags.plus(esp, 0x118u, 4u);
        s.finish(0xfa422u, guard_return, 4u);
    } else {
        edi = s.pop_word(0xfa397u);
        esi = s.pop_word(0xfa398u);
        ebp = s.pop_word(0xfa399u);
        s.at(0xfa39au);
        s.set(0, flags.logic(0u, 1u), 1u);
        ebx = s.pop_word(0xfa39cu);
        s.at(0xfa39du);
        esp = flags.plus(esp, 0x118u, 4u);
        s.finish(0xfa3a3u, guard_return, 4u);
    }
    return veto;
}

// This view binds only the local cursor fields used by the native object scan.
class ScanStorage final : public SourcePhysicsContactMemory {
    const SourcePhysicsContactMemory &memory_;
    std::array<std::byte, 16> scan_{};

public:
    static constexpr Word local = 0x100u;

    explicit ScanStorage(const SourcePhysicsContactMemory &memory) : memory_(memory) {
        scan_[0] = std::byte(biped_mask);
    }

    void read(Word address, std::span<std::byte> destination) const override {
        if (address >= local && address - local < scan_.size()) {
            const auto offset = address - local;
            if (destination.size() > scan_.size() - offset)
                throw std::runtime_error("Save biped record cursor read exceeds its local data");
            std::ranges::copy(std::span(scan_).subspan(offset, destination.size()), destination.begin());
        } else {
            memory_.read(address, destination);
        }
    }

    void write(Word address, std::span<const std::byte> source) override {
        if (address < local || address - local >= scan_.size() || source.size() > scan_.size() - (address - local))
            throw std::runtime_error("Save biped record cursor write exceeds its local data");
        std::ranges::copy(source, scan_.begin() + (address - local));
    }
};

struct PlayerPosition {
    Word datum;
    std::array<Word, 3> point;
};

Word body(const SourcePhysicsContactMemory &memory, Word rows, Word datum) {
    return r(memory, rows + (datum & 0xffffu) * 12u + 8u);
}

} // namespace

void native_campaign_save_biped_records_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        biped_record_veto(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

NativeCampaignSaveBipedRecordsStageTu15 native_campaign_save_biped_records_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame s(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    s.load(abi);
    bool veto{};
    try {
        s.push_word(0x22cc53u, diagnostic);
        s.push_word(0x22cc58u, guard_return);
        veto = biped_record_veto(s);
        s.at(guard_return);
        s.flags.logic(s.reg(0, 1u), 1u);
        s.at(0x22cc5fu);
        if (veto) {
            s.at(0x22cc61u);
            s.set(3, s.flags.logic(0u, 1u), 1u);
        }
        s.at(0x22cc63u);
        s.set(0, s.reg(3, 1u), 1u);
        s.gp[3] = s.pop_word(0x22cc65u);
        static_cast<void>(s.pop_word(0x22cc66u));
    } catch (...) {
        abi = s.save();
        throw;
    }
    abi = s.save();
    return veto ? NativeCampaignSaveBipedRecordsStageTu15::biped_record_veto
                : NativeCampaignSaveBipedRecordsStageTu15::safe;
}

std::optional<Word> native_campaign_save_biped_records_datum_tu15(
    const SourcePhysicsContactMemory &memory, NativeTu15PhysicsFrameFp &fp) {
    FpScope scope({fp.control_word, fp.mxcsr});
    std::vector<PlayerPosition> players;
    const auto pool = r(memory, player_pool);
    Word index = none;
    while ((index = native_tu15_data_array_next(memory, pool, signed_word(index + 1u))) != none) {
        const auto stride = r(memory, pool + 0x24u);
        const auto row = r(memory, pool + 0x44u) + stride * index;
        if (!row)
            break;
        const auto datum = r(memory, row + 0x2cu);
        if (datum == none)
            continue;
        const auto rows = r(memory, r(memory, object_pool) + 0x44u);
        const auto unit = body(memory, rows, datum);
        players.push_back({datum, {r(memory, unit + 0x30u), r(memory, unit + 0x34u), r(memory, unit + 0x38u)}});
    }
    if (players.empty())
        return {};

    ScanStorage storage(memory);
    const Query query{memory};
    __m128 lanes[5]{};
    bool has_range = false;
    for (;;) {
        const auto objects = r(memory, object_pool);
        const auto rows = r(memory, objects + 0x44u);
        const auto cursor = r(storage, ScanStorage::local + 6u, 2u);
        const auto biped = native_tu15_scan_objects(storage,
            {{ScanStorage::local}, rows, cursor, r(memory, objects + 0x38u)});
        if (!biped.object) {
            fp.mxcsr = _mm_getcsr();
            return {};
        }
        if (!has_range) {
            lanes[3] = scalar(r(memory, range_squared));
            has_range = true;
        }
        for (const auto &player : players) {
            if (r(memory, body(memory, rows, player.datum) + 0x14u) != biped.datum &&
                query.close(biped.object, [&](unsigned axis) { return player.point[axis]; }, lanes) &&
                query.has_record(biped.object)) {
                fp.mxcsr = _mm_getcsr();
                return biped.datum;
            }
        }
    }
}

} // namespace halo2
