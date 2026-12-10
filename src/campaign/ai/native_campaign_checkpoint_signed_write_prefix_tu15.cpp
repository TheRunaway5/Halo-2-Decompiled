#include "halo2/native_campaign_checkpoint_signed_write_prefix_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
using Next = NativeCheckpointSignedWritePrefixTu15;
constexpr Word invalid = UINT32_MAX;
constexpr Word worker_join = 0x1ab3d0u;
constexpr Word entries[]{0x2b7846u, 0x2b7987u, 0x2b7a9eu, 0x2b7b04u};

Word enter(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x2b7820u);
    esp = s.flags.minus(esp, 0x18u, 4u);
    s.push_word(0x2b7823u, ebx);
    s.push_word(0x2b7824u, ebp);
    s.push_word(0x2b7825u, esi);
    esi = s.read(0x2b7826u, esp + 0x2cu);
    eax = s.read(0x2b782au, esi + 0x1cu);
    s.store(0x2b782du, eax + 4u, 4u);
    ecx = s.read(0x2b7834u, esi);
    s.push_word(0x2b7836u, edi);
    s.store(0x2b7837u, esp + 0x10u, 1u);
    if (ecx >= std::size(entries) || s.read(0x2b783fu, 0x2b7bbcu + ecx * 4u) != entries[ecx])
        throw std::runtime_error("Checkpoint signed write lost its original phase dispatch");
    return ecx;
}

Next initialize_signed_write(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edx = s.read(0x2b7846u, esi + 0x1cu);
    s.push_word(0x2b7849u, 0u);
    s.push_word(0x2b784bu, 0u);
    s.push_word(0x2b784du, 4u);
    s.push_word(0x2b784fu, 0u);
    s.push_word(0x2b7851u, 0u);
    s.push_word(0x2b7853u, 0x40000000u);
    s.at(0x2b7858u);
    edx = s.flags.plus(edx, 8u, 4u);
    s.push_word(0x2b785bu, edx);
    s.call(0x2b785cu, 0x2dc640u, 0x2b7861u, 28u);
    s.at(0x2b7861u);
    s.flags.minus(eax, UINT32_MAX, 4u);
    s.store(0x2b7864u, esi + 0x14u, eax);
    s.at(0x2b7867u);
    if (s.flags.zf)
        return Next::open_failed;

    s.set(1, s.read(0x2b786du, esi + 0x21u, 1u), 1u);
    s.at(0x2b7870u);
    s.flags.logic(ecx & 255u, 1u);
    s.at(0x2b7872u);
    if (!s.flags.zf)
        return Next::query_existing_size;

    s.set(3, s.read(0x2b7894u, esi + 0x20u, 1u), 1u);
    s.at(0x2b7897u);
    ecx = s.flags.logic(0u, 4u);
    s.at(0x2b7899u);
    s.flags.logic(ebx & 255u, 1u);
    s.at(0x2b789bu);
    s.set(1, !s.flags.zf, 1u);
    s.push_word(0x2b789eu, ecx);
    s.call(0x2b789fu, 0x2e07e5u, 0x2b78a4u, 4u);
    s.at(0x2b78a4u);
    s.flags.minus(eax, UINT32_MAX, 4u);
    s.store(0x2b78a7u, esi + 0x18u, eax);
    s.at(0x2b78aau);
    if (!s.flags.zf) {
        edx = s.read(0x2b78acu, esi + 8u);
        ecx = s.read(0x2b78afu, esi + 4u);
        s.push_word(0x2b78b2u, edx);
        s.push_word(0x2b78b3u, ecx);
        s.push_word(0x2b78b4u, eax);
        s.call(0x2b78b5u, 0x2e07f9u, 0x2b78bau, 12u);
        s.at(0x2b78bau);
        s.flags.logic(eax, 4u);
        s.at(0x2b78bcu);
        if (s.flags.zf)
            s.store(0x2b78beu, esi, 1u);
    }
    return Next::initialize_scratch;
}

