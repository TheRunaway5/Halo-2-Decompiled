#include "halo2/native_campaign_checkpoint_validate_metadata_tu15.hpp"

#include "campaign/native_campaign_cache_build_check_tu15.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

void find_path_separator(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    auto &flags = frame.flags;
    constexpr Word caller_return = 0x12707du;
    if (r(frame.memory, esp, 4u) != caller_return)
        throw std::runtime_error("Checkpoint path search lost its original caller");

    frame.at(0x32baf0u);
    eax = flags.logic(0u, 4u);
    frame.set(0, frame.read(0x32baf2u, esp + 8u, 1u), 1u);
    frame.push_word(0x32baf6u, ebx);
    ebx = eax;
    eax = flags.shift(eax, 8u, 4u);
    edx = frame.read(0x32bafcu, esp + 8u);

    const auto not_found = [&] {
        ebx = frame.pop_word(0x32bb66u);
        eax = flags.logic(0u, 4u);
        frame.finish(0x32bb69u, caller_return);
    };
    // The original reads individual bytes until it reaches a word boundary.
    flags.logic(edx & 3u, 4u);
    while (!flags.zf) {
        frame.set(1, frame.read(0x32bb08u, edx, 1u), 1u);
        edx = flags.plus(edx, 1u, 4u);
        flags.minus(ecx & 255u, ebx & 255u, 1u);
        if (flags.zf) {
            eax = edx - 1u;
            ebx = frame.pop_word(0x32bae3u);
            frame.finish(0x32bae4u, caller_return);
            return;
        }
        flags.logic(ecx & 255u, 1u);
        if (flags.zf) {
            not_found();
            return;
        }
        flags.logic(edx & 3u, 4u);
    }

    ebx = flags.logic(ebx | eax, 4u);
    frame.push_word(0x32bb1fu, edi);
    eax = ebx;
    ebx = flags.shift(ebx, 16u, 4u);
    frame.push_word(0x32bb25u, esi);
    ebx = flags.logic(ebx | eax, 4u);
    const auto restore_word_scan = [&](Word saved_esi, Word saved_edi) {
        esi = frame.pop_word(saved_esi);
        edi = frame.pop_word(saved_edi);
    };
    constexpr Word bias = 0x7efefeffu, byte_edges = 0x81010100u;
    constexpr std::array<Word, 4> match_esi{0x32bbaau, 0x32bba3u, 0x32bb9cu, 0x32bb92u};
    constexpr std::array<Word, 4> match_edi{0x32bbabu, 0x32bba4u, 0x32bb9du, 0x32bb93u};
    constexpr std::array<Word, 4> match_ebx{0x32bbacu, 0x32bba5u, 0x32bb9eu, 0x32bb97u};
    constexpr std::array<Word, 4> match_return{0x32bbadu, 0x32bba6u, 0x32bb9fu, 0x32bb98u};

    for (;;) {
        const auto word = frame.read(0x32bb28u, edx);
        const auto masked = word ^ ebx;
        esi = word + bias;
        edi = masked + bias;
        edx = flags.plus(edx, 4u, 4u);
        ecx = flags.logic((~masked ^ edi) & byte_edges, 4u);
        eax = ~word ^ esi;
        if (!flags.zf) {
            eax = frame.read(0x32bb6au, edx - 4u);
            for (unsigned byte = 0; byte < 4; ++byte) {
                if (byte == 2) eax = flags.right(eax, 16u, 4u, false);
                const auto current = eax >> ((byte & 1u) * 8u) & 255u;
                flags.minus(current, ebx & 255u, 1u);
                if (flags.zf) {
                    eax = edx - 4u + byte;
                    restore_word_scan(match_esi[byte], match_edi[byte]);
                    ebx = frame.pop_word(match_ebx[byte]);
                    frame.finish(match_return[byte], caller_return);
                    return;
                }
                flags.logic(current, 1u);
                if (flags.zf) {
                    restore_word_scan(0x32bb64u, 0x32bb65u);
                    not_found();
                    return;
                }
            }
            continue;
        }
        eax = flags.logic(eax & byte_edges, 4u);
        if (flags.zf) continue;
        eax = flags.logic(eax & 0x01010100u, 4u);
        if (flags.zf && flags.logic(esi & 0x80000000u, 4u)) {
            esi &= 0x80000000u;
            continue;
        }
        restore_word_scan(0x32bb64u, 0x32bb65u);
        not_found();
        return;
    }
}

