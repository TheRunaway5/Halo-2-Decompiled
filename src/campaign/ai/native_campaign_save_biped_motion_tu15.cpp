#include "halo2/native_campaign_save_biped_motion_tu15.hpp"

#include "halo2/native_tu15_data_array_iteration.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word player_pool = 0x4f54f4u;
constexpr Word object_pool = 0x4ecbd0u;
constexpr Word diagnostic = 0x47c914u;
constexpr Word motion_return = 0x22cc4fu;
constexpr Word none = 0xffffffffu;
constexpr Word biped_mask = 2u;
constexpr Word max_units = 16u;
constexpr Word range_squared = 0x4500b8u;
constexpr Word speed_squared = 0x46a0d0u;

std::int32_t signed_word(Word value) {
    return std::bit_cast<std::int32_t>(value);
}

__m128 scalar(Word bits) {
    return _mm_castsi128_ps(_mm_cvtsi32_si128(signed_word(bits)));
}

__m128 add_scalar(__m128 left, __m128 right) {
    asm volatile("addss %1,%0" : "+x"(left) : "x"(right));
    return left;
}

__m128 subtract_scalar(__m128 left, __m128 right) {
    asm volatile("subss %1,%0" : "+x"(left) : "x"(right));
    return left;
}

__m128 multiply_scalar(__m128 left, __m128 right) {
    asm volatile("mulss %1,%0" : "+x"(left) : "x"(right));
    return left;
}

bool above(__m128 left, __m128 right) {
    unsigned char result;
    asm volatile("comiss %2,%1; seta %0" : "=qm"(result) : "x"(left), "x"(right) : "cc");
    return result != 0;
}

bool above_or_equal(__m128 left, __m128 right) {
    unsigned char result;
    asm volatile("comiss %2,%1; setae %0" : "=qm"(result) : "x"(left), "x"(right) : "cc");
    return result != 0;
}

struct MotionArithmetic {
    const SourcePhysicsContactMemory &memory;
    Frame *frame{};

    void at(Word site) const {
        if (frame)
            frame->at(site);
    }

    __m128 load(Word site, Word address) const {
        at(site);
        return scalar(r(memory, address, 4));
    }

    template<class Position>
    bool veto(Word biped, Position position, __m128 *lanes) const {
        auto &x = lanes[0];
        auto &y = lanes[1];
        auto &z = lanes[2];
        const auto &range = lanes[3];
        const auto &speed = lanes[4];
        auto &square = lanes[5];
        z = load(0xfa09au, biped + 0x38u);
        y = load(0xfa09fu, biped + 0x34u);
        x = load(0xfa0a4u, biped + 0x30u);
        at(0xfa0a9u);
        if (frame)
            frame->gp[1] = frame->gp[2] * 3u;
        at(0xfa0acu);
        z = subtract_scalar(z, scalar(position(2)));
        at(0xfa0b2u);
        y = subtract_scalar(y, scalar(position(1)));
        at(0xfa0b8u);
        x = subtract_scalar(x, scalar(position(0)));
        at(0xfa0beu);
        if (frame)
            frame->gp[1] = frame->gp[4] + frame->gp[1] * 4u + 0x64u;

        // The source adds the Z and Y squares first in both reductions.
        at(0xfa0c2u);
        square = z;
        at(0xfa0c5u);
        square = multiply_scalar(square, z);
        at(0xfa0c9u);
        z = y;
        at(0xfa0ccu);
        z = multiply_scalar(z, y);
        at(0xfa0d0u);
        y = x;
        at(0xfa0d3u);
        square = add_scalar(square, z);
        at(0xfa0d7u);
        y = multiply_scalar(y, x);
        at(0xfa0dbu);
        square = add_scalar(square, y);
        at(0xfa0dfu);
        const auto in_range = above(range, square);
        at(0xfa0e2u);
        if (!in_range)
            return false;

        z = load(0xfa0e4u, biped + 0x88u);
        y = load(0xfa0ecu, biped + 0x8cu);
        x = load(0xfa0f4u, biped + 0x90u);
        at(0xfa0fcu);
        square = z;
        at(0xfa0ffu);
        square = multiply_scalar(square, z);
        at(0xfa103u);
        z = y;
        at(0xfa106u);
        z = multiply_scalar(z, y);
        at(0xfa10au);
        y = x;
        at(0xfa10du);
        square = add_scalar(square, z);
        at(0xfa111u);
        y = multiply_scalar(y, x);
        at(0xfa115u);
        square = add_scalar(square, y);
        at(0xfa119u);
        const auto moving = above_or_equal(square, speed);
        at(0xfa11cu);
        return moving;
    }
};

