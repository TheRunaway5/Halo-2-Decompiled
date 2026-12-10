#pragma once

#include "halo2/detail/native_process_heap_segment.hpp"

namespace halo2::native_process_heap_constructor {

using native_process_startup::Frame;
using physics_step_detail::w;

template<class State, class Resolve, class Dispatch>
struct Constructor {
    Frame<State> frame;
    Resolve resolve;
    Dispatch dispatch;

    static constexpr std::uint32_t page_bytes = 0x1000u;
    static constexpr std::uint32_t reserve_memory = 0x2000u;
    static constexpr std::uint32_t commit_memory = 0x1000u;
    static constexpr std::uint32_t release_memory = 0x8000u;
    static constexpr std::uint32_t read_write = 4;
    static constexpr std::uint32_t parameters_bytes = 0x30u;
    static constexpr std::uint32_t heap_layout_bytes = 0x590u;
    static constexpr std::uint32_t heap_layout_with_lock = 0x5acu;
    static constexpr std::uint32_t descriptor_count = 8;
    static constexpr std::uint32_t descriptor_bytes = 16;
    static constexpr std::uint32_t free_list_count = 128;

    auto &flags() const { return frame.flags(); }
    bool negative() const { return flags().sf != flags().of; }
    auto creation_flags() const { return frame.base + 8; }
    auto caller_base() const { return frame.base + 12; }
    auto reserve_size() const { return frame.base + 16; }
    auto commit_size() const { return frame.base + 20; }
    auto lock_argument() const { return frame.base + 24; }
    auto parameters() const { return frame.base - 0x78u; }
    auto commit_callback() const { return parameters() + 0x24u; }
    auto reservation_query() const { return frame.base - 0x48u; }
    auto query_size() const { return reservation_query() + 12u; }
    auto query_state() const { return reservation_query() + 16u; }
    auto segment_flags() const { return frame.base - 40u; }
    auto header_size() const { return frame.base - 36u; }
    auto commit_base() const { return frame.base - 32u; }
    auto reserve_base() const { return frame.base - 28u; }

    void clear_words(std::uint32_t site) {
        const auto step = (frame.state.other_flags & 0x400u) ? std::uint32_t(-4) : 4u;
        frame.at(site);
        while (frame.scratch) {
            w(frame.state.memory, frame.state.observe, site, frame.parameter, 4, frame.result);
            frame.parameter += step;
            --frame.scratch;
            frame.at(site);
        }
    }

    void set_masked(std::uint32_t site, std::uint32_t address, std::uint32_t keep,
                    std::uint32_t bits, unsigned width = 4) {
        const auto saved = frame.read(site, address, width);
        w(frame.state.memory, frame.state.observe, site, address, width, flags().logic((saved & keep) | bits, width));
    }

    bool copy_parameters() {
        frame.at(0x2da846u);
        frame.record = flags().logic(0, 4);
        frame.store(0x2da848u, reserve_base(), frame.record);
        frame.at(0x2da84bu);
        frame.enabled = flags().logic(0, 4);
        frame.push(0x2da84du, parameters_bytes / 4);
        frame.scratch = frame.pop(0x2da84fu);
        frame.at(0x2da850u);
        frame.result = flags().logic(0, 4);
        frame.at(0x2da852u);
        frame.parameter = parameters();
        clear_words(0x2da855u);

        frame.result = frame.read(0x2da857u, frame.base + 28);
        frame.at(0x2da85au);
        flags().minus(frame.result, frame.record, 4);
        frame.at(0x2da85cu);
        if (flags().zf) return true;

        frame.store(0x2da85eu, frame.base - 4, frame.record);
        flags().minus(frame.read(0x2da861u, frame.result), parameters_bytes, 4);
        frame.at(0x2da864u);
        if (flags().zf) {
            frame.push(0x2da866u, parameters_bytes);
            frame.push(0x2da868u, frame.result);
            frame.at(0x2da869u);
            frame.result = parameters();
            frame.push(0x2da86cu, frame.result);
            frame.call(0x2da86du, 0x326e20u, 0x2da872u, resolve, dispatch);
            frame.at(0x2da872u);
            frame.stack = flags().plus(frame.stack, 12, 4);
        }
        set_masked(0x2da875u, frame.base - 4, 0, 0xffffffffu);
        frame.at(0x2da879u);
        frame.at(0x2da895u);
        flags().minus(frame.enabled, frame.record, 4);
        frame.at(0x2da897u);
        return !negative();
    }