void finish(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x2b7b8fu, esi + 0x14u);
    s.at(0x2b7b92u);
    s.flags.minus(eax, invalid, 4u);
    s.at(0x2b7b95u);
    if (!s.flags.zf) {
        s.push_word(0x2b7b97u, eax);
        s.call(0x2b7b98u, 0x2dbe2au, 0x2b7b9du, 4u);
    }
    esi = s.read(0x2b7b9du, esi + 0x18u);
    s.at(0x2b7ba0u);
    s.flags.minus(esi, invalid, 4u);
    s.at(0x2b7ba3u);
    if (!s.flags.zf) {
        s.push_word(0x2b7ba5u, 0u);
        s.push_word(0x2b7ba7u, esi);
        s.call(0x2b7ba8u, 0x2e0847u, 0x2b7badu, 8u);
    }
    eax = s.read(0x2b7badu, esp + 0x10u);
    edi = s.pop_word(0x2b7bb1u);
    esi = s.pop_word(0x2b7bb2u);
    ebp = s.pop_word(0x2b7bb3u);
    ebx = s.pop_word(0x2b7bb4u);
    s.at(0x2b7bb5u);
    esp = s.flags.plus(esp, 0x18u, 4u);
    s.finish(0x2b7bb8u, worker_join, 12u);
}

void publish_success(Frame &s) {
    const auto esi = s.gp[6];
    s.gp[2] = s.read(0x2b7b7eu, esi + 0x1cu);
    s.store(0x2b7b81u, s.gp[2] + 4u, 0u);
    s.gp[0] = s.read(0x2b7b88u, esi + 0x1cu);
    s.at(0x2b7b8bu);
    w(s.memory, s.observe, 0x2b7b8bu, s.gp[0] + 2u, 1u, 1u);
    finish(s);
}

void yield_after_edi(Frame &s, Word pc) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    esi = s.pop_word(pc);
    s.store(pc + 1u, esp + 8u, 0u);
    eax = s.read(pc + 9u, esp + 8u);
    ebp = s.pop_word(pc + 13u);
    ebx = s.pop_word(pc + 14u);
    s.at(pc + 15u);
    esp = s.flags.plus(esp, 0x18u, 4u);
    s.finish(pc + 18u, worker_join, 12u);
}

void clear_scratch(Frame &s, Word pc, Word width) {
    auto &count = s.gp[1];
    auto &destination = s.gp[7];
    const Word stride = (s.other_flags & 0x400u) ? 0u - width : width;
    s.at(pc);
    while (count) {
        const auto advance = [&] { --count; destination += stride; };
        if (s.observe)
            w(s.memory, [&](const auto &store) { advance(); s.observe(store); }, pc, destination, width, 0u);
        else {
            w(s.memory, {}, pc, destination, width, 0u);
            advance();
        }
        if (count) s.at(pc);
    }
}

