#include "halo2/native_campaign_checkpoint_signed_queue_tu15.hpp"

#include "campaign/native_campaign_cache_request_queue_tu15.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_live_support_leaves.hpp"
#include "platform/native_tu15_async_queue_abi.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word request_bytes = 0x22u;
constexpr Word signed_file_worker = 0x2b74d0u;
constexpr Word signed_write_worker = 0x2b7820u;
constexpr Word signed_queue_thunk = 0x1ab3c0u;
constexpr Word submitted_count = 0x4ef1c0u;

void small_store(Frame &s, Word site, Word address, Word value) {
    s.at(site);
    w(s.memory, s.observe, site, address, 1u, value);
}

void copy_words(Frame &s, Word site, Word width) {
    auto &count = s.gp[1];
    auto &source = s.gp[6];
    auto &destination = s.gp[7];
    const Word stride = (s.other_flags & 0x400u) ? 0u - width : width;
    while (count) {
        const auto word = s.read(site, source, width);
        const auto advance = [&] {
            --count;
            source += stride;
            destination += stride;
        };
        if (s.observe) {
            w(s.memory, [&](const auto &store) { advance(); s.observe(store); }, site, destination, width, word);
        } else {
            w(s.memory, {}, site, destination, width, word);
            advance();
        }
    }
}

void copy_path(Frame &s) {
    struct Io {
        Frame &frame;
        Word rd(Word site, Word address, unsigned width) { return frame.read(site, address, width); }
        void st(Word site, Word address, unsigned width, std::uint64_t value) {
            frame.at(site);
            w(frame.memory, frame.observe, site, address, width, value);
        }
    } io{s};
    native_tu15_leaves::Machine<decltype(s.flags)> machine{s.gp, {}, s.flags};
    try {
        native_tu15_leaves::kernel_32a4e0(io, machine);
    } catch (...) {
        machine.materialize_fault_flags();
        s.gp = machine.gp;
        s.flags = machine.flags;
        throw;
    }
    s.gp = machine.gp;
    s.flags = machine.flags;
}

void compare_queue_jobs(Frame &s) {
    NativeAsyncOrder order;
    order.incoming_priority = std::bit_cast<std::int32_t>(s.gp[2]);
    order.other_priority = std::bit_cast<std::int32_t>(s.gp[1]);
    order.incoming = s.gp[7];
    order.other = s.gp[3];
    order.read_callback = 0x1aaa80u;
    const auto mark = [](Frame &child, Word site) { child.at(site); };
    native_raw_x87_detail::Scope scope(s);
    native_async_queue_abi_detail::Order storage(s, 0x1ab330u, mark, scope);
    native_async_before(storage, order);
}

void dispatch_queue(Frame &s, Word target, Word site) {
    if (site == 0x123392u && target == 0x1232c0u) {
        if (!native_raw_x87_detail::supported(s))
            throw std::runtime_error("Checkpoint signed queue requires the native insertion frame");
        auto compare = [](Frame &child) { compare_queue_jobs(child); };
        const auto mark = [](Frame &child, Word pc) { child.at(pc); };
        native_raw_x87_detail::Scope scope(s);
        native_async_queue_abi_detail::Insertion storage(s, target, compare, mark, scope);
        NativeAsyncInsertion insertion;
        native_async_insert(storage, insertion);
        return;
    }
    s.required(site, target, false);
}

void publish_request(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    native_campaign_cache_request_queue_tu15::ReadRequestQueue records(s, dispatch_queue);
    s.push_word(0x1ab43cu, 0x1ab441u);
    records.acquire_record();
    s.at(0x1ab441u);
    edi = eax + 8u;
    s.at(0x1ab444u);
    ecx = 10u;
    s.at(0x1ab449u);
    esi = esp + 8u;
    copy_words(s, 0x1ab44du, 4u);
    ecx = s.read(0x1ab44fu, esp + 0x3cu);
    s.store(0x1ab453u, eax + 0x38u, ebx);
    s.store(0x1ab456u, eax, ecx);
    s.store(0x1ab458u, eax + 0x34u, signed_queue_thunk);
    s.store(0x1ab45fu, eax + 0x30u, 0u);
    s.push_word(0x1ab466u, 0x1ab46bu);
    records.publish_record();
}

