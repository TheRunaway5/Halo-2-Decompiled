#pragma once
// Native TU1.5 sound DMA descriptor allocator (38E71C).
// Allocates a zero-filled contiguous buffer via direct run_3879cb for the
// byte count in desc->size (+0x08), stores desc->virtual_addr (+0x00), maps
// null -> E_OUTOFMEMORY (0x8007000E) and non-null -> S_OK (0), and queries
// physical address via kernel import 0x41B7BC into desc->physical_addr (+0x04)
// on success.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_dma_descriptor_alloc {

inline constexpr std::uint32_t dma_alloc_target = 0x3879cbu;
inline constexpr std::uint32_t mm_phys_import_global = 0x41b7bcu;
inline constexpr std::uint32_t zero_fill_arg = 1u;
inline constexpr std::uint32_t hresult_mask = 0x7ff8fff2u;
inline constexpr std::uint32_t hresult_out_of_memory = 0x8007000eu;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct DmaBufferDescriptorLayout {
    std::uint32_t virtual_addr;  // +0x00
    std::uint32_t physical_addr; // +0x04
    std::uint32_t byte_size;     // +0x08
};
static_assert(offsetof(DmaBufferDescriptorLayout, virtual_addr) == 0x00u);
static_assert(offsetof(DmaBufferDescriptorLayout, physical_addr) == 0x04u);
static_assert(offsetof(DmaBufferDescriptorLayout, byte_size) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_dma_descriptor_alloc {
    enum class Access : unsigned {
        desc_ptr_arg,
        protect_arg_read,
        align_arg_read,
        desc_size_read,
        desc_virt_write,
        phys_import_read,
        desc_phys_write,
    };

    enum class Outcome : unsigned {
        alloc_failed,
        allocated_mapped,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_esi_edi();
        const std::uint32_t desc = memory.load32(desc_ptr_arg, frame.esp_offset(0x0cu));
        frame.push_zero_fill();
        const std::uint32_t protect = memory.load32(protect_arg_read, frame.esp_offset(0x18u));
        frame.push_protect(protect);
        const std::uint32_t align = memory.load32(align_arg_read, frame.esp_offset(0x18u));
        frame.push_align(align);
        const std::uint32_t sz = memory.load32(desc_size_read, at(desc, offsetof(DmaBufferDescriptorLayout, byte_size)));
        frame.push_size(sz);

        std::uint32_t live_desc = desc;
        const std::uint32_t virt = frame.call_dma_alloc(live_desc);
        const bool succeeded = frame.eval_hresult(virt);
        memory.store32(desc_virt_write, at(live_desc, offsetof(DmaBufferDescriptorLayout, virtual_addr)), virt);
        if (!succeeded) {
            frame.epilogue();
            return Outcome::alloc_failed;
        }

        frame.push_virt_addr(virt);
        const std::uint32_t phys_target = memory.load32(phys_import_read, mm_phys_import_global);
        const std::uint32_t phys = frame.call_mm_phys(phys_target, live_desc);
        memory.store32(desc_phys_write, at(live_desc, offsetof(DmaBufferDescriptorLayout, physical_addr)), phys);
        frame.epilogue();
        return Outcome::allocated_mapped;
    }
};

} // namespace halo2::native_sound_dma_descriptor_alloc
