#pragma once

#include "halo2/detail/native_process_startup.hpp"
#include "halo2/source_tu15_interrupt.hpp"

#include <bit>

namespace halo2::native_tu15_interrupt {

template<class State>
struct Dispatch {
    native_process_startup::Frame<State> frame;

    static constexpr std::uint32_t dispatch_running = 0x80035c08u;
    static constexpr std::uint32_t software_interrupt_disabled = 0x80035c34u;
    static constexpr std::uint32_t processor_state = 0x80035bdcu;
    static constexpr std::uint32_t current_irql = 0x80035c00u;
    static constexpr std::uint32_t bitmask_by_irql = 0x800142a4u;
    static constexpr std::uint32_t pending_interrupts = 0x80035a1cu;
    static constexpr std::uint32_t interrupt_routines = 0x80035938u;
    static constexpr std::uint32_t pic_mask = 0x80035a24u;
    static constexpr std::uint32_t interrupt_enable = 0x200u;
    static constexpr std::uint32_t saved_irql = 0x54u;
    static constexpr std::uint32_t dispatch_level = 2;

    auto &flags() const { return frame.flags(); }

    std::uint32_t read_owned(std::uint32_t site,std::uint32_t address) {
        if(!frame.state.data)throw SourceTu15TimerDataUnavailable({site,address,4});
        frame.state.data(frame.state.memory,{site,address,4});
        return physics_step_detail::r(frame.state.memory,address,4);
    }

    void call(std::uint32_t site,std::uint32_t target,std::uint32_t resume) {
        frame.push(site,resume);
        frame.state.required(site,target,false);
    }

    void call_pending_interrupt(std::uint32_t site,std::uint32_t resume) {
        frame.push(site,resume);
        const auto target=read_owned(site,interrupt_routines+frame.scratch*4u);
        frame.state.required(site,target,false);
    }

    void restore_interrupt_flags(std::uint32_t restore,std::uint32_t ret) {
        const auto saved=frame.pop(restore);
        frame.state.other_flags=saved&~0x8d5u;
        flags().load(saved);
        (void)frame.pop(ret);
    }

    void write_pic_mask(std::uint32_t site,std::uint16_t port) {
        frame.at(site);
        if(!frame.state.ports)throw std::runtime_error("Original PIC output requires its port owner");
        frame.state.ports({site,port,std::uint8_t(frame.result)});
    }

    void lower_irql() {
        frame.at(0x80014368u);
        frame.scratch=flags().logic(frame.scratch&0xffu,4);
        frame.push(0x8001436eu,frame.state.other_flags|flags().bits());
        frame.at(0x8001436fu);
        frame.state.other_flags&=~interrupt_enable;
        frame.store(0x80014370u,current_irql,frame.scratch);
        frame.at(0x80014376u);
        frame.link=read_owned(0x80014376u,pending_interrupts);
        frame.at(0x8001437cu);
        const auto unmasked=read_owned(0x8001437cu,bitmask_by_irql+frame.scratch*4u);
        frame.link=flags().logic(frame.link&unmasked,4);
        frame.at(0x80014383u);
        if(flags().zf) {
            restore_interrupt_flags(0x80014385u,0x80014386u);
            return;
        }

        frame.at(0x80014388u);
        flags().zf=frame.link==0;
        if(frame.link)frame.scratch=31u-std::countl_zero(frame.link);
        frame.at(0x8001438bu);
        flags().minus(frame.scratch,dispatch_level,4);
        frame.at(0x8001438eu);
        if(flags().cf || flags().zf) {
            call_pending_interrupt(0x80014390u,0x80014397u);
            restore_interrupt_flags(0x80014397u,0x80014398u);
            return;
        }

        frame.at(0x80014399u);
        frame.result=read_owned(0x80014399u,pic_mask);
        write_pic_mask(0x8001439eu,0x21u);
        frame.at(0x800143a0u);
        frame.result=flags().right(frame.result,8,4,false);
        write_pic_mask(0x800143a3u,0xa1u);
        frame.at(0x800143a5u);
        frame.link=1;
        frame.at(0x800143aau);
        frame.link=flags().shift(frame.link,std::uint8_t(frame.scratch),4);
        frame.at(0x800143acu);
        const auto pending=read_owned(0x800143acu,pending_interrupts);
        physics_step_detail::w(frame.state.memory,frame.state.observe,0x800143acu,pending_interrupts,4,
            flags().logic(pending^frame.link,4));
        call_pending_interrupt(0x800143b2u,0x800143b9u);
        restore_interrupt_flags(0x800143b9u,0x800143bau);
    }

