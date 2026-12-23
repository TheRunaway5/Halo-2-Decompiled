#pragma once
#include "halo2/source_runtime_write_protection.hpp"
#include <memory>

namespace halo2::model_writes {
class Scope;
struct DeferredRows {
    std::span<const SourceRuntimeNativeWriteRange> runs;
    bool claimed{};
};
struct Service {
    void* owner{};
    void (*begin)(void*,Scope&,SourceRuntimeNativeWriteRange,DeferredRows*){};
};
struct Counts {std::uint64_t windows{},stores{},refusals{};};

// Model kernels also run in the standalone cache and original-image oracles,
// which have no live bank. Only the live owner constructs and destroys the
// window. Keep its storage local to the kernel, including for nested calls.
class Scope final {
    using Window=SourceRuntimeNativeWriteWindow;
    alignas(Window) std::byte storage_[sizeof(Window)];
    Window* window_{};
    void (*finish_)(Window*) noexcept{};
    Counts* counts_{};
public:
    Scope()=default;
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    ~Scope(){close();}
    // A retained result may replay its scalar stores only while the original
    // owner still holds the callback-free window for this output.
    bool active() const noexcept {return window_!=nullptr;}
    void begin(Service service,std::uint32_t at,std::size_t bytes,DeferredRows* rows=nullptr) {
        close();
        if(service.begin && bytes)service.begin(service.owner,*this,{at,bytes},rows);
    }
    void borrow(SourceRuntimeMemory& bank,SourceRuntimeNativeWriteRange range,
        const SourceRuntimeWriteSerial& serial,const void* inert,Counts& counts,DeferredRows* rows=nullptr) noexcept {
        close();
        auto* slot=reinterpret_cast<Window*>(storage_);
        const auto allowed=std::span(&inert,1);
        if(rows) {
            std::uint64_t next=range.address;
            for(const auto& [at,n]:rows->runs) {
                if(!n || at<next || std::uint64_t(at)+n>std::uint64_t(range.address)+range.bytes) {
                    ++counts.refusals;
                    return;
                }
                next=std::uint64_t(at)+n;
            }
        }
        auto* window=rows
            ? ::new (slot) Window(bank,rows->runs,serial,inert,Window::DeferredNodes{rows->claimed})
            : range.address>=0x80000000u
            ? std::construct_at(slot,bank,range,serial,allowed,Window::PinPhysicalPages{})
            : std::construct_at(slot,bank,std::span(&range,1),serial,allowed);
        if(!*window) {
            ++counts.refusals;
            std::destroy_at(window);
            return;
        }
        ++counts.windows;
        counts_=&counts;
        window_=window;
        finish_=[](Window* w) noexcept {std::destroy_at(w);};
    }
    void close() noexcept {
        if(window_) {
            counts_->stores+=window_->writes();
            finish_(window_);
            window_=nullptr;
        }
    }
    // A refused extent or a store beyond it must go through the original
    // owner with no outstanding borrow or deferred write count.
    bool store(std::uint32_t at,std::span<const std::byte> bytes) noexcept {
        if(!window_)return false;
        if(window_->store(at,bytes))return true;
        close();
        return false;
    }
};
}
