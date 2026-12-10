#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_crt_memmove {

// The two original images have the same copy routine and jump-table
// layout, with this displacement for every instruction and table entry.
inline constexpr std::uint32_t title_update_offset = 0x3b70u;

struct Addresses {
    std::uint32_t table_offset;
    std::uint32_t observation_offset;
};

template<class State>
struct Copy {
    State &state;
    Addresses addresses;
    std::uint32_t &value = state.gp[0];
    std::uint32_t &count = state.gp[1];
    std::uint32_t &tail = state.gp[2];
    std::uint32_t &stack = state.gp[4];
    std::uint32_t &base = state.gp[5];
    std::uint32_t &source = state.gp[6];
    std::uint32_t &destination = state.gp[7];

    static constexpr std::uint32_t direction_flag = 0x400u;
    static constexpr std::uint32_t forward_tail_table = 0x326f6cu;
    static constexpr std::uint32_t backward_tail_table = 0x327108u;
    static constexpr std::array forward_prefix{0x326e90u, 0x326ebcu, 0x326ee0u};
    static constexpr std::array backward_prefix{0x32701cu, 0x327040u, 0x327068u};
    static constexpr std::array forward_words{
        0x326f63u, 0x326f50u, 0x326f48u, 0x326f40u, 0x326f38u, 0x326f30u, 0x326f28u, 0x326f20u};
    static constexpr std::array backward_words{
        0x3270ffu, 0x3270ecu, 0x3270e4u, 0x3270dcu, 0x3270d4u, 0x3270ccu, 0x3270c4u, 0x3270bcu};
    static constexpr std::array forward_tails{0x326f7cu, 0x326f84u, 0x326f90u, 0x326fa4u};
    static constexpr std::array backward_tails{0x327118u, 0x327120u, 0x327130u, 0x327144u};

    auto &flags() const { return state.flags; }
    auto site(std::uint32_t original) const { return original + addresses.observation_offset; }
    void at(std::uint32_t original) const {
        if (state.services.instruction) state.services.instruction(site(original));
    }
    std::uint32_t read(std::uint32_t original, std::uint32_t address, unsigned width = 4) const {
        at(original);
        return physics_step_detail::r(state.memory, address, width);
    }
    void push(std::uint32_t original, std::uint32_t word) {
        at(original);
        state.push(site(original), word);
    }
    auto pop(std::uint32_t original) {
        at(original);
        return state.pop();
    }
    template<std::size_t Size>
    unsigned branch(std::uint32_t original, std::uint32_t table, std::uint32_t index,
                    const std::array<std::uint32_t, Size> &targets) const {
        const auto target = read(original, table + addresses.table_offset + index * 4u) - addresses.table_offset;
        for (unsigned i = 0; i < Size; ++i) {
            if (target == targets[i]) return i;
        }
        const auto has_target = [&](const auto &choices) {
            for (auto choice : choices) {
                if (target == choice) return true;
            }
            return false;
        };
        if (addresses.table_offset &&
            !has_target(forward_prefix) && !has_target(backward_prefix) &&
            !has_target(forward_words) && !has_target(backward_words) &&
            !has_target(forward_tails) && !has_target(backward_tails)) {
            throw std::runtime_error("Unbound TU1.5 contact dispatch target");
        }
        throw std::runtime_error("Required original solver dispatch target unavailable");
    }

    void read_byte(std::uint32_t original, std::uint32_t offset) {
        state.set(0, read(original, source + offset, 1), 1, 0);
    }
    void write_byte(std::uint32_t original, std::uint32_t offset) {
        at(original);
        physics_step_detail::w(state.memory, state.observe, site(original), destination + offset, 1,
            std::uint8_t(value));
    }
    void copy_byte(std::uint32_t load, std::uint32_t store, std::uint32_t offset) {
        read_byte(load, offset);
        write_byte(store, offset);
    }
    void repeated_words(std::uint32_t original) {
        const auto step = (state.other_flags & direction_flag) ? std::uint32_t(-4) : 4u;
        at(original);
        while (count) {
            const auto word = physics_step_detail::r(state.memory, source, 4);
            physics_step_detail::w(state.memory, state.observe, site(original), destination, 4, word);
            source += step;
            destination += step;
            --count;
            at(original);
        }
    }

