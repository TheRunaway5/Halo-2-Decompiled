#pragma once

#include "halo2/detail/native_process_heap_segment.hpp"

#include <array>
#include <bit>
#include <functional>

namespace halo2::native_tu15_heap_growth {

using native_process_startup::Frame;
using native_process_heap_segment::block_flags;
using native_process_heap_segment::block_links;
using native_process_heap_segment::block_previous_units;
using native_process_heap_segment::block_segment_index;
using native_process_heap_segment::heap_bucket_bitmap;
using native_process_heap_segment::heap_free_units;
using native_process_heap_segment::heap_segments;
using native_process_heap_segment::last_block_in_range;
using native_process_heap_segment::maximum_block_units;
using native_process_heap_segment::replace_low;
using physics_step_detail::w;

inline constexpr std::uint32_t allocation_import = 0x41b6d4u;
inline constexpr std::uint32_t release_import = 0x41b6d0u;
inline constexpr std::uint32_t guard_compare_import = 0x41b6d8u;
inline constexpr std::uint32_t heap_commit_callback = 0x584;
inline constexpr std::uint32_t segment_first_block = 0x28;
inline constexpr std::uint32_t segment_end = 0x2c;
inline constexpr std::uint32_t segment_uncommitted_pages = 0x30;
inline constexpr std::uint32_t segment_range_count = 0x34;
inline constexpr std::uint32_t segment_ranges = 0x38;
inline constexpr std::uint32_t segment_last_block = 0x40;
inline constexpr std::uint32_t page_bytes = 0x1000;

template<SourcePhysicsContactImage Image>
constexpr std::uint32_t heap_image_address(std::uint32_t tu15_address) {
    if constexpr (Image == SourcePhysicsContactImage::TitleUpdate15) return tu15_address;
    // The heap code and its return addresses share a single relocation.
    // Kernel import cells and the SEH operands come from separate sections.
    switch (tu15_address) {
    case allocation_import: return 0x417c34u;
    case release_import: return 0x417c30u;
    case guard_compare_import: return 0x417c38u;
    case 0x41b680u: return 0x417be0u;
    case 0x41b67cu: return 0x417bdcu;
    case 0x41bc50u: return 0x4181b0u;
    case 0x32a6e4u: return 0x326b74u;
    case 0x32a71fu: return 0x326bafu;
    default: return tu15_address - native_process_heap_segment::title_update_offset;
    }
}

template<class State, SourcePhysicsContactImage Image>
struct HeapFrame : Frame<State, Image == SourcePhysicsContactImage::MapPack11
        ? 0u-native_process_heap_segment::title_update_offset : 0u> {
    using Base = Frame<State, Image == SourcePhysicsContactImage::MapPack11
        ? 0u-native_process_heap_segment::title_update_offset : 0u>;
    explicit HeapFrame(State &state) : Base{state} {}

    static constexpr auto address(std::uint32_t tu15_address) {
        return heap_image_address<Image>(tu15_address);
    }

    void write_at(std::uint32_t site, std::uint32_t location, unsigned width, std::uint32_t value) const {
        w(this->state.memory, this->state.observe, Base::observation_site(site), location, width, value);
    }

    template<class Dispatch>
    void call_code(std::uint32_t site, std::uint32_t target, std::uint32_t resume, Dispatch &dispatch) const {
        Base::call(site, target, resume, address, dispatch);
    }

    template<class Dispatch>
    void call_pointer(std::uint32_t site, std::uint32_t cell, std::uint32_t resume, Dispatch &dispatch) const {
        const auto target = this->read(site, cell);
        this->state.push(Base::observation_site(site), address(resume));
        dispatch(this->state, target, Base::observation_site(site));
    }

    template<class Dispatch>
    void call_register(std::uint32_t site, std::uint32_t target, std::uint32_t resume, Dispatch &dispatch) const {
        this->push(site, address(resume));
        dispatch(this->state, target, Base::observation_site(site));
    }
};

template<class State, class Dispatch, SourcePhysicsContactImage Image>
struct CoalesceFreeBlocks {
    HeapFrame<State, Image> frame;
    Dispatch dispatch;

    using UnlinkSites = std::array<std::uint32_t,18>;
    using GuardSites = std::array<std::uint32_t,16>;
    static constexpr UnlinkSites unlink_before_previous{
        0x2dd567u,0x2dd56au,0x2dd56du,0x2dd56fu,0x2dd571u,0x2dd574u,
        0x2dd576u,0x2dd579u,0x2dd57eu,0x2dd580u,0x2dd583u,0x2dd585u,
        0x2dd588u,0x2dd58au,0x2dd58du,0x2dd58fu,0x2dd596u,0x2dd598u};
    static constexpr UnlinkSites unlink_previous{
        0x2dd5d6u,0x2dd5d9u,0x2dd5dcu,0x2dd5deu,0x2dd5e0u,0x2dd5e3u,
        0x2dd5e5u,0x2dd5e8u,0x2dd5edu,0x2dd5efu,0x2dd5f2u,0x2dd5f4u,
        0x2dd5f7u,0x2dd5f9u,0x2dd5fcu,0x2dd5feu,0x2dd605u,0x2dd607u};
    static constexpr UnlinkSites unlink_before_following{
        0x2dd6b3u,0x2dd6b6u,0x2dd6b9u,0x2dd6bbu,0x2dd6bdu,0x2dd6c0u,
        0x2dd6c2u,0x2dd6c5u,0x2dd6cau,0x2dd6ccu,0x2dd6cfu,0x2dd6d1u,
        0x2dd6d4u,0x2dd6d6u,0x2dd6d9u,0x2dd6dbu,0x2dd6e2u,0x2dd6e4u};
    static constexpr UnlinkSites unlink_following{
        0x2dd737u,0x2dd73au,0x2dd73du,0x2dd73fu,0x2dd741u,0x2dd744u,
        0x2dd746u,0x2dd749u,0x2dd74eu,0x2dd750u,0x2dd753u,0x2dd755u,
        0x2dd758u,0x2dd75au,0x2dd75du,0x2dd75fu,0x2dd766u,0x2dd768u};
    static constexpr GuardSites guard_before_previous{
        0x2dd59bu,0x2dd59eu,0x2dd5a1u,0x2dd5a3u,0x2dd5a6u,0x2dd5a9u,0x2dd5acu,0x2dd5afu,
        0x2dd5b1u,0x2dd5b4u,0x2dd5b6u,0x2dd5b9u,0x2dd5beu,0x2dd5bfu,0x2dd5c2u,0x2dd5c3u};
    static constexpr GuardSites guard_previous{
        0x2dd60au,0x2dd60du,0x2dd610u,0x2dd612u,0x2dd615u,0x2dd618u,0x2dd61bu,0x2dd61eu,
        0x2dd620u,0x2dd623u,0x2dd625u,0x2dd628u,0x2dd62du,0x2dd62eu,0x2dd631u,0x2dd632u};
    static constexpr GuardSites guard_before_following{
        0x2dd6e7u,0x2dd6eau,0x2dd6edu,0x2dd6efu,0x2dd6f2u,0x2dd6f5u,0x2dd6f8u,0x2dd6fbu,
        0x2dd6fdu,0x2dd700u,0x2dd702u,0x2dd705u,0x2dd70au,0x2dd70bu,0x2dd70eu,0x2dd70fu};
    static constexpr GuardSites guard_following{
        0x2dd76bu,0x2dd76eu,0x2dd771u,0x2dd773u,0x2dd776u,0x2dd779u,0x2dd77cu,0x2dd77fu,
        0x2dd781u,0x2dd784u,0x2dd786u,0x2dd789u,0x2dd78eu,0x2dd78fu,0x2dd792u,0x2dd793u};

