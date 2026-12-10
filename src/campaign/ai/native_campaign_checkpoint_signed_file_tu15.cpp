#include "halo2/native_campaign_checkpoint_signed_file_tu15.hpp"

#include "audio/native_tu15_sound_x87_primitives.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word header_destination = 0x00u;
constexpr Word header_bytes = 0x04u;
constexpr Word payload_destination = 0x08u;
constexpr Word payload_bytes = 0x0cu;
constexpr Word file = 0x10u;
constexpr Word transferred = 0x14u;
constexpr Word signature = 0x18u;
constexpr Word state = 0x1cu;
constexpr Word key_mode = 0x20u;
constexpr Word phase = 0x21u;
constexpr Word invalid = 0xffffffffu;
constexpr Word local_bytes = 0x2cu;
constexpr Word worker_join = 0x1ab3d0u;

void fild(Frame &s, Word site, Word address) {
    s.fp.push(static_cast<long double>(std::bit_cast<std::int32_t>(s.read(site, address))));
}

void add_unsigned_correction(Frame &s, Word site) {
    const auto correction = s.read(site, 0x46a0c8u);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto &value = s.fp.st(0);
    asm volatile("fldt %0\n\tfadds %1\n\tfstpt %0" : "+m"(value) : "m"(correction) : "st");
#else
    throw std::runtime_error("Checkpoint signed read requires native x87 correction");
#endif
}

void divide_progress(Frame &s, Word site, Word address) {
    const auto total = s.read(site, address);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto &value = s.fp.st(0);
    asm volatile("fldt %0\n\tfdivs %1\n\tfstpt %0" : "+m"(value) : "m"(total) : "st");
#else
    throw std::runtime_error("Checkpoint signed read requires native x87 progress division");
#endif
}

void spill(Frame &s, Word site, Word address) {
    s.at(site);
    const auto value = native_sound_x87_detail::single_spill(s.fp.st(0), s.fp.status);
    if (!s.observe) {
        w(s.memory, {}, site, address, 4u, value);
        s.fp.pop();
        return;
    }
    w(s.memory, [&](const auto &store) { s.fp.pop(); s.observe(store); }, site, address, 4u, value);
}

void finish_request(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    ebx = s.read(0x2b75b8u, ebx + signature);
    s.at(0x2b75bbu);
    s.flags.minus(ebx, invalid, 4u);
    s.at(0x2b75beu);
    if (!s.flags.zf) {
        s.push_word(0x2b75c0u, 0u);
        s.push_word(0x2b75c2u, ebx);
        s.call(0x2b75c3u, 0x2e0847u, 0x2b75c8u, 8u);
    }
    edi = s.pop_word(0x2b75c8u);
    esi = s.pop_word(0x2b75c9u);
    ebp = s.pop_word(0x2b75cau);
    s.at(0x2b75cbu);
    eax = 1u;
    ebx = s.pop_word(0x2b75d0u);
    s.at(0x2b75d1u);
    esp = s.flags.plus(esp, local_bytes, 4u);
    s.finish(0x2b75d4u, worker_join, 12u);
}

void close_request(Frame &s) {
    auto &eax = s.gp[0];
    eax = s.read(0x2b75aau, s.gp[3] + file);
    s.at(0x2b75adu);
    s.flags.minus(eax, invalid, 4u);
    s.at(0x2b75b0u);
    if (!s.flags.zf) {
        s.push_word(0x2b75b2u, eax);
        s.call(0x2b75b3u, 0x2dbe2au, 0x2b75b8u, 4u);
    }
    finish_request(s);
}

void open_checkpoint(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0x2b76d0u, 0u);
    s.push_word(0x2b76d2u, 0u);
    s.push_word(0x2b76d4u, 4u);
    s.push_word(0x2b76d6u, 0u);
    s.push_word(0x2b76d8u, 0u);
    s.push_word(0x2b76dau, 0x80000000u);
    s.at(0x2b76dfu);
    eax = s.flags.plus(eax, 8u, 4u);
    s.push_word(0x2b76e2u, eax);
    s.call(0x2b76e3u, 0x2dc640u, 0x2b76e8u, 28u);
}

