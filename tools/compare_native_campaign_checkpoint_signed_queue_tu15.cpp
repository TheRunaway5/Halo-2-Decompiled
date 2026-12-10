#include "checkpoint_signed_queue_comparison_memory.hpp"

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "campaign/native_campaign_cache_read_progress_tu15.hpp"
#include "halo2/native_campaign_checkpoint_signed_queue_tu15.hpp"
#include "halo2/native_campaign_checkpoint_signed_read_tu15.hpp"
#include "halo2/native_synchronization.hpp"

namespace {
using namespace native_campaign_ai_behavior_score_detail;

void verify(bool condition, const char *reason) {
    if (!condition) throw std::runtime_error(reason);
}

SourcePhysicsWorldRuntimeAbi initial_abi(const json &frame) {
    SourcePhysicsWorldRuntimeAbi abi;
    abi.gp = frame.at("gp").get<decltype(abi.gp)>();
    abi.eflags = frame.at("flags");
    abi.x87_status = frame.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{frame.at("fp")[0], frame.at("fp")[2]};
    const auto xmm = unhex(frame.at("xmm"));
    verify(xmm.size() == sizeof(abi.xmm), "invalid SSE fixture");
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    return abi;
}

// The success lanes of the three original Xbox synchronization wrappers.
// The host operation acquires or releases a real mutex or semaphore.
void wait(Frame &s, const NativeSynchronizationServices &sync, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0x2e0478u, 0u);
    s.push_word(0x2e047au, s.read(0x2e047au, esp + 12u));
    s.push_word(0x2e047eu, s.read(0x2e047eu, esp + 12u));
    s.push_word(0x2e0482u, 0x2e0487u);
    s.push_word(0x2e0362u, ebp);
    ebp = esp;
    s.push_word(0x2e0365u, ecx);
    s.push_word(0x2e0366u, ecx);
    s.push_word(0x2e0367u, esi);
    s.push_word(0x2e0368u, s.read(0x2e0368u, ebp + 12u));
    eax = ebp - 8u;
    s.push_word(0x2e036eu, eax);
    s.push_word(0x2e036fu, 0x2e0374u);
    verify(s.read(0x2e01bau, esp + 8u) == UINT32_MAX, "non-infinite source wait");
    eax = s.flags.logic(0u, 4u);
    s.finish(0x2e01e5u, 0x2e0374u, 8u);
    esi = eax;
    s.push_word(0x2e0376u, esi);
    s.push_word(0x2e0377u, s.read(0x2e0377u, ebp + 16u));
    s.push_word(0x2e037au, 1u);
    const auto handle = s.read(0x2e037cu, ebp + 8u);
    s.push_word(0x2e037cu, handle);
    s.push_word(0x2e037fu, 0x2e0385u);
    const auto result = sync.wait(handle, 0u);
    verify(!result.error && result.state == NativeSynchronizationWaitState::Acquired, "host wait did not acquire");
    eax = 0;
    s.finish(0x2e037fu, 0x2e0385u, 16u);
    s.flags.logic(eax, 4u);
    verify(s.read(0x2e0389u, ebp + 16u) == 0, "unexpected alertable wait");
    s.flags.minus(0u, 0u, 4u);
    esi = s.pop_word(0x2e03a1u);
    esp = ebp;
    ebp = s.pop_word(0x2e03a2u);
    s.finish(0x2e03a3u, 0x2e0487u, 12u);
    s.finish(0x2e0487u, continuation, 8u);
}

void release(Frame &s, const NativeSynchronizationServices &sync, Word continuation) {
    auto &esp = s.gp[4];
    s.push_word(0x2e0342u, 0u);
    const auto handle = s.read(0x2e0344u, esp + 8u);
    s.push_word(0x2e0344u, handle);
    s.push_word(0x2e0348u, 0x2e034eu);
    verify(!sync.release_mutex(handle), "host mutex release failed");
    s.finish(0x2e0348u, 0x2e034eu, 8u);
    s.gp[0] = s.flags.logic(0u, 4u);
    s.gp[0] = s.flags.increment(0u, 4u, false);
    s.finish(0x2e035fu, continuation, 4u);
}

void signal(Frame &s, const NativeSynchronizationServices &sync, Word continuation) {
    auto &esp = s.gp[4];
    const auto previous_at = s.read(0x2e02c4u, esp + 12u);
    s.push_word(0x2e02c4u, previous_at);
    const auto count = s.read(0x2e02c8u, esp + 12u);
    s.push_word(0x2e02c8u, count);
    const auto handle = s.read(0x2e02ccu, esp + 12u);
    s.push_word(0x2e02ccu, handle);
    s.push_word(0x2e02d0u, 0x2e02d6u);
    const auto result = sync.release_semaphore(handle, std::int32_t(count));
    verify(!result.error && result.previous_count.has_value(), "host semaphore release failed");
    if (previous_at) s.store(0x800000deu, previous_at, Word(*result.previous_count));
    s.finish(0x2e02d0u, 0x2e02d6u, 12u);
    s.gp[0] = s.flags.logic(0u, 4u);
    s.gp[0] = s.flags.increment(0u, 4u, false);
    s.finish(0x2e02e7u, continuation, 12u);
}