bool validate_metadata(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    frame.at(0x127033u);
    esi = eax;
    frame.at(0x127035u);
    eax = esi + 0x108u;
    frame.push_word(0x12703bu, eax);
    frame.at(0x12703cu);
    frame.set(3, frame.flags.logic(0u, 1u), 1u);
    frame.push_word(0x12703eu, 0x127043u);
    native_campaign_cache_build_check_tu15::check_build(frame);
    frame.at(0x127043u);
    frame.flags.logic(eax & 0xffu, 1u);
    frame.at(0x127045u);
    if (frame.flags.zf) return false;

    ecx = frame.read(0x127047u, esi);
    frame.flags.minus(ecx, frame.read(0x127049u, 0x4f295cu), 4u);
    frame.at(0x12704fu);
    if (!frame.flags.zf) return false;

    edx = frame.read(0x127051u, esi + 4u);
    frame.flags.minus(edx, frame.read(0x127054u, 0x4f2950u), 4u);
    frame.at(0x12705au);
    if (!frame.flags.zf) return false;

    frame.at(0x12705cu);
    edx = esi + 8u;
    frame.at(0x12705fu);
    eax = edx;
    frame.push_word(0x127061u, edi);
    frame.at(0x127062u);
    edi = eax + 1u;
    do {
        frame.set(1, frame.read(0x127065u, eax, 1u), 1u);
        frame.at(0x127067u);
        eax = frame.flags.increment(eax, 4u, false);
        frame.at(0x127068u);
        frame.flags.logic(ecx & 0xffu, 1u);
        frame.at(0x12706au);
    } while (!frame.flags.zf);
    frame.at(0x12706cu);
    eax = frame.flags.minus(eax, edi, 4u);
    frame.store(0x12706eu, esp + 0xcu, eax);
    edi = frame.pop_word(0x127072u);
    frame.at(0x127073u);
    if (frame.flags.zf) return false;

    frame.push_word(0x127075u, '\\');
    frame.push_word(0x127077u, edx);
    frame.push_word(0x127078u, 0x12707du);
    find_path_separator(frame);
    frame.at(0x12707du);
    esp = frame.flags.plus(esp, 8u, 4u);
    frame.at(0x127080u);
    frame.flags.logic(eax, 4u);
    frame.at(0x127082u);
    if (frame.flags.zf) return false;

    frame.at(0x127084u);
    esi = frame.flags.plus(esi, 0x130u, 4u);
    frame.push_word(0x12708au, esi);
    frame.call(0x12708bu, 0x13ac60u, 0x127090u, 4u);
    frame.at(0x127090u);
    frame.flags.logic(eax & 0xffu, 1u);
    frame.at(0x127092u);
    frame.set(0, 1u, 1u);
    frame.at(0x127094u);
    return !frame.flags.zf;
}

bool same_string(const SourcePhysicsContactMemory &memory, Word left, Word right) {
    for (Word offset = 0;; ++offset) {
        const auto byte = r(memory, left + offset, 1u);
        if (byte != r(memory, right + offset, 1u)) return false;
        if (!byte) return true;
    }
}

} // namespace

bool native_campaign_checkpoint_saved_options_valid_tu15(const SourcePhysicsContactMemory &memory, Word options) {
    const auto mode = r(memory, options, 4u);
    const auto startup = r(memory, options + 4u, 1u);
    const auto rate = r(memory, options + 6u, 2u);
    if (mode >= 6u || startup >= 6u || !rate || rate > 300u || !r(memory, options + 0x1cu, 1u) ||
        r(memory, options + 0x120u, 2u) >= 16u)
        return false;

    constexpr unsigned capacity = 16;
    constexpr Word members_offset = 0x26cu;
    constexpr Word participants_offset = 0x2d4u, participant_stride = 0xe4u;
    constexpr Word empty_identity = 0x44a088u;
    const auto members = r(memory, options + 0x268u, 4u);
    const auto member = [&](unsigned i) { return options + members_offset + i * 6u; };
    const auto participant = [&](unsigned i) { return options + participants_offset + i * participant_stride; };
    const auto compare = [&](Word a, Word b, unsigned bytes) {
        std::array<std::byte, 12> left{}, right{};
        memory.read(a, std::span(left).first(bytes));
        memory.read(b, std::span(right).first(bytes));
        return left == right;
    };

    bool valid = !(members & 0xffff0000u);
    for (unsigned i = 0; valid && i < capacity; ++i) {
        if (!(members & (1u << i))) continue;
        for (unsigned j = i + 1; valid && j < capacity; ++j)
            if (members & (1u << j)) valid = !compare(member(i), member(j), 6u);
    }

    unsigned participants = 0;
    for (unsigned i = 0; i < capacity; ++i) {
        const auto row = participant(i);
        if (!r(memory, row, 1u)) continue;
        ++participants;
        const auto identity = row + 0xeu;
        valid = valid && r(memory, row + 2u, 2u) < 4u && !compare(identity, empty_identity, 12u);
        for (unsigned j = i + 1; valid && j < capacity; ++j) {
            const auto other = participant(j);
            if (r(memory, other, 1u)) valid = !compare(identity, other + 0xeu, 12u);
        }

        const auto owner = row + 8u;
        if (r(memory, row + 1u, 1u)) {
            valid = valid && compare(owner, empty_identity, 6u);
        } else if (valid) {
            bool found = false;
            for (unsigned j = 0; !found && j < capacity; ++j)
                if (members & (1u << j)) found = compare(owner, member(j), 6u);
            valid = found;
        }
    }

    if (!valid || !mode) return false;
    if (mode >= 4u) return true;
    if (mode == 1u) {
        const auto difficulty = r(memory, options + 0x12au, 2u);
        const auto cooperative = r(memory, options + 0x12cu, 1u);
        if (difficulty >= 4u || participants != (cooperative ? 2u : 1u)) return false;
    } else if (!participants) {
        return false;
    }
    return r(memory, options + 0x2ccu, 1u) != 0;
}