bool read_header(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x2b76e8u);
    s.flags.minus(eax, invalid, 4u);
    s.store(0x2b76ebu, ebx + file, eax);
    s.at(0x2b76eeu);
    if (s.flags.zf)
        return false;

    edx = s.read(0x2b76f4u, ebx + header_bytes);
    s.push_word(0x2b76f7u, 0u);
    s.at(0x2b76f9u);
    ecx = esp + 0x48u;
    s.push_word(0x2b76fdu, ecx);
    ecx = s.read(0x2b76feu, ebx + header_destination);
    s.push_word(0x2b7700u, edx);
    s.push_word(0x2b7701u, ecx);
    s.push_word(0x2b7702u, eax);
    s.call(0x2b7703u, 0x2dc131u, 0x2b7708u, 20u);
    return true;
}

bool header_admitted(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x2b7708u);
    s.flags.logic(eax, 4u);
    s.at(0x2b770au);
    if (s.flags.zf)
        return false;

    edx = s.read(0x2b7710u, esp + 0x44u);
    s.flags.minus(edx, s.read(0x2b7714u, ebx + header_bytes), 4u);
    s.at(0x2b7717u);
    return s.flags.zf;
}

bool start_signature(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.set(1, s.read(0x2b771du, ebx + key_mode, 1u), 1u);
    s.at(0x2b7720u);
    eax = s.flags.logic(0u, 4u);
    s.at(0x2b7722u);
    s.flags.logic(ecx & 0xffu, 1u);
    s.at(0x2b7724u);
    s.set(0, !s.flags.zf, 1u);
    s.push_word(0x2b7727u, eax);
    s.call(0x2b7728u, 0x2e07e5u, 0x2b772du, 4u);
    s.at(0x2b772du);
    s.flags.minus(eax, invalid, 4u);
    s.store(0x2b7730u, ebx + signature, eax);
    s.at(0x2b7733u);
    if (s.flags.zf)
        return false;

    ecx = s.read(0x2b7739u, ebx + header_bytes);
    s.at(0x2b773cu);
    s.flags.logic(ecx, 4u);
    s.at(0x2b773eu);
    if (!s.flags.zf) {
        s.push_word(0x2b7740u, ecx);
        ecx = s.read(0x2b7741u, ebx + header_destination);
        s.push_word(0x2b7743u, ecx);
        s.push_word(0x2b7744u, eax);
        s.call(0x2b7745u, 0x2e07f9u, 0x2b774au, 12u);
        s.at(0x2b774au);
        s.flags.logic(eax, 4u);
        s.at(0x2b774cu);
        if (!s.flags.zf)
            return false;
    }
    return true;
}

void publish_open_progress(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edx = s.read(0x2b7752u, ebx + header_bytes);
    fild(s, 0x2b7755u, ebx + header_bytes);
    s.at(0x2b7758u);
    s.flags.logic(edx, 4u);
    s.at(0x2b775au);
    if (s.flags.sf)
        add_unsigned_correction(s, 0x2b775cu);
    divide_progress(s, 0x2b7762u, esp + 0x10u);
    eax = s.read(0x2b7766u, ebx + state);
    edi = s.pop_word(0x2b7769u);
    esi = s.pop_word(0x2b776au);
    ebp = s.pop_word(0x2b776bu);
    spill(s, 0x2b776cu, eax + 0x108u);
    s.at(0x2b7772u);
    w(s.memory, s.observe, 0x2b7772u, ebx + phase, 1u, 1u);
    s.at(0x2b7776u);
    eax = s.flags.logic(0u, 4u);
    ebx = s.pop_word(0x2b7778u);
    s.at(0x2b7779u);
    esp = s.flags.plus(esp, local_bytes, 4u);
    s.finish(0x2b777cu, worker_join, 12u);
}

void finish_header(Frame &s) {
    if (header_admitted(s) && start_signature(s)) {
        publish_open_progress(s);
        return;
    }
    close_request(s);
}

void after_open(Frame &s) {
    if (read_header(s))
        finish_header(s);
    else
        close_request(s);
}