    void default_parameter(std::uint32_t offset, std::uint32_t cell, std::uint32_t compare,
                           std::uint32_t branch, std::uint32_t load, std::uint32_t store) {
        const auto parameter = parameters() + offset;
        flags().minus(frame.read(compare, parameter), frame.record, 4);
        frame.at(branch);
        if (flags().zf) {
            frame.result = frame.read(load, resolve(cell));
            frame.store(store, parameter, frame.result);
        }
    }

    void configure_parameters() {
        flags().logic(frame.read(0x2da89du, resolve(0x566ef2u), 1) & 0x20u, 1);
        frame.at(0x2da8a4u);
        if (!flags().zf) set_masked(0x2da8a6u, creation_flags(), 0xffu, 0x80u, 1);

        default_parameter(4,  0x469200u, 0x2da8aau, 0x2da8adu, 0x2da8afu, 0x2da8b4u);
        default_parameter(8,  0x469204u, 0x2da8b7u, 0x2da8bau, 0x2da8bcu, 0x2da8c1u);
        default_parameter(12, 0x46920cu, 0x2da8c4u, 0x2da8c7u, 0x2da8c9u, 0x2da8ceu);
        default_parameter(16, 0x469208u, 0x2da8d1u, 0x2da8d4u, 0x2da8d6u, 0x2da8dbu);

        flags().minus(frame.read(0x2da8deu, parameters() + 20), frame.record, 4);
        frame.at(0x2da8e1u);
        if (flags().zf) frame.store(0x2da8e3u, parameters() + 20, 0x7ffdefffu);
        flags().minus(frame.read(0x2da8eau, parameters() + 24), frame.record, 4);
        frame.at(0x2da8edu);
        if (!flags().zf) {
            flags().minus(frame.read(0x2da8efu, parameters() + 24), 0xff000u, 4);
            frame.at(0x2da8f6u);
            if (flags().cf || flags().zf) return;
        }
        frame.store(0x2da8f8u, parameters() + 24, 0xff000u);
    }

    void write_reserve_size() {
        frame.store(0x2da927u, reserve_size(), frame.result);
        frame.at(0x2da92au);
    }

    void size_reservation() {
        frame.result = frame.read(0x2da8ffu, commit_size());
        frame.at(0x2da902u);
        flags().minus(frame.result, frame.record, 4);
        frame.at(0x2da904u);
        if (flags().zf) {
            frame.store(0x2da906u, commit_size(), page_bytes);
            frame.result = frame.read(0x2da90du, reserve_size());
            frame.at(0x2da910u);
            flags().minus(frame.result, frame.record, 4);
            frame.at(0x2da912u);
            if (flags().zf) {
                frame.store(0x2da914u, reserve_size(), 0x40000u);
                frame.at(0x2da91bu);
            } else {
                frame.at(0x2da91du);
                frame.result = flags().plus(frame.result, page_bytes - 1, 4);
                frame.at(0x2da922u);
                frame.result = flags().logic(frame.result & ~(page_bytes - 1), 4);
                write_reserve_size();
            }
            return;
        }

        frame.at(0x2da92cu);
        frame.result = flags().plus(frame.result, page_bytes - 1, 4);
        frame.at(0x2da931u);
        frame.scratch = ~(page_bytes - 1);
        frame.at(0x2da936u);
        frame.result = flags().logic(frame.result & frame.scratch, 4);
        frame.store(0x2da938u, commit_size(), frame.result);
        frame.link = frame.read(0x2da93bu, reserve_size());
        frame.at(0x2da93eu);
        flags().minus(frame.link, frame.record, 4);
        frame.at(0x2da940u);
        if (flags().zf) {
            constexpr std::uint32_t reservation_alignment = 0x10000u;
            frame.at(0x2da942u);
            frame.result = flags().plus(frame.result, reservation_alignment - 1, 4);
            frame.at(0x2da947u);
            frame.result = flags().logic(frame.result & ~(reservation_alignment - 1), 4);
            frame.at(0x2da94cu);
            write_reserve_size();
        } else {
            frame.at(0x2da94eu);
            frame.link = flags().plus(frame.link, page_bytes - 1, 4);
            frame.at(0x2da954u);
            frame.link = flags().logic(frame.link & frame.scratch, 4);
            frame.store(0x2da956u, reserve_size(), frame.link);
        }
    }