    auto &flags() const { return frame.flags(); }
    auto unit_count_pointer() const { return frame.base + 16; }
    auto already_listed() const { return frame.base + 20; }

    void unlink(std::uint32_t block, const UnlinkSites &sites) {
        const auto &[next, previous, compare, update_next, update_previous, still_occupied,
                     size, small, large_bucket, extend, copy, mask, one, byte_index, shift, address,
                     bitmap, reload] = sites;
        frame.scratch = frame.read(next, block + block_links);
        frame.link = frame.read(previous, block + block_links + 4);
        frame.at(compare);
        flags().minus(frame.scratch, frame.link, 4);
        frame.store(update_next, frame.link, frame.scratch);
        frame.store(update_previous, frame.scratch + 4, frame.link);
        frame.at(still_occupied);
        if (!flags().zf) return;

        replace_low(frame.scratch, std::uint16_t(frame.read(size, block, 2)));
        frame.at(small);
        flags().minus(std::uint16_t(frame.scratch), 0x80u, 2);
        frame.at(large_bucket);
        if (!flags().cf) return;
        frame.at(extend);
        frame.scratch = std::uint16_t(frame.scratch);
        frame.at(copy);
        frame.result = frame.scratch;
        frame.at(mask);
        frame.scratch = flags().logic(frame.scratch & 7u, 4);
        frame.at(one);
        replace_low(frame.link, std::uint8_t(1));
        frame.at(byte_index);
        frame.result = flags().right(frame.result, 3, 4, false);
        frame.at(shift);
        replace_low(frame.link, std::uint8_t(flags().shift(std::uint8_t(frame.link), std::uint8_t(frame.scratch), 1)));
        frame.at(address);
        frame.result += frame.enabled + heap_bucket_bitmap;
        const auto byte = frame.read(bitmap, frame.result, 1);
        frame.write_at(bitmap, frame.result, 1,
            flags().logic(byte ^ std::uint8_t(frame.link), 1));
        frame.result = frame.read(reload, unit_count_pointer());
    }

    void compare_guard_if_marked(std::uint32_t block, const GuardSites &sites, std::uint32_t resume) {
        const auto &[load_flags, guard_bit, skip, size, bytes, payload, trailer, no_trailer,
                     trailer_limit, trailer_too_small, remove_trailer, push_pattern,
                     push_length, first_payload, push_address, call] = sites;
        replace_low(frame.scratch, std::uint8_t(frame.read(load_flags, block + block_flags, 1)));
        frame.at(guard_bit);
        flags().logic(std::uint8_t(frame.scratch) & 4u, 1);
        frame.at(skip);
        if (flags().zf) return;

        frame.result = frame.read(size, block, 2);
        frame.at(bytes);
        frame.result = flags().shift(frame.result, 4, 4);
        frame.at(payload);
        frame.result = flags().minus(frame.result, 0x18u, 4);
        frame.at(trailer);
        flags().logic(std::uint8_t(frame.scratch) & 2u, 1);
        frame.at(no_trailer);
        if (!flags().zf) {
            frame.at(trailer_limit);
            flags().minus(frame.result, 4, 4);
            frame.at(trailer_too_small);
            if (!flags().cf && !flags().zf) {
                frame.at(remove_trailer);
                frame.result = flags().minus(frame.result, 4, 4);
            }
        }
        frame.push(push_pattern, 0xfeeefeeeu);
        frame.push(push_length, frame.result);
        frame.at(first_payload);
        frame.result = block + 0x18u;
        frame.push(push_address, frame.result);
        frame.call_pointer(call, frame.address(guard_compare_import), resume, dispatch);
        frame.result = frame.read(resume, unit_count_pointer());
    }