void collect_player_units(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    for (;;) {
        s.at(0xf9fe0u);
        eax = esi + 1u;
        s.at(0xf9fe3u);
        flags.logic(eax, 4);
        s.at(0xf9fe5u);
        if (flags.sf)
            return;
        esi = s.read(0xf9fe7u, ebp + 0x38u);
        s.at(0xf9feau);
        flags.minus(eax, esi, 4);
        s.at(0xf9fecu);
        if (flags.sf == flags.of)
            return;
        edx = s.read(0xf9feeu, ebp + 0x48u);
        for (;;) {
            s.at(0xf9ff1u);
            ecx = eax;
            s.at(0xf9ff3u);
            ecx = flags.logic(ecx & 31u, 4);
            s.at(0xf9ff6u);
            ebp = 1u;
            s.at(0xf9ffbu);
            ebp = flags.shift(ebp, ecx, 4);
            s.at(0xf9ffdu);
            ecx = eax;
            s.at(0xf9fffu);
            ecx = flags.right(ecx, 5u, 4, true);
            flags.logic(s.read(0xfa002u, edx + ecx * 4u) & ebp, 4);
            s.at(0xfa005u);
            if (!flags.zf)
                break;
            s.at(0xfa00bu);
            eax = flags.increment(eax, 4, false);
            s.at(0xfa00cu);
            flags.minus(eax, esi, 4);
            s.at(0xfa00eu);
            if (flags.sf == flags.of)
                return;
        }
        s.at(0xfa153u);
        flags.minus(eax, none, 4);
        s.at(0xfa156u);
        if (flags.zf)
            return;
        ebp = s.read(0xfa15cu, player_pool);
        ecx = s.read(0xfa162u, ebp + 0x24u);
        edx = s.read(0xfa165u, ebp + 0x44u);
        s.at(0xfa168u);
        ecx = flags.product(ecx, eax);
        s.at(0xfa16bu);
        ecx = flags.plus(ecx, edx, 4);
        s.at(0xfa16du);
        esi = eax;
        s.at(0xfa16fu);
        if (flags.zf)
            return;
        s.at(0xfa175u);
        flags.minus(ebx, max_units, 4);
        s.at(0xfa178u);
        if (flags.sf == flags.of)
            return;
        eax = s.read(0xfa17eu, ecx + 0x2cu);
        s.at(0xfa181u);
        flags.minus(eax, none, 4);
        s.at(0xfa184u);
        if (flags.zf)
            continue;
        edx = s.read(0xfa18au, object_pool);
        edx = s.read(0xfa190u, edx + 0x44u);
        s.at(0xfa193u);
        eax = flags.logic(eax & 0xffffu, 4);
        s.at(0xfa198u);
        eax *= 3u;
        eax = s.read(0xfa19bu, edx + eax * 4u + 8u);
        flags.minus(s.read(0xfa19fu, eax + 0x14u), none, 4);
        s.at(0xfa1a3u);
        if (!flags.zf)
            continue;
        eax = s.read(0xfa1a9u, ecx + 0x2cu);
        s.store(0xfa1acu, esp + ebx * 4u + 0x24u, eax);
        s.at(0xfa1b0u);
        eax = flags.logic(eax & 0xffffu, 4);
        s.at(0xfa1b5u);
        ecx = eax * 3u;
        edx = s.read(0xfa1b8u, edx + ecx * 4u + 8u);
        s.at(0xfa1bcu);
        edx = flags.plus(edx, 0x30u, 4);
        ecx = s.read(0xfa1bfu, edx);
        s.at(0xfa1c1u);
        eax = edi;
        s.store(0xfa1c3u, eax, ecx);
        ecx = s.read(0xfa1c5u, edx + 4u);
        edx = s.read(0xfa1c8u, edx + 8u);
        s.store(0xfa1cbu, eax + 4u, ecx);
        s.at(0xfa1ceu);
        ebx = flags.increment(ebx, 4, false);
        s.store(0xfa1cfu, eax + 8u, edx);
        s.at(0xfa1d2u);
        edi = flags.plus(edi, 0xcu, 4);
        s.at(0xfa1d5u);
    }
}