    void finish(const std::array<std::uint32_t, 5> &sites) {
        value = read(sites[0], base + 8);
        source = pop(sites[1]);
        destination = pop(sites[2]);
        at(sites[3]);
        stack = base;
        base = state.pop();
        (void)pop(sites[4]);
    }
    void finish_forward(unsigned bytes) {
        if (bytes == 0) {
            finish({0x326f7cu, 0x326f7fu, 0x326f80u, 0x326f81u, 0x326f82u});
        } else if (bytes == 1) {
            copy_byte(0x326f84u, 0x326f86u, 0);
            finish({0x326f88u, 0x326f8bu, 0x326f8cu, 0x326f8du, 0x326f8eu});
        } else if (bytes == 2) {
            copy_byte(0x326f90u, 0x326f92u, 0);
            copy_byte(0x326f94u, 0x326f97u, 1);
            finish({0x326f9au, 0x326f9du, 0x326f9eu, 0x326f9fu, 0x326fa0u});
        } else {
            copy_byte(0x326fa4u, 0x326fa6u, 0);
            copy_byte(0x326fa8u, 0x326fabu, 1);
            copy_byte(0x326faeu, 0x326fb1u, 2);
            finish({0x326fb4u, 0x326fb7u, 0x326fb8u, 0x326fb9u, 0x326fbau});
        }
    }
    void finish_backward(unsigned bytes) {
        if (bytes == 0) {
            finish({0x327118u, 0x32711bu, 0x32711cu, 0x32711du, 0x32711eu});
        } else if (bytes == 1) {
            copy_byte(0x327120u, 0x327123u, 3);
            finish({0x327126u, 0x327129u, 0x32712au, 0x32712bu, 0x32712cu});
        } else if (bytes == 2) {
            copy_byte(0x327130u, 0x327133u, 3);
            copy_byte(0x327136u, 0x327139u, 2);
            finish({0x32713cu, 0x32713fu, 0x327140u, 0x327141u, 0x327142u});
        } else {
            copy_byte(0x327144u, 0x327147u, 3);
            copy_byte(0x32714au, 0x32714du, 2);
            copy_byte(0x327150u, 0x327153u, 1);
            finish({0x327156u, 0x327159u, 0x32715au, 0x32715bu, 0x32715cu});
        }
    }

