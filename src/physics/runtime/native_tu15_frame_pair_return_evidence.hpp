#pragma once

#include "halo2/physics_contact_record.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace halo2::native_pair_return_evidence {
using Word = std::uint32_t;

// Diagnostic executable only. Inspect the eight caller stores at the
// 2F8994 continuation, after the solver has reused its argument slots.
// Read already published pages directly. A provider read would change
// the access trace and could invoke a callback at the wrong instruction.
using Row = std::array<Word, 12>;
inline Row snapshot(const SourcePhysicsContactMemory &bank, Word top, Word sp, Word result, bool typed) {
    Row row{Word(typed),top,sp,result};
    const auto copy = [&](Word address, Word &value, unsigned count) {
        auto *out = reinterpret_cast<std::byte *>(&value);
        while (count) {
            const auto n = std::min<unsigned>(count,4096u - (address & 4095u));
            const auto *page = bank.direct_page(address,n);
            if (!page) throw std::runtime_error("Unpublished pair return page in accounting run");
            std::memcpy(out,page->bytes+(address & 4095u),n);
            address+=n;
            out+=n;
            count-=n;
        }
    };
    for (unsigned i=0;i!=6;++i) copy(top-24u+i*4u,row[4+i],4);
    copy(top+0x10u,row[10],4);
    copy(top+0xfcu,row[11],1);
    return row;
}

class Returns {
public:
    Returns() {
        if (const auto *path=std::getenv("HALO2_NATIVE_PAIR_RETURNS");path && *path) {
            file_=std::fopen(path,"wb");
            if (!file_) throw std::runtime_error("Cannot open pair return evidence");
        }
    }
    Returns(const Returns &)=delete;
    Returns &operator=(const Returns &)=delete;
    ~Returns() {
        if (file_ && std::fclose(file_)!=0) std::fputs("Incomplete pair return evidence\n",stderr);
    }
    void record(const SourcePhysicsContactMemory &bank, Word top, Word sp, Word result, bool typed) const {
        if (!file_) return;
        const auto row=snapshot(bank,top,sp,result,typed);
        if (std::fwrite(row.data(),sizeof(Word),row.size(),file_)!=row.size())
            throw std::runtime_error("Cannot record pair return evidence");
    }
private:
    std::FILE *file_{};
};

inline void record(const SourcePhysicsContactMemory &bank, Word top, Word sp, Word result, bool typed) {
    static const Returns returns;
    returns.record(bank,top,sp,result,typed);
}
} // namespace halo2::native_pair_return_evidence