void initialize_scratch_and_blank_header(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edi = s.read(0x2b78c4u, 0x50eba4u);
    edx = s.read(0x2b78cau, esp + 0x2cu);
    s.at(0x2b78ceu);
    s.flags.minus(edi, 0x506ba0u, 4u);
    s.at(0x2b78d4u);
    s.set(0, !s.flags.zf, 1u);
    s.at(0x2b78d7u);
    w(s.memory, s.observe, 0x2b78d7u, 0x50ebacu, 1u, eax);
    eax = s.read(0x2b78dcu, 0x50eba8u);
    s.store(0x2b78e1u, 0x50eba0u, edx);
    ecx = s.read(0x2b78e7u, esi + 8u);
    s.at(0x2b78eau);
    s.flags.minus(eax, ecx, 4u);
    s.at(0x2b78ecu);
    if (s.flags.cf || s.flags.zf) ecx = eax;
    s.at(0x2b78efu);
    edx = ecx;
    s.at(0x2b78f1u);
    ecx = s.flags.right(ecx, 2u, 4u, false);
    s.at(0x2b78f4u);
    ebx = eax;
    s.at(0x2b78f6u);
    eax = s.flags.logic(0u, 4u);
    s.store(0x2b78f8u, esp + 0x2cu, edi);
    clear_scratch(s, 0x2b78fcu, 4u);
    s.at(0x2b78feu);
    ecx = edx;
    s.at(0x2b7900u);
    ecx = s.flags.logic(ecx & 3u, 4u);
    clear_scratch(s, 0x2b7903u, 1u);
    ecx = s.read(0x2b7905u, esi + 8u);
    s.at(0x2b7908u);
    edi = s.flags.logic(0u, 4u);
    s.at(0x2b790au);
    s.flags.logic(ecx, 4u);
    s.at(0x2b790cu);
    s.set(0, 1u, 1u);
    s.at(0x2b790eu);
    if (s.flags.zf) {
        edi = s.pop_word(0x2b7a88u);
        yield_after_edi(s, 0x2b7a89u);
        return;
    }
    if (!ebx) throw std::runtime_error("Checkpoint blank header requires its retained nonempty scratch extent");

    do {
        s.at(0x2b7914u);
        s.flags.logic(eax & 255u, 1u);
        s.at(0x2b7916u);
        if (s.flags.zf) { finish(s); return; }
        eax = s.read(0x2b791cu, esi + 8u);
        s.at(0x2b791fu);
        eax = s.flags.minus(eax, edi, 4u);
        s.push_word(0x2b7921u, 0u);
        s.at(0x2b7923u);
        s.flags.minus(eax, ebx, 4u);
        s.push_word(0x2b7925u, 0u);
        s.at(0x2b7927u);
        ebp = ebx;
        s.at(0x2b7929u);
        if (s.flags.cf || s.flags.zf) ebp = eax;
        eax = s.read(0x2b792cu, esi + 0x14u);
        s.push_word(0x2b792fu, edi);
        s.push_word(0x2b7930u, eax);
        s.call(0x2b7931u, 0x2dc378u, 0x2b7936u, 16u);
        s.at(0x2b7936u);
        s.flags.minus(eax, edi, 4u);
        s.at(0x2b7938u);
        bool success = s.flags.zf;
        if (success) {
            edx = s.read(0x2b793au, esp + 0x2cu);
            eax = s.read(0x2b793eu, esi + 0x14u);
            s.push_word(0x2b7941u, 0u);
            s.at(0x2b7943u);
            ecx = esp + 0x34u;
            s.push_word(0x2b7947u, ecx);
            s.push_word(0x2b7948u, ebp);
            s.push_word(0x2b7949u, edx);
            s.push_word(0x2b794au, eax);
            s.call(0x2b794bu, 0x2dc21eu, 0x2b7950u, 20u);
            s.at(0x2b7950u);
            s.flags.logic(eax, 4u);
            s.at(0x2b7952u);
            success = !s.flags.zf;
            if (success) {
                s.flags.minus(s.read(0x2b7954u, esp + 0x30u), ebp, 4u);
                s.at(0x2b7958u);
                success = s.flags.zf;
            }
        }
        if (success) {
            s.at(0x2b795au);
            s.set(0, 1u, 1u);
            s.at(0x2b795cu);
        } else {
            s.at(0x2b795eu);
            s.set(0, s.flags.logic(0u, 1u), 1u);
        }
        ecx = s.read(0x2b7960u, esi + 8u);
        s.at(0x2b7963u);
        edi = s.flags.plus(edi, ebx, 4u);
        s.at(0x2b7965u);
        s.flags.minus(edi, ecx, 4u);
        s.at(0x2b7967u);
    } while (s.flags.cf);
    s.at(0x2b7969u);
    s.flags.logic(eax & 255u, 1u);
    s.at(0x2b796bu);
    if (s.flags.zf) { finish(s); return; }
    edi = s.pop_word(0x2b7971u);
    yield_after_edi(s, 0x2b7972u);
}

