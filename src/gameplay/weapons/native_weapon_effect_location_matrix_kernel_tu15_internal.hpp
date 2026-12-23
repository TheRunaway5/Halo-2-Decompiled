// Included by the Effect dispatcher after its memory and ABI helpers.
namespace effect_location_matrix {

struct Resume {
    std::uint32_t pc;
};

bool admitted(const Services &services, const Observer &observer) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_WEAPON_EFFECT_LOCATION_COPY");
        return value && *value;
    }();
    return !reference && (!services.instruction || services.immutable_instruction_cursor.identifies(services)) &&
        native_model_marker_lookup_detail::protocol(services, observer);
}

struct FieldCounts {
    unsigned long long calls{}, accepted{}, reads{}, fallback_reads{}, copies{}, stores{};
    ~FieldCounts() {
        std::fprintf(stderr, "Native effect location fields: calls=%llu accepted=%llu reads=%llu "
                     "fallback_reads=%llu copies=%llu stores=%llu\n",
                     calls, accepted, reads, fallback_reads, copies, stores);
    }
};

FieldCounts *field_counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local FieldCounts total;
    return &total;
}

bool reference_fields() {
    static const bool reference = [] {
        const auto *local = std::getenv("HALO2_REFERENCE_FRAME_EFFECT_LOCATION_FIELDS");
        const auto *inputs = std::getenv("HALO2_REFERENCE_MATRIX_INPUTS");
        return (local && *local) || (inputs && *inputs);
    }();
    return reference;
}

class Frame {
    Memory &memory;
    Abi &abi;
    const Observer &observer;
    const Services &services;
    IteratorRegisters registers{abi.gp, abi.eflags};
    const Services::InstructionCursor *cursor;
    std::uint32_t transferred_stack{};

    void at(std::uint32_t pc) const {
        if (cursor)
            *cursor->position = pc;
    }

    void recheck(std::uint32_t next) const {
        if (cursor ? (cursor->first_trace && *cursor->first_trace) ||
                         (cursor->second_trace && *cursor->second_trace)
                   : bool(services.instruction))
            throw Resume{next};
    }

    std::uint32_t load(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return read(memory, address, width);
    }

    void put(std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        if (observer) {
            store(memory, observer, pc, address, value);
        } else {
            const std::array bytes{std::byte(value), std::byte(value >> 8u),
                                   std::byte(value >> 16u), std::byte(value >> 24u)};
            memory.write(address, bytes);
        }
    }

    void save(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        if (observer) {
            push(memory, abi, observer, pc, value);
        } else {
            const auto stack = abi.gp[4] - 4u;
            put(pc, stack, value);
            abi.gp[4] = stack;
        }
    }

    std::uint32_t restore(std::uint32_t pc) {
        at(pc);
        return pop(memory, abi);
    }

    bool zero() const {
        return (abi.eflags & 64u) != 0;
    }

    void logic(std::uint32_t value, unsigned width = 4) {
        iterator_logic_flags(registers, value, width);
    }

    void compare(std::uint32_t value, std::uint32_t other, unsigned width = 4) {
        iterator_flags(registers, value, other, width, true);
    }

    void invoke(std::uint32_t pc, std::uint32_t target) {
        call(memory, abi, observer, services, pc, target);
        recheck(pc + 5u);
    }

