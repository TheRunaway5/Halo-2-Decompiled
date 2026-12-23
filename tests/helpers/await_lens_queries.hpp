#pragma once
#include "halo2/renderer.hpp"
#include <chrono>
#include <thread>

namespace halo2::test {
// A draw without readback can return before its submission retires. These
// fixtures have exactly one outstanding batch. Return its first nonempty
// result as-is so partial, stale and duplicate deliveries remain observable.
inline auto await_lens_queries(Renderer &renderer) {
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds{3};
    for(;;) {
        auto results=renderer.take_lens_query_results();
        if(!results.empty() || std::chrono::steady_clock::now()>=deadline)return results;
        std::this_thread::yield();
    }
}
}
