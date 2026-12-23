#pragma once
#include "halo2/native_tu15_physics_frame.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace halo2::model_lighting {
// D65C0 consumes the five words already produced by 3DFD0. The output is
// also its temporary working storage. Retain the ordered stores, including
// intermediate clamps and same-value writes, rather than just the final RGB.
class Conversion final {
public:
    enum class Refusal : std::uint8_t {
        None, Ranges, Bytes, Stores, FunctionLimit, FunctionMemory, Service, Unsafe, Count
    };
private:
    using Word=std::uint32_t;
    // Both branches of D65C0 write offsets +00 through +4C. The record's
    // last word at +50 belongs to the caller and is only copied by 3DAF0.
    static constexpr Word size=0x50;
    struct Operand {Word address;std::uint16_t offset,bytes;};
    struct Store {Word offset,value;};
    std::array<Operand,64> operands_{};
    std::array<std::byte,768> bytes_{};
    std::array<Store,64> stores_{};
    unsigned reads_{},used_{},writes_{};
    Word written_{};
    Refusal refusal_{};
    // D5D30 reads the same variable in a non-address order, and 13DE70
    // visits each authored curve separately. Coalesce only consecutive,
    // actually consumed bytes. Never pull an intervening gap into the key.
    // Allow at most one pass per D5D30 curve to bound oversized definitions.
    unsigned passes_{};
    bool pack_ranges() {
        if(passes_==4)return false;
        ++passes_;
        std::sort(operands_.begin(),operands_.begin()+reads_,
                  [](const Operand& a,const Operand& b){return a.address<b.address;});
        decltype(bytes_) packed;
        unsigned count{},offset{};
        for(unsigned i=0;i<reads_;++i) {
            const auto field=operands_[i];
            std::memcpy(packed.data()+offset,bytes_.data()+field.offset,field.bytes);
            if(count && std::uint64_t(operands_[count-1].address)+operands_[count-1].bytes==field.address)
                operands_[count-1].bytes+=field.bytes;
            else operands_[count++]={field.address,std::uint16_t(offset),field.bytes};
            offset+=field.bytes;
        }
        const bool reduced=count<reads_;
        reads_=count;
        std::memcpy(bytes_.data(),packed.data(),used_);
        return reduced;
    }
public:
    struct Input {
        Word object{},token{},output{};
        std::int32_t type{};
        std::array<Word,5> sample{};
        NativeTu15PhysicsFrameFp fp;
    } input;
    NativeTu15PhysicsFrameFp after;
    Word frame{};
    bool fallback{};
    Refusal refusal() const {return refusal_;}
    void decline(Refusal reason=Refusal::Unsafe) {
        if(refusal_==Refusal::None)refusal_=reason;
    }
    void store(Word address,Word value) {
        if(refusal_!=Refusal::None)return;
        const auto offset=address-input.output;
        if(offset>=size || offset%4)return decline();
        if(writes_==stores_.size())return decline(Refusal::Stores);
        written_|=1u<<(offset/4);
        stores_[writes_++]={offset,value};
    }
    void read(Word address,const void* value,unsigned width) {
        if(refusal_!=Refusal::None)return;
        const auto offset=address-input.output;
        if(offset<size) {
            // A local read is determined by a previous store in this same
            // conversion. Never assume the record starts out initialized.
            if(width!=4 || offset%4 || !(written_&(1u<<(offset/4))))decline();
            return;
        }
        if(!width || width>8 || std::uint64_t(address)+width>(std::uint64_t{1}<<32))
            return decline();
        // Keep only actual operands. Merge consecutive fields and avoid
        // recording a repeated min/max or a shared function blob twice.
        for(auto i=reads_;i;--i) {
            const auto& r=operands_[i-1];
            const auto delta=address-r.address;
            if(delta<r.bytes && width<=r.bytes-delta) {
                if(std::memcmp(bytes_.data()+r.offset+delta,value,width))decline();
                return;
            }
        }
        if(used_+width>bytes_.size())return decline(Refusal::Bytes);
        if(reads_ && std::uint64_t(operands_[reads_-1].address)+operands_[reads_-1].bytes==address)
            operands_[reads_-1].bytes+=width;
        else {
            if(reads_==operands_.size() && !pack_ranges())return decline(Refusal::Ranges);
            operands_[reads_++]={address,std::uint16_t(used_),std::uint16_t(width)};
        }
        std::memcpy(bytes_.data()+used_,value,width);
        used_+=width;
    }
    bool complete() const {
        return refusal_==Refusal::None && reads_ && written_==((1u<<(size/4))-1u);
    }
    template<class Ordinary>
    bool matches(const Input& current,Ordinary ordinary) const {
        if(!complete() || input.object!=current.object || input.token!=current.token ||
           input.output!=current.output || input.type!=current.type || input.sample!=current.sample ||
           input.fp.control_word!=current.fp.control_word || input.fp.status!=current.fp.status ||
           input.fp.mxcsr!=current.fp.mxcsr)return false;
        const auto* output=ordinary(current.output,size);
        if(!output)return false;
        for(unsigned n=0;n<reads_;++n) {
            const auto& r=operands_[n];
            const auto* p=ordinary(r.address,r.bytes);
            // Source addresses can alias one physical allocation. An
            // earlier output store must never change a later external read.
            if(!p || std::uintptr_t(p)-std::uintptr_t(output)<size ||
               std::uintptr_t(output)-std::uintptr_t(p)<r.bytes ||
               std::memcmp(p,bytes_.data()+r.offset,r.bytes))return false;
        }
        return true;
    }
    template<class Write> void replay(Write write) const {
        for(unsigned i=0;i<writes_;++i)
            write(input.output+stores_[i].offset,stores_[i].value);
    }
};
} // namespace halo2::model_lighting