void query_existing_size(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0x2b7874u, 0u);
    s.push_word(0x2b7876u, eax);
    s.call(0x2b7877u, 0x2dc605u, 0x2b787cu, 8u);
    s.at(0x2b787cu);
    s.flags.minus(eax, invalid, 4u);
    s.at(0x2b787fu);
    if (!s.flags.zf) {
        ecx = s.read(0x2b7881u, esi + 0x10u);
        edx = s.read(0x2b7884u, esi + 8u);
        s.at(0x2b7887u);
        ecx += edx + 20u;
        s.at(0x2b788bu);
        s.flags.minus(eax, ecx, 4u);
        s.at(0x2b788du);
        if (!s.flags.cf) {
            s.at(0x2b788fu);
            publish_success(s);
            return;
        }
        s.store(0x2b78beu, esi, 1u);
    }
    initialize_scratch_and_blank_header(s);
}

void advance_written_payload(Frame &s) {
    s.at(0x2b7a7cu);
    if (!s.flags.zf) { finish(s); return; }
    s.store(0x2b7a82u, s.gp[6], 2u);
    s.gp[7] = s.pop_word(0x2b7a88u);
    yield_after_edi(s, 0x2b7a89u);
}

void write_zero_payload(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edi = s.read(0x2b7992u, 0x50eba4u);
    ecx = s.read(0x2b7998u, esp + 0x2cu);
    s.store(0x2b799cu, 0x50eba0u, ecx);
    ecx = s.read(0x2b79a2u, 0x50eba8u);
    s.at(0x2b79a8u);
    s.flags.minus(edi, 0x506ba0u, 4u);
    s.at(0x2b79aeu);
    s.set(2, !s.flags.zf, 1u);
    s.at(0x2b79b1u);
    w(s.memory, s.observe, 0x2b79b1u, 0x50ebacu, 1u, edx & 255u);
    eax = s.read(0x2b79b7u, esi + 0x10u);
    ebx = s.read(0x2b79bau, esi + 8u);
    s.at(0x2b79bdu);
    eax = s.flags.minus(eax, ecx, 4u);
    s.at(0x2b79bfu);
    eax = s.flags.plus(eax, ebx, 4u);
    s.at(0x2b79c1u);
    ebx = s.flags.logic(0u, 4u);
    s.at(0x2b79c3u);
    s.flags.logic(eax, 4u);
    s.at(0x2b79c5u);
    s.set(3, s.flags.zf || s.flags.sf != s.flags.of, 1u);
    s.at(0x2b79c8u);
    ebp = ecx;
    s.at(0x2b79cau);
    edx = ecx;
    s.at(0x2b79ccu);
    ecx = s.flags.right(ecx, 2u, 4u, false);
    s.store(0x2b79cfu, esp + 0x2cu, edi);
    s.push_word(0x2b79d3u, 0u);
    s.push_word(0x2b79d5u, 0u);
    s.at(0x2b79d7u);
    ebx = s.flags.increment(ebx, 4u, true);
    s.at(0x2b79d8u);
    ebx = s.flags.logic(ebx & eax, 4u);
    s.at(0x2b79dau);
    eax = s.flags.logic(0u, 4u);
    clear_scratch(s, 0x2b79dcu, 4u);
    s.at(0x2b79deu);
    ecx = edx;
    s.at(0x2b79e0u);
    ecx = s.flags.logic(ecx & 3u, 4u);
    clear_scratch(s, 0x2b79e3u, 1u);
    eax = s.read(0x2b79e5u, esi + 0x10u);
    ecx = s.read(0x2b79e8u, esi + 8u);
    edx = s.read(0x2b79ebu, esi + 0x14u);
    s.at(0x2b79eeu);
    eax = s.flags.minus(eax, ebx, 4u);
    s.at(0x2b79f0u);
    eax = s.flags.plus(eax, ecx, 4u);
    s.push_word(0x2b79f2u, ebx);
    s.at(0x2b79f3u);
    s.flags.minus(eax, ebp, 4u);
    s.push_word(0x2b79f5u, edx);
    s.at(0x2b79f6u);
    if (s.flags.cf || s.flags.zf) ebp = eax;
    s.call(0x2b79f9u, 0x2dc378u, 0x2b79feu, 16u);
    s.at(0x2b79feu);
    s.flags.minus(eax, ebx, 4u);
    s.at(0x2b7a00u);
    if (!s.flags.zf) { finish(s); return; }
    ecx = s.read(0x2b7a06u, esp + 0x2cu);
    edx = s.read(0x2b7a0au, esi + 0x14u);
    s.push_word(0x2b7a0du, 0u);
    s.at(0x2b7a0fu);
    eax = esp + 0x34u;
    s.push_word(0x2b7a13u, eax);
    s.push_word(0x2b7a14u, ebp);
    s.push_word(0x2b7a15u, ecx);
    s.push_word(0x2b7a16u, edx);
    s.call(0x2b7a17u, 0x2dc21eu, 0x2b7a1cu, 20u);
    s.at(0x2b7a1cu);
    s.flags.logic(eax, 4u);
    s.at(0x2b7a1eu);
    if (s.flags.zf) { finish(s); return; }
    s.flags.minus(ebp, s.read(0x2b7a24u, esp + 0x30u), 4u);
    s.at(0x2b7a28u);
    advance_written_payload(s);
}