void finish_payload_pass(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edx = s.read(0x2b7690u, ebx + header_bytes);
    s.at(0x2b7693u);
    edx = s.flags.plus(edx, eax, 4u);
    s.at(0x2b7695u);
    s.flags.logic(edx, 4u);
    s.store(0x2b7697u, esp + 0x40u, edx);
    fild(s, 0x2b769bu, esp + 0x40u);
    s.at(0x2b769fu);
    if (s.flags.sf)
        add_unsigned_correction(s, 0x2b76a1u);
    divide_progress(s, 0x2b76a7u, esp + 0x10u);
    eax = s.read(0x2b76abu, ebx + state);
    edi = s.pop_word(0x2b76aeu);
    esi = s.pop_word(0x2b76afu);
    ebp = s.pop_word(0x2b76b0u);
    ebx = s.pop_word(0x2b76b1u);
    spill(s, 0x2b76b2u, eax + 0x108u);
    s.at(0x2b76b8u);
    eax = s.flags.logic(0u, 4u);
    s.at(0x2b76bau);
    esp = s.flags.plus(esp, local_bytes, 4u);
    s.finish(0x2b76bdu, worker_join, 12u);
}

bool read_payload_chunk(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    esi = s.read(0x2b7623u, ebx + header_bytes);
    s.push_word(0x2b7626u, 0u);
    s.at(0x2b7628u);
    esi = s.flags.plus(esi, eax, 4u);
    eax = s.read(0x2b762au, ebx + file);
    s.push_word(0x2b762du, 0u);
    s.push_word(0x2b762fu, esi);
    s.push_word(0x2b7630u, eax);
    s.call(0x2b7631u, 0x2dc378u, 0x2b7636u, 16u);
    s.at(0x2b7636u);
    s.flags.minus(eax, esi, 4u);
    s.at(0x2b7638u);
    if (!s.flags.zf)
        return false;

    edx = s.read(0x2b763eu, ebx + file);
    s.push_word(0x2b7641u, 0u);
    s.at(0x2b7643u);
    ecx = esp + 0x48u;
    s.push_word(0x2b7647u, ecx);
    s.push_word(0x2b7648u, edi);
    s.push_word(0x2b7649u, ebp);
    s.push_word(0x2b764au, edx);
    s.call(0x2b764bu, 0x2dc131u, 0x2b7650u, 20u);
    s.at(0x2b7650u);
    s.flags.logic(eax, 4u);
    s.at(0x2b7652u);
    if (s.flags.zf)
        return false;

    eax = s.read(0x2b7658u, esp + 0x44u);
    s.at(0x2b765cu);
    s.flags.minus(eax, edi, 4u);
    s.at(0x2b765eu);
    return s.flags.zf;
}

void stream_payload(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x2b75d7u, ebx + transferred);
    s.at(0x2b75dau);
    s.flags.minus(eax, ecx, 4u);
    s.at(0x2b75dcu);
    if (!s.flags.cf) {
        edi = s.pop_word(0x2b76c0u);
        esi = s.pop_word(0x2b76c1u);
        ebp = s.pop_word(0x2b76c2u);
        s.at(0x2b76c3u);
        w(s.memory, s.observe, 0x2b76c3u, ebx + phase, 1u, 2u);
        s.at(0x2b76c7u);
        eax = s.flags.logic(0u, 4u);
        ebx = s.pop_word(0x2b76c9u);
        s.at(0x2b76cau);
        esp = s.flags.plus(esp, local_bytes, 4u);
        s.finish(0x2b76cdu, worker_join, 12u);
        return;
    }

    edx = s.read(0x2b75e2u, ebx + payload_destination);
    s.at(0x2b75e5u);
    s.flags.logic(edx, 4u);
    s.at(0x2b75e7u);
    if (!s.flags.zf) {
        s.at(0x2b75e9u);
        ebp = edx + eax;
        s.at(0x2b75ecu);
        ecx = s.flags.minus(ecx, eax, 4u);
        s.at(0x2b75eeu);
        s.at(0x2b7621u);
        edi = ecx;
    } else {
        ebp = s.read(0x2b75f0u, 0x50eba4u);
        ecx = s.read(0x2b75f6u, esp + 0x40u);
        edi = s.read(0x2b75fau, 0x50eba8u);
        s.at(0x2b7600u);
        s.flags.minus(ebp, 0x506ba0u, 4u);
        s.at(0x2b7606u);
        s.set(2, !s.flags.zf, 1u);
        s.store(0x2b7609u, 0x50eba0u, ecx);
        s.at(0x2b760fu);
        w(s.memory, s.observe, 0x2b760fu, 0x50ebacu, 1u, edx);
        eax = s.read(0x2b7615u, ebx + transferred);
        ecx = s.read(0x2b7618u, ebx + payload_bytes);
        s.at(0x2b761bu);
        ecx = s.flags.minus(ecx, eax, 4u);
        s.at(0x2b761du);
        s.flags.minus(edi, ecx, 4u);
        s.at(0x2b761fu);
        if (!s.flags.cf && !s.flags.zf) {
            s.at(0x2b7621u);
            edi = ecx;
        }
    }
    if (!read_payload_chunk(s)) {
        close_request(s);
        return;
    }
    s.push_word(0x2b7664u, eax);
    eax = s.read(0x2b7665u, ebx + signature);
    s.push_word(0x2b7668u, ebp);
    s.push_word(0x2b7669u, eax);
    s.call(0x2b766au, 0x2e07f9u, 0x2b766fu, 12u);
    s.at(0x2b766fu);
    s.flags.logic(eax, 4u);
    s.at(0x2b7671u);
    if (!s.flags.zf) {
        close_request(s);
        return;
    }

    ecx = s.read(0x2b7677u, esp + 0x44u);
    edx = s.read(0x2b767bu, ebx + transferred);
    s.at(0x2b767eu);
    edx = s.flags.plus(edx, ecx, 4u);
    ecx = s.read(0x2b7680u, ebx + payload_bytes);
    s.at(0x2b7683u);
    eax = edx;
    s.at(0x2b7685u);
    s.flags.minus(eax, ecx, 4u);
    s.store(0x2b7687u, ebx + transferred, edx);
    s.at(0x2b768au);
    if (!s.flags.cf) {
        s.at(0x2b768cu);
        w(s.memory, s.observe, 0x2b768cu, ebx + phase, 1u, 2u);
    }
    finish_payload_pass(s);
}