    void copy_short_words(unsigned words, bool backwards) {
        // The short paths keep the word count live and use fixed addresses
        // from either end. Update the cursors only after the final word.
        const auto last_site = backwards ? 0x3270ecu : 0x326f50u;
        for (auto remaining = words; remaining != 0; --remaining) {
            const auto load = last_site - (remaining - 1u) * 8u;
            const auto word_offset = (count + (backwards ? remaining : 0u - remaining)) * 4u;
            value = read(load, source + word_offset);
            at(load + 4);
            physics_step_detail::w(state.memory, state.observe, site(load + 4), destination + word_offset, 4, value);
        }
        if (words) {
            at(last_site + 8);
            value = count * 4u;
            at(last_site + 15);
            source = flags().plus(source, value, 4);
            at(last_site + 17);
            destination = flags().plus(destination, value, 4);
        }
    }
    void forward_bulk(std::uint32_t compare, std::uint32_t check, std::uint32_t block, std::uint32_t remainder) {
        at(compare);
        flags().minus(count, 8, 4);
        at(check);
        if (flags().cf) {
            const auto words = branch(0x326e7cu, 0x326f00u, count, forward_words);
            copy_short_words(words, false);
            finish_forward(branch(0x326f63u, forward_tail_table, tail, forward_tails));
        } else {
            repeated_words(block);
            finish_forward(branch(remainder, forward_tail_table, tail, forward_tails));
        }
    }
    void forward() {
        at(0x326e40u);
        flags().logic(destination & 3u, 4);
        at(0x326e46u);
        if (flags().zf) {
            at(0x326e48u);
            count = flags().right(count, 2, 4, false);
            at(0x326e4bu);
            tail = flags().logic(tail & 3u, 4);
            forward_bulk(0x326e4eu, 0x326e51u, 0x326e53u, 0x326e55u);
            return;
        }

        at(0x326e5cu);
        value = destination;
        at(0x326e5eu);
        tail = 3;
        at(0x326e63u);
        count = flags().minus(count, 4, 4);
        at(0x326e66u);
        if (flags().cf) {
            finish_forward(branch(0x326e74u, forward_tail_table + 16, count, forward_tails));
            return;
        }
        at(0x326e68u);
        value = flags().logic(value & 3u, 4);
        at(0x326e6bu);
        count = flags().plus(count, value, 4);
        const auto alignment = branch(0x326e6du, 0x326e80u, value, forward_prefix);
        if (alignment == 0) {
            at(0x326e90u);
            tail = flags().logic(tail & count, 4);
            copy_byte(0x326e92u, 0x326e94u, 0);
            copy_byte(0x326e96u, 0x326e99u, 1);
            read_byte(0x326e9cu, 2);
            at(0x326e9fu);
            count = flags().right(count, 2, 4, false);
            write_byte(0x326ea2u, 2);
            at(0x326ea5u);
            source = flags().plus(source, 3, 4);
            at(0x326ea8u);
            destination = flags().plus(destination, 3, 4);
            forward_bulk(0x326eabu, 0x326eaeu, 0x326eb0u, 0x326eb2u);
        } else if (alignment == 1) {
            at(0x326ebcu);
            tail = flags().logic(tail & count, 4);
            copy_byte(0x326ebeu, 0x326ec0u, 0);
            read_byte(0x326ec2u, 1);
            at(0x326ec5u);
            count = flags().right(count, 2, 4, false);
            write_byte(0x326ec8u, 1);
            at(0x326ecbu);
            source = flags().plus(source, 2, 4);
            at(0x326eceu);
            destination = flags().plus(destination, 2, 4);
            forward_bulk(0x326ed1u, 0x326ed4u, 0x326ed6u, 0x326ed8u);
        } else {
            at(0x326ee0u);
            tail = flags().logic(tail & count, 4);
            copy_byte(0x326ee2u, 0x326ee4u, 0);
            at(0x326ee6u);
            source = flags().plus(source, 1, 4);
            at(0x326ee9u);
            count = flags().right(count, 2, 4, false);
            at(0x326eecu);
            destination = flags().plus(destination, 1, 4);
            forward_bulk(0x326eefu, 0x326ef2u, 0x326ef4u, 0x326ef6u);
        }
    }