void write_payload(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.set(0, s.read(0x2b7987u, esi + 0x21u, 1u), 1u);
    s.at(0x2b798au);
    s.flags.logic(eax & 255u, 1u);
    s.at(0x2b798cu);
    if (!s.flags.zf) { write_zero_payload(s); return; }
    edi = s.read(0x2b7a2au, esi + 8u);
    eax = s.read(0x2b7a2du, esi + 0x14u);
    ebx = s.read(0x2b7a30u, esi + 0xcu);
    ebp = s.read(0x2b7a33u, esi + 0x10u);
    s.push_word(0x2b7a36u, 0u);
    s.push_word(0x2b7a38u, 0u);
    s.push_word(0x2b7a3au, edi);
    s.push_word(0x2b7a3bu, eax);
    s.call(0x2b7a3cu, 0x2dc378u, 0x2b7a41u, 16u);
    s.at(0x2b7a41u);
    s.flags.minus(eax, edi, 4u);
    s.at(0x2b7a43u);
    if (!s.flags.zf) { finish(s); return; }
    edx = s.read(0x2b7a49u, esi + 0x14u);
    s.push_word(0x2b7a4cu, 0u);
    s.at(0x2b7a4eu);
    ecx = esp + 0x30u;
    s.push_word(0x2b7a52u, ecx);
    s.push_word(0x2b7a53u, ebp);
    s.push_word(0x2b7a54u, ebx);
    s.push_word(0x2b7a55u, edx);
    s.call(0x2b7a56u, 0x2dc21eu, 0x2b7a5bu, 20u);
    s.at(0x2b7a5bu);
    s.flags.logic(eax, 4u);
    s.at(0x2b7a5du);
    if (s.flags.zf) { finish(s); return; }
    eax = s.read(0x2b7a63u, esp + 0x2cu);
    s.at(0x2b7a67u);
    s.flags.minus(eax, ebp, 4u);
    s.at(0x2b7a69u);
    if (!s.flags.zf) { finish(s); return; }
    s.push_word(0x2b7a6fu, eax);
    eax = s.read(0x2b7a70u, esi + 0x18u);
    s.push_word(0x2b7a73u, ebx);
    s.push_word(0x2b7a74u, eax);
    s.call(0x2b7a75u, 0x2e07f9u, 0x2b7a7au, 12u);
    s.at(0x2b7a7au);
    s.flags.logic(eax, 4u);
    advance_written_payload(s);
}