bool read_trailer(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edx = s.read(0x2b752au, ebx + header_bytes);
    eax = s.read(0x2b752du, ebx + file);
    s.push_word(0x2b7530u, 0u);
    s.push_word(0x2b7532u, 0u);
    s.at(0x2b7534u);
    esi = ecx + edx;
    s.push_word(0x2b7537u, esi);
    s.push_word(0x2b7538u, eax);
    s.call(0x2b7539u, 0x2dc378u, 0x2b753eu, 16u);
    s.at(0x2b753eu);
    s.flags.minus(eax, esi, 4u);
    s.at(0x2b7540u);
    if (!s.flags.zf)
        return false;

    eax = s.read(0x2b7542u, ebx + file);
    s.push_word(0x2b7545u, 0u);
    s.at(0x2b7547u);
    ecx = esp + 0x48u;
    s.push_word(0x2b754bu, ecx);
    s.push_word(0x2b754cu, 0x14u);
    s.at(0x2b754eu);
    edx = esp + 0x20u;
    s.push_word(0x2b7552u, edx);
    s.push_word(0x2b7553u, eax);
    s.call(0x2b7554u, 0x2dc131u, 0x2b7559u, 20u);
    s.at(0x2b7559u);
    s.flags.logic(eax, 4u);
    s.at(0x2b755bu);
    if (s.flags.zf)
        return false;
    s.flags.minus(s.read(0x2b755du, esp + 0x44u), 0x14u, 4u);
    s.at(0x2b7562u);
    return s.flags.zf;
}

void compare_signature(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edx = s.read(0x2b7564u, ebx + signature);
    s.at(0x2b7567u);
    ecx = esp + 0x28u;
    s.push_word(0x2b756bu, ecx);
    s.push_word(0x2b756cu, edx);
    s.call(0x2b756du, 0x2e0847u, 0x2b7572u, 8u);
    s.at(0x2b7572u);
    s.flags.logic(eax, 4u);
    s.at(0x2b7574u);
    if (s.flags.zf) {
        edx = s.read(0x2b7576u, ebx + state);
        s.at(0x2b7579u);
        ecx = 5u;
        s.at(0x2b757eu);
        edi = esp + 0x14u;
        s.at(0x2b7582u);
        esi = esp + 0x28u;
        s.at(0x2b7586u);
        eax = s.flags.logic(0u, 4u);
        const Word stride = (s.other_flags & 0x400u) ? 0u - 4u : 4u;
        do {
            const auto calculated = s.read(0x2b7588u, esi);
            s.flags.minus(calculated, r(s.memory, edi, 4u), 4u);
            esi += stride;
            edi += stride;
        } while (--ecx && s.flags.zf);
        s.at(0x2b758au);
        s.set(1, s.flags.zf, 1u);
        s.at(0x2b758du);
        w(s.memory, s.observe, 0x2b758du, edx + 2u, 1u, ecx);
    }
    s.store(0x2b7590u, ebx + signature, invalid);
}

