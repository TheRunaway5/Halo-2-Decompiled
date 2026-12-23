#pragma once

#include "halo2/cache.hpp"
#include "halo2/source_execution_inputs.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <utility>
#include <vector>

namespace halo2 {
namespace native_display_cache {struct ClockAccess;}

// Whole 12F110 is a command-clock operation even when caches are private.
// Only its external 33B595 samples and the 12EF60 pressure input travel.
// Each executor runs its own real sweep, dequeues, page operations, pressure
// adjustment and request reset. Neither jobs nor returned values are cloned.
class SourceTextureScheduleTu15 final {
    // This tape owns only 33B595 inputs. It never tracks calls, stores
    // or topology. Keep it bound while a cache kernel holds its short
    // write window, including during replay of a skipped display prefix.
    inline static thread_local const SourceExecutionInputs* active_clock_{};
    struct Binding {
        SourceExecutionInputBinding binding;
        const SourceExecutionInputs* previous;
        Binding(SourceRuntimeMemory& bank,SourceExecutionInputs& clock)
            :binding(bank,clock),previous(std::exchange(active_clock_,&clock)) {}
        ~Binding(){active_clock_=previous;}
    };
    friend struct native_display_cache::ClockAccess;
    static SourceRuntimeNativeWriteWindow cache_window(SourceRuntimeMemory& bank,
        std::span<const SourceRuntimeNativeWriteRange> ranges,const SourceRuntimeWriteSerial& serial,
        std::span<const void* const> inert) noexcept {
        using Window=SourceRuntimeNativeWriteWindow;
        const bool bound=active_clock_ && source_execution_inputs(bank)==active_clock_ && !active_clock_->tracks_calls();
        return Window(bank,ranges,serial,inert,Window::TextureClock{bound});
    }
    using Word=std::uint32_t;
    static constexpr Word pressure=0x4ef1c0u;
    static Word read(const SourceRuntimeMemory& memory,Word at) {
        const auto bytes=memory.view(at,sizeof(Word));
        if constexpr (std::endian::native==std::endian::little) {
            Word value;
            std::memcpy(&value,bytes.data(),sizeof value);
            return value;
        } else return Bytes(bytes).u32(0);
    }
    struct Clock {
        Word allocator,epoch,pages,deadline;
        bool operator==(const Clock&) const=default;
        explicit Clock(const SourceRuntimeMemory& memory)
            :allocator(read(memory,0x4f2d34u)),epoch(read(memory,0x4f2d58u)),
             pages(read(memory,allocator+0x38u)),deadline(read(memory,0x4f2d50u)) {}
    };
    struct Step {
        Clock before,after;
        Word queue_pressure;
        std::array<SourceExecutionInput,2> inputs{};
        unsigned count{};
    };
    std::vector<Step> pending_;
public:
    // With a private display the command thread still supplies the live
    // 33B595 input. Only that recorder may take a comparison sample. A
    // consuming display or an unrelated recording owns its own inputs.
    static bool samples_host_clock(const SourceRuntimeMemory& bank) noexcept {
        const auto* inputs=source_execution_inputs(bank);
        return !inputs || (inputs==active_clock_ && !inputs->replaying() && !inputs->tracks_calls());
    }
    template<class Run> void capture(SourceRuntimeMemory& command,Run run) {
        const Clock before(command);
        const auto queue_pressure=read(command,pressure);
        SourceExecutionInputs clock(2);
        {
            Binding binding(command,clock);
            run();
        }
        const auto samples=clock.finish();
        if(samples.empty() || samples.size()>2)
            throw FormatError("Local texture update lost its native deadline input");
        Step step{before,Clock(command),queue_pressure};
        for(const auto& input:samples) {
            if(input.kind!=SourceExecutionInputKind::Milliseconds || input.operand)
                throw FormatError("Local texture update acquired a different external operand");
            step.inputs[step.count++]=input;
        }
        pending_.push_back(step);
    }
    // A skipped display retains the entire ordered command prefix. The
    // consumer never references the producer's mutable input queue.
    class Packet {
        friend class SourceTextureScheduleTu15;
        std::vector<Step> steps_;
    public:
        std::size_t size() const {return steps_.size();}
        template<class Run> void consume(SourceRuntimeMemory& display,Run run) {
            auto steps=std::exchange(steps_,{});
            for(const auto& step:steps) {
                if(Clock(display)!=step.before)
                    throw FormatError("Local texture scheduler crossed an unobserved cache epoch");
                const auto original=read(display,pressure);
                const auto set_pressure=[&](Word value) {
                    display.write(pressure,std::as_bytes(std::span(&value,1)));
                };
                SourceExecutionInputs clock(std::span(step.inputs).first(step.count),2);
                if(original!=step.queue_pressure)set_pressure(step.queue_pressure);
                try {
                    Binding binding(display,clock);
                    run();
                } catch(...) {
                    if(original!=step.queue_pressure)set_pressure(original);
                    throw;
                }
                if(original!=step.queue_pressure)set_pressure(original);
                clock.finish();
                if(Clock(display)!=step.after || read(display,0x4f2d54u))
                    throw FormatError("Local texture scheduler did not complete its native cache update");
            }
        }
    };
    Packet publish() {
        Packet result;
        result.steps_=std::exchange(pending_,{});
        return result;
    }
};
} // namespace halo2