bool write_header(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    ecx = s.read(0x2b7aa5u, esi + 0x14u);
    s.push_word(0x2b7aa8u, 0u);
    s.push_word(0x2b7aaau, 0u);
    s.push_word(0x2b7aacu, 0u);
    s.push_word(0x2b7aaeu, ecx);
    s.call(0x2b7aafu, 0x2dc378u, 0x2b7ab4u, 16u);
    s.at(0x2b7ab4u);
    s.flags.logic(eax, 4u);
    s.at(0x2b7ab6u);
    if (!s.flags.zf) return false;
    ecx = s.read(0x2b7abcu, esi + 4u);
    s.push_word(0x2b7abfu, eax);
    eax = s.read(0x2b7ac0u, esi + 8u);
    s.at(0x2b7ac3u);
    edx = esp + 0x30u;
    s.push_word(0x2b7ac7u, edx);
    edx = s.read(0x2b7ac8u, esi + 0x14u);
    s.push_word(0x2b7acbu, eax);
    s.push_word(0x2b7accu, ecx);
    s.push_word(0x2b7acdu, edx);
    s.call(0x2b7aceu, 0x2dc21eu, 0x2b7ad3u, 20u);
    s.at(0x2b7ad3u);
    s.flags.logic(eax, 4u);
    s.at(0x2b7ad5u);
    if (s.flags.zf) return false;
    eax = s.read(0x2b7adbu, esp + 0x2cu);
    s.flags.minus(eax, s.read(0x2b7adfu, esi + 8u), 4u);
    s.at(0x2b7ae2u);
    return s.flags.zf;
}

void publish_header(Frame &s) {
    const auto esi = s.gp[6];
    s.set(0, s.read(0x2b7a9eu, esi + 0x21u, 1u), 1u);
    s.at(0x2b7aa1u);
    s.flags.logic(s.gp[0] & 255u, 1u);
    s.at(0x2b7aa3u);
    if (s.flags.zf && !write_header(s)) { finish(s); return; }
    s.gp[7] = s.pop_word(0x2b7ae8u);
    s.store(0x2b7ae9u, esi, 3u);
    yield_after_edi(s, 0x2b7aefu);
}

void fill_zero_trailer(Frame &s) {
    s.at(0x2b7b0du);
    s.gp[1] = s.flags.logic(0u, 4u);
    for (Word offset = 0; offset < 20u; offset += 4u)
        s.store(0x2b7b0fu + offset, s.gp[4] + 0x14u + offset, 0u);
    s.at(0x2b7b23u);
}

void finish_signature(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x2b7b25u, esi + 0x18u);
    s.at(0x2b7b28u);
    edx = esp + 0x14u;
    s.push_word(0x2b7b2cu, edx);
    s.push_word(0x2b7b2du, eax);
    s.call(0x2b7b2eu, 0x2e0847u, 0x2b7b33u, 8u);
    s.at(0x2b7b33u);
    eax = s.flags.minus(0u, eax, 4u);
    s.at(0x2b7b35u);
    s.set(0, s.flags.minus(0u, s.flags.cf, 1u), 1u);
    s.at(0x2b7b37u);
    s.set(0, s.flags.increment(eax & 255u, 1u, false), 1u);
    s.store(0x2b7b39u, esi + 0x18u, invalid);
}