    static std::uint32_t signed_word(std::uint32_t value) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }

    template<bool Fields>
    std::uint32_t field(FieldCounts *counts, std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        if constexpr (Fields) {
            // Resolve again for each operand. A previous MOVSD can replace
            // an input, switch backing or install an observer.
            if (!observer) {
                if (const auto *page = memory.direct_page(address, width)) {
                    at(pc);
                    std::uint32_t value{};
                    std::memcpy(&value, page->bytes + (address & 4095u), width);
                    if (counts) ++counts->reads;
                    return value;
                }
            }
            if (counts) ++counts->fallback_reads;
        }
        return load(pc, address, width);
    }

    bool copy_scratch() {
        using Provider = native_frame_marker::Provider;
        const auto *provider = Provider::current;
        if (!provider || !provider->location_copy || !cursor || observer || (abi.eflags & 1024u)) return false;
        const auto *owner = Provider::world_frame(memory, abi, services, observer, cursor->position);
        const auto &gp = abi.gp;
        return owner && provider == Provider::current &&
            provider->location_copy(*owner, {gp[4], gp[6], gp[7]});
    }

    template<bool Fields = false>
    void copy_words(std::uint32_t transfer, std::uint32_t successor, FieldCounts *counts = nullptr) {
        auto &gp = abi.gp;
        gp[1] = 13;
        if constexpr (Fields) {
            if (copy_scratch()) {
                gp[6] += 52;
                gp[7] += 52;
                gp[1] = 0;
                if (counts) {
                    counts->reads += 13;
                    ++counts->copies;
                    counts->stores += 13;
                }
                recheck(successor);
                return;
            }
        }
        do {
            // Each original MOVSD reads before writing. Its cursor advances
            // only on success, even when operands or the saved stack alias.
            const auto word = field<Fields>(counts, transfer, gp[6]);
            put(transfer, gp[7], word);
            const auto step = (abi.eflags & 1024u) ? std::uint32_t(-4) : 4u;
            gp[6] += step;
            gp[7] += step;
            --gp[1];
            recheck(gp[1] ? transfer : successor);
        } while (gp[1]);
    }

    void close(std::uint32_t edi, std::uint32_t esi, std::uint32_t ret, unsigned arguments) {
        if (transferred_stack &&
            native_frame_effect_transfer::enter(memory, abi, observer, services, ret, transferred_stack)) return;
        abi.gp[7] = restore(edi);
        recheck(esi);
        abi.gp[6] = restore(esi);
        recheck(ret);
        restore(ret);
        abi.gp[4] += arguments;
    }

    bool copy_player_matrix() {
        auto &gp = abi.gp;
        logic((gp[0] >> 8u) & 255u, 1);
        if (!(abi.eflags & 128u))
            return false;
        gp[1] = load(0x17dd60u, gp[6] + 0x58u);
        recheck(0x17dd63u);
        compare(gp[1], none);
        if (zero())
            return false;
        gp[0] &= 0x7fffu;
        logic(gp[0]);
        save(0x17dd6du, gp[7]);
        recheck(0x17dd6eu);
        save(0x17dd6eu, gp[0]);
        recheck(0x17dd6fu);
        gp[0] = load(0x17dd6fu, gp[6] + 0x48u);
        recheck(0x17dd72u);
        save(0x17dd72u, gp[0]);
        recheck(0x17dd73u);
        invoke(0x17dd73u, 0x1693abu);
        close(0x17dd78u, 0x17dd79u, 0x17dd7au, 0);
        return true;
    }

    template<bool Fields>
    void copy_object_matrix(FieldCounts *counts) {
        auto &gp = abi.gp;
        gp[0] = field<Fields>(counts, 0x17dd87u, gp[6] + 0x48u);
        recheck(0x17dd8au);
        gp[0] &= 65535u;
        logic(gp[0]);
        gp[1] = gp[0] * 3u;
        gp[0] = field<Fields>(counts, 0x17dd92u, 0x4ecbd0u);
        recheck(0x17dd97u);
        gp[0] = field<Fields>(counts, 0x17dd97u, gp[0] + 0x44u);
        recheck(0x17dd9au);
        gp[1] = field<Fields>(counts, 0x17dd9au, gp[0] + gp[1] * 4u + 8u);
        recheck(0x17dd9eu);
        gp[0] = signed_word(field<Fields>(counts, 0x17dd9eu, gp[1] + 0x116u, 2));
        recheck(0x17dda5u);
        gp[6] = signed_word(gp[2]) * 52u;
        gp[0] = iterator_flags(registers, gp[0], gp[1], 4, false);
        gp[6] = iterator_flags(registers, gp[6], gp[0], 4, false);
        copy_words<Fields>(0x17ddb4u, 0x17ddb6u, counts);
        close(0x17ddb6u, 0x17ddb7u, 0x17ddb8u, 0);
    }

    bool select_player_location() {
        auto &gp = abi.gp;
        if (zero())
            return false;
        compare(gp[6], 65535u, 2);
        if (zero())
            return false;
        logic(gp[6] & 0x8000u);
        if (zero())
            return false;
        gp[0] = load(0x17dddau, gp[2] + 0x58u);
        recheck(0x17ddddu);
        compare(gp[0], none);
        return !zero();
    }

