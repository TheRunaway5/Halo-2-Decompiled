#pragma once

#include "halo2/detail/native_process_startup.hpp"
#include "halo2/source_tu15_timer.hpp"

namespace halo2::native_tu15_kernel_timer {

template<class State>
struct TimerProcedures {
    native_process_startup::Frame<State> frame;

    static constexpr auto current_irql = 0x80035c00u;
    static constexpr auto bucket_count = 32u;
    static constexpr auto list_link = 8u;
    static constexpr auto timer_type = 8u;
    static constexpr auto timer_absolute = 1u;
    static constexpr auto timer_inserted = 3u;
    static constexpr auto timer_signal = 4u;
    static constexpr auto timer_waiters = 8u;
    static constexpr auto due_low = 16u;
    static constexpr auto due_high = 20u;
    static constexpr auto timer_links = 24u;
    static constexpr auto timer_dpc = 32u;
    static constexpr auto timer_period = 36u;
    static constexpr auto system_clock = 0x8003a880u;
    static constexpr auto interrupt_clock = 0x8003a890u;
    static constexpr auto timer_buckets = 0x8003a900u;
    static constexpr auto reciprocal_low = 0x80010cc8u;
    static constexpr auto reciprocal_high = 0x80010cccu;
    static constexpr auto reciprocal_shift = 0x80010cd0u;

    auto &flags() const { return frame.flags(); }
    auto saved_timer() const { return frame.base-4u; }

    auto read_owned(std::uint32_t site,std::uint32_t address,unsigned width=4) {
        frame.at(site);
        auto &state=frame.state;
        if(!state.data_owner)throw SourceTu15TimerDataUnavailable({site,address,width});
        state.data_owner(state.memory,{site,address,width});
        return physics_step_detail::r(state.memory,address,width);
    }

    static void set_low(std::uint32_t &word,std::uint32_t value) {
        word=(word&0xffffff00u)|std::uint8_t(value);
    }

    void call_owner(std::uint32_t site,std::uint32_t target,std::uint32_t resume) {
        frame.push(site,resume);
        frame.state.required(site,target,false);
    }

    void clear_inserted(std::uint32_t site,std::uint32_t timer) {
        const auto status=timer+timer_inserted;
        (void)frame.read(site,status,1);
        physics_step_detail::w(frame.state.memory,frame.state.observe,site,status,1,flags().logic(0,1));
    }

    void read_clock_sample(std::uint32_t first,std::uint32_t clock) {
        frame.result=read_owned(first,clock+4u);
        frame.scratch=read_owned(first+5u,clock);
        flags().minus(frame.result,read_owned(first+11u,clock+8u),4);
    }

    void read_clock(std::uint32_t first,std::uint32_t clock,std::uint32_t branch,std::uint32_t retry) {
        for(;;) {
            read_clock_sample(first,clock);
            frame.at(branch);
            if(flags().zf)return;
            frame.at(retry);
        }
    }

    void set_one_shot() {
        // The relative offsets retain the right-to-left setup of the
        // callback, zero period, interval and timer record.
        frame.forward(0x800195d6u,frame.stack+16u);
        frame.push(0x800195dau,0);
        frame.forward(0x800195dcu,frame.stack+20u);
        frame.forward(0x800195e0u,frame.stack+20u);
        frame.forward(0x800195e4u,frame.stack+20u);
        frame.push(0x800195e8u,0x800195edu);
        set_timer();
        (void)frame.pop(0x800195edu);
        frame.stack+=16u;
    }

    void raise_dispatch_level() {
        frame.at(0x80014348u);
        frame.result=flags().logic(0,4);
        frame.result=std::uint8_t(read_owned(0x8001434au,current_irql,1));
        frame.store(0x8001434fu,current_irql,2,1);
        (void)frame.pop(0x80014356u);
    }

    void initialize_dpc() {
        frame.result=frame.read(0x8001a384u,frame.stack+4u);
        frame.scratch=frame.read(0x8001a388u,frame.stack+8u);
        const auto flags_byte=frame.result+2u;
        (void)frame.read(0x8001a38cu,flags_byte,1);
        physics_step_detail::w(frame.state.memory,frame.state.observe,0x8001a38cu,flags_byte,1,flags().logic(0,1));
        frame.store(0x8001a390u,frame.result+12u,frame.scratch);
        frame.scratch=frame.read(0x8001a393u,frame.stack+12u);
        frame.store(0x8001a397u,frame.result,0x13u,2);
        frame.store(0x8001a39cu,frame.result+16u,frame.scratch);
        (void)frame.pop(0x8001a39fu);
        frame.stack+=12u;
    }

