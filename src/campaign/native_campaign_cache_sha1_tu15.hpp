#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"
#include <algorithm>

namespace halo2::native_campaign_cache_sha1_tu15 {

using Word = std::uint32_t;
using Memory = SourcePhysicsContactMemory;

inline constexpr Word init_entry = 0x2e1010u;
inline constexpr Word update_entry = 0x2e100au;
inline constexpr Word final_entry = 0x2e1004u;
inline constexpr Word context_bytes = 0x74u;
inline constexpr Word digest_bytes = 20u;

inline constexpr bool owns(Word entry) {
    return entry == init_entry || entry == update_entry || entry == final_entry;
}

namespace detail {

using physics_step_detail::r;
constexpr Word state_offset = 0x18u;
constexpr Word count_high_offset = 0x2cu;
constexpr Word count_low_offset = 0x30u;
constexpr Word block_offset = 0x34u;
constexpr Word block_bytes = 64u;
constexpr std::array<Word, 5> initial_state{
    0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u
};

inline void write_word(Memory &memory, Word address, Word value) {
    std::array<std::byte, 4> bytes{};
    for (unsigned i = 0; i < bytes.size(); ++i)
        bytes[i] = std::byte(value >> (i * 8u));
    memory.write(address, bytes);
}

inline void compress(Memory &memory, Word state, std::span<const std::byte, block_bytes> block) {
    std::array<Word, 80> schedule{};
    for (unsigned i = 0; i < 16; ++i) {
        for (unsigned j = 0; j < 4; ++j)
            schedule[i] = (schedule[i] << 8u) | std::to_integer<Word>(block[i * 4u + j]);
    }
    for (unsigned i = 16; i < schedule.size(); ++i)
        schedule[i] = std::rotl(schedule[i - 3] ^ schedule[i - 8] ^ schedule[i - 14] ^ schedule[i - 16], 1);

    std::array<Word, 5> prior{};
    for (unsigned i = 0; i < prior.size(); ++i)
        prior[i] = r(memory, state + i * 4u);
    auto [a, b, c, d, e] = prior;
    for (unsigned i = 0; i < schedule.size(); ++i) {
        Word mix;
        Word constant;
        if (i < 20) {
            mix = (b & c) | (~b & d);
            constant = 0x5a827999u;
        } else if (i < 40) {
            mix = b ^ c ^ d;
            constant = 0x6ed9eba1u;
        } else if (i < 60) {
            mix = (b & c) | (b & d) | (c & d);
            constant = 0x8f1bbcdcu;
        } else {
            mix = b ^ c ^ d;
            constant = 0xca62c1d6u;
        }
        const Word next = std::rotl(a, 5) + mix + e + constant + schedule[i];
        e = d;
        d = c;
        c = std::rotl(b, 30);
        b = a;
        a = next;
    }
    const std::array updated{a, b, c, d, e};
    for (unsigned i = 0; i < updated.size(); ++i)
        write_word(memory, state + i * 4u, prior[i] + updated[i]);
}

inline void read_block(const Memory &memory, Word address, std::span<std::byte> bytes) {
    if (const auto view = memory.try_read_view(address, bytes.size())) {
        std::ranges::copy(*view, bytes.begin());
        return;
    }
    for (std::size_t i = 0; i < bytes.size(); i += 4)
        memory.read(address + Word(i), bytes.subspan(i, 4));
}

template<class Read>
void copy_to_buffer(Memory &memory, Word buffer, Read &read, Word offset, Word count) {
    std::array<std::byte, 4> word{};
    // Forward dword copies followed by byte copies retain the source's alias behavior.
    while (count >= word.size()) {
        read(offset, word);
        memory.write(buffer, word);
        offset += 4u;
        buffer += 4u;
        count -= 4u;
    }
    while (count != 0) {
        auto byte = std::span(word).first(1);
        read(offset++, byte);
        memory.write(buffer++, byte);
        --count;
    }
}

struct UpdateResult {
    Word remainder;
    Word buffer_offset;
};

template<class Read>
UpdateResult append(Memory &memory, Word context, Word count, Word alignment, Read read) {
    const Word old_count = r(memory, context + count_low_offset);
    const Word new_count = old_count + count;
    write_word(memory, context + count_low_offset, new_count);
    if (new_count < count)
        write_word(memory, context + count_high_offset, r(memory, context + count_high_offset) + 1u);

    const Word buffer = context + block_offset;
    const Word state = context + state_offset;
    Word buffered = old_count & (block_bytes - 1u);
    Word consumed = 0;
    std::array<std::byte, block_bytes> block{};
    if (buffered && buffered + count >= block_bytes) {
        consumed = block_bytes - buffered;
        copy_to_buffer(memory, buffer + buffered, read, 0, consumed);
        read_block(memory, buffer, block);
        compress(memory, state, block);
        buffered = 0;
    }
    const bool copy_full_blocks = ((alignment + consumed) & 3u) != 0;
    while (count - consumed >= block_bytes) {
        if (copy_full_blocks) {
            copy_to_buffer(memory, buffer, read, consumed, block_bytes);
            read_block(memory, buffer, block);
        } else {
            read(consumed, block);
        }
        compress(memory, state, block);
        consumed += block_bytes;
    }
    const Word remainder = count - consumed;
    copy_to_buffer(memory, buffer + buffered, read, consumed, remainder);
    return {remainder, buffered};
}

} // namespace detail

inline void initialize(Memory &memory, Word context) {
    using namespace detail;
    write_word(memory, context + count_high_offset, 0);
    write_word(memory, context + count_low_offset, 0);
    for (unsigned i = 0; i < initial_state.size(); ++i)
        write_word(memory, context + state_offset + i * 4u, initial_state[i]);
}

inline detail::UpdateResult update(Memory &memory, Word context, Word bytes, Word count) {
    return detail::append(memory, context, count, bytes & 3u,
        [&](Word offset, std::span<std::byte> output) {
            if (output.size() == detail::block_bytes) {
                detail::read_block(memory, bytes + offset, output);
            } else {
                memory.read(bytes + offset, output);
            }
        });
}

inline Word finalize(Memory &memory, Word context, Word digest, Word entry_stack) {
    using namespace detail;
    const std::uint64_t count = (std::uint64_t(r(memory, context + count_high_offset)) << 32u) |
                                r(memory, context + count_low_offset);
    const Word used = Word(count) & (block_bytes - 1u);
    const Word padding_bytes = (used < 56u ? block_bytes : 2u * block_bytes) - used;
    std::array<std::byte, 72> padding{std::byte{0x80}};
    const std::uint64_t bits = count << 3u;
    for (unsigned i = 0; i < 8; ++i)
        padding[padding_bytes - 1u - i] = std::byte(bits >> (i * 8u));
    append(memory, context, padding_bytes, entry_stack & 3u,
        [&](Word offset, std::span<std::byte> output) {
            std::ranges::copy(std::span(padding).subspan(offset, output.size()), output.begin());
        });

    Word last_byte = 0;
    // Reverse each state word independently, preserving the original output
    // order when a caller points the destination into the context.
    for (unsigned i = 0; i < digest_bytes; ++i) {
        const Word source_byte = context + state_offset + (i ^ 3u);
        last_byte = r(memory, source_byte, 1);
        const auto byte = std::byte(last_byte);
        memory.write(digest + i, std::span(&byte, 1));
    }
    write_word(memory, context + state_offset, initial_state[0]);
    write_word(memory, context + count_high_offset, 0);
    write_word(memory, context + count_low_offset, 0);
    for (unsigned i = 1; i < initial_state.size(); ++i)
        write_word(memory, context + state_offset + i * 4u, initial_state[i]);
    return last_byte;
}

// English TU1.5 title thunks call the original kernel's stdcall services.
// The provider's stack work is private to the call. Its caller-owned
// context and output are ordinary retained memory with no native handles.
template<class State>
bool run(State &state, Word entry) {
    if (!owns(entry))
        return false;
    if ((state.other_flags & 0x400u) != 0)
        throw std::runtime_error("Original campaign cache SHA requires the clear-direction call ABI");

    state.instruction_literal(entry);
    auto &gp = state.gp;
    const Word stack = gp[4];
    const Word context = detail::r(state.memory, stack + 4u);
    Word argument_bytes;
    if (entry == init_entry) {
        initialize(state.memory, context);
        gp[0] = context;
        gp[1] = state.flags.logic(0, 4);
        argument_bytes = 4;
    } else if (entry == update_entry) {
        const Word bytes = detail::r(state.memory, stack + 8u);
        const Word count = detail::r(state.memory, stack + 12u);
        const auto result = update(state.memory, context, bytes, count);
        gp[0] = result.remainder == 0 ? context : result.remainder;
        gp[1] = result.buffer_offset;
        gp[2] = result.buffer_offset;
        state.flags.logic(result.remainder & 3u, 4);
        argument_bytes = 12;
    } else {
        const Word digest = detail::r(state.memory, stack + 8u);
        gp[2] = (digest & ~0xffu) | finalize(state.memory, context, digest, stack);
        gp[0] = 0;
        gp[1] = digest + digest_bytes + 1u;
        state.flags.plus(stack - 0x50u, 0x50u, 4);
        argument_bytes = 8;
    }
    state.pop();
    gp[4] += argument_bytes;
    return true;
}

} // namespace halo2::native_campaign_cache_sha1_tu15