    void merge_previous() {
        flags().minus(frame.read(0x2dd561u, already_listed(), 1), 0, 1);
        frame.at(0x2dd565u);
        if (!flags().zf) {
            unlink(frame.parameter, unlink_before_previous);
            compare_guard_if_marked(frame.parameter, guard_before_previous, 0x2dd5c9u);
            frame.scratch = frame.read(0x2dd5ccu, frame.parameter, 2);
            const auto free = frame.read(0x2dd5cfu, frame.enabled + heap_free_units);
            frame.write_at(0x2dd5cfu, frame.enabled + heap_free_units, 4,
                flags().minus(free, frame.scratch, 4));
            frame.store(0x2dd5d2u, already_listed(), 0, 1);
        }
        unlink(frame.record, unlink_previous);
        compare_guard_if_marked(frame.record, guard_previous, 0x2dd638u);
        replace_low(frame.scratch, std::uint8_t(frame.read(0x2dd63bu, frame.parameter + block_flags, 1)));
        frame.at(0x2dd63eu);
        replace_low(frame.scratch, std::uint8_t(flags().logic(std::uint8_t(frame.scratch) & last_block_in_range, 1)));
        frame.at(0x2dd641u);
        flags().logic(std::uint8_t(frame.scratch) & last_block_in_range, 1);
        frame.store(0x2dd644u, frame.record + block_flags, frame.scratch, 1);
        frame.at(0x2dd647u);
        if (!flags().zf) {
            frame.scratch = frame.read(0x2dd649u, frame.record + block_segment_index, 1);
            frame.scratch = frame.read(0x2dd64du, frame.enabled + heap_segments + frame.scratch * 4);
            frame.store(0x2dd651u, frame.scratch + segment_last_block, frame.record);
        }
        frame.scratch = frame.read(0x2dd654u, frame.record, 2);
        const auto units = frame.read(0x2dd657u, frame.result);
        frame.write_at(0x2dd657u, frame.result, 4, flags().plus(units, frame.scratch, 4));
        frame.scratch = frame.read(0x2dd659u, frame.record, 2);
        const auto free = frame.read(0x2dd65cu, frame.enabled + heap_free_units);
        frame.write_at(0x2dd65cu, frame.enabled + heap_free_units, 4,
            flags().minus(free, frame.scratch, 4));
        flags().logic(frame.read(0x2dd65fu, frame.record + block_flags, 1) & last_block_in_range, 1);
        replace_low(frame.scratch, std::uint16_t(frame.read(0x2dd663u, frame.result, 2)));
        frame.at(0x2dd666u);
        frame.parameter = frame.record;
        frame.store(0x2dd668u, frame.record, frame.scratch, 2);
        frame.at(0x2dd66bu);
        if (flags().zf) {
            frame.scratch = frame.read(0x2dd66du, frame.result);
            replace_low(frame.link, std::uint16_t(frame.read(0x2dd66fu, frame.result, 2)));
            frame.at(0x2dd672u);
            frame.scratch = flags().shift(frame.scratch, 4, 4);
            frame.store(0x2dd675u, frame.record + frame.scratch + block_previous_units, frame.link, 2);
            frame.at(0x2dd67au);
        }
    }

    void merge_following() {
        flags().minus(frame.read(0x2dd6adu, already_listed(), 1), 0, 1);
        frame.at(0x2dd6b1u);
        if (!flags().zf) {
            unlink(frame.parameter, unlink_before_following);
            compare_guard_if_marked(frame.parameter, guard_before_following, 0x2dd715u);
            frame.scratch = frame.read(0x2dd718u, frame.parameter, 2);
            const auto free = frame.read(0x2dd71bu, frame.enabled + heap_free_units);
            frame.write_at(0x2dd71bu, frame.enabled + heap_free_units, 4,
                flags().minus(free, frame.scratch, 4));
        }
        replace_low(frame.scratch, std::uint8_t(frame.read(0x2dd71eu, frame.record + block_flags, 1)));
        frame.at(0x2dd721u);
        replace_low(frame.scratch, std::uint8_t(flags().logic(std::uint8_t(frame.scratch) & last_block_in_range, 1)));
        frame.at(0x2dd724u);
        flags().logic(std::uint8_t(frame.scratch) & last_block_in_range, 1);
        frame.store(0x2dd727u, frame.parameter + block_flags, frame.scratch, 1);
        frame.at(0x2dd72au);
        if (!flags().zf) {
            frame.scratch = frame.read(0x2dd72cu, frame.parameter + block_segment_index, 1);
            frame.scratch = frame.read(0x2dd730u, frame.enabled + heap_segments + frame.scratch * 4);
            frame.store(0x2dd734u, frame.scratch + segment_last_block, frame.parameter);
        }
        unlink(frame.record, unlink_following);
        compare_guard_if_marked(frame.record, guard_following, 0x2dd799u);
        frame.scratch = frame.read(0x2dd79cu, frame.record, 2);
        const auto units = frame.read(0x2dd79fu, frame.result);
        frame.write_at(0x2dd79fu, frame.result, 4, flags().plus(units, frame.scratch, 4));
        frame.scratch = frame.read(0x2dd7a1u, frame.record, 2);
        const auto free = frame.read(0x2dd7a4u, frame.enabled + heap_free_units);
        frame.write_at(0x2dd7a4u, frame.enabled + heap_free_units, 4,
            flags().minus(free, frame.scratch, 4));
        flags().logic(frame.read(0x2dd7a7u, frame.parameter + block_flags, 1) & last_block_in_range, 1);
        replace_low(frame.scratch, std::uint16_t(frame.read(0x2dd7abu, frame.result, 2)));
        frame.store(0x2dd7aeu, frame.parameter, frame.scratch, 2);
        frame.at(0x2dd7b1u);
        if (flags().zf) {
            frame.scratch = frame.read(0x2dd7b3u, frame.result);
            replace_low(frame.result, std::uint16_t(frame.read(0x2dd7b5u, frame.result, 2)));
            frame.at(0x2dd7b8u);
            frame.scratch = flags().shift(frame.scratch, 4, 4);
            frame.store(0x2dd7bbu, frame.parameter + frame.scratch + block_previous_units, frame.result, 2);
        }
    }