void compare_banks(const Memory &memory, const json &row) {
    for (const auto &bank : row.at("banks")) {
        const auto address = bank.at(0).get<Word>();
        const auto &actual = memory.banks.at(address);
        const auto expected = unhex(bank.at(2));
        const auto mismatch = std::mismatch(actual.begin(), actual.end(), expected.begin());
        if (mismatch.first != actual.end())
            throw std::runtime_error("different memory at " + std::to_string(address + (mismatch.first - actual.begin())));
    }
}

void compare_stores(const json &stores, const json &expected) {
    if (stores == expected) return;
    std::size_t index = 0;
    while (index < stores.size() && index < expected.size() && stores[index] == expected[index]) ++index;
    throw std::runtime_error("different ordered store " + std::to_string(index) + " native " +
        (index < stores.size() ? stores[index].dump() : "end") + " original " +
        (index < expected.size() ? expected[index].dump() : "end"));
}

struct WorkerBoundary {};

void compare_lane(const json &row, const NativeSynchronizationServices &sync, bool worker, bool writer) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto abi = initial_abi(row.at("before"));
    const auto fp = *abi.floating_point;
    auto stores = json::array();
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = [&](auto &mem, const auto &call, auto &child, const auto &note) {
        if (worker && call.instruction == 0x1ab3ceu && call.target == (writer ? 0x2b7820u : 0x2b74d0u) && !call.tail)
            throw WorkerBoundary{};
        if (writer && !call.tail && call.instruction == 0x21df81u && call.target == 0x2b7bd0u) {
            native_campaign_checkpoint_signed_write_queue_tu15(mem, child, fp, services, note);
            return;
        }
        Frame frame(mem, note, services, SourcePhysicsContactImage::TitleUpdate15);
        frame.load(child);
        const auto continuation = r(mem, child.gp[4], 4u);
        verify(!call.tail && continuation == call.instruction + 5u, "different synchronization frame");
        if (call.target == 0x2e0478u) wait(frame, sync, continuation);
        else if (call.target == 0x2e0342u) release(frame, sync, continuation);
        else if (call.target == 0x2e02c4u) signal(frame, sync, continuation);
        else throw std::runtime_error("unexpected synchronization owner");
        child = frame.save();
    };
    if (worker) {
        physics_step_detail::FpScope controls(fp);
        Frame scheduler(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
        scheduler.load(abi);
        auto dispatch = [&](Frame &state, Word target, Word site) {
            if (site == 0x123639u && target == 0x1ab3c0u) {
                auto job = state.save();
                try {
                    native_campaign_checkpoint_signed_worker_handoff_tu15(memory, job, fp, services, observe);
                } catch (const WorkerBoundary &) {
                    state.load(job);
                    throw;
                }
                throw std::runtime_error("signed-worker boundary was never reached");
            }
            state.required(site, target, false);
        };
        try {
            native_campaign_cache_read_progress_tu15::ReadWorkerPass(scheduler, dispatch).run(true);
            throw std::runtime_error("original scheduler must hand off a signed job");
        } catch (const WorkerBoundary &) {
            abi = scheduler.save();
        }
    } else if (writer) {
        native_campaign_checkpoint_signed_write_tu15(memory, abi, fp, services, observe);
    } else {
        native_campaign_checkpoint_signed_queue_tu15(memory, abi, fp, services, observe);
    }
    compare_stores(stores, row.at("stores"));
    compare_banks(memory, row);
    check_frame(abi, row.at("after"), 0xed5u);
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto cases = json::parse(input);
    unsigned handoffs = 0, returns = 0, rejections = 0;
    for (const auto &row : cases) try {
        NativeSynchronization handles({0x31u, 0x34u});
        const auto sync = handles.services();
        const auto first = sync.create_mutex(false);
        const auto second = sync.create_mutex(false);
        const auto initial_count = row.at("initial_pending").get<unsigned>();
        const auto semaphore = sync.create_semaphore(std::int32_t(initial_count), 150);
        verify(!first.error && !second.error && !semaphore.error && first.handle == 0x31u &&
            second.handle == 0x32u && semaphore.handle == 0x33u, "unexpected synchronization aliases");
        const bool writer = row.value("writer", false);
        const bool accepted = row.value("accepted", true);
        compare_lane(row.at("producer"), sync, false, writer);
        verify(handles.checkpoint().objects.at(2).count == int(initial_count + unsigned(accepted)),
            "permit count differed on signed request return");
        returns += accepted;
        rejections += !accepted;
        if (!row.at("worker").is_null()) {
            compare_lane(row.at("worker"), sync, true, writer);
            verify(handles.checkpoint().objects.at(2).count == int(initial_count), "worker did not consume permit");
            ++handoffs;
        }
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << returns << " exact signed queue returns, " << handoffs << " exact signed worker handoffs";
    if (rejections) std::cout << ", " << rejections << " exact profile refusals";
    std::cout << '\n';
}