    bool select_lock_layout() {
        frame.store(0x2da959u, header_size(), heap_layout_bytes);
        flags().logic(frame.read(0x2da960u, creation_flags(), 1) & 1u, 1);
        frame.at(0x2da964u);
        if (!flags().zf) {
            flags().minus(frame.read(0x2da97eu, lock_argument()), frame.record, 4);
            frame.at(0x2da981u);
            return flags().zf;
        }

        flags().minus(frame.read(0x2da966u, lock_argument()), frame.record, 4);
        frame.at(0x2da969u);
        if (flags().zf) {
            frame.store(0x2da971u, header_size(), heap_layout_with_lock);
            set_masked(0x2da978u, lock_argument(), 0, 0xffffffffu);
            frame.at(0x2da97cu);
        } else {
            set_masked(0x2da96bu, creation_flags() + 3, 0xffu, 0x80u, 1);
            frame.at(0x2da96fu);
        }
        return true;
    }

    bool attach_callback_backing() {
        frame.enabled = frame.read(0x2da997u, parameters() + 28);
        frame.at(0x2da99au);
        flags().minus(frame.enabled, frame.record, 4);
        frame.at(0x2da99cu);
        if (flags().zf) return false;
        frame.result = frame.read(0x2da9a2u, parameters() + 32);
        frame.at(0x2da9a5u);
        flags().minus(frame.result, frame.record, 4);
        frame.at(0x2da9a7u);
        if (flags().zf) return false;
        frame.at(0x2da9adu);
        flags().minus(frame.enabled, frame.result, 4);
        frame.at(0x2da9afu);
        if (!flags().cf && !flags().zf) return false;
        flags().logic(frame.read(0x2da9b5u, creation_flags(), 1) & 2u, 1);
        frame.at(0x2da9b9u);
        if (!flags().zf) return false;

        frame.store(0x2da9bfu, commit_base(), frame.parameter);
        frame.at(0x2da9c2u);
        frame.enabled = flags().plus(frame.enabled, frame.parameter, 4);
        frame.store(0x2da9c4u, reserve_size(), frame.result);
        frame.at(0x2da9c7u);
        frame.scratch = page_bytes / 4;
        frame.at(0x2da9ccu);
        frame.result = flags().logic(0, 4);
        clear_words(0x2da9ceu);
        frame.at(0x2da9d0u);
        return true;
    }

    void include_adjacent_reservation() {
        frame.at(0x2daa0fu);
        frame.scratch = page_bytes / 4;
        frame.at(0x2daa14u);
        frame.result = flags().logic(0, 4);
        clear_words(0x2daa16u);
        frame.result = frame.read(0x2daa18u, query_size());
        frame.store(0x2daa1bu, commit_size(), frame.result);
        frame.scratch = frame.read(0x2daa1eu, commit_base());
        frame.at(0x2daa21u);
        frame.enabled = frame.result + frame.scratch;
        frame.at(0x2daa24u);
        frame.result = reservation_query();
        frame.push(0x2daa27u, frame.result);
        frame.push(0x2daa28u, frame.enabled);
        frame.push(0x2daa29u, resolve(0x2daa2bu));
        dispatch(frame.state, frame.record, 0x2daa29u);
        frame.scratch = frame.read(0x2daa2bu, commit_size());
        frame.store(0x2daa2eu, reserve_size(), frame.scratch);
        frame.at(0x2daa31u);
        flags().logic(frame.result, 4);
        frame.at(0x2daa33u);
        if (negative()) return;
        flags().minus(frame.read(0x2daa35u, query_state()), reserve_memory, 4);
        frame.at(0x2daa3cu);
        if (!flags().zf) return;
        frame.result = frame.read(0x2daa3eu, query_size());
        frame.at(0x2daa41u);
        frame.result = flags().plus(frame.result, frame.scratch, 4);
        frame.store(0x2daa43u, reserve_size(), frame.result);
        frame.at(0x2daa46u);
    }

