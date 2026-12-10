#include "halo2/source_runtime_sound_event_port.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
namespace halo2 {namespace {
bool retained_backing(const SourceRuntimeMemory& memory,std::uint32_t address,
    std::span<const std::byte> bytes,SourceRuntimeMemory::Access access) {
    if(memory.find_unowned_range(address,address+std::uint32_t(bytes.size()),bytes.size(),1))return false;
    if(!std::ranges::equal(memory.view(address,bytes.size()),bytes))
        throw std::invalid_argument("Sound event state or import differs from its authenticated initial bytes");
    if(access==SourceRuntimeMemory::Access::ReadWrite)
        memory.validate_mutable_view(address,bytes.size());
    else if(!memory.is_read_only(address,bytes.size()))
        throw std::invalid_argument("Sound event import is writable");
    return true;
}
}
void mount_native_tu15_sound_event_port_data(SourceRuntimeMemory& memory) {
    // The original source observes only ServiceRoutine/context/cleanup identity.
    // Private PCI/IRQL/dispatch-code fields have no mounted source substitute.
    using enum SourceRuntimeMemory::Access;
    constexpr std::uint32_t interrupt_cells=0x3912d8u;
    constexpr std::array<std::byte,8> loader_zero{};
    constexpr std::array imports{std::pair{0x41b708u,0x80000071u},std::pair{0x41b70cu,0x8000006bu},
        std::pair{0x41b7a8u,0x8000002cu},std::pair{0x41b7b4u,0x8000006du},std::pair{0x41b7b0u,0x80000062u}};
    const bool retained_cells=retained_backing(memory,interrupt_cells,loader_zero,ReadWrite);
    std::array<std::array<std::byte,4>,imports.size()> literal_bytes{};
    std::array<bool,imports.size()> retained_imports{};
    for(std::size_t i=0;i<imports.size();++i) {
        const auto [address,value]=imports[i];
        for(unsigned byte=0;byte<4;++byte)literal_bytes[i][byte]=std::byte(value>>(8u*byte));
        retained_imports[i]=retained_backing(memory,address,literal_bytes[i],ReadOnly);
    }
    if(!retained_cells)
        memory.mount(interrupt_cells,loader_zero,ReadWrite,"source sound interrupt cleanup cells, loader zero");
    for(std::size_t i=0;i<imports.size();++i)
        if(!retained_imports[i])
            memory.mount(imports[i].first,literal_bytes[i],ReadOnly,"authenticated sound native event import");
}
}