    void try_previous() {
        frame.result = frame.read(0x2dd530u, frame.parameter + block_previous_units, 2);
        frame.at(0x2dd534u);
        frame.result = flags().shift(frame.result, 4, 4);
        frame.at(0x2dd537u);
        frame.record = frame.parameter;
        frame.at(0x2dd539u);
        frame.record = flags().minus(frame.record, frame.result, 4);
        frame.at(0x2dd53bu);
        flags().minus(frame.record, frame.parameter, 4);
        frame.at(0x2dd53du);
        if (!flags().zf) {
            flags().logic(frame.read(0x2dd543u, frame.record + block_flags, 1) & 1u, 1);
            frame.at(0x2dd547u);
            if (flags().zf) {
                frame.scratch = frame.read(0x2dd54du, frame.record, 2);
                frame.result = frame.read(0x2dd550u, unit_count_pointer());
                frame.scratch = flags().plus(frame.scratch, frame.read(0x2dd553u, frame.result), 4);
                frame.at(0x2dd555u);
                flags().minus(frame.scratch, maximum_block_units, 4);
                frame.at(0x2dd55bu);
                if (flags().cf || flags().zf) merge_previous();
                return;
            }
        }
        frame.result = frame.read(0x2dd67cu, unit_count_pointer());
    }

    void try_following() {
        flags().logic(frame.read(0x2dd67fu, frame.parameter + block_flags, 1) & last_block_in_range, 1);
        frame.at(0x2dd683u);
        if (!flags().zf) return;
        frame.scratch = frame.read(0x2dd689u, frame.result);
        frame.at(0x2dd68bu);
        frame.record = frame.scratch;
        frame.at(0x2dd68du);
        frame.record = flags().shift(frame.record, 4, 4);
        frame.at(0x2dd690u);
        frame.record = flags().plus(frame.record, frame.parameter, 4);
        flags().logic(frame.read(0x2dd692u, frame.record + block_flags, 1) & 1u, 1);
        frame.at(0x2dd696u);
        if (!flags().zf) return;
        frame.link = frame.read(0x2dd69cu, frame.record, 2);
        frame.at(0x2dd69fu);
        frame.link = flags().plus(frame.link, frame.scratch, 4);
        frame.at(0x2dd6a1u);
        flags().minus(frame.link, maximum_block_units, 4);
        frame.at(0x2dd6a7u);
        if (flags().cf || flags().zf) merge_following();
    }

