#pragma once
#include "halo2/source_bsp_admission.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::detail {
// The render calls use 12-byte rows after checking the full datum through
// the pool's dynamic stride. They name the same body only on this layout.
// No table address or result survives an intervening call into the World.
class LiveObjectRowsTu15 {
    using Word=std::uint32_t;
    struct Counts {
        unsigned long long queues{},rows{},validated{},batches{},bodies{},resolved{};
        ~Counts() {
            if(queues || bodies)std::fprintf(stderr,
                "Native render object rows: queues=%llu rows=%llu validated=%llu batches=%llu bodies=%llu resolved=%llu\n",
                queues,rows,validated,batches,bodies,resolved);
        }
    };
    static Counts* metrics() {
        static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
        if(!enabled)return nullptr;
        thread_local Counts counts;
        return &counts;
    }
    static bool enabled() {
        static const bool reference=std::getenv("HALO2_REFERENCE_RENDER_OBJECT_ROWS") ||
                                    std::getenv("HALO2_REFERENCE_WORLD_DATUM_LOOKUP");
        return !reference && std::endian::native==std::endian::little;
    }

    const SourceRuntimeMemory& memory;
    Word rows{};
    std::int32_t limit{};

    template<class T=Word>
    static T field(std::span<const std::byte> bytes,unsigned offset=0) {
        T value;
        std::memcpy(&value,bytes.data()+offset,sizeof(value));
        return value;
    }
    explicit LiveObjectRowsTu15(const SourceRuntimeMemory& bank):memory(bank) {
        const auto global=memory.try_read_view(0x4ecbd0u,4);
        if(!global)return;
        const auto layout=memory.try_read_view(field(*global)+0x24u,0x24u);
        if(!layout || field(*layout)!=12u)return;
        limit=field<std::int32_t>(*layout,0x14);
        rows=field(*layout,0x20);
    }
    Word resolve(Word datum) const {
        const Word index=datum&0xffffu;
        if(datum==0xffffffffu || std::int32_t(index)>=limit)return 0;
        const Word address=rows+index*12u;
        if(!address)return 0;
        const auto row=memory.try_read_view(address,12);
        if(!row)return 0;
        const auto salt=field<std::uint16_t>(*row);
        if(!salt || salt!=(datum>>16))return 0;
        // object_body also verifies four readable bytes of body storage.
        // Defer a pending node read or a missing page to that exact path.
        const Word body=field(*row,8);
        return body && memory.try_read_view(body,4) ? body : 0;
    }

public:
    static Word body(const SourceRuntimeMemory& bank,Word datum) {
        if(!enabled())return 0;
        const Word value=LiveObjectRowsTu15(bank).resolve(datum);
        if(auto* stats=metrics()) {
            ++stats->bodies;
            stats->resolved+=value!=0;
        }
        return value;
    }

    // Stop at the first uncertain row. The caller resumes with its original
    // per-object validation in order, after this read-only batch has ended.
    static std::size_t checked_prefix(const SourceRuntimeMemory& bank,
                                      std::span<const SourceBspAdmissionRecord> queue) {
        if(queue.empty() || !enabled())return 0;
        const LiveObjectRowsTu15 table(bank);
        std::size_t n=0;
        while(n<queue.size() && table.resolve(queue[n].id))++n;
        if(auto* stats=metrics()) {
            ++stats->queues;
            stats->rows+=queue.size();
            stats->validated+=n;
            stats->batches+=n!=0;
        }
        return n;
    }
};
} // namespace halo2::detail
