#pragma once
#include <vulkan/vulkan.h>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>

namespace halo2::detail {

// Ownership of the Vulkan queue passes to this worker between submit and
// finish. Only the four handles/indices below cross that boundary. Neither
// the views nor the simulation, target leases or command buffer are borrowed.
struct PresentImage {
    VkQueue queue{};
    VkSemaphore ready{};
    VkSwapchainKHR swapchain{};
    std::uint32_t image{};

    VkResult send(PFN_vkQueuePresentKHR present) const noexcept {
        VkPresentInfoKHR info{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        info.waitSemaphoreCount=1;
        info.pWaitSemaphores=&ready;
        info.swapchainCount=1;
        info.pSwapchains=&swapchain;
        info.pImageIndices=&image;
        return present(queue,&info);
    }
};

// One outstanding presentation at most. A completed result still owns the
// slot until consumed, including OUT_OF_DATE, SUBOPTIMAL and device errors.
class PresentWorker {
public:
    using Clock=std::chrono::steady_clock;
    struct Receipt { VkResult result; Clock::time_point completed; };

    explicit PresentWorker(PFN_vkQueuePresentKHR present)
        :present_(present),thread_([this]{run();}) {}
    ~PresentWorker() {
        {
            std::lock_guard lock(mutex_);
            stopping_=true;
        }
        changed_.notify_one();
        thread_.join();
    }
    PresentWorker(const PresentWorker&)=delete;
    PresentWorker& operator=(const PresentWorker&)=delete;

    void submit(PresentImage image) {
        {
            std::lock_guard lock(mutex_);
            if(outstanding_)throw std::logic_error("Vulkan presentation already owns the queue");
            outstanding_=true;
            image_=image;
        }
        changed_.notify_one();
    }

    // A nonblocking test lets the CPU prepare another view while the driver
    // still owns the queue. All queue users and teardown take the waiting path.
    std::optional<Receipt> finish(bool wait=true) {
        std::unique_lock lock(mutex_);
        if(!outstanding_)return {};
        if(wait)changed_.wait(lock,[&]{return receipt_.has_value();});
        if(!receipt_)return {};
        const auto result=receipt_;
        receipt_.reset();
        outstanding_=false;
        return result;
    }

private:
    void run() {
        std::unique_lock lock(mutex_);
        for(;;) {
            changed_.wait(lock,[&]{return stopping_ || image_.has_value();});
            if(!image_)return;
            const auto image=*image_;
            image_.reset();
            lock.unlock();
            const Receipt receipt{image.send(present_),Clock::now()};
            lock.lock();
            receipt_=receipt;
            changed_.notify_one();
        }
    }
    PFN_vkQueuePresentKHR present_;
    std::mutex mutex_;
    std::condition_variable changed_;
    bool stopping_{},outstanding_{};
    std::optional<PresentImage> image_;
    std::optional<Receipt> receipt_;
    std::thread thread_;
};
} // namespace halo2::detail