void finalize_signature(Frame &s) {
    if (read_trailer(s))
        compare_signature(s);
    auto &eax = s.gp[0];
    eax = s.read(0x2b7597u, s.gp[3] + state);
    const auto complete = s.read(0x2b759au, 0x46a0d0u);
    s.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(complete)));
    s.store(0x2b75a2u, eax + 0x108u, complete);
    close_request(s);
}

void start_signed_file(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x2b74d0u);
    esp = s.flags.minus(esp, local_bytes, 4u);
    s.push_word(0x2b74d3u, ebx);
    ebx = s.read(0x2b74d4u, esp + 0x38u);
    eax = s.read(0x2b74d8u, ebx + payload_bytes);
    ecx = s.read(0x2b74dbu, ebx + header_bytes);
    s.push_word(0x2b74deu, ebp);
    s.at(0x2b74dfu);
    edx = eax + ecx + 0x14u;
    s.at(0x2b74e3u);
    s.flags.logic(edx, 4u);
    s.push_word(0x2b74e5u, esi);
    s.store(0x2b74e6u, esp + 0x40u, edx);
    fild(s, 0x2b74eau, esp + 0x40u);
    s.push_word(0x2b74eeu, edi);
    s.at(0x2b74efu);
    if (s.flags.sf)
        add_unsigned_correction(s, 0x2b74f1u);
    eax = s.read(0x2b74f7u, ebx + state);
    spill(s, 0x2b74fau, esp + 0x10u);
    s.store(0x2b74feu, eax + 4u, 4u);
    eax = s.read(0x2b7505u, ebx + state);
    s.set(1, s.read(0x2b7508u, eax + 1u, 1u), 1u);
    s.at(0x2b750bu);
    s.flags.logic(ecx & 0xffu, 1u);
    s.at(0x2b750du);
    if (!s.flags.zf) {
        close_request(s);
        return;
    }
    const auto request_phase = std::bit_cast<std::int8_t>(std::uint8_t(s.read(0x2b7513u, ebx + phase, 1u)));
    s.at(0x2b7517u);
    ecx = s.flags.minus(Word(std::int32_t(request_phase)), 0u, 4u);
    s.at(0x2b751au);
    if (s.flags.zf) {
        open_checkpoint(s);
        after_open(s);
        return;
    }
    s.at(0x2b7520u);
    ecx = s.flags.increment(ecx, 4u, true);
    ecx = s.read(0x2b7521u, ebx + payload_bytes);
    s.at(0x2b7524u);
    if (s.flags.zf)
        stream_payload(s);
    else
        finalize_signature(s);
}

} // namespace

void native_campaign_checkpoint_signed_file_start_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe,
    NativeCheckpointSignedFilePhaseTu15 entry) {
    const auto passed_sp = abi.gp[4];
    const auto saved_bytes = entry == NativeCheckpointSignedFilePhaseTu15::begin ? 0u : local_bytes + 16u;
    const auto sp = passed_sp + saved_bytes;
    if (sp < passed_sp || sp > UINT32_MAX - 16u || r(memory, sp, 4u) != worker_join || r(memory, sp + 12u, 4u) != 0x22u)
        throw std::runtime_error("Checkpoint signed file owner requires the original queue callback frame");
    const auto packet = r(memory, sp + 4u, 4u);
    // The original FILD spill aliases the incoming parameter word.
    const auto parameters = saved_bytes ? abi.gp[3] : r(memory, sp + 8u, 4u);
    if (packet > UINT32_MAX - 4u || packet + 4u != parameters || r(memory, packet, 4u) != 0x2b74d0u)
        throw std::runtime_error("Checkpoint signed file owner requires the original queue callback frame");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        switch (entry) {
        case NativeCheckpointSignedFilePhaseTu15::begin: start_signed_file(frame); break;
        case NativeCheckpointSignedFilePhaseTu15::open_returned: after_open(frame); break;
        case NativeCheckpointSignedFilePhaseTu15::header_returned: finish_header(frame); break;
        case NativeCheckpointSignedFilePhaseTu15::file_closed: finish_request(frame); break;
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2