    bool attach_queried_backing() {
        frame.at(0x2da9d2u);
        frame.result = reservation_query();
        frame.push(0x2da9d5u, frame.result);
        frame.forward(0x2da9d6u, caller_base());
        frame.record = frame.read(0x2da9d9u, resolve(0x417c40u));
        frame.push(0x2da9dfu, resolve(0x2da9e1u));
        dispatch(frame.state, frame.record, 0x2da9dfu);
        frame.at(0x2da9e1u);
        flags().logic(frame.result, 4);
        frame.at(0x2da9e3u);
        if (negative()) return false;

        frame.parameter = frame.read(0x2da9e9u, reservation_query());
        flags().minus(frame.parameter, frame.read(0x2da9ecu, caller_base()), 4);
        frame.at(0x2da9efu);
        if (!flags().zf) return false;
        flags().minus(frame.read(0x2da9f5u, query_state()), 0x10000u, 4);
        frame.at(0x2da9fcu);
        if (flags().zf) return false;

        frame.store(0x2daa02u, commit_base(), frame.parameter);
        frame.at(0x2daa05u);
        frame.result = page_bytes;
        flags().minus(frame.read(0x2daa0au, query_state()), frame.result, 4);
        frame.at(0x2daa0du);
        if (flags().zf) {
            include_adjacent_reservation();
        } else {
            frame.store(0x2daa48u, commit_size(), frame.result);
            frame.at(0x2daa4bu);
            frame.enabled = frame.parameter;
        }
        return true;
    }

    bool reserve_new_backing() {
        flags().minus(frame.read(0x2daa5cu, commit_callback()), frame.record, 4);
        frame.at(0x2daa5fu);
        if (!flags().zf) return false;
        frame.push(0x2daa65u, read_write);
        frame.push(0x2daa67u, reserve_memory);
        frame.at(0x2daa6cu);
        frame.result = reserve_size();
        frame.push(0x2daa6fu, frame.result);
        frame.push(0x2daa70u, frame.record);
        frame.at(0x2daa71u);
        frame.result = reserve_base();
        frame.push(0x2daa74u, frame.result);
        frame.call_import(0x2daa75u, 0x417c34u, 0x2daa7bu, resolve, dispatch);
        frame.at(0x2daa7bu);
        flags().logic(frame.result, 4);
        frame.at(0x2daa7du);
        if (negative()) return false;

        frame.store(0x2daa83u, segment_flags(), frame.record);
        flags().minus(frame.read(0x2daa86u, commit_size()), frame.record, 4);
        frame.at(0x2daa89u);
        if (flags().zf) frame.store(0x2daa8bu, commit_size(), page_bytes);
        frame.enabled = frame.read(0x2daa92u, reserve_base());
        frame.store(0x2daa95u, commit_base(), frame.enabled);
        return true;
    }

    bool attach_backing() {
        frame.parameter = frame.read(0x2da987u, caller_base());
        frame.at(0x2da98au);
        flags().minus(frame.parameter, frame.record, 4);
        frame.at(0x2da98cu);
        if (flags().zf) return reserve_new_backing();

        flags().minus(frame.read(0x2da992u, commit_callback()), frame.record, 4);
        frame.at(0x2da995u);
        if (!(flags().zf ? attach_queried_backing() : attach_callback_backing())) return false;
        frame.store(0x2daa4du, segment_flags(), 1);
        frame.result = frame.read(0x2daa54u, caller_base());
        frame.store(0x2daa57u, reserve_base(), frame.result);
        frame.at(0x2daa5au);
        return true;
    }