    void backward_bulk(std::uint32_t compare, std::uint32_t check, std::uint32_t set_direction,
                       std::uint32_t block, std::uint32_t clear_direction, std::uint32_t remainder) {
        at(compare);
        flags().minus(count, 8, 4);
        at(check);
        if (flags().cf) {
            at(0x326fe4u);
            count = flags().minus(0, count, 4);
            const auto words = branch(0x326fe6u, 0x3270b8u, count, backward_words);
            copy_short_words(words, true);
            finish_backward(branch(0x3270ffu, backward_tail_table, tail, backward_tails));
        } else {
            at(set_direction);
            state.other_flags |= direction_flag;
            repeated_words(block);
            at(clear_direction);
            state.other_flags &= ~direction_flag;
            finish_backward(branch(remainder, backward_tail_table, tail, backward_tails));
        }
    }
    void backward() {
        at(0x326fbcu);
        source += count - 4u;
        at(0x326fc0u);
        destination += count - 4u;
        at(0x326fc4u);
        flags().logic(destination & 3u, 4);
        at(0x326fcau);
        if (flags().zf) {
            at(0x326fccu);
            count = flags().right(count, 2, 4, false);
            at(0x326fcfu);
            tail = flags().logic(tail & 3u, 4);
            backward_bulk(0x326fd2u, 0x326fd5u, 0x326fd7u, 0x326fd8u, 0x326fdau, 0x326fdbu);
            return;
        }
        at(0x326ff0u);
        value = destination;
        at(0x326ff2u);
        tail = 3;
        at(0x326ff7u);
        flags().minus(count, 4, 4);
        at(0x326ffau);
        if (flags().cf) {
            finish_backward(branch(0x327008u, backward_tail_table, count, backward_tails));
            return;
        }
        at(0x326ffcu);
        value = flags().logic(value & 3u, 4);
        at(0x326fffu);
        count = flags().minus(count, value, 4);
        const auto alignment = branch(0x327001u, 0x32700cu, value, backward_prefix);
        if (alignment == 0) {
            read_byte(0x32701cu, 3);
            at(0x32701fu);
            tail = flags().logic(tail & count, 4);
            write_byte(0x327021u, 3);
            at(0x327024u);
            source = flags().minus(source, 1, 4);
            at(0x327027u);
            count = flags().right(count, 2, 4, false);
            at(0x32702au);
            destination = flags().minus(destination, 1, 4);
            backward_bulk(0x32702du, 0x327030u, 0x327032u, 0x327033u, 0x327035u, 0x327036u);
        } else if (alignment == 1) {
            read_byte(0x327040u, 3);
            at(0x327043u);
            tail = flags().logic(tail & count, 4);
            write_byte(0x327045u, 3);
            read_byte(0x327048u, 2);
            at(0x32704bu);
            count = flags().right(count, 2, 4, false);
            write_byte(0x32704eu, 2);
            at(0x327051u);
            source = flags().minus(source, 2, 4);
            at(0x327054u);
            destination = flags().minus(destination, 2, 4);
            backward_bulk(0x327057u, 0x32705au, 0x32705cu, 0x32705du, 0x32705fu, 0x327060u);
        } else {
            read_byte(0x327068u, 3);
            at(0x32706bu);
            tail = flags().logic(tail & count, 4);
            write_byte(0x32706du, 3);
            copy_byte(0x327070u, 0x327073u, 2);
            read_byte(0x327076u, 1);
            at(0x327079u);
            count = flags().right(count, 2, 4, false);
            write_byte(0x32707cu, 1);
            at(0x32707fu);
            source = flags().minus(source, 3, 4);
            at(0x327082u);
            destination = flags().minus(destination, 3, 4);
            backward_bulk(0x327085u, 0x327088u, 0x32708eu, 0x32708fu, 0x327091u, 0x327092u);
        }
    }

    void run() {
        push(0x326e20u, base);
        at(0x326e21u);
        base = stack;
        push(0x326e23u, destination);
        push(0x326e24u, source);
        source = read(0x326e25u, base + 12);
        count = read(0x326e28u, base + 16);
        destination = read(0x326e2bu, base + 8);
        at(0x326e2eu);
        value = count;
        at(0x326e30u);
        tail = count;
        at(0x326e32u);
        value = flags().plus(value, source, 4);
        at(0x326e34u);
        flags().minus(destination, source, 4);
        at(0x326e36u);
        if (!flags().cf && !flags().zf) {
            at(0x326e38u);
            flags().minus(destination, value, 4);
            at(0x326e3au);
            if (flags().cf) {
                backward();
                return;
            }
        }
        forward();
    }
};

template<class State>
void run(State &state, Addresses addresses) {
    Copy<State>{state, addresses}.run();
}

} // namespace halo2::native_crt_memmove
