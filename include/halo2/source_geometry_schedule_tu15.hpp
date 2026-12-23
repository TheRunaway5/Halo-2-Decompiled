#pragma once
#include <cstdint>
#include <exception>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace halo2 {
class SourcePhysicsContactMemory;

// 1307C0 can refresh a resident page, enqueue a prediction or call 130980.
// The resulting queue omits hits, duplicates and requests refused under
// pressure. Publish the calls in order so each private allocator can make
// those decisions using its own pages. Never transfer a resource token.
class SourceGeometryScheduleTu15 final {
    using Word=std::uint32_t;
    const SourcePhysicsContactMemory& command_;
    inline static thread_local SourceGeometryScheduleTu15* active_{};
    bool nested_{};
    static SourceGeometryScheduleTu15* recording(const SourcePhysicsContactMemory& source) {
        return active_ && !active_->nested_ && &source==&active_->command_?active_:nullptr;
    }
public:
    struct Action {
        Word header;
        std::optional<Word> request_flags; // absent for 1307C0, including a resident touch
    };
    using Packet=std::vector<Action>;
private:
    Packet pending_;
public:
    explicit SourceGeometryScheduleTu15(const SourcePhysicsContactMemory& command):command_(command) {
        if(active_)throw std::logic_error("Local geometry schedule already bound on this executor");
        active_=this;
    }
    SourceGeometryScheduleTu15(const SourceGeometryScheduleTu15&)=delete;
    SourceGeometryScheduleTu15& operator=(const SourceGeometryScheduleTu15&)=delete;
    ~SourceGeometryScheduleTu15() {
        if(active_!=this || nested_)std::terminate();
        active_=nullptr;
    }

    // Enclose the entire original prediction. 130833's nested 130980 is
    // part of that action and must never be delivered a second time.
    class Prediction final {
        SourceGeometryScheduleTu15* owner_;
    public:
        Prediction(const SourcePhysicsContactMemory& source,Word header):owner_(recording(source)) {
            if(owner_) {
                if(header)owner_->pending_.push_back({header,std::nullopt});
                owner_->nested_=true;
            }
        }
        Prediction(const Prediction&)=delete;
        Prediction& operator=(const Prediction&)=delete;
        ~Prediction(){if(owner_)owner_->nested_=false;}
    };
    static void request(const SourcePhysicsContactMemory& source,Word header,Word flags) {
        if(auto* owner=recording(source))owner->pending_.push_back({header,flags});
    }

    template<class Admits> Packet publish(Admits admits) {
        if(recording(command_)!=this)throw std::logic_error("Incomplete local geometry operation");
        for(const auto& action:pending_)if(!admits(action.header))
            throw std::runtime_error("Local geometry request lost its authored section");
        return std::exchange(pending_,{});
    }

    // Both worlds consume 130890 exactly once per completed model frame.
    // The command-side drain owns its 130783 calls and local completions.
    template<class Advance> void advance(Advance run) {
        if(recording(command_)!=this)throw std::logic_error("Nested local geometry frame");
        nested_=true;
        try{run();}
        catch(...){nested_=false;throw;}
        nested_=false;
    }
};
} // namespace halo2