public:
    Frame(Memory &memory, Abi &abi, const Observer &observer, const Services &services)
        : memory(memory), abi(abi), observer(observer), services(services),
          cursor(services.instruction ? &services.instruction_cursor : nullptr) {}

    void direct(std::uint32_t caller_stack) {
        // Only the immutable World cursor identifies a caller. It is an
        // output (and may be uninitialized) in all other service tables.
        transferred_stack = caller_stack;
        const auto caller = caller_stack ? 0x17de06u :
            cursor && services.immutable_instruction_cursor.identifies(services) ? *cursor->position : 0u;
        auto &gp = abi.gp;
        compare(gp[0], 65535u, 2);
        if (!caller_stack) {
            save(0x17dd54u, gp[6]);
            recheck(0x17dd55u);
        }
        save(0x17dd55u, gp[7]);
        recheck(0x17dd56u);
        gp[7] = gp[1];
        gp[6] = gp[2];
        if (zero()) {
            gp[2] = none;
            logic(gp[2]);
        } else {
            if (copy_player_matrix())
                return;
            gp[0] &= 0x7fffu;
            logic(gp[0]);
            gp[2] = gp[0];
        }
        if (caller == 0x17de06u) {
            auto *counts = field_counts();
            if (counts) ++counts->calls;
            if (cursor && !observer && !reference_fields() && std::endian::native == std::endian::little) {
                if (counts) ++counts->accepted;
                return copy_object_matrix<true>(counts);
            }
        }
        copy_object_matrix<false>(nullptr);
    }

    void selected() {
        auto &gp = abi.gp;
        logic(gp[0] & 255u, 1);
        save(0x17ddc2u, gp[6]);
        recheck(0x17ddc3u);
        gp[6] = load(0x17ddc3u, gp[4] + 8u);
        recheck(0x17ddc7u);
        save(0x17ddc7u, gp[7]);
        recheck(0x17ddc8u);
        gp[7] = gp[1];
        if (select_player_location()) {
            gp[1] = gp[6] & 0x7fffu;
            logic(gp[1]);
            using namespace native_frame_weapon;
            if (request(Segment::location,memory,abi,observer,services) == Next::declined) {
                save(0x17ddeau, gp[1]);
                recheck(0x17ddebu);
                gp[1] = load(0x17ddebu, gp[2] + 0x48u);
                recheck(0x17ddeeu);
                save(0x17ddeeu, gp[1]);
                recheck(0x17ddefu);
                invoke(0x17ddefu, 0x169376u);
            }
            gp[6] = gp[0];
            copy_words(0x17ddfbu, 0x17ddfdu);
            close(0x17ddfdu, 0x17ddfeu, 0x17ddffu, 4);
        } else {
            gp[1] = gp[7];
            gp[0] = gp[6];
            const auto top = gp[4];
            if (native_frame_effect_transfer::enter(memory, abi, observer, services, 0x17de06u)) {
                copy_effect_location(memory, abi, observer, services, top);
                recheck(0x17de0bu);
            } else {
                invoke(0x17de06u, 0x17dd50u);
            }
            close(0x17de0bu, 0x17de0cu, 0x17de0du, 4);
        }
    }
};

} // namespace effect_location_matrix
