#pragma once

#include <functional>
#include <memory>
#include <thread>

namespace halo2 {

// A retained native owner needs the same executor from construction through
// destruction. Unlike the two shared overlap jobs this lane can itself start
// posing jobs. The caller can wait on it with native_overlap_join/finished_by.
class NativeExecutionLane final {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    // A pool-only timing control leaves dedicated executors available.
    static bool available() noexcept;
    NativeExecutionLane();
    ~NativeExecutionLane();
    NativeExecutionLane(const NativeExecutionLane&)=delete;
    NativeExecutionLane& operator=(const NativeExecutionLane&)=delete;
    std::thread::id executor() const noexcept;
    void run(const std::function<void()>& task,const std::function<void()>& concurrent);
};

} // namespace halo2