void make_request(Frame &s, Word return_pc) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    constexpr Word local_bytes = 0x2cu;
    s.at(0x1ab3e0u);
    const Word local = esp = s.flags.minus(esp, local_bytes, 4u);
    s.at(0x1ab3e3u);
    ecx = s.flags.logic(0u, 4u);
    s.at(0x1ab3e5u);
    s.flags.minus(eax, 0x23u, 4u);
    s.store(0x1ab3e8u, local, ecx);
    for (Word offset = 4u; offset < 0x28u; offset += 4u)
        s.store(0x1ab3e7u + offset, local + offset, ecx);
    s.at(0x1ab40fu);
    s.push_word(0x1ab411u, esi);
    esi = s.read(0x1ab412u, esp + 0x34u);
    s.at(0x1ab416u);
    ecx = eax;
    s.store(0x1ab418u, esp + 4u, edx);
    s.at(0x1ab41cu);
    edx = ecx;
    s.at(0x1ab41eu);
    ecx = s.flags.right(ecx, 2u, 4u, false);
    s.push_word(0x1ab421u, edi);
    s.at(0x1ab422u);
    edi = esp + 0xcu;
    copy_words(s, 0x1ab426u, 4u);
    s.at(0x1ab428u);
    ecx = edx;
    s.at(0x1ab42au);
    ecx = s.flags.logic(ecx & 3u, 4u);
    copy_words(s, 0x1ab42du, 1u);
    small_store(s, 0x1ab42fu, esp + 0x2fu, eax);
    const auto sequence = s.read(0x1ab433u, submitted_count);
    w(s.memory, s.observe, 0x1ab433u, submitted_count, 4u, s.flags.increment(sequence, 4u, false));
    small_store(s, 0x1ab439u, ebx, 0u);
    publish_request(s);
    edi = s.pop_word(0x1ab46bu);
    esi = s.pop_word(0x1ab46cu);
    s.at(0x1ab46du);
    esp = s.flags.plus(esp, local_bytes, 4u);
    s.finish(0x1ab470u, return_pc, 8u);
}

void submit_signed_read(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    constexpr Word local_bytes = 0x24u;
    s.at(0x2b7780u);
    esp = s.flags.minus(esp, local_bytes, 4u);
    s.at(0x2b7783u);
    s.xmm[0] = _mm_setzero_ps();
    s.push_word(0x2b7786u, ebx);
    s.push_word(0x2b7787u, edi);
    s.push_word(0x2b7788u, 0x100u);
    s.at(0x2b778du);
    ebx = s.flags.logic(0u, 4u);
    s.push_word(0x2b778fu, eax);
    s.at(0x2b7790u);
    edi = esi + 8u;
    small_store(s, 0x2b7793u, esi + 1u, ebx);
    s.push_word(0x2b7796u, edi);
    small_store(s, 0x2b7797u, esi + 2u, ebx);
    s.store(0x2b779au, esi + 0x108u, 0u);
    s.store(0x2b77a2u, esi + 4u, 4u);
    s.push_word(0x2b77a9u, 0x2b77aeu);
    copy_path(s);
    edx = s.read(0x2b77aeu, esp + 0x40u);
    eax = s.read(0x2b77b2u, esp + 0x44u);
    ecx = s.read(0x2b77b6u, esp + 0x3cu);
    s.at(0x2b77bau);
    esp = s.flags.plus(esp, 12u, 4u);
    s.store(0x2b77bdu, esp + 0xcu, edx);
    s.set(2, s.read(0x2b77c1u, esp + 0x40u, 1u), 1u);
    s.store(0x2b77c5u, esp + 0x10u, eax);
    small_store(s, 0x2b77c9u, edi + 0xffu, ebx);
    s.push_word(0x2b77cfu, 2u);
    s.at(0x2b77d1u);
    eax = esp + 0xcu;
    s.store(0x2b77d5u, esp + 0xcu, ecx);
    ecx = s.read(0x2b77d9u, esp + 0x40u);
    s.at(0x2b77ddu);
    edi = s.flags.logic(0xffffffffu, 4u);
    s.store(0x2b77e0u, esp + 0x20u, ebx);
    small_store(s, 0x2b77e4u, esp + 0x2cu, edx);
    small_store(s, 0x2b77e8u, esp + 0x2du, ebx);
    s.push_word(0x2b77ecu, eax);
    s.at(0x2b77edu);
    ebx = esi;
    s.at(0x2b77efu);
    eax = request_bytes;
    s.at(0x2b77f4u);
    edx = signed_file_worker;
    s.store(0x2b77f9u, esp + 0x1cu, ecx);
    s.store(0x2b77fdu, esp + 0x20u, edi);
    s.store(0x2b7801u, esp + 0x28u, edi);
    s.store(0x2b7805u, esp + 0x2cu, esi);
    s.push_word(0x2b7809u, 0x2b780eu);
    make_request(s, 0x2b780eu);
    s.at(0x2b780eu);
    ecx = s.flags.logic(0u, 4u);
    s.at(0x2b7810u);
    s.flags.minus(eax, edi, 4u);
    s.at(0x2b7812u);
    s.set(1, !s.flags.zf, 1u);
    edi = s.pop_word(0x2b7815u);
    s.at(0x2b7816u);
    s.set(0, ecx, 1u);
    ebx = s.pop_word(0x2b7818u);
    s.at(0x2b7819u);
    esp = s.flags.plus(esp, local_bytes, 4u);
    s.finish(0x2b781cu, 0x21df16u, 20u);
}