    void initialize_bucket_table(std::uint32_t start,std::uint32_t table) {
        frame.push(start,bucket_count);
        frame.at(start+2u);
        frame.result=table;
        frame.scratch=frame.pop(start+7u);
        do {
            frame.store(start+8u,frame.result+4u,frame.result);
            frame.store(start+11u,frame.result,frame.result);
            frame.at(start+13u);
            frame.result=flags().plus(frame.result,list_link,4);
            frame.at(start+16u);
            frame.scratch=flags().increment(frame.scratch,4,true);
            frame.at(start+17u);
        } while(!flags().zf);
    }

    void initialize_timer_tables() {
        initialize_bucket_table(0x8001cd34u,0x8003aa20u);
        frame.push(0x8001cd47u,0);
        frame.push(0x8001cd49u,0x8001c29bu);
        frame.push(0x8001cd4eu,0x8003a8c0u);
        frame.push(0x8001cd53u,0x8001cd58u);
        initialize_dpc();
        initialize_bucket_table(0x8001cd58u,0x8003a900u);
        frame.at(0x8001cd6bu);
        frame.result=0x8003a8a8u;
        frame.store(0x8001cd70u,frame.result+4u,frame.result);
        frame.store(0x8001cd75u,frame.result,frame.result);
        (void)frame.pop(0x8001cd7au);
    }

    void initialize_timer() {
        frame.result=frame.read(0x800194c0u,frame.stack+4u);
        const auto type=frame.read(0x800194c4u,frame.stack+8u,1);
        frame.scratch=(frame.scratch&0xffffff00u)|type;
        frame.at(0x800194c8u);
        const auto header=flags().plus(std::uint8_t(frame.scratch),timer_type,1);
        frame.scratch=(frame.scratch&0xffffff00u)|std::uint8_t(header);
        frame.at(0x800194cbu);
        frame.link=flags().logic(0,4);
        frame.store(0x800194cdu,frame.result,std::uint8_t(frame.scratch),1);
        frame.at(0x800194cfu);
        frame.scratch=frame.result+list_link;
        frame.store(0x800194d2u,frame.result+3u,0,1);
        frame.store(0x800194d5u,frame.result+2u,10,1);
        frame.store(0x800194d9u,frame.result+4u,0);
        frame.store(0x800194dcu,frame.result+12u,frame.scratch);
        frame.store(0x800194dfu,frame.scratch,frame.scratch);
        frame.store(0x800194e1u,frame.result+16u,0);
        frame.store(0x800194e4u,frame.result+20u,0);
        frame.store(0x800194e7u,frame.result+36u,0);
        (void)frame.pop(0x800194eau);
        frame.stack+=8u;
    }

    void multiply_reciprocal(std::uint32_t site,std::uint32_t part) {
        const auto factor=read_owned(site,part);
        const auto product=std::uint64_t(frame.result)*factor;
        frame.result=std::uint32_t(product);
        frame.link=std::uint32_t(product>>32);
        flags().cf=flags().of=frame.link!=0;
    }

    void add_carry(std::uint32_t site,std::uint32_t &word) {
        frame.at(site);
        word=flags().plus(word,unsigned(flags().cf),4);
    }

    void shift_bucket_product() {
        frame.at(0x8001cd24u);
        const unsigned count=frame.scratch&31u;
        if(!count)return;
        const auto low=frame.result;
        frame.result=(low>>count)|(frame.link<<(32-count));
        flags().cf=((low>>(count-1))&1u)!=0;
        if(count==1)flags().of=((low^frame.result)>>31)!=0;
        flags().result(frame.result,4);
    }