bool native_campaign_checkpoint_options_match_tu15(const SourcePhysicsContactMemory &memory, Word current, Word saved) {
    if (!same_string(memory, current + 0x1cu, saved + 0x1cu)) return false;
    const auto mode = r(memory, current, 4u);
    if (mode != r(memory, saved, 4u) || r(memory, current + 6u, 2u) != r(memory, saved + 6u, 2u))
        return false;

    const auto local_member_mask = [&](Word options) {
        if (!r(memory, options + 0x2ccu, 1u)) return 0u;
        std::array<std::byte, 6> local{};
        memory.read(options + 0x2cdu, local);
        Word mask = 0;
        for (unsigned i = 0; i < 16; ++i) {
            const auto row = options + 0x2d4u + i * 0xe4u;
            if (!r(memory, row, 1u) || r(memory, row + 1u, 1u)) continue;
            std::array<std::byte, 6> owner{};
            memory.read(row + 8u, owner);
            if (owner == local) mask |= 1u << (r(memory, row + 2u, 1u) & 31u);
        }
        return mask;
    };
    if (local_member_mask(current) != local_member_mask(saved)) return false;

    if (mode == 1u) {
        return r(memory, current + 0x12cu, 1u) == r(memory, saved + 0x12cu, 1u) &&
               r(memory, current + 0x12au, 2u) == r(memory, saved + 0x12au, 2u);
    }
    if (mode == 2u) {
        std::array<std::byte, 0x130> current_variant{}, saved_variant{};
        memory.read(current + 0x134u, current_variant);
        memory.read(saved + 0x134u, saved_variant);
        return current_variant == saved_variant;
    }
    return true;
}

void native_campaign_checkpoint_validate_metadata_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    const auto caller = r(memory, abi.gp[4], 4u);
    if (caller != 0x126bf2u && caller != 0x1270afu)
        throw std::runtime_error("Checkpoint metadata validation requires an original durable loader caller");

    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        frame.push_word(0x127030u, frame.gp[1]);
        frame.push_word(0x127031u, frame.gp[3]);
        frame.push_word(0x127032u, frame.gp[6]);
        if (!validate_metadata(frame)) {
            frame.at(0x127096u);
            frame.set(0, frame.gp[3] & 0xffu, 1u);
        }
        frame.gp[6] = frame.pop_word(0x127098u);
        frame.gp[3] = frame.pop_word(0x127099u);
        frame.gp[1] = frame.pop_word(0x12709au);
        frame.finish(0x12709bu, caller);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

bool native_campaign_checkpoint_metadata_matches_tu15(const SourcePhysicsContactMemory &memory,
    Word current, Word saved) {
    if (!same_string(memory, saved + 0x108u, r(memory, 0x44892cu, 4u)) ||
        r(memory, saved, 4u) != r(memory, 0x4f295cu, 4u) ||
        r(memory, saved + 4u, 4u) != r(memory, 0x4f2950u, 4u))
        return false;

    bool has_separator = false;
    for (Word offset = 8u;; ++offset) {
        const auto byte = r(memory, saved + offset, 1u);
        if (!byte) break;
        has_separator |= byte == '\\';
    }
    return has_separator && native_campaign_checkpoint_saved_options_valid_tu15(memory, saved + 0x130u) &&
           same_string(memory, current + 8u, saved + 8u) &&
           r(memory, current + 0x128u, 4u) == r(memory, saved + 0x128u, 4u) &&
           native_campaign_checkpoint_options_match_tu15(memory, current + 0x130u, saved + 0x130u) &&
           r(memory, current + 0x1248u, 2u) == r(memory, saved + 0x1248u, 2u);
}

} // namespace halo2
