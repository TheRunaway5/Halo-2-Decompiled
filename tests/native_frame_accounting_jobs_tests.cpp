#include "halo2/detail/native_frame_accounting.hpp"
#include "halo2/native_execution_accounting.hpp"
#include "gameplay/multiplayer/local_presentation_executor.hpp"
#include <array>
#include <atomic>
#include <barrier>
#include <cstdlib>
#include <iostream>
#include <thread>

namespace {
using namespace halo2;
using Frame = execution_accounting::FrameScope;
constexpr execution_accounting::UnitIdentity unit{"job.cpp", "a", "b", "tu15"};
execution_accounting::Counter calls(&unit, "feed", 1);
std::array<std::atomic<unsigned>, Frame::count + 1> expected{};
struct Fault {};

void require(bool ok) {
    if (!ok) throw std::logic_error("Unexpected accounting executor or phase");
}
void visit(Frame::Phase phase) {
    require(Frame::current == phase);
    execution_accounting::Scope record(calls, 1);
    record.literal();
    ++expected[phase];
}

// Two outstanding tasks must use both the worker and the caller when
// workers are available. Keep nested work on its normal inline path.
void batch(Frame::Phase phase, bool fail) {
    const auto caller = std::this_thread::get_id();
    const bool parallel = native_parallel_workers() != 0;
    std::barrier rendezvous(2);
    std::atomic<bool> remote{};
    bool stopped = false;
    try {
        native_parallel_for(2, [&](std::size_t index) {
            if (parallel) rendezvous.arrive_and_wait();
            if (caller != std::this_thread::get_id()) remote = true;
            visit(phase);
            {
                Frame nested(Frame::update);
                native_parallel_for(2, [](std::size_t) { visit(Frame::update); });
                if (fail && index == 0) throw Fault{};
            }
            visit(phase);
        });
    } catch (Fault) { stopped = true; }
    require(stopped == fail && remote == parallel);
    visit(phase);
}

void overlaps() {
    const auto caller = std::this_thread::get_id();
    const char *setting = std::getenv("HALO2_REFERENCE_SERIAL_NATIVE");
    const bool serial = setting && *setting;
    {
        Frame frame(Frame::effects);
        const auto job = [&] {
#if defined(__x86_64__) && !defined(_MSC_VER)
            require((caller == std::this_thread::get_id()) == serial);
#endif
            visit(Frame::effects);
            Frame nested(Frame::late);
            visit(Frame::late);
        };
        native_overlap_run2(job, job, [] {
            Frame command(Frame::command);
            visit(Frame::command);
        });
        bool failed = false;
        try {
            native_overlap_run([] {
                visit(Frame::effects);
                Frame nested(Frame::move);
                visit(Frame::move);
                throw Fault{};
            }, [] { native_overlap_join(); });
        } catch (Fault) { failed = true; }
        require(failed);
        visit(Frame::effects);
    }
    const auto unmarked = [] { visit(Frame::count); };
    native_overlap_run2(unmarked, unmarked, unmarked);
}

void presentation(bool enabled) {
    const auto command_thread = std::this_thread::get_id();
    LocalPresentationExecutor executor(enabled);
    require(executor.parallel() == (enabled && native_parallel_workers() != 0));
    using Order = LocalPresentationExecutor::FinishOrder;
    for (auto order : {Order::concurrent, Order::command_first, Order::display_first}) {
        executor.test_finish_order(order);
        Frame outer(Frame::display);
        bool sampled = false;
        executor.run([&] {
            require(std::this_thread::get_id() == executor.display());
            visit(Frame::display);
            if (executor.parallel()) {
                bool blocked = false;
                try { executor.command([] {}); } catch (const std::logic_error &) { blocked = true; }
                require(blocked);
                executor.accept_sample();
            }
            {
                Frame placed(Frame::placement);
                bool failed = false;
                try {
                    executor.command([&] {
                        require(std::this_thread::get_id() == command_thread);
                        visit(Frame::placement);
                        Frame nested(Frame::move);
                        visit(Frame::move);
                        throw Fault{};
                    });
                } catch (Fault) { failed = true; }
                require(failed);
                visit(Frame::placement);
            }
            executor.command([&] {
                require(std::this_thread::get_id() == command_thread);
                visit(Frame::display);
            });
            executor.release();
            bool closed = false;
            try { executor.command([] {}); } catch (const std::logic_error &) { closed = true; }
            require(closed);
            LocalViewJobs<unsigned> jobs;
            unsigned next{};
            for (unsigned i = 0; i != 4; ++i)
                jobs.add(i, [i] { visit(Frame::display); return i; }, [&](unsigned value) {
                    require(value == next++ && std::this_thread::get_id() == executor.display());
                    visit(Frame::display);
                });
            jobs.finish();
            require(next == 4);
        }, [&] {
            require(std::this_thread::get_id() == command_thread);
            visit(Frame::display);
            Frame command(Frame::command);
            visit(Frame::command);
        }, [&] {
            require(std::this_thread::get_id() == command_thread);
            visit(Frame::display);
            sampled = true;
            return true;
        });
        require(sampled == executor.parallel());
        // Post-join work uses the same persistent lane.
        executor.invoke([] { visit(Frame::display); });
        visit(Frame::display);
    }
    bool failed = false;
    try {
        Frame frame(Frame::command);
        executor.invoke([] {
            visit(Frame::command);
            Frame nested(Frame::placement);
            throw Fault{};
        });
    } catch (Fault) { failed = true; }
    require(failed);
    executor.invoke([] { visit(Frame::count); });
}
} // namespace

int main() {
    visit(Frame::count);
    for (auto phase : {Frame::display, Frame::command, Frame::count}) {
        Frame owner(phase);
        batch(phase, true);
        batch(phase, false);
    }
    overlaps();
    presentation(true);
    presentation(false);
    visit(Frame::count);
    for (auto &count : expected) std::cout << count.load() << ' ';
    std::cout << '\n';
}