bool scan_moving_bipeds(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0xfa010u);
    flags.logic(ebx, 4);
    s.at(0xfa012u);
    if (signed_word(ebx) <= 0)
        return false;

    s.at(0xfa018u);
    const auto scan = eax = esp + 0x14u;
    s.push_word(0xfa01cu, scan);
    s.store(0xfa01du, scan + 0xcu, 0x86868686u);
    s.store(0xfa025u, scan, biped_mask);
    s.at(0xfa02du);
    w(s.memory, s.observe, 0xfa02du, scan + 4u, 1u, 0u);
    s.at(0xfa032u);
    w(s.memory, s.observe, 0xfa032u, scan + 6u, 2u, 0u);
    s.store(0xfa039u, scan + 8u, none);
    s.push_word(0xfa041u, 0xfa046u);
    native_object_scan_detail::run_source_abi(s);
    s.at(0xfa046u);
    flags.logic(eax, 4);
    s.store(0xfa048u, esp + 0x10u, eax);
    s.at(0xfa04cu);
    if (!eax)
        return false;

    const MotionArithmetic math{s.memory, &s};
    s.xmm[3] = math.load(0xfa052u, range_squared);
    s.xmm[4] = math.load(0xfa05au, speed_squared);
    for (;;) {
        s.at(0xfa062u);
        ebp = flags.logic(0u, 4);
        s.at(0xfa064u);
        flags.logic(ebx, 4);
        s.at(0xfa066u);
        if (signed_word(ebx) > 0) {
            ecx = s.read(0xfa06cu, object_pool);
            esi = s.read(0xfa072u, ecx + 0x44u);
            edi = s.read(0xfa075u, esp + 0x1cu);
            s.at(0xfa079u);
            edx = flags.logic(0u, 4);
            s.at(0xfa07bu);
            for (;;) {
                ecx = s.read(0xfa080u, esp + edx * 4u + 0x24u);
                s.at(0xfa084u);
                ecx = flags.logic(ecx & 0xffffu, 4);
                s.at(0xfa08au);
                ecx *= 3u;
                ecx = s.read(0xfa08du, esi + ecx * 4u + 8u);
                const auto attachment = s.read(0xfa091u, ecx + 0x14u);
                flags.minus(attachment, edi, 4);
                s.at(0xfa094u);
                const auto position = [&](unsigned axis) { return r(s.memory, esp + ecx * 4u + 0x64u + axis * 4u, 4); };
                if (attachment != edi && math.veto(eax, position, s.xmm))
                    return true;
                s.at(0xfa122u);
                ebp = flags.increment(ebp, 2, false) | (ebp & 0xffff0000u);
                s.at(0xfa123u);
                edx = std::bit_cast<std::int16_t>(std::uint16_t(ebp));
                s.at(0xfa126u);
                flags.minus(edx, ebx, 4);
                s.at(0xfa128u);
                if (flags.sf == flags.of)
                    break;
            }
        }
        s.at(0xfa12eu);
        edx = esp + 0x14u;
        s.push_word(0xfa132u, edx);
        s.push_word(0xfa133u, 0xfa138u);
        native_object_scan_detail::run_source_abi(s);
        s.at(0xfa138u);
        flags.logic(eax, 4);
        s.store(0xfa13au, esp + 0x10u, eax);
        s.at(0xfa13eu);
        if (!eax)
            return false;
    }
}

bool moving_biped_veto(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0xf9fc0u);
    esp = flags.minus(esp, 0x114u, 4);
    s.push_word(0xf9fc6u, ebx);
    s.push_word(0xf9fc7u, ebp);
    ebp = s.read(0xf9fc8u, player_pool);
    s.push_word(0xf9fceu, esi);
    s.push_word(0xf9fcfu, edi);
    s.at(0xf9fd0u);
    ebx = flags.logic(0u, 4);
    s.at(0xf9fd2u);
    esi = flags.logic(none, 4);
    s.at(0xf9fd5u);
    edi = esp + 0x64u;
    s.at(0xf9fd9u);
    collect_player_units(s);
    const auto veto = scan_moving_bipeds(s);
    if (veto) {
        eax = s.read(0xfa1dau, esp + 0x128u);
        s.store(0xfa1e1u, eax, edi);
    }
    const auto epilogue = veto ? 0xfa1e3u : 0xfa144u;
    edi = s.pop_word(epilogue);
    esi = s.pop_word(epilogue + 1u);
    ebp = s.pop_word(epilogue + 2u);
    s.at(epilogue + 3u);
    s.set(0, veto ? 1u : flags.logic(0u, 1u), 1u);
    ebx = s.pop_word(epilogue + 5u);
    s.at(epilogue + 6u);
    esp = flags.plus(esp, 0x114u, 4);
    s.finish(epilogue + 12u, motion_return, 4u);
    return veto;
}

// BCEE0's cursor is local to the typed call. The retained object table has
// read authority, and the iterator can write only its own four fields.
class MotionScanStorage final : public SourcePhysicsContactMemory {
    const SourcePhysicsContactMemory &memory_;
    std::array<std::byte, 16> scan_{};

public:
    static constexpr Word local = 0x100u;

    explicit MotionScanStorage(const SourcePhysicsContactMemory &memory) : memory_(memory) {
        scan_[0] = std::byte(biped_mask);
    }