    void release_new_backing() {
        flags().minus(frame.read(0x2daab8u, caller_base()), 0, 4);
        frame.at(0x2daabcu);
        if (!flags().zf) return;

        frame.push(0x2daac2u, release_memory);
        frame.at(0x2daac7u);
        frame.result = reserve_size();
        frame.push(0x2daacau, frame.result);
        frame.at(0x2daacbu);
        frame.result = reserve_base();
        frame.push(0x2daaceu, frame.result);
        frame.call_import(0x2daacfu, 0x417c30u, 0x2daad5u, resolve, dispatch);
        frame.at(0x2daad5u);
    }

    bool ensure_commitment() {
        flags().minus(frame.read(0x2daa98u, commit_base()), frame.enabled, 4);
        frame.at(0x2daa9bu);
        if (!flags().zf) return true;
        frame.push(0x2daa9du, read_write);
        frame.push(0x2daa9fu, commit_memory);
        frame.at(0x2daaa4u);
        frame.result = commit_size();
        frame.push(0x2daaa7u, frame.result);
        frame.push(0x2daaa8u, 0);
        frame.at(0x2daaaau);
        frame.result = commit_base();
        frame.push(0x2daaadu, frame.result);
        frame.call_import(0x2daaaeu, 0x417c34u, 0x2daab4u, resolve, dispatch);
        frame.at(0x2daab4u);
        flags().logic(frame.result, 4);
        frame.at(0x2daab6u);
        if (negative()) {
            release_new_backing();
            return false;
        }
        frame.enabled = flags().plus(frame.enabled, frame.read(0x2daadau, commit_size()), 4);
        return true;
    }

    void initialize_descriptor_pool() {
        frame.link = frame.read(0x2daaddu, reserve_base());
        frame.at(0x2daae0u);
        frame.result = frame.link + 0x597u;
        frame.at(0x2daae6u);
        frame.result = flags().logic(frame.result & ~7u, 4);
        frame.record = frame.read(0x2daae9u, header_size());
        frame.at(0x2daaecu);
        frame.parameter = free_list_count;
        frame.at(0x2daaf1u);
        frame.record = flags().plus(frame.record, frame.parameter, 4);
        frame.at(0x2daaf3u);
        frame.link = flags().plus(frame.link, native_process_heap_ranges::heap_free_descriptors, 4);
        frame.push(0x2daaf6u, descriptor_count);
        frame.scratch = frame.pop(0x2daaf8u);
        do {
            frame.store(0x2daaf9u, frame.link, frame.result);
            frame.at(0x2daafbu);
            frame.link = frame.result;
            frame.at(0x2daafdu);
            frame.result = flags().plus(frame.result, descriptor_bytes, 4);
            frame.at(0x2dab00u);
            frame.scratch = flags().increment(frame.scratch, 4, true);
            frame.at(0x2dab01u);
        } while (!flags().zf);
        frame.at(0x2dab03u);
        frame.scratch = frame.result;
        frame.clear_word(0x2dab05u, frame.link);
    }

    void include_extra_header_storage() {
        flags().logic(frame.read(0x2dab08u, resolve(0x566ef1u), 1) & 8u, 1);
        frame.at(0x2dab0fu);
        if (!flags().zf) {
            frame.at(0x2dab11u);
            frame.result = flags().plus(frame.result, 7, 4);
            frame.at(0x2dab14u);
            frame.result = flags().logic(frame.result & ~7u, 4);
            frame.scratch = frame.read(0x2dab17u, reserve_base());
            frame.store(0x2dab1au, frame.scratch + 0x17c, frame.result);
            frame.at(0x2dab20u);
            frame.result = 0x60cu;
            frame.at(0x2dab25u);
            frame.record = flags().plus(frame.record, frame.result, 4);
            frame.scratch = frame.read(0x2dab27u, reserve_base());
            frame.scratch = frame.read(0x2dab2au, frame.scratch + 0x17c);
            frame.at(0x2dab30u);
            frame.scratch = flags().plus(frame.scratch, frame.result, 4);
        }
        frame.at(0x2dab32u);
        frame.record = flags().plus(frame.record, 15, 4);
        frame.at(0x2dab35u);
        frame.record = flags().logic(frame.record & ~15u, 4);
    }

