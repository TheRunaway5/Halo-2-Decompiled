#pragma once

#include <atomic>
#include <memory>
#include <stdexcept>
#include <thread>

namespace halo2::detail {

// Only the enumerated presentation objects take part. Their checkpoints keep
// the original creating thread id. Forks and independent matches do not inherit
// the display grant. No native runtime, memory bank or observer uses this path.
class LocalPresentationAdapters final {
    struct Group {
        const std::thread::id command=std::this_thread::get_id();
        const std::thread::id display;
        std::atomic<bool> borrowed{};
        explicit Group(std::thread::id id):display(id) {}
        void check_command() const {
            if(command!=std::this_thread::get_id())
                throw std::logic_error("Foreign presentation adapter handoff");
        }
    };
    std::shared_ptr<Group> group_;
    bool sealed_{};
public:
    class Owner {
        friend class LocalPresentationAdapters;
        const std::thread::id creator_=std::this_thread::get_id();
        std::shared_ptr<const Group> group_;
    public:
        Owner()=default;
        Owner(const Owner&)=delete;
        Owner& operator=(const Owner&)=delete;
        bool on_display() const noexcept {
            return group_ && group_->display==std::this_thread::get_id() &&
                   group_->borrowed.load(std::memory_order_acquire);
        }
        operator std::thread::id() const noexcept {
            return group_ && group_->borrowed.load(std::memory_order_acquire)?group_->display:creator_;
        }
    };
    class Frame {
        friend class LocalPresentationAdapters;
        std::shared_ptr<Group> group_;
    public:
        explicit Frame(LocalPresentationAdapters& adapters):group_(adapters.group_) {
            if(group_)group_->check_command();
            adapters.sealed_=true;
            if(!group_)return;
            if(group_->borrowed.exchange(true,std::memory_order_acq_rel))
                throw std::logic_error("Nested presentation adapter loan");
        }
        Frame(const Frame&)=delete;
        Frame& operator=(const Frame&)=delete;
        // On the command executor after the display's release signal, or
        // after a join if the frame stopped before reaching that signal.
        void reclaim() {
            if(!group_)return;
            group_->check_command();
            group_->borrowed.store(false,std::memory_order_release);
            group_.reset();
        }
        ~Frame(){reclaim();}
    };
    LocalPresentationAdapters()=default;
    LocalPresentationAdapters(const LocalPresentationAdapters&)=delete;
    LocalPresentationAdapters& operator=(const LocalPresentationAdapters&)=delete;
    void bind(std::thread::id display) {
        if(group_ || sealed_ || display==std::thread::id{} || display==std::this_thread::get_id())
            throw std::logic_error("Invalid presentation adapter executor");
        group_=std::make_shared<Group>(display);
    }
    void attach(Owner& owner,bool busy=false) {
        if(!group_ || sealed_ || owner.group_ || busy || owner.creator_!=group_->command)
            throw std::logic_error("Invalid presentation adapter enrollment");
        group_->check_command();
        owner.group_=group_;
    }
    template<typename Adapter> void include(Adapter& adapter) {
        adapter.attach_presentation(*this);
    }
    [[nodiscard]] Frame lend() {return Frame(*this);}
};
} // namespace halo2::detail