    void read(Word address, std::span<std::byte> out) const override {
        if (address >= local && address - local < scan_.size()) {
            const auto offset = address - local;
            if (out.size() > scan_.size() - offset)
                throw std::runtime_error("Biped scanner read beyond its typed cursor");
            std::ranges::copy(std::span(scan_).subspan(offset, out.size()), out.begin());
        } else {
            memory_.read(address, out);
        }
    }

    void write(Word address, std::span<const std::byte> data) override {
        if (address < local || address - local >= scan_.size() || data.size() > scan_.size() - (address - local))
            throw std::runtime_error("Biped scanner wrote outside its typed cursor");
        std::ranges::copy(data, scan_.begin() + (address - local));
    }
};

struct UnitLocation {
    Word datum;
    std::array<Word, 3> position;
};

Word object_body(const SourcePhysicsContactMemory &memory, Word rows, Word datum) {
    return r(memory, rows + (datum & 0xffffu) * 12u + 8u, 4);
}

std::array<Word, 3> position(const SourcePhysicsContactMemory &memory, Word body) {
    return {r(memory, body + 0x30u, 4), r(memory, body + 0x34u, 4), r(memory, body + 0x38u, 4)};
}

} // namespace

void native_campaign_save_biped_motion_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        moving_biped_veto(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

NativeCampaignSaveBipedMotionStageTu15 native_campaign_save_biped_motion_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame s(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    s.load(abi);
    bool veto{};
    try {
        s.push_word(0x22cc45u, diagnostic);
        s.push_word(0x22cc4au, motion_return);
        veto = moving_biped_veto(s);
        s.at(motion_return);
        s.flags.logic(s.reg(0, 1u), 1u);
        s.at(0x22cc51u);
        if (veto) {
            s.at(0x22cc61u);
            s.set(3, s.flags.logic(0u, 1u), 1u);
            s.at(0x22cc63u);
            s.set(0, s.reg(3, 1u), 1u);
            s.gp[3] = s.pop_word(0x22cc65u);
            static_cast<void>(s.pop_word(0x22cc66u));
        }
    } catch (...) {
        abi = s.save();
        throw;
    }
    abi = s.save();
    return veto ? NativeCampaignSaveBipedMotionStageTu15::moving_biped_veto
                : NativeCampaignSaveBipedMotionStageTu15::next_safety_pending;
}

std::optional<Word> native_campaign_save_biped_motion_datum_tu15(
    const SourcePhysicsContactMemory &memory, NativeTu15PhysicsFrameFp &fp) {
    FpScope controls({fp.control_word, fp.mxcsr});
    std::array<UnitLocation, max_units> units{};
    unsigned count = 0;
    auto players = r(memory, player_pool, 4);
    Word slot = none;
    while ((slot = native_tu15_data_array_next(memory, players, signed_word(slot + 1u))) != none) {
        players = r(memory, player_pool, 4);
        const auto row = r(memory, players + 0x44u, 4) + r(memory, players + 0x24u, 4) * slot;
        if (!row || count == units.size())
            break;
        const auto datum = r(memory, row + 0x2cu, 4);
        if (datum == none)
            continue;
        const auto rows = r(memory, r(memory, object_pool, 4) + 0x44u, 4);
        const auto body = object_body(memory, rows, datum);
        if (r(memory, body + 0x14u, 4) == none)
            units[count++] = {datum, position(memory, body)};
    }
    if (!count)
        return {};

    MotionScanStorage storage(memory);
    const MotionArithmetic math{memory};
    __m128 lanes[6]{};
    bool initialized = false;
    std::optional<Word> selected;
    for (;;) {
        const auto pool = r(memory, object_pool, 4);
        const auto rows = r(memory, pool + 0x44u, 4);
        const auto cursor = r(storage, MotionScanStorage::local + 6u, 2);
        const auto biped = native_tu15_scan_objects(storage,
            {{MotionScanStorage::local}, rows, cursor, r(memory, pool + 0x38u, 4)});
        if (!biped.object)
            break;
        if (!initialized) {
            lanes[3] = math.load(0xfa052u, range_squared);
            lanes[4] = math.load(0xfa05au, speed_squared);
            initialized = true;
        }
        for (const auto &unit : std::span(units).first(count)) {
            const auto body = object_body(memory, rows, unit.datum);
            if (r(memory, body + 0x14u, 4) != biped.datum &&
                math.veto(biped.object, [&](unsigned axis) { return unit.position[axis]; }, lanes)) {
                selected = biped.datum;
                break;
            }
        }
        if (selected)
            break;
    }
    fp.mxcsr = _mm_getcsr();
    return selected;
}

} // namespace halo2