    void initialize_heap_header() {
        frame.at(0x2dab38u);
        frame.result = frame.record;
        frame.at(0x2dab3au);
        frame.result = flags().right(frame.result, 4, 4, false);
        frame.link = frame.read(0x2dab3du, reserve_base());
        frame.store(0x2dab40u, frame.link, frame.result, 2);
        frame.result = frame.read(0x2dab43u, reserve_base());
        frame.store(0x2dab46u, frame.result + 5, 1, 1);
        frame.result = frame.read(0x2dab4au, reserve_base());
        frame.store(0x2dab4du, frame.result + 16, 0xeeffeeffu);
        frame.link = frame.read(0x2dab54u, reserve_base());
        frame.result = frame.read(0x2dab57u, creation_flags());
        frame.store(0x2dab5au, frame.link + 20, frame.result);
        frame.at(0x2dab5du);
        frame.result = flags().logic(frame.result & 0x6001007du, 4);
        frame.link = frame.read(0x2dab62u, reserve_base());
        frame.store(0x2dab65u, frame.link + 24, frame.result);
        frame.result = frame.read(0x2dab68u, reserve_base());
        set_masked(0x2dab6bu, frame.result + 0x170, 0, 0xffffu, 2);
        frame.at(0x2dab74u);
        frame.link = frame.scratch;
        frame.result = frame.read(0x2dab76u, reserve_base());
        frame.at(0x2dab79u);
        frame.link = flags().minus(frame.link, frame.result, 4);
        frame.store(0x2dab7bu, frame.result + 0x3a, frame.link, 2);
        frame.result = frame.read(0x2dab7fu, reserve_base());
        frame.clear_word(0x2dab82u, frame.result + 0x3c);
    }

    void initialize_free_lists() {
        frame.result = frame.read(0x2dab86u, reserve_base());
        frame.at(0x2dab89u);
        frame.result = flags().plus(frame.result, native_process_heap_segment::heap_free_lists, 4);
        do {
            frame.store(0x2dab8eu, frame.result + 4, frame.result);
            frame.store(0x2dab91u, frame.result, frame.result);
            frame.at(0x2dab93u);
            frame.result = flags().plus(frame.result, 8, 4);
            frame.at(0x2dab96u);
            frame.parameter = flags().increment(frame.parameter, 4, true);
            frame.at(0x2dab97u);
        } while (!flags().zf);

        frame.result = frame.read(0x2dab99u, reserve_base());
        frame.at(0x2dab9cu);
        frame.link = frame.result + 0x58;
        frame.store(0x2dab9fu, frame.result + 0x5c, frame.link);
        frame.result = frame.read(0x2daba2u, reserve_base());
        frame.link = frame.read(0x2daba5u, frame.result + 0x5c);
        frame.store(0x2daba8u, frame.result + 0x58, frame.link);
    }

    void publish_lock() {
        frame.parameter = frame.read(0x2dababu, lock_argument());
        frame.at(0x2dabaeu);
        flags().minus(frame.parameter, 0xffffffffu, 4);
        frame.at(0x2dabb1u);
        if (flags().zf) {
            frame.at(0x2dabb3u);
            frame.parameter = frame.scratch;
            frame.push(0x2dabb5u, frame.scratch);
            frame.call_import(0x2dabb6u, 0x417c3cu, 0x2dabbcu, resolve, dispatch);
        }
        frame.result = frame.read(0x2dabbcu, reserve_base());
        frame.store(0x2dabbfu, frame.result + 0x580, frame.parameter);
    }

    bool install_first_segment() {
        frame.result = frame.read(0x2dabc5u, commit_base());
        frame.scratch = frame.read(0x2dabc8u, reserve_size());
        frame.at(0x2dabcbu);
        frame.scratch = flags().plus(frame.scratch, frame.result, 4);
        frame.push(0x2dabcdu, frame.scratch);
        frame.push(0x2dabceu, frame.enabled);
        frame.push(0x2dabcfu, frame.result);
        frame.forward(0x2dabd0u, segment_flags());
        frame.push(0x2dabd3u, 0);
        frame.result = frame.read(0x2dabd5u, reserve_base());
        frame.at(0x2dabd8u);
        frame.record = flags().plus(frame.record, frame.result, 4);
        frame.push(0x2dabdau, frame.record);
        frame.push(0x2dabdbu, frame.result);
        frame.push(0x2dabdcu, resolve(0x2dabe1u));
        native_process_heap_segment::install_segment(frame.state, resolve, dispatch);
        frame.at(0x2dabe1u);
        flags().logic(std::uint8_t(frame.result), 1);
        frame.at(0x2dabe3u);
        return !flags().zf;
    }