void publish_trailer(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.set(1, s.read(0x2b7b04u, esi + 0x21u, 1u), 1u);
    s.at(0x2b7b07u);
    s.flags.logic(ecx & 255u, 1u);
    s.at(0x2b7b09u);
    s.set(0, 1u, 1u);
    s.at(0x2b7b0bu);
    if (s.flags.zf) finish_signature(s);
    else fill_zero_trailer(s);
    edi = s.read(0x2b7b40u, esi + 0x10u);
    edi = s.flags.plus(edi, s.read(0x2b7b43u, esi + 8u), 4u);
    s.at(0x2b7b46u);
    s.flags.logic(eax & 255u, 1u);
    s.at(0x2b7b48u);
    if (s.flags.zf) { finish(s); return; }
    ecx = s.read(0x2b7b4au, esi + 0x14u);
    s.push_word(0x2b7b4du, 0u);
    s.push_word(0x2b7b4fu, 0u);
    s.push_word(0x2b7b51u, edi);
    s.push_word(0x2b7b52u, ecx);
    s.call(0x2b7b53u, 0x2dc378u, 0x2b7b58u, 16u);
    s.at(0x2b7b58u);
    s.flags.minus(eax, edi, 4u);
    s.at(0x2b7b5au);
    if (!s.flags.zf) { finish(s); return; }
    ecx = s.read(0x2b7b5cu, esi + 0x14u);
    s.push_word(0x2b7b5fu, 0u);
    s.at(0x2b7b61u);
    edx = esp + 0x30u;
    s.push_word(0x2b7b65u, edx);
    s.push_word(0x2b7b66u, 20u);
    s.at(0x2b7b68u);
    eax = esp + 0x20u;
    s.push_word(0x2b7b6cu, eax);
    s.push_word(0x2b7b6du, ecx);
    s.call(0x2b7b6eu, 0x2dc21eu, 0x2b7b73u, 20u);
    s.at(0x2b7b73u);
    s.flags.logic(eax, 4u);
    s.at(0x2b7b75u);
    if (s.flags.zf) { finish(s); return; }
    s.flags.minus(s.read(0x2b7b77u, esp + 0x2cu), 20u, 4u);
    s.at(0x2b7b7cu);
    if (!s.flags.zf) { finish(s); return; }
    publish_success(s);
}

Word request_at(SourcePhysicsContactMemory &memory, const SourcePhysicsWorldRuntimeAbi &abi) {
    const auto sp = abi.gp[4];
    if (sp > invalid - 16u || r(memory, sp, 4u) != worker_join || r(memory, sp + 12u, 4u) != 0x22u)
        throw std::runtime_error("Checkpoint signed write requires the original queue callback frame");
    const auto packet = r(memory, sp + 4u, 4u), request = r(memory, sp + 8u, 4u);
    if (packet > invalid - 4u || packet + 4u != request || request > invalid - 0x22u || r(memory, packet, 4u) != 0x2b7820u)
        throw std::runtime_error("Checkpoint signed write requires its original queued request");
    return request;
}
} // namespace

NativeCheckpointSignedWritePrefixTu15 native_campaign_checkpoint_signed_write_prefix_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (r(memory, request_at(memory, abi), 4u))
        throw std::runtime_error("Checkpoint signed write requires its original phase-zero request");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        enter(frame);
        const auto next = initialize_signed_write(frame);
        abi = frame.save();
        return next;
    } catch (...) {
        abi = frame.save();
        throw;
    }
}

void native_campaign_checkpoint_signed_write_worker_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    const auto request = request_at(memory, abi);
    const auto mode = r(memory, request + 0x20u, 2u);
    if ((mode != 0u && mode != 0x100u) || r(memory, request, 4u) >= std::size(entries) ||
            (mode == 0x100u && (r(memory, request + 4u, 4u) || r(memory, request + 8u, 4u) ||
                r(memory, request + 0xcu, 4u) || r(memory, request + 0x18u, 4u) != invalid)))
        throw std::runtime_error("Checkpoint signed write requires the original current-title or no-header request");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        switch (enter(frame)) {
        case 0:
            switch (initialize_signed_write(frame)) {
            case Next::open_failed: finish(frame); break;
            case Next::query_existing_size: query_existing_size(frame); break;
            case Next::initialize_scratch: initialize_scratch_and_blank_header(frame); break;
            }
            break;
        case 1: write_payload(frame); break;
        case 2: publish_header(frame); break;
        case 3: publish_trailer(frame); break;
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2