    void run() {
        frame.push(0x2dd524u, frame.base);
        frame.at(0x2dd525u);
        frame.base = frame.stack;
        frame.push(0x2dd527u, frame.enabled);
        frame.enabled = frame.read(0x2dd528u, frame.base + 8);
        frame.push(0x2dd52bu, frame.record);
        frame.push(0x2dd52cu, frame.parameter);
        frame.parameter = frame.read(0x2dd52du, frame.base + 12);
        try_previous();
        try_following();
        frame.at(0x2dd7c0u);
        frame.result = frame.parameter;
        frame.parameter = frame.pop(0x2dd7c2u);
        frame.record = frame.pop(0x2dd7c3u);
        frame.enabled = frame.pop(0x2dd7c4u);
        frame.base = frame.pop(0x2dd7c5u);
        (void)frame.pop(0x2dd7c6u);
        frame.stack += 16;
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Dispatch>
void coalesce_free_blocks(State &state, Dispatch dispatch) {
    CoalesceFreeBlocks<State, Dispatch, Image>{HeapFrame<State, Image>{state}, dispatch}.run();
}

template<class State, class Dispatch, SourcePhysicsContactImage Image>
struct CommitRange {
    HeapFrame<State, Image> frame;
    Dispatch dispatch;

    auto &flags() const { return frame.flags(); }
    auto previous_range() const { return frame.base - 4; }
    auto incoming_link() const { return frame.base - 8; }
    auto commit_address() const { return frame.base + 12; }
    auto committed_block() const { return frame.base + 8; }
    auto previous_block() const { return frame.base + 20; }

    bool choose_range() {
        frame.at(0x2dd376u);
        frame.result = frame.parameter + segment_ranges;
        frame.record = frame.read(0x2dd379u, frame.result);
        frame.at(0x2dd37bu);
        flags().logic(frame.record, 4);
        frame.store(0x2dd37du, incoming_link(), frame.result);
        frame.at(0x2dd380u);
        if (flags().zf) return false;

        frame.enabled = frame.read(0x2dd382u, frame.base + 16);
        frame.result = frame.read(0x2dd385u, frame.enabled);
        frame.scratch = frame.read(0x2dd387u, frame.base + 20);
        do {
            flags().minus(frame.read(0x2dd38au, frame.record + 8), frame.result, 4);
            frame.at(0x2dd38du);
            if (!flags().cf) {
                frame.at(0x2dd38fu);
                flags().logic(frame.scratch, 4);
                frame.at(0x2dd391u);
                if (flags().zf) return true;
                flags().minus(frame.read(0x2dd393u, frame.record + 4), frame.scratch, 4);
                frame.at(0x2dd396u);
                if (flags().zf) return true;
            }
            frame.store(0x2dd398u, previous_range(), frame.record);
            frame.store(0x2dd39bu, incoming_link(), frame.record);
            frame.record = frame.read(0x2dd39eu, frame.record);
            frame.at(0x2dd3a0u);
            flags().logic(frame.record, 4);
            frame.at(0x2dd3a2u);
        } while (!flags().zf);
        return false;
    }

    bool commit() {
        frame.result = frame.read(0x2dd3adu, frame.record + 4);
        frame.scratch = frame.read(0x2dd3b0u, frame.base + 8);
        frame.store(0x2dd3b3u, commit_address(), frame.result);
        frame.result = frame.read(0x2dd3b6u, frame.scratch + heap_commit_callback);
        frame.at(0x2dd3bcu);
        flags().logic(frame.result, 4);
        frame.at(0x2dd3beu);
        if (flags().zf) {
            frame.push(0x2dd3cau, 4);
            frame.push(0x2dd3ccu, 0x1000u);
            frame.push(0x2dd3d1u, frame.enabled);
            frame.push(0x2dd3d2u, 0);
            frame.at(0x2dd3d4u);
            frame.result = commit_address();
            frame.push(0x2dd3d7u, frame.result);
            frame.call_pointer(0x2dd3d8u, frame.address(allocation_import), 0x2dd3deu, dispatch);
        } else {
            frame.push(0x2dd3c0u, frame.enabled);
            frame.at(0x2dd3c1u);
            frame.link = commit_address();
            frame.push(0x2dd3c4u, frame.link);
            frame.push(0x2dd3c5u, frame.scratch);
            frame.call_register(0x2dd3c6u, frame.result, 0x2dd3c8u, dispatch);
            frame.at(0x2dd3c8u);
        }
        frame.at(0x2dd3deu);
        flags().logic(frame.result, 4);
        frame.at(0x2dd3e0u);
        return flags().sf == flags().of;
    }

    void update_page_count() {
        frame.result = frame.read(0x2dd3e2u, frame.enabled);
        frame.at(0x2dd3e4u);
        frame.result = flags().right(frame.result, 12, 4, false);
        const auto uncommitted = frame.read(0x2dd3e7u, frame.parameter + segment_uncommitted_pages);
        frame.write_at(0x2dd3e7u, frame.parameter + segment_uncommitted_pages, 4,
            flags().minus(uncommitted, frame.result, 4));
        frame.result = frame.read(0x2dd3eau, frame.parameter + 28);
        flags().minus(frame.result, frame.read(0x2dd3edu, frame.record + 8), 4);
        frame.at(0x2dd3f0u);
        if (flags().zf) frame.clear_word(0x2dd3f2u, frame.parameter + 28);
    }

    bool find_previous_block() {
        frame.enabled = frame.read(0x2dd3f6u, frame.parameter + segment_last_block);
        flags().logic(frame.read(0x2dd3f9u, frame.enabled + block_flags, 1) & last_block_in_range, 1);
        frame.result = frame.read(0x2dd3fdu, commit_address());
        frame.store(0x2dd400u, committed_block(), frame.result);
        frame.at(0x2dd403u);
        if (!flags().zf) {
            frame.scratch = frame.read(0x2dd405u, frame.enabled, 2);
            frame.at(0x2dd408u);
            frame.scratch = flags().shift(frame.scratch, 4, 4);
            frame.at(0x2dd40bu);
            frame.scratch = flags().plus(frame.scratch, frame.enabled, 4);
            flags().minus(frame.scratch, frame.read(0x2dd40du, frame.record + 4), 4);
            frame.at(0x2dd410u);
            if (flags().zf) return true;
        }

        frame.scratch = frame.read(0x2dd412u, previous_range());
        frame.at(0x2dd415u);
        flags().logic(frame.scratch, 4);
        frame.at(0x2dd417u);
        if (flags().zf) {
            frame.enabled = frame.read(0x2dd419u, frame.parameter + segment_first_block);
            frame.at(0x2dd41cu);
        } else {
            frame.enabled = frame.read(0x2dd41eu, frame.scratch + 8);
            frame.scratch = frame.read(0x2dd421u, previous_range());
            frame.enabled = flags().plus(frame.enabled, frame.read(0x2dd424u, frame.scratch + 4), 4);
        }
        flags().logic(frame.read(0x2dd427u, frame.enabled + block_flags, 1) & last_block_in_range, 1);
        frame.at(0x2dd42bu);
        if (!flags().zf) return true;

        frame.scratch = frame.read(0x2dd42du, frame.parameter + segment_end);
        for (;;) {
            frame.link = frame.read(0x2dd430u, frame.enabled, 2);
            frame.at(0x2dd433u);
            frame.link = flags().shift(frame.link, 4, 4);
            frame.store(0x2dd436u, previous_block(), frame.enabled);
            frame.at(0x2dd439u);
            frame.enabled = flags().plus(frame.enabled, frame.link, 4);
            frame.at(0x2dd43bu);
            flags().minus(frame.enabled, frame.scratch, 4);
            frame.at(0x2dd43du);
            if (!flags().cf) break;
            flags().minus(frame.read(0x2dd43fu, frame.enabled, 2), 0, 2);
            frame.at(0x2dd443u);
            if (flags().zf) break;
            flags().logic(frame.read(0x2dd445u, frame.enabled + block_flags, 1) & last_block_in_range, 1);
            frame.at(0x2dd449u);
            if (!flags().zf) {
                frame.at(0x2dd44bu);
                return true;
            }
        }
        flags().minus(frame.enabled, frame.read(0x2dd44du, commit_address()), 4);
        frame.at(0x2dd450u);
        if (!flags().zf) return false;
        frame.enabled = frame.read(0x2dd456u, previous_block());
        return true;
    }

    void consume_range() {
        const auto previous_flags = frame.read(0x2dd459u, frame.enabled + block_flags, 1);
        frame.write_at(0x2dd459u, frame.enabled + block_flags, 1,
            flags().logic(previous_flags & 0xefu, 1));
        frame.scratch = frame.read(0x2dd45du, frame.base + 16);
        frame.link = frame.read(0x2dd460u, frame.scratch);
        const auto start = frame.read(0x2dd462u, frame.record + 4);
        frame.write_at(0x2dd462u, frame.record + 4, 4, flags().plus(start, frame.link, 4));
        frame.link = frame.read(0x2dd465u, frame.scratch);
        const auto remaining = frame.read(0x2dd467u, frame.record + 8);
        frame.write_at(0x2dd467u, frame.record + 8, 4,
            flags().minus(remaining, frame.link, 4));
        frame.at(0x2dd46au);
        if (!flags().zf) {
            frame.store(0x2dd49du, frame.result + block_flags, last_block_in_range, 1);
            frame.store(0x2dd4a1u, frame.parameter + segment_last_block, frame.result);
            return;
        }

        frame.scratch = frame.read(0x2dd46cu, frame.record + 4);
        flags().minus(frame.scratch, frame.read(0x2dd46fu, frame.parameter + segment_end), 4);
        frame.at(0x2dd472u);
        if (flags().zf) {
            frame.store(0x2dd474u, frame.result + block_flags, last_block_in_range, 1);
            frame.at(0x2dd478u);
        } else {
            frame.store(0x2dd47au, frame.result + block_flags, 0, 1);
            frame.result = frame.read(0x2dd47eu, frame.parameter + segment_first_block);
        }
        frame.scratch = frame.read(0x2dd481u, incoming_link());
        frame.store(0x2dd484u, frame.parameter + segment_last_block, frame.result);
        frame.result = frame.read(0x2dd487u, frame.record);
        frame.push(0x2dd489u, frame.record);
        frame.push(0x2dd48au, frame.parameter);
        frame.store(0x2dd48bu, frame.scratch, frame.result);
        frame.call_code(0x2dd48du, 0x2dd2b3u, 0x2dd492u, dispatch);
        const auto ranges = frame.read(0x2dd492u, frame.parameter + segment_range_count);
        frame.write_at(0x2dd492u, frame.parameter + segment_range_count, 4,
            flags().increment(ranges, 4, true));
        frame.result = frame.read(0x2dd495u, committed_block());
        frame.scratch = frame.read(0x2dd498u, frame.base + 16);
        frame.at(0x2dd49bu);
    }

    void write_committed_block() {
        replace_low(frame.link, std::uint8_t(frame.read(0x2dd4a4u, frame.enabled + block_segment_index, 1)));
        frame.store(0x2dd4a7u, frame.result + block_segment_index, frame.link, 1);
        frame.scratch = frame.read(0x2dd4aau, frame.scratch);
        frame.at(0x2dd4acu);
        frame.scratch = flags().right(frame.scratch, 4, 4, false);
        flags().logic(frame.read(0x2dd4afu, frame.result + block_flags, 1) & last_block_in_range, 1);
        frame.store(0x2dd4b3u, frame.result, frame.scratch, 2);
        replace_low(frame.scratch, std::uint16_t(frame.read(0x2dd4b6u, frame.enabled, 2)));
        frame.store(0x2dd4b9u, frame.result + block_previous_units, frame.scratch, 2);
        frame.at(0x2dd4bdu);
        if (flags().zf) {
            replace_low(frame.scratch, std::uint16_t(frame.read(0x2dd4bfu, frame.result, 2)));
            frame.at(0x2dd4c2u);
            frame.link = std::uint16_t(frame.scratch);
            frame.at(0x2dd4c5u);
            frame.link = flags().shift(frame.link, 4, 4);
            frame.store(0x2dd4c8u, frame.result + frame.link + block_previous_units, frame.scratch, 2);
        }
    }

    void update_largest_range() {
        flags().minus(frame.read(0x2dd4cdu, frame.parameter + 28), 0, 4);
        frame.at(0x2dd4d1u);
        if (!flags().zf) return;
        frame.scratch = frame.read(0x2dd4d7u, frame.parameter + segment_ranges);
        frame.at(0x2dd4dau);
        for (;;) {
            frame.at(0x2dd4e9u);
            flags().logic(frame.scratch, 4);
            frame.at(0x2dd4ebu);
            if (flags().zf) break;
            frame.link = frame.read(0x2dd4dcu, frame.scratch + 8);
            flags().minus(frame.link, frame.read(0x2dd4dfu, frame.parameter + 28), 4);
            frame.at(0x2dd4e2u);
            if (!flags().cf) frame.store(0x2dd4e4u, frame.parameter + 28, frame.link);
            frame.scratch = frame.read(0x2dd4e7u, frame.scratch);
        }
        frame.at(0x2dd4edu);
    }

    bool update_segment() {
        if (!choose_range() || !commit()) return false;
        update_page_count();
        if (!find_previous_block()) return false;
        consume_range();
        write_committed_block();
        update_largest_range();
        return true;
    }

    void run() {
        frame.push(0x2dd367u, frame.base);
        frame.at(0x2dd368u);
        frame.base = frame.stack;
        frame.push(0x2dd36au, frame.scratch);
        frame.push(0x2dd36bu, frame.scratch);
        frame.clear_word(0x2dd36cu, previous_range());
        frame.push(0x2dd370u, frame.enabled);
        frame.push(0x2dd371u, frame.record);
        frame.push(0x2dd372u, frame.parameter);
        frame.parameter = frame.read(0x2dd373u, frame.base + 12);
        if (!update_segment()) {
            frame.at(0x2dd3a4u);
            frame.result = flags().logic(0, 4);
        }
        frame.parameter = frame.pop(0x2dd3a6u);
        frame.record = frame.pop(0x2dd3a7u);
        frame.enabled = frame.pop(0x2dd3a8u);
        frame.leave(0x2dd3a9u);
        (void)frame.pop(0x2dd3aau);
        frame.stack += 16u;
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Dispatch>
void commit_range(State &state, Dispatch dispatch) {
    CommitRange<State, Dispatch, Image>{HeapFrame<State, Image>{state}, dispatch}.run();
}

template<class State, class Dispatch, SourcePhysicsContactImage Image>
struct ExtendHeap {
    HeapFrame<State, Image> frame;
    Dispatch dispatch;

    static constexpr std::uint32_t segment_limit = 64;
    auto &flags() const { return frame.flags(); }
    bool negative() const { return flags().sf != flags().of; }
    auto base_cell() const { return frame.base - 4; }
    auto rounded_request() const { return frame.base - 8; }
    auto empty_index() const { return frame.base - 12; }
    auto commit_size() const { return frame.base - 16; }
    auto segment_index() const { return frame.base + 15; }
    auto reserve_floor() const { return frame.base + 12; }
    auto reserve_size() const { return frame.base + 8; }

    bool try_committing_existing_range() {
        do {
            frame.scratch = frame.read(0x2ddee1u, segment_index(), 1);
            frame.scratch = frame.read(0x2ddee5u, frame.parameter + heap_segments + frame.scratch * 4);
            frame.at(0x2ddee9u);
            flags().logic(frame.scratch, 4);
            frame.store(0x2ddeebu, base_cell(), frame.scratch);
            frame.at(0x2ddeeeu);
            if (flags().zf) {
                flags().minus(frame.read(0x2ddf14u, empty_index(), 1), segment_limit, 1);
                frame.at(0x2ddf18u);
                if (flags().zf) {
                    replace_low(frame.scratch, std::uint8_t(frame.read(0x2ddf1au, segment_index(), 1)));
                    frame.store(0x2ddf1du, empty_index(), frame.scratch, 1);
                }
            } else {
                flags().minus(frame.record, frame.read(0x2ddef0u, frame.scratch + segment_uncommitted_pages), 4);
                frame.at(0x2ddef3u);
                if (flags().cf || flags().zf) {
                    flags().minus(frame.result, frame.read(0x2ddef5u, frame.scratch + 28), 4);
                    frame.at(0x2ddef8u);
                    if (flags().cf || flags().zf) {
                        frame.push(0x2ddefau, 0);
                        frame.at(0x2ddefcu);
                        frame.result = rounded_request();
                        frame.push(0x2ddeffu, frame.result);
                        frame.push(0x2ddf00u, frame.scratch);
                        frame.push(0x2ddf01u, frame.parameter);
                        frame.call_code(0x2ddf02u, 0x2dd367u, 0x2ddf07u, dispatch);
                        frame.at(0x2ddf07u);
                        flags().logic(frame.result, 4);
                        frame.at(0x2ddf09u);
                        if (!flags().zf) return true;
                        frame.result = frame.read(0x2ddf0fu, rounded_request());
                        frame.at(0x2ddf12u);
                    }
                }
            }
            const auto index = frame.read(0x2ddf20u, segment_index(), 1);
            frame.write_at(0x2ddf20u, segment_index(), 1,
                flags().increment(index, 1, false));
            flags().minus(frame.read(0x2ddf23u, segment_index(), 1), segment_limit, 1);
            frame.at(0x2ddf27u);
        } while (flags().cf);
        return false;
    }

    void insert_committed_block() {
        const auto bytes = frame.read(0x2de003u, rounded_request());
        frame.write_at(0x2de003u, rounded_request(), 4,
            flags().right(bytes, 4, 4, false));
        frame.push(0x2de007u, 0);
        frame.at(0x2de009u);
        frame.scratch = rounded_request();
        frame.push(0x2de00cu, frame.scratch);
        frame.push(0x2de00du, frame.result);
        frame.push(0x2de00eu, frame.parameter);
        frame.call_code(0x2de00fu, 0x2dd524u, 0x2de014u, dispatch);
        frame.forward(0x2de014u, rounded_request());
        frame.at(0x2de017u);
        frame.record = frame.result;
        frame.push(0x2de019u, frame.record);
        frame.push(0x2de01au, frame.parameter);
        frame.call_code(0x2de01bu, 0x2dd7c9u, 0x2de020u, dispatch);
        frame.at(0x2de020u);
        frame.result = frame.record;
        frame.at(0x2de022u);
    }

    bool reserve_new_segment() {
        frame.scratch = frame.read(0x2ddf3du, frame.parameter + 32);
        frame.clear_word(0x2ddf40u, base_cell());
        frame.at(0x2ddf44u);
        frame.result = frame.enabled + page_bytes;
        frame.at(0x2ddf4au);
        flags().minus(frame.result, frame.scratch, 4);
        frame.store(0x2ddf4cu, reserve_floor(), frame.result);
        frame.store(0x2ddf4fu, reserve_size(), frame.result);
        frame.at(0x2ddf52u);
        if (flags().cf || flags().zf) frame.store(0x2ddf54u, reserve_size(), frame.scratch);

        frame.record = frame.read(0x2ddf57u, frame.address(allocation_import));
        frame.push(0x2ddf5du, 4);
        frame.at(0x2ddf5fu);
        frame.enabled = 0x2000u;
        frame.push(0x2ddf64u, frame.enabled);
        frame.at(0x2ddf65u);
        frame.result = reserve_size();
        frame.push(0x2ddf68u, frame.result);
        frame.push(0x2ddf69u, 0);
        frame.at(0x2ddf6bu);
        frame.result = base_cell();
        frame.push(0x2ddf6eu, frame.result);
        frame.call_register(0x2ddf6fu, frame.record, 0x2ddf71u, dispatch);
        frame.at(0x2ddf71u);
        flags().logic(frame.result, 4);
        frame.at(0x2ddf73u);
        if (!negative()) return true;

        do {
            frame.scratch = frame.read(0x2ddf75u, reserve_floor());
            flags().minus(frame.read(0x2ddf78u, reserve_size()), frame.scratch, 4);
            frame.at(0x2ddf7bu);
            if (flags().zf) break;
            const auto failed_size = frame.read(0x2ddf7du, reserve_size());
            frame.write_at(0x2ddf7du, reserve_size(), 4,
                flags().right(failed_size, 1, 4, false));
            flags().minus(frame.read(0x2ddf80u, reserve_size()), frame.scratch, 4);
            frame.at(0x2ddf83u);
            if (flags().cf) frame.store(0x2ddf85u, reserve_size(), frame.scratch);
            frame.push(0x2ddf88u, 4);
            frame.push(0x2ddf8au, frame.enabled);
            frame.at(0x2ddf8bu);
            frame.result = reserve_size();
            frame.push(0x2ddf8eu, frame.result);
            frame.push(0x2ddf8fu, 0);
            frame.at(0x2ddf91u);
            frame.result = base_cell();
            frame.push(0x2ddf94u, frame.result);
            frame.call_register(0x2ddf95u, frame.record, 0x2ddf97u, dispatch);
            frame.at(0x2ddf97u);
            flags().logic(frame.result, 4);
            frame.at(0x2ddf99u);
        } while (negative());
        frame.at(0x2ddf9bu);
        flags().logic(frame.result, 4);
        frame.at(0x2ddf9du);
        return !negative();
    }

    void commit_new_segment() {
        frame.result = frame.read(0x2ddfa3u, reserve_size());
        const auto reserve = frame.read(0x2ddfa6u, frame.parameter + 32);
        frame.write_at(0x2ddfa6u, frame.parameter + 32, 4,
            flags().plus(reserve, frame.result, 4));
        frame.scratch = frame.read(0x2ddfa9u, reserve_floor());
        frame.result = frame.read(0x2ddfacu, frame.parameter + 36);
        frame.at(0x2ddfafu);
        flags().minus(frame.scratch, frame.result, 4);
        frame.store(0x2ddfb1u, commit_size(), frame.scratch);
        frame.at(0x2ddfb4u);
        if (flags().cf || flags().zf) frame.store(0x2ddfb6u, commit_size(), frame.result);

        frame.push(0x2ddfb9u, 4);
        frame.push(0x2ddfbbu, 0x1000u);
        frame.at(0x2ddfc0u);
        frame.result = commit_size();
        frame.push(0x2ddfc3u, frame.result);
        frame.push(0x2ddfc4u, 0);
        frame.at(0x2ddfc6u);
        frame.result = base_cell();
        frame.push(0x2ddfc9u, frame.result);
        frame.call_register(0x2ddfcau, frame.record, 0x2ddfccu, dispatch);
        frame.at(0x2ddfccu);
        frame.record = frame.result;
        frame.at(0x2ddfceu);
        flags().logic(frame.record, 4);
    }

    bool register_new_segment() {
        frame.result = frame.read(0x2ddfd2u, base_cell());
        frame.scratch = frame.read(0x2ddfd5u, reserve_size());
        frame.at(0x2ddfd8u);
        frame.scratch = flags().plus(frame.scratch, frame.result, 4);
        frame.push(0x2ddfdau, frame.scratch);
        frame.scratch = frame.read(0x2ddfdbu, commit_size());
        frame.at(0x2ddfdeu);
        frame.scratch = flags().plus(frame.scratch, frame.result, 4);
        frame.push(0x2ddfe0u, frame.scratch);
        frame.push(0x2ddfe1u, frame.result);
        frame.push(0x2ddfe2u, 0);
        frame.forward(0x2ddfe4u, empty_index());
        frame.push(0x2ddfe7u, frame.result);
        frame.push(0x2ddfe8u, frame.parameter);
        frame.call_code(0x2ddfe9u, 0x2ddd9bu, 0x2ddfeeu, dispatch);
        frame.at(0x2ddfeeu);
        flags().logic(std::uint8_t(frame.result), 1);
        frame.at(0x2ddff0u);
        if (flags().zf) {
            frame.at(0x2ddff2u);
            frame.record = 0xc0000017u;
        }
        frame.at(0x2ddff7u);
        flags().logic(frame.record, 4);
        frame.at(0x2ddff9u);
        if (negative()) return false;
        frame.result = frame.read(0x2ddffbu, base_cell());
        frame.result = frame.read(0x2ddffeu, frame.result + segment_first_block);
        frame.at(0x2de001u);
        return true;
    }

    void release_segment() {
        frame.push(0x2de024u, 0x8000u);
        frame.at(0x2de029u);
        frame.result = reserve_size();
        frame.push(0x2de02cu, frame.result);
        frame.at(0x2de02du);
        frame.result = base_cell();
        frame.push(0x2de030u, frame.result);
        frame.call_pointer(0x2de031u, frame.address(release_import), 0x2de037u, dispatch);
    }

    bool grow() {
        if (try_committing_existing_range()) {
            insert_committed_block();
            return true;
        }
        flags().minus(frame.read(0x2ddf29u, empty_index(), 1), segment_limit, 1);
        frame.at(0x2ddf2du);
        if (flags().zf) return false;
        flags().logic(frame.read(0x2ddf33u, frame.parameter + 20, 1) & 2u, 1);
        frame.at(0x2ddf37u);
        if (flags().zf || !reserve_new_segment()) return false;
        commit_new_segment();
        frame.at(0x2ddfd0u);
        if (!negative() && register_new_segment()) return true;
        release_segment();
        return false;
    }

    void run() {
        frame.reserve(0x2ddeb9u, 0x2ddebau, 0x2ddebcu, 16);
        frame.push(0x2ddebfu, frame.enabled);
        frame.enabled = frame.read(0x2ddec0u, frame.base + 12);
        frame.push(0x2ddec3u, frame.record);
        frame.at(0x2ddec4u);
        frame.record = frame.enabled + page_bytes - 1;
        frame.at(0x2ddecau);
        frame.record = flags().right(frame.record, 12, 4, false);
        frame.at(0x2ddecdu);
        frame.result = frame.record;
        frame.at(0x2ddecfu);
        frame.result = flags().shift(frame.result, 12, 4);
        frame.push(0x2dded2u, frame.parameter);
        frame.parameter = frame.read(0x2dded3u, frame.base + 8);
        frame.store(0x2dded6u, rounded_request(), frame.result);
        frame.store(0x2dded9u, empty_index(), segment_limit, 1);
        frame.store(0x2ddeddu, segment_index(), 0, 1);
        if (!grow()) {
            frame.at(0x2de037u);
            frame.result = flags().logic(0, 4);
        }
        frame.parameter = frame.pop(0x2de039u);
        frame.record = frame.pop(0x2de03au);
        frame.enabled = frame.pop(0x2de03bu);
        frame.leave(0x2de03cu);
        (void)frame.pop(0x2de03du);
        frame.stack += 8;
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Dispatch>
void extend_heap(State &state, Dispatch dispatch) {
    ExtendHeap<State, Dispatch, Image>{HeapFrame<State, Image>{state}, dispatch}.run();
}

template<class State>
void first_set_bucket_bit(State &state) {
    Frame<State> frame{state};
    frame.at(0x2e0c80u);
    frame.flags().zf = !frame.scratch;
    if (frame.scratch) frame.result = std::countr_zero(frame.scratch);
    (void)frame.pop(0x2e0c83u);
}

} // namespace halo2::native_tu15_heap_growth