    void publish_limits() {
        frame.result = frame.read(0x2dabe9u, reserve_base());
        set_masked(0x2dabecu, frame.result + 0x38, 0, 0, 2);
        frame.result = frame.read(0x2dabf1u, reserve_base());
        frame.scratch = frame.read(0x2dabf4u, parameters() + 4);
        frame.store(0x2dabf7u, frame.result + 32, frame.scratch);
        frame.result = frame.read(0x2dabfau, reserve_base());
        frame.scratch = frame.read(0x2dabfdu, parameters() + 8);
        frame.store(0x2dac00u, frame.result + 36, frame.scratch);
        frame.result = frame.read(0x2dac03u, parameters() + 12);
        frame.at(0x2dac06u);
        frame.result = flags().right(frame.result, 4, 4, false);
        frame.scratch = frame.read(0x2dac09u, reserve_base());
        frame.store(0x2dac0cu, frame.scratch + 40, frame.result);
        frame.result = frame.read(0x2dac0fu, parameters() + 16);
        frame.at(0x2dac12u);
        frame.result = flags().right(frame.result, 4, 4, false);
        frame.scratch = frame.read(0x2dac15u, reserve_base());
        frame.store(0x2dac18u, frame.scratch + 44, frame.result);
        frame.result = frame.read(0x2dac1bu, reserve_base());
        frame.scratch = frame.read(0x2dac1eu, parameters() + 20);
        frame.store(0x2dac21u, frame.result + 52, frame.scratch);
        frame.result = frame.read(0x2dac24u, parameters() + 24);
        frame.at(0x2dac27u);
        frame.result = flags().plus(frame.result, 15, 4);
        frame.at(0x2dac2au);
        frame.result = flags().right(frame.result, 4, 4, false);
        frame.scratch = frame.read(0x2dac2du, reserve_base());
        frame.store(0x2dac30u, frame.scratch + 28, frame.result);
        frame.result = frame.read(0x2dac33u, reserve_base());
        frame.scratch = frame.read(0x2dac36u, commit_callback());
        frame.store(0x2dac39u, frame.result + 0x584, frame.scratch);
        frame.result = frame.read(0x2dac3fu, reserve_base());
        frame.store(0x2dac42u, frame.result + 0x50, 0x1fu);
        frame.result = frame.read(0x2dac49u, reserve_base());
        frame.store(0x2dac4cu, frame.result + 0x54, 0xfffffff0u);
        frame.result = frame.read(0x2dac53u, reserve_base());
    }

    bool initialize_heap() {
        if (!copy_parameters()) return false;
        configure_parameters();
        size_reservation();
        if (!select_lock_layout() || !attach_backing() || !ensure_commitment()) return false;
        initialize_descriptor_pool();
        include_extra_header_storage();
        initialize_heap_header();
        initialize_free_lists();
        publish_lock();
        if (!install_first_segment()) return false;
        publish_limits();
        return true;
    }

    void run() {
        frame.push(0x2da83au, 0x68u);
        frame.push(0x2da83cu, resolve(0x418190u));
        frame.push(0x2da841u, resolve(0x2da846u));
        native_process_startup::enter_exception_frame(frame.state, resolve);
        if (!initialize_heap()) {
            frame.at(0x2dabe5u);
            frame.result = flags().logic(0, 4);
            frame.at(0x2dabe7u);
        }
        frame.push(0x2dac56u, resolve(0x2dac5bu));
        native_process_startup::leave_exception_frame(frame.state);
        (void)frame.pop(0x2dac5bu);
        frame.stack += 24;
    }
};

template<class State, class Resolve, class Dispatch>
void construct_heap(State &state, Resolve resolve, Dispatch dispatch) {
    Constructor<State, Resolve, Dispatch>{{state}, resolve, dispatch}.run();
}

} // namespace halo2::native_process_heap_constructor