    void save_scheduler_frame() {
        frame.at(0x80018bcau);
        frame.stack=flags().minus(frame.stack,16,4);
        frame.store(0x80018bcdu,frame.stack+12u,frame.enabled);
        frame.store(0x80018bd1u,frame.stack+8u,frame.record);
        frame.store(0x80018bd5u,frame.stack+4u,frame.parameter);
        frame.store(0x80018bd9u,frame.stack,frame.base);
    }

    void restore_scheduler_frame() {
        frame.base=frame.read(0x80018c0bu,frame.stack);
        frame.parameter=frame.read(0x80018c0eu,frame.stack+4u);
        frame.record=frame.read(0x80018c12u,frame.stack+8u);
        frame.enabled=frame.read(0x80018c16u,frame.stack+12u);
        frame.at(0x80018c1au);
        frame.stack=flags().plus(frame.stack,16,4);
    }

    void switch_dispatch_thread() {
        save_scheduler_frame();
        frame.at(0x80018bdcu);
        frame.enabled=processor_state;
        frame.record=frame.read(0x80018be2u,frame.enabled+0x2cu);
        frame.parameter=frame.read(0x80018be5u,frame.enabled+0x28u);
        frame.store(0x80018be8u,frame.enabled+0x2cu,0);
        frame.store(0x80018befu,frame.enabled+0x28u,frame.record);
        frame.store(0x80018bf2u,frame.parameter+saved_irql,std::uint8_t(frame.scratch),1);
        frame.at(0x80018bf5u);
        frame.scratch=frame.parameter;
        call(0x80018bf7u,0x8001bd68u,0x80018bfcu);
        set_low(frame.scratch,frame.read(0x80018bfcu,frame.parameter+saved_irql,1));
        call(0x80018bffu,0x80018dc0u,0x80018c04u);
        frame.at(0x80018c04u);
        set_low(frame.result,flags().logic(std::uint8_t(frame.result),1));
        set_low(frame.scratch,frame.read(0x80018c06u,frame.record+saved_irql,1));
        frame.at(0x80018c09u);
        if(!flags().zf) {
            frame.at(0x80018c22u);
            set_low(frame.scratch,1);
            frame.push(0x80018c24u,0x80018c29u);
            lower_irql();
            frame.at(0x80018c29u);
            frame.result=flags().logic(0,4);
            call(0x80018c2bu,0x8001bb3du,0x80018c30u);
            frame.at(0x80018c30u);
            frame.scratch=flags().logic(0,4);
            frame.at(0x80018c32u);
        }
        restore_scheduler_frame();
        frame.at(0x80018c1du);
        lower_irql();
    }

    static void set_low(std::uint32_t &word,std::uint32_t value) {
        word=(word&0xffffff00u)|std::uint8_t(value);
    }

    void finish_dispatch() {
        frame.at(0x80018ba0u);
        flags().minus(read_owned(0x80018ba0u,dispatch_running),0,4);
        frame.at(0x80018ba7u);
        if(!flags().zf) {
            frame.at(0x80018bc5u);
            flags().minus(std::uint8_t(frame.scratch),dispatch_level,1);
            frame.at(0x80018bc8u);
            if(flags().sf!=flags().of) {
                switch_dispatch_thread();
                return;
            }
            frame.at(0x80018baeu);
            flags().minus(read_owned(0x80018baeu,software_interrupt_disabled),0,4);
            frame.at(0x80018bb5u);
            if(flags().zf) {
                frame.push(0x80018bb7u,frame.scratch);
                frame.at(0x80018bb8u);
                set_low(frame.scratch,dispatch_level);
                call(0x80018bbau,0x80014128u,0x80018bbfu);
                frame.scratch=frame.pop(0x80018bbfu);
                frame.at(0x80018bc0u);
                lower_irql();
                return;
            }
        }
        frame.at(0x80018ba9u);
        lower_irql();
    }
};

template<class State>
void lower_irql(State &state) {
    Dispatch<State>{{state}}.lower_irql();
}

template<class State>
void finish_dispatch(State &state) {
    Dispatch<State>{{state}}.finish_dispatch();
}

} // namespace halo2::native_tu15_interrupt