    void select_bucket() {
        // Store the absolute deadline, then take the bucket from the
        // high part of the deadline times the retained reciprocal.
        frame.at(0x8001ccacu);
        frame.stack=flags().minus(frame.stack,20,4);
        frame.store(0x8001ccafu,frame.stack+16u,frame.enabled);
        frame.enabled=frame.read(0x8001ccb3u,frame.stack+32u);
        frame.scratch=frame.read(0x8001ccb7u,frame.stack+36u);
        frame.enabled=flags().minus(frame.enabled,frame.read(0x8001ccbbu,frame.stack+24u),4);
        frame.scratch=flags().borrow(frame.scratch,frame.read(0x8001ccbfu,frame.stack+28u),4);
        frame.result=frame.read(0x8001ccc3u,frame.stack+40u);
        frame.store(0x8001ccc7u,frame.result+due_low,frame.enabled);
        frame.store(0x8001cccau,frame.result+due_high,frame.scratch);

        frame.at(0x8001cccdu);
        frame.result=frame.enabled;
        multiply_reciprocal(0x8001cccfu,reciprocal_low);
        frame.store(0x8001ccd5u,frame.stack+12u,frame.link);
        frame.at(0x8001ccd9u);
        frame.result=frame.enabled;
        multiply_reciprocal(0x8001ccdbu,reciprocal_high);
        frame.store(0x8001cce1u,frame.stack+8u,frame.result);
        frame.store(0x8001cce5u,frame.stack+4u,frame.link);
        frame.at(0x8001cce9u);
        frame.result=frame.scratch;
        multiply_reciprocal(0x8001ccebu,reciprocal_low);
        frame.store(0x8001ccf1u,frame.stack,frame.link);

        frame.at(0x8001ccf4u);
        frame.enabled=flags().logic(0,4);
        frame.result=flags().plus(frame.result,frame.read(0x8001ccf6u,frame.stack+8u),4);
        add_carry(0x8001ccfau,frame.enabled);
        frame.result=flags().plus(frame.result,frame.read(0x8001ccfdu,frame.stack+12u),4);
        add_carry(0x8001cd01u,frame.enabled);
        frame.at(0x8001cd04u);
        frame.result=frame.scratch;
        multiply_reciprocal(0x8001cd06u,reciprocal_high);
        frame.at(0x8001cd0cu);
        frame.result=flags().plus(frame.result,frame.enabled,4);
        add_carry(0x8001cd0eu,frame.link);
        frame.result=flags().plus(frame.result,frame.read(0x8001cd11u,frame.stack),4);
        add_carry(0x8001cd14u,frame.link);
        frame.result=flags().plus(frame.result,frame.read(0x8001cd17u,frame.stack+4u),4);
        add_carry(0x8001cd1bu,frame.link);
        set_low(frame.scratch,read_owned(0x8001cd1eu,reciprocal_shift,1));
        shift_bucket_product();
        frame.enabled=frame.read(0x8001cd27u,frame.stack+16u);
        frame.at(0x8001cd2bu);
        frame.stack=flags().plus(frame.stack,20,4);
        frame.at(0x8001cd2eu);
        frame.result=flags().logic(frame.result&(bucket_count-1u),4);
        (void)frame.pop(0x8001cd31u);
        frame.stack+=20u;
    }

    bool find_insertion_predecessor() {
        frame.scratch=timer_buckets+frame.result*list_link;
        frame.result=frame.read(0x8001c3f5u,frame.scratch+4u);
        frame.at(0x8001c3f8u);
        flags().minus(frame.result,frame.scratch,4);
        frame.at(0x8001c3fau);
        if(flags().zf)return false;

        frame.parameter=frame.read(0x8001c3fcu,frame.link+due_high);
        for(;;) {
            frame.record=frame.read(0x8001c3ffu,frame.result-(timer_links-due_high));
            frame.at(0x8001c402u);
            flags().minus(frame.parameter,frame.record,4);
            frame.at(0x8001c404u);
            if(flags().zf) {
                frame.enabled=frame.read(0x8001c406u,frame.link+due_low);
                flags().minus(frame.enabled,frame.read(0x8001c409u,frame.result-(timer_links-due_low)),4);
                frame.at(0x8001c40cu);
                if(!flags().cf)return true;
                frame.at(0x8001c412u);
                flags().minus(frame.parameter,frame.record,4);
            }
            frame.at(0x8001c414u);
            if(!flags().cf && !flags().zf)return true;
            frame.result=frame.read(0x8001c41au,frame.result+4u);
            frame.at(0x8001c41du);
            flags().minus(frame.result,frame.scratch,4);
            frame.at(0x8001c41fu);
            if(flags().zf)return false;
        }
    }