void submit_signed_write(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    constexpr Word local_bytes = 0x24u;
    s.at(0x2b7bd0u);
    esp = s.flags.minus(esp, local_bytes, 4u);
    s.xmm[0] = s.scalar(0x2b7bd3u, 0x46a0dcu);
    s.push_word(0x2b7bdbu, ebx);
    s.push_word(0x2b7bdcu, ebp);
    ebp = s.read(0x2b7bddu, esp + 0x30u);
    s.push_word(0x2b7be1u, edi);
    s.push_word(0x2b7be2u, 0x100u);
    s.at(0x2b7be7u);
    ebx = s.flags.logic(0u, 4u);
    s.push_word(0x2b7be9u, eax);
    s.at(0x2b7beau);
    edi = esi + 8u;
    small_store(s, 0x2b7bedu, esi + 1u, ebx);
    s.push_word(0x2b7bf0u, edi);
    small_store(s, 0x2b7bf1u, esi + 2u, ebx);
    s.store(0x2b7bf4u, esi + 0x108u, Word(_mm_cvtsi128_si32(_mm_castps_si128(s.xmm[0]))));
    s.store(0x2b7bfcu, esi + 4u, 4u);
    s.push_word(0x2b7c03u, 0x2b7c08u);
    copy_path(s);
    edx = s.read(0x2b7c08u, esp + 0x48u);
    eax = s.read(0x2b7c0cu, esp + 0x4cu);
    ecx = s.read(0x2b7c10u, esp + 0x44u);
    s.at(0x2b7c14u);
    esp = s.flags.plus(esp, 12u, 4u);
    small_store(s, 0x2b7c17u, edi + 0xffu, ebx);
    s.at(0x2b7c1du);
    edi = s.flags.logic(0xffffffffu, 4u);
    s.store(0x2b7c20u, esp + 0x18u, edx);
    s.store(0x2b7c24u, esp + 0x1cu, eax);
    s.at(0x2b7c28u);
    s.flags.minus(ebp, ebx, 4u);
    s.at(0x2b7c2au);
    s.set(2, s.flags.zf, 1u);
    s.push_word(0x2b7c2du, 2u);
    s.at(0x2b7c2fu);
    eax = esp + 0x10u;
    s.store(0x2b7c33u, esp + 0x18u, ecx);
    s.set(1, s.read(0x2b7c37u, esp + 0x48u, 1u), 1u);
    s.store(0x2b7c3bu, esp + 0x10u, ebx);
    small_store(s, 0x2b7c3fu, esp + 0x31u, edx);
    s.push_word(0x2b7c43u, eax);
    s.at(0x2b7c44u);
    ebx = esi;
    s.at(0x2b7c46u);
    eax = request_bytes;
    s.at(0x2b7c4bu);
    edx = signed_write_worker;
    s.store(0x2b7c50u, esp + 0x18u, ebp);
    s.store(0x2b7c54u, esp + 0x28u, edi);
    s.store(0x2b7c58u, esp + 0x2cu, edi);
    s.store(0x2b7c5cu, esp + 0x30u, esi);
    small_store(s, 0x2b7c60u, esp + 0x34u, ecx);
    s.push_word(0x2b7c64u, 0x2b7c69u);
    make_request(s, 0x2b7c69u);
    s.at(0x2b7c69u);
    ecx = s.flags.logic(0u, 4u);
    s.at(0x2b7c6bu);
    s.flags.minus(eax, edi, 4u);
    edi = s.pop_word(0x2b7c6du);
    s.at(0x2b7c6eu);
    s.set(1, !s.flags.zf, 1u);
    ebp = s.pop_word(0x2b7c71u);
    s.at(0x2b7c72u);
    s.set(0, ecx, 1u);
    ebx = s.pop_word(0x2b7c74u);
    s.at(0x2b7c75u);
    esp = s.flags.plus(esp, local_bytes, 4u);
    s.finish(0x2b7c78u, 0x21df86u, 20u);
}

void forward_worker_request(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x1ab3c0u, esp + 4u);
    const auto size = std::bit_cast<std::int8_t>(std::uint8_t(s.read(0x1ab3c4u, eax + 0x27u, 1u)));
    ecx = Word(std::int32_t(size));
    s.push_word(0x1ab3c8u, ecx);
    s.at(0x1ab3c9u);
    edx = eax + 4u;
    s.push_word(0x1ab3ccu, edx);
    s.push_word(0x1ab3cdu, eax);
    const auto callback = r(s.memory, eax, 4u);
    if ((callback != signed_file_worker && callback != signed_write_worker) || ecx != request_bytes)
        throw std::runtime_error("Checkpoint signed worker requires its original read or write request");
    s.call(0x1ab3ceu, callback, 0x1ab3d0u, 12u);
    s.finish(0x1ab3d0u, 0x12363cu, 4u);
}

void run(void (*body)(Frame &), Word caller, SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (r(memory, abi.gp[4], 4u) != caller)
        throw std::runtime_error("Checkpoint signed queue requires its original caller");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        body(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace

void native_campaign_checkpoint_signed_queue_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run(submit_signed_read, 0x21df16u, memory, abi, fp, services, observe);
}

void native_campaign_checkpoint_signed_write_queue_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run(submit_signed_write, 0x21df86u, memory, abi, fp, services, observe);
}

void native_campaign_checkpoint_signed_worker_handoff_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run(forward_worker_request, 0x12363cu, memory, abi, fp, services, observe);
}

} // namespace halo2
