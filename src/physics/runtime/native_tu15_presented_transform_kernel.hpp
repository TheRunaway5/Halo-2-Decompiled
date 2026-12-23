#pragma once

#include "physics/runtime/native_tu15_presented_transform.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>

namespace halo2::native_presented_transform {
struct Totals {
    unsigned long long single{},multiple{},declined{};
    ~Totals() {
        std::fprintf(stderr,"Native presented transforms: single=%llu multiple=%llu declined=%llu\n",
            single,multiple,declined);
    }
};

class Scope final {
    const Provider *prior=Provider::current;
    native_frame_tick::Owner owner;
    const SourceRuntimeNativeWriteLease& lease;
    const void *journal;
    Word entry_sp,component;
    Provider local{&owner.bank,&owner.cursor,this,&issue};

    static bool issue(const void *context,Word stack,Word frame,Word matrix,Rows& out) noexcept {
        const auto& self=*static_cast<const Scope *>(context);
        const bool emitted=self.pack(stack,frame,matrix,out);
        static const bool measure=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
        if(measure) {
            thread_local Totals count;
            if(!emitted)++count.declined;
            else if(frame==self.entry_sp-0x150u)++count.single;
            else ++count.multiple;
        }
        return emitted;
    }

    bool pack(Word stack,Word frame,Word matrix,Rows& out) const noexcept {
        // 1DC270 pushes EBX and EDI. The multiple-body loop also saves
        // ESI. Either call uses the same 52-byte WORLD transform. Check the
        // real return address and component before touching the output.
        if(std::endian::native!=std::endian::little || !owner.receipts ||
           !journal || !owner.unwatched || !lease ||
           entry_sp<0x600001c0u || entry_sp>0x60100000u || (entry_sp&3u) ||
           entry_sp>owner.high || stack<0x60000000u ||
           matrix!=entry_sp-0x138u || stack!=(frame&~15u)-0x60u ||
           stack<owner.low)return false;
        const bool single=frame==entry_sp-0x150u;
        if(!single && frame!=entry_sp-0x154u)return false;
        const Word output=stack+0x10u;
        constexpr Word bytes=0x50u;
        if(!owner.unwatched(owner.receipts,output,bytes))return false;
        std::array<Word,12> matrix_rows;
        {
            // One contiguous ordinary span proves the two call arguments
            // and all matrix words are disjoint from the output, including
            // physically aliased regions. Never retain a borrow into a write.
            const auto input=owner.bank.try_read_view(output,matrix+0x34u-output);
            if(!input)return false;
            const auto target=owner.bank.try_write_extent(output,bytes);
            if(!target || input->data()!=target->data())return false;
            const auto at=[&](Word address){return input->data()+(address-output);};
            std::array<Word,2> call;
            static_assert(sizeof(call)==8 && sizeof(matrix_rows)==48);
            std::memcpy(call.data(),at(frame+4u),sizeof(call));
            if(call[0]!=(single?0x1dc332u:0x1dc5ebu) || call[1]!=component)return false;
            std::memcpy(matrix_rows.data(),at(matrix+4u),sizeof(matrix_rows));
        }
        // The scratch journal excludes this entire stack, and neither a
        // service nor an observer can enter during these exact 18 stores.
        SourceRuntimeNativeWriteWindow writes(owner.bank,{output,bytes},owner.serial,
            std::array{owner.receipts,journal},SourceRuntimeNativeWriteWindow::WithinCall{lease});
        if(!writes)return false;
        const auto& m=matrix_rows;
        const std::array<Word,16> rows{
            m[9],m[10],m[11],0, m[0],m[1],m[2],0, m[3],m[4],m[5],0, m[6],m[7],m[8],0};
        out={{m[9],m[10],m[11],0},component};
        const auto vector=std::as_bytes(std::span(out.translation));
        // MOVAPS in this owner commits low and high 64-bit halves separately.
        if(!writes.store_words(output,rows) || !writes.store(output+0x40u,vector.first<8>()) ||
           !writes.store(output+0x48u,vector.last<8>()))std::terminate();
        return true;
    }

public:
    Scope(native_frame_tick::Owner authority,const SourceRuntimeNativeWriteLease& parent,
          const void *excluded,Word stack,Word row) noexcept
        :owner(authority),lease(parent),journal(excluded),entry_sp(stack),component(row) {
        static const bool reference=std::getenv("HALO2_REFERENCE_PRESENTED_TRANSFORM")!=nullptr;
        Provider::current=reference ? nullptr : &local;
    }
    ~Scope(){Provider::current=prior;}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
};
} // namespace halo2::native_presented_transform