    void link_after_predecessor() {
        frame.scratch=frame.read(0x8001c4aeu,frame.result);
        frame.store(0x8001c4b0u,frame.link+timer_links,frame.scratch);
        frame.link=frame.read(0x8001c4b3u,saved_timer());
        frame.store(0x8001c4b6u,frame.link+timer_links+4u,frame.result);
        frame.link=frame.read(0x8001c4b9u,saved_timer());
        frame.at(0x8001c4bcu);
        frame.link=flags().plus(frame.link,timer_links,4);
        frame.store(0x8001c4bfu,frame.scratch+4u,frame.link);
        frame.scratch=frame.read(0x8001c4c2u,saved_timer());
        frame.at(0x8001c4c5u);
        frame.scratch=flags().plus(frame.scratch,timer_links,4);
        frame.store(0x8001c4c8u,frame.result,frame.scratch);
        frame.at(0x8001c4cau);
        frame.result=flags().logic(0,4);
        frame.at(0x8001c4ccu);
        frame.result=flags().increment(frame.result,4,false);
        frame.at(0x8001c4cdu);
    }

    void link_at_bucket_front() {
        frame.result=frame.read(0x8001c421u,frame.scratch);
        frame.store(0x8001c423u,frame.link+timer_links,frame.result);
        frame.link=frame.read(0x8001c426u,saved_timer());
        frame.store(0x8001c429u,frame.link+timer_links+4u,frame.scratch);
        frame.link=frame.read(0x8001c42cu,saved_timer());
        frame.at(0x8001c42fu);
        frame.link=flags().plus(frame.link,timer_links,4);
        frame.store(0x8001c432u,frame.result+4u,frame.link);
        frame.link=frame.read(0x8001c435u,saved_timer());
        frame.at(0x8001c438u);
        frame.result=frame.link+timer_links;
        frame.store(0x8001c43bu,frame.scratch,frame.result);
    }

    void read_insertion_clock() {
        read_clock_sample(0x8001c43du,interrupt_clock);
        frame.store(0x8001c44eu,frame.base+20u,frame.result);
        frame.store(0x8001c451u,frame.base+16u,frame.scratch);
        frame.at(0x8001c454u);
        if(flags().zf)return;
        do {
            frame.at(0x8001c456u);
            read_clock_sample(0x8001c458u,interrupt_clock);
            frame.store(0x8001c469u,frame.base+20u,frame.result);
            frame.store(0x8001c46cu,frame.base+16u,frame.scratch);
            frame.at(0x8001c46fu);
        } while(!flags().zf);
        frame.link=frame.read(0x8001c471u,saved_timer());
    }

    bool deadline_has_passed() {
        frame.record=frame.read(0x8001c474u,frame.link+due_high);
        frame.at(0x8001c477u);
        flags().minus(frame.record,frame.result,4);
        frame.at(0x8001c479u);
        if(flags().zf) {
            flags().minus(frame.read(0x8001c47bu,frame.link+due_low),frame.scratch,4);
            frame.at(0x8001c47eu);
            if(flags().cf || flags().zf)return true;
            frame.at(0x8001c480u);
            flags().minus(frame.record,frame.result,4);
        }
        frame.at(0x8001c482u);
        return flags().cf;
    }

    void signal_and_unlink() {
        clear_inserted(0x8001c484u,frame.link);
        frame.scratch=frame.read(0x8001c488u,saved_timer());
        frame.result=frame.read(0x8001c48bu,frame.scratch+timer_links);
        frame.scratch=frame.read(0x8001c48eu,frame.scratch+timer_links+4u);
        frame.store(0x8001c491u,frame.scratch,frame.result);
        frame.store(0x8001c493u,frame.result+4u,frame.scratch);
        frame.result=frame.read(0x8001c496u,saved_timer());
        frame.store(0x8001c499u,frame.result+timer_signal,1);
        frame.link=frame.read(0x8001c4a0u,saved_timer());
    }

    void insert_timer() {
        frame.push(0x8001c3cfu,frame.base);
        frame.at(0x8001c3d0u);
        frame.base=frame.stack;
        frame.push(0x8001c3d2u,frame.scratch);
        frame.push(0x8001c3d3u,frame.enabled);
        frame.push(0x8001c3d4u,frame.record);
        frame.push(0x8001c3d5u,frame.parameter);
        frame.push(0x8001c3d6u,frame.scratch);
        frame.forward(0x8001c3d7u,frame.base+20u);
        frame.store(0x8001c3dau,saved_timer(),frame.scratch);
        frame.forward(0x8001c3ddu,frame.base+16u);
        frame.forward(0x8001c3e0u,frame.base+12u);
        frame.forward(0x8001c3e3u,frame.base+8u);
        frame.push(0x8001c3e6u,0x8001c3ebu);
        select_bucket();

        frame.link=frame.read(0x8001c3ebu,saved_timer());
        frame.at(0x8001c3eeu);
        if(find_insertion_predecessor())link_after_predecessor();
        else {
            link_at_bucket_front();
            read_insertion_clock();
            if(deadline_has_passed())signal_and_unlink();
            frame.result=frame.read(0x8001c4a3u,frame.link+timer_inserted,1);
        }
        frame.parameter=frame.pop(0x8001c4a7u);
        frame.record=frame.pop(0x8001c4a8u);
        frame.enabled=frame.pop(0x8001c4a9u);
        frame.leave(0x8001c4aau);
        (void)frame.pop(0x8001c4abu);
        frame.stack+=16u;
    }

