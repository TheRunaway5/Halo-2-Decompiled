#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace halo2::detail {
// The caller can fall back independently of the native child. Count each
// side of the 136CE0 boundary on its executor without timing the transfer.
enum class ModelUnitAccess { Push, Read, Direct, Section };
inline void record_model_unit_access(ModelUnitAccess access,bool grouped) noexcept {
    static const bool enabled=[] {
        const auto* value=std::getenv("HALO2_RECEIVER_TRANSFER_STATS");
        return value && *value;
    }();
    if(!enabled)return;
    struct Totals {
        std::uint64_t pushes[2]{},reads[2]{},direct{},sections{};
        ~Totals() {
            std::fprintf(stderr,"Model unit transfers: grouped_pushes=%llu scalar_pushes=%llu "
                "grouped_reads=%llu scalar_reads=%llu direct_calls=%llu section_residues=%llu\n",
                static_cast<unsigned long long>(pushes[1]),static_cast<unsigned long long>(pushes[0]),
                static_cast<unsigned long long>(reads[1]),static_cast<unsigned long long>(reads[0]),
                static_cast<unsigned long long>(direct),static_cast<unsigned long long>(sections));
        }
    };
    thread_local Totals totals;
    switch(access) {
    case ModelUnitAccess::Push: ++totals.pushes[grouped];break;
    case ModelUnitAccess::Read: ++totals.reads[grouped];break;
    case ModelUnitAccess::Direct: ++totals.direct;break;
    case ModelUnitAccess::Section: ++totals.sections;break;
    }
}
} // namespace halo2::detail