    bool prepare_relative_interval() {
        // A nonnegative due time is absolute system time. Subtract
        // it from the current system clock to obtain a relative interval.
        flags().minus(frame.read(0x8001c4edu,frame.base+12u),frame.link,4);
        frame.at(0x8001c4f0u);
        if(flags().sf!=flags().of)return true;
        frame.at(0x8001c4f2u);
        read_clock(0x8001c4f6u,system_clock,0x8001c507u,0x8001c4f4u);
        frame.scratch=flags().minus(frame.scratch,frame.read(0x8001c509u,frame.base+8u),4);
        frame.result=flags().borrow(frame.result,frame.read(0x8001c50cu,frame.base+12u),4);
        frame.at(0x8001c50fu);
        if(flags().sf) {
            frame.store(0x8001c525u,frame.base+12u,frame.result);
            frame.result=frame.read(0x8001c528u,saved_timer());
            frame.store(0x8001c52bu,frame.base+8u,frame.scratch);
            frame.store(0x8001c52eu,frame.result+timer_absolute,1,1);
            frame.at(0x8001c532u);
            return true;
        }
        frame.result=frame.read(0x8001c511u,saved_timer());
        frame.store(0x8001c514u,frame.result+timer_signal,1);
        frame.result=frame.read(0x8001c51bu,saved_timer());
        frame.store(0x8001c51eu,frame.result+timer_inserted,std::uint8_t(frame.link),1);
        frame.at(0x8001c521u);
        frame.result=flags().logic(0,4);
        frame.at(0x8001c523u);
        return false;
    }

    void queue_timer_interval() {
        frame.push(0x8001c4cfu,frame.base);
        frame.at(0x8001c4d0u);
        frame.base=frame.stack;
        frame.push(0x8001c4d2u,frame.scratch);
        frame.store(0x8001c4d3u,saved_timer(),frame.scratch);
        frame.store(0x8001c4d6u,frame.scratch+timer_inserted,1,1);
        frame.result=frame.read(0x8001c4dau,saved_timer());
        frame.at(0x8001c4ddu);
        frame.link=flags().logic(0,4);
        frame.store(0x8001c4dfu,frame.result+timer_absolute,0,1);
        frame.result=frame.read(0x8001c4e2u,saved_timer());
        flags().minus(frame.read(0x8001c4e5u,frame.result+timer_period),frame.link,4);
        frame.at(0x8001c4e8u);
        if(flags().zf)frame.store(0x8001c4eau,frame.result+timer_signal,0);
        if(prepare_relative_interval()) {
            read_clock(0x8001c536u,interrupt_clock,0x8001c547u,0x8001c534u);
            frame.push(0x8001c549u,frame.result);
            frame.push(0x8001c54au,frame.scratch);
            frame.forward(0x8001c54bu,frame.base+12u);
            frame.scratch=frame.read(0x8001c54eu,saved_timer());
            frame.forward(0x8001c551u,frame.base+8u);
            frame.push(0x8001c554u,0x8001c559u);
            insert_timer();
        }
        frame.leave(0x8001c559u);
        (void)frame.pop(0x8001c55au);
        frame.stack+=8u;
    }

    void unlink_previous_timer() {
        frame.result=frame.read(0x80019538u,frame.record+timer_links);
        frame.scratch=frame.read(0x8001953bu,frame.record+timer_links+4u);
        clear_inserted(0x8001953eu,frame.record);
        frame.store(0x80019542u,frame.scratch,frame.result);
        frame.store(0x80019544u,frame.result+4u,frame.scratch);
    }

    void notify_expired_timer() {
        frame.at(0x80019568u);
        frame.result=frame.record+timer_waiters;
        flags().minus(frame.read(0x8001956bu,frame.result),frame.result,4);
        frame.at(0x8001956du);
        if(!flags().zf) {
            frame.at(0x8001956fu);
            frame.link=flags().logic(0,4);
            frame.at(0x80019571u);
            frame.scratch=frame.record;
            call_owner(0x80019573u,0x8001c033u,0x80019578u);
        }

        frame.at(0x80019578u);
        flags().logic(frame.parameter,4);
        frame.at(0x8001957au);
        if(flags().zf)return;
        frame.at(0x8001957cu);
        read_clock(0x80019580u,system_clock,0x80019591u,0x8001957eu);
        frame.push(0x80019593u,frame.result);
        frame.push(0x80019594u,frame.scratch);
        frame.forward(0x80019595u,frame.record+timer_dpc);
        call_owner(0x80019598u,0x8001a3c3u,0x8001959du);
    }

    void schedule_next_period() {
        frame.at(0x8001959du);
        flags().logic(frame.enabled,4);
        frame.at(0x8001959fu);
        if(flags().zf)return;

        // The kernel multiplication owner converts milliseconds to a
        // negative interval in 100 ns units.
        frame.result=frame.read(0x800195a1u,frame.record+timer_period);
        frame.push(0x800195a4u,0xffffffffu);
        frame.at(0x800195a6u);
        frame.link=(frame.result>>31)?0xffffffffu:0;
        frame.push(0x800195a7u,0xffffd8f0u);
        frame.push(0x800195acu,frame.link);
        frame.push(0x800195adu,frame.result);
        call_owner(0x800195aeu,0x8002dab0u,0x800195b3u);
        frame.at(0x800195b3u);
        frame.parameter=frame.result;
        frame.at(0x800195b5u);
        frame.enabled=frame.link;
        do {
            frame.push(0x800195b7u,frame.enabled);
            frame.push(0x800195b8u,frame.parameter);
            frame.at(0x800195b9u);
            frame.scratch=frame.record;
            frame.push(0x800195bbu,0x800195c0u);
            queue_timer_interval();
            frame.at(0x800195c0u);
            flags().logic(frame.result,4);
            frame.at(0x800195c2u);
        } while(flags().zf);
    }

    void set_timer() {
        frame.push(0x8001951cu,frame.base);
        frame.at(0x8001951du);
        frame.base=frame.stack;
        frame.push(0x8001951fu,frame.scratch);
        frame.push(0x80019520u,frame.enabled);
        frame.push(0x80019521u,frame.record);
        frame.push(0x80019522u,frame.parameter);
        frame.push(0x80019523u,0x80019528u);
        raise_dispatch_level();

        frame.record=frame.read(0x80019528u,frame.base+8u);
        frame.store(0x8001952bu,frame.base-1u,std::uint8_t(frame.result),1);
        set_low(frame.result,frame.read(0x8001952eu,frame.record+timer_inserted,1));
        frame.at(0x80019531u);
        flags().logic(std::uint8_t(frame.result),1);
        // The original frame reuses the top byte of the timer argument
        // to keep the previous insertion state for the Boolean result.
        frame.store(0x80019533u,frame.base+11u,std::uint8_t(frame.result),1);
        frame.at(0x80019536u);
        if(!flags().zf)unlink_previous_timer();

        frame.forward(0x80019547u,frame.base+16u);
        frame.parameter=frame.read(0x8001954au,frame.base+24u);
        frame.enabled=frame.read(0x8001954du,frame.base+20u);
        frame.forward(0x80019550u,frame.base+12u);
        frame.clear_word(0x80019553u,frame.record+timer_signal);
        frame.at(0x80019557u);
        frame.scratch=frame.record;
        frame.store(0x80019559u,frame.record+timer_dpc,frame.parameter);
        frame.store(0x8001955cu,frame.record+timer_period,frame.enabled);
        frame.push(0x8001955fu,0x80019564u);
        queue_timer_interval();
        frame.at(0x80019564u);
        flags().logic(frame.result,4);
        frame.at(0x80019566u);
        if(flags().zf) {
            notify_expired_timer();
            schedule_next_period();
        }

        set_low(frame.scratch,frame.read(0x800195c4u,frame.base-1u,1));
        call_owner(0x800195c7u,0x80018ba0u,0x800195ccu);
        set_low(frame.result,frame.read(0x800195ccu,frame.base+11u,1));
        frame.parameter=frame.pop(0x800195cfu);
        frame.record=frame.pop(0x800195d0u);
        frame.enabled=frame.pop(0x800195d1u);
        frame.leave(0x800195d2u);
        (void)frame.pop(0x800195d3u);
        frame.stack+=20u;
    }
};

} // namespace halo2::native_tu15_kernel_timer
