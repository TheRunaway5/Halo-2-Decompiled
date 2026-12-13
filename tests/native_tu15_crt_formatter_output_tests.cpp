#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_crt_bounded_formatter.hpp"
#include "physics/runtime/native_tu15_crt_bounded_utf16.hpp"
#include "physics/runtime/native_tu15_crt_formatter_flush.hpp"
#include "physics/runtime/native_tu15_crt_formatter_output.hpp"
#include "physics/runtime/native_tu15_crt_missing_float.hpp"
#include "physics/runtime/native_crt_utf16_find.hpp"
#include "physics/runtime/native_tu15_crt_utf16_length.hpp"
#if defined(HALO2_TEST_CRT_PARSER_EMISSION)
#include "halo2/detail/native_process_startup.hpp"
#include "physics/runtime/native_tu15_crt_character_conversion.hpp"
#include "physics/runtime/native_tu15_crt_exit.hpp"
#include "physics/runtime/native_tu15_crt_parser_emission.hpp"
#endif
#if defined(HALO2_TEST_CRT_PARSER_FRAME)
#include "physics/runtime/native_tu15_crt_parser_frame.hpp"
#endif
#if defined(HALO2_TEST_CRT_PARSER_GRAMMAR)
#include "physics/runtime/native_tu15_crt_parser_grammar.hpp"
#endif
#if defined(HALO2_TEST_CRT_PARSER_COUNT)
#include "physics/runtime/native_tu15_crt_parser_count.hpp"
#endif
#if defined(HALO2_TEST_CRT_PARSER_INTEGER)
#include "physics/runtime/native_tu15_crt_divide.hpp"
#include "physics/runtime/native_tu15_crt_parser_integer.hpp"
#endif
#if defined(HALO2_TEST_CRT_PARSER_FLOAT) || defined(HALO2_TEST_CRT_PARSER_BOUND_FLOAT)
#include "halo2/source_crt_float_tu15.hpp"
#include "halo2/detail/native_crt_allocation.hpp"
#include "halo2/detail/native_crt_memmove.hpp"
#include "halo2/detail/native_tu15_heap_growth.hpp"
#include "halo2/detail/native_world_heap_allocation.hpp"
#include "physics/runtime/native_tu15_crt_parser_float.hpp"
#endif
#if defined(HALO2_TEST_CRT_PARSER_TEXT_FINALIZE)
#include "physics/runtime/native_tu15_crt_parser_text_finalize.hpp"
#endif
#if defined(HALO2_TEST_CRT_PARSER_RADIX)
#include "physics/runtime/native_tu15_crt_parser_radix.hpp"
#endif
#if defined(HALO2_TEST_CRT_PARSER_CONVERSION)
#include "physics/runtime/native_tu15_crt_character_conversion.hpp"
#include "physics/runtime/native_tu15_crt_parser_conversion.hpp"
#include "physics/runtime/native_tu15_crt_thread.hpp"
#endif

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#if defined(HALO2_TEST_CRT_BOUNDED_WIDE_FORMATTER)
#include "physics/runtime/native_crt_single_byte_widen.hpp"
#include "physics/runtime/native_tu15_crt_bounded_wide_formatter.hpp"
#include "physics/runtime/native_tu15_crt_character_conversion.hpp"
#include "physics/runtime/native_tu15_crt_divide.hpp"
#include "physics/runtime/native_tu15_crt_put_wide_character.hpp"
#include "physics/runtime/native_tu15_crt_thread.hpp"
#endif

#if defined(HALO2_TEST_CRT_PARSER_BOUND_OWNER) || defined(HALO2_TEST_CRT_PARSER_PUBLIC_PROVIDER)
#include "crt_parser_bound_owner.inc"
#endif

#if defined(HALO2_TEST_BOUNDED_UTF16_PUBLIC_PROVIDER) || defined(HALO2_TEST_UTF16_FIND_PUBLIC_PROVIDER)
namespace halo2 {
using namespace physics_world_runtime_detail;
void source_run_network_session_startup_tu15(SourcePhysicsContactMemory&, std::uint32_t,
    SourcePhysicsWorldRuntimeAbi&, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices&, const SourcePhysicsContactRecordObserver&);
void source_run_map_world_support_tu15(SourcePhysicsContactMemory&, std::uint32_t,
    SourcePhysicsWorldRuntimeAbi&, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices&, const SourcePhysicsContactRecordObserver&);
void source_run_combat_action_tu15(SourcePhysicsContactMemory&, std::uint32_t,
    SourcePhysicsWorldRuntimeAbi&, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices&, const SourcePhysicsContactRecordObserver&);
void run_utf16_mappack_public_fixture(SourcePhysicsContactMemory&, std::uint32_t,
    SourcePhysicsWorldRuntimeAbi&, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices&, const SourcePhysicsContactRecordObserver&);
}
#endif

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
#if defined(HALO2_TEST_CRT_PARSER_FLOAT) || defined(HALO2_TEST_CRT_PARSER_BOUND_FLOAT)
#include "crt_parser_float_heap.inc"
#endif

std::vector<std::byte> decode(const std::string& text) {
    std::vector<std::byte> result;
    for (std::size_t i = 0; i < text.size(); i += 2)
        result.push_back(std::byte(std::stoul(text.substr(i, 2), nullptr, 16)));
    return result;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    for (auto byte : bytes) {
        const auto value = std::to_integer<unsigned>(byte);
        result += digits[value >> 4];
        result += digits[value & 15u];
    }
    return result;
}

// The existing production flush owner is extracted into owned scratch for
// this test. Its file writes and allocations are outside these fixtures.
void unexpected_flush_child(WorldState&) {
    throw std::runtime_error("Fixture reached a flush dependency");
}
#if !defined(HALO2_TEST_NATIVE_FORMATTER_FLUSH)
constexpr auto run_332274 = unexpected_flush_child;
constexpr auto run_3305e4 = unexpected_flush_child;
constexpr auto run_330ac1 = unexpected_flush_child;
constexpr auto run_331900 = unexpected_flush_child;
#include "original_formatter_flush.inc"
#endif
#if defined(HALO2_TEST_BOUNDED_FORMATTER)
constexpr auto run_3305b9 = unexpected_flush_child;
constexpr auto run_3322a0 = unexpected_flush_child;
constexpr auto run_32ed91 = unexpected_flush_child;
void unexpected_parser_dispatch(WorldState&, std::uint32_t, std::uint32_t, bool) {
    throw std::runtime_error("Bounded fixture reached an unexpected parser service");
}
#include "original_formatter_parser.inc"
#endif
#if defined(HALO2_TEST_CRT_BOUNDED_WIDE_FORMATTER)
template<SourcePhysicsContactImage Image>
void flush_wide_fixture(WorldState& child) {
    using namespace native_tu15_crt_stdio;
    flush_character<false, Image>(child, descriptor_device_flag<false, Image, WorldState>,
                                  unexpected_flush_child, unexpected_flush_child, unexpected_flush_child);
}
#include "original_wide_formatter_children.inc"
#endif

struct Interrupted {};
struct AccessFault {
    std::uint32_t address;
    unsigned width;
    bool write;
};

struct FixtureMemory : frame_misc_harness::Memory {
    std::uint32_t fault_address{};
    unsigned fault_width{};
    bool write_fault{};

    void read(std::uint32_t at, std::span<std::byte> out) const override {
        if (fault_width && at <= fault_address && fault_address - at < out.size()) {
            // The observed-store helper first fetches the preimage. A
            // declared write fault belongs to that original store even
            // when its preimage lies beyond the last mapped byte.
            throw AccessFault{fault_address, static_cast<unsigned>(out.size()), write_fault};
        }
        Memory::read(at, out);
    }
    void write(std::uint32_t at, std::span<const std::byte> in) override {
        if (write_fault && fault_width && at <= fault_address && fault_address - at < in.size())
            throw AccessFault{fault_address, static_cast<unsigned>(in.size()), true};
        Memory::write(at, in);
    }
};

template<bool Literal, SourcePhysicsContactImage Image>
Json run(const Json& row) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_tu15_crt_stdio;
    constexpr auto pc = Address::crt;
    FixtureMemory memory;
    for (const auto& bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<std::uint32_t>();
        for (const auto byte : decode(bank.at("hex")))
            memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    const auto& initial = row.at("entry_abi");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{
        initial.at("x87_control_word").get<std::uint16_t>(), initial.at("mxcsr").get<std::uint32_t>()};
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = initial.at("x87_values").size();
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane]);
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < abi.xmm.size(); ++lane) {
        auto bytes = decode(initial.at("xmm")[lane]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[lane].data(), bytes.data(), bytes.size());
    }

    constexpr auto return_address = 0x63000000u;
    const auto stop = row.at("exit_entry").get<std::uint32_t>();
    Json instructions = Json::array(), writes = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    WorldState* live_state = nullptr;
    const auto mutation = row.value("mutation", Json{});
    const auto fault = row.value("fault", Json{});
    if (!fault.is_null()) {
        memory.fault_address = fault.at("address");
        memory.fault_width = fault.at("width");
        memory.write_fault = fault.at("write");
    }
    const auto stop_after_repeats = row.value("before_repeat", 0u);
    unsigned repeats = 0, mutation_hits = 0;
    services.instruction = [&](std::uint32_t site) {
        if (site == stop && fault.is_null() && repeats++ == stop_after_repeats) throw Interrupted{};
        instructions.push_back(site);
        if (!mutation.is_null() && site == mutation.at("site") &&
            mutation_hits++ == mutation.value("skip", 0u)) {
            for (const auto& replacement : mutation.at("gp"))
                live_state->gp[replacement.at(0).get<unsigned>()] = replacement.at(1).get<std::uint32_t>();
            for (const auto& cell : mutation.value("words", Json::array()))
                memory.put(cell.at(0).get<std::uint32_t>(), cell.at(1).get<std::uint32_t>(), 4);
            if (mutation.contains("direction"))
                live_state->other_flags = (live_state->other_flags & ~0x400u) | mutation.at("direction").get<unsigned>();
#if defined(HALO2_TEST_CRT_PARSER_INTEGER)
            if (mutation.contains("carry")) live_state->flags.cf = mutation.at("carry").get<bool>();
#endif
        }
    };
#if defined(HALO2_TEST_CRT_PARSER_FLOAT) || defined(HALO2_TEST_CRT_PARSER_BOUND_FLOAT)
    services.required_owner = [&](SourcePhysicsContactMemory& memory, const SourcePhysicsContactRuntimeCall& call,
                                  SourcePhysicsContactRuntimeAbi& child, const SourcePhysicsContactRecordObserver& stores) {
        using FloatAddress = native_crt_image::Addresses<Image>;
        if (call.target == FloatAddress::crt(0x32cf16u)) {
            WorldState state{memory,stores,services,Image};
            state.load(child);
            try {
                allocate_test_heap<Image>(state);
            } catch (...) {
                child=state.save();
                throw;
            }
            child=state.save();
            return;
        }
        if (call.target == stop) throw Interrupted{};
        if constexpr (Image == SourcePhysicsContactImage::TitleUpdate15) {
            if (call.target == 0x32a990u) {
                WorldState state{memory,stores,services,Image};
                state.load(child);
                native_crt_memmove::run(state,{native_crt_memmove::title_update_offset,0u});
                child=state.save();
                return;
            }
            if (source_crt_float_tu15_owns_entry(call.target)) {
                source_run_crt_float_tu15(memory,call.target,child,*child.floating_point,services,stores);
                return;
            }
        }
        throw std::runtime_error("Unexpected registered floating CRT dependency " + std::to_string(call.target));
    };
#endif
    const SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
        writes.push_back({{"instruction", store.instruction}, {"address", store.address},
                          {"before", encode(store.before)}, {"written", encode(store.written)}});
    };
    const physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{memory, observe, services, Image};
    live_state = &state;
    state.load(abi);
    const auto flush = [](WorldState& child) {
#if defined(HALO2_TEST_NATIVE_FORMATTER_FLUSH)
        flush_character<Literal, Image>(child, descriptor_device_flag<Literal, Image, WorldState>,
                                        unexpected_flush_child, unexpected_flush_child, unexpected_flush_child);
#else
        run_original_formatter_flush<Image>(child);
#endif
    };
    const auto emit = [&](WorldState& child) { emit_character<Literal, Image>(child, flush); };
    const auto entry = row.at("entry").get<std::uint32_t>();
    Json fatal_frame;
    Json access_fault;
#if defined(HALO2_TEST_CRT_PARSER_EMISSION)
    Json parser_calls = Json::array();
#endif
    bool interrupted = false;
    try {
#if defined(HALO2_TEST_CRT_BOUNDED_WIDE_FORMATTER)
        if (entry == pc(0x32bff9u)) {
            format_bounded_wide_buffer<Literal, Image>(state, run_wide_fixture_32db25<Image>,
                [](WorldState& child, std::uint32_t) { flush_wide_fixture<Image>(child); });
        } else if (entry == pc(0x32bf34u)) {
            const auto errno_owner = [](WorldState& child) {
                using namespace native_tu15_crt_thread;
                errno_address<Literal, Image>(child, [](WorldState& local) {
                    thread_context<Literal, Image>(local, unexpected_flush_child,
                        thread_token<Literal, Image, WorldState>,
                        [](auto&, auto, auto) { throw std::runtime_error("Unexpected errno dependency"); });
                });
            };
            const auto route = [&](WorldState& child, std::uint32_t target, std::uint32_t) {
                if (target == pc(0x3305b9u)) {
                    native_tu15_crt_character_conversion::to_byte<Literal, Image>(child,
                        [&](WorldState& local, std::uint32_t service, std::uint32_t) {
                            if (service != pc(0x32f1e5u)) throw std::runtime_error("Unexpected conversion dependency");
                            errno_owner(local);
                        });
                } else if (target == pc(0x32f1e5u)) {
                    errno_owner(child);
                } else {
                    wide_fixture_dispatch<Image>(child, target, 0, false);
                }
            };
            put_wide_character<Literal, Image>(state, route, run_wide_fixture_330491<Image>);
        } else
#endif
#if defined(HALO2_TEST_UTF16_FIND_PUBLIC_PROVIDER)
        if (entry == pc(0x1a7c10u) || entry == pc(0x32bdc2u)) {
            try {
                HALO2_TEST_UTF16_FIND_PUBLIC_PROVIDER(memory, entry, abi, *abi.floating_point, services, observe);
            } catch (...) {
                state.load(abi);
                throw;
            }
            state.load(abi);
        } else
#endif
        if (entry == pc(0x32d1cau))
            emit(state);
        else if (entry == pc(0x32d1fdu))
            emit_repeat<Literal, Image>(state, emit);
        else if (entry == pc(0x32d221u))
            emit_span<Literal, Image>(state, emit);
#if defined(HALO2_TEST_CRT_PARSER_BOUND_OWNER)
        else if (entry == 0x32d258u) {
            if constexpr (Literal) bound_parser_prepared::run_32d258(state);
            else bound_parser_raw::run_32d258(state);
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_PUBLIC_PROVIDER)
        else if (entry == 0x32d258u || entry == 0x32ba80u) {
            const auto provider = Literal ? bound_parser_prepared::source_run_physics_live_support_tu15
                                          : bound_parser_raw::source_run_physics_live_support_tu15;
            try {
                provider(memory, entry, abi, *abi.floating_point, services, observe);
            } catch (...) {
                state.load(abi);
                throw;
            }
            state.load(abi);
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_FRAME)
        else if (entry == pc(0x32d258u) || entry == pc(0x32d9aau)) {
            const auto next = decode_parser_state<Literal, Image>(state, entry);
            if (next) {
                if (*next != stop) throw std::runtime_error("Wrong format state destination");
                throw Interrupted{};
            }
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_GRAMMAR)
        else if (row.value("parser_grammar", false)) {
            const auto next = apply_parser_grammar<Literal, Image>(state, entry, emit);
            if (next != stop) throw std::runtime_error("Wrong native CRT grammar continuation");
            throw Interrupted{};
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_COUNT)
        else if (entry == pc(0x32d7a6u)) {
            if (write_parser_count<Literal, Image>(state) != stop)
                throw std::runtime_error("Wrong native CRT count continuation");
            throw Interrupted{};
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_INTEGER)
        else if (row.value("parser_integer", false)) {
            const auto next = stage_parser_integer<Literal, Image>(state, entry,
                native_tu15_crt_integer::divide_unsigned_64<Literal, Image, WorldState>);
            if (next != stop) throw std::runtime_error("Wrong native CRT integer continuation");
            throw Interrupted{};
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_FLOAT)
        else if (row.value("parser_float", false)) {
            const auto route = [&](WorldState& child, std::uint32_t target, std::uint32_t call) {
                if (target == stop) throw Interrupted{};
                if (target == pc(0x32cf16u)) {
                    allocate_test_heap<Image>(child);
                    return;
                }
                child.required(call,target,false);
            };
            const auto next = stage_parser_float<Literal, Image>(state, entry, route);
            if (next != stop) throw std::runtime_error("Wrong native CRT float continuation");
            throw Interrupted{};
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_TEXT_FINALIZE)
        else if (row.value("parser_text_finalize", false)) {
            if (finalize_parser_text<Literal, Image>(state, entry) != stop)
                throw std::runtime_error("Wrong native CRT text continuation");
            throw Interrupted{};
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_RADIX)
        else if (row.value("parser_radix", false)) {
            if (collect_parser_integer<Literal, Image>(state, entry) != stop)
                throw std::runtime_error("Wrong native CRT radix continuation");
            throw Interrupted{};
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_CONVERSION)
        else if (entry == pc(0x32d483u)) {
            const auto convert = [](WorldState& child) {
                native_tu15_crt_character_conversion::to_byte<Literal, Image>(child,
                    [](WorldState& owner, std::uint32_t target, std::uint32_t call) {
                        using namespace native_tu15_crt_thread;
                        if (target != pc(0x32f1e5u) || call != pc(0x3305cfu))
                            throw std::runtime_error("Unexpected character conversion child");
                        errno_address<Literal, Image>(owner, [](WorldState& local) {
                            thread_context<Literal, Image>(local,
                                [](auto&) { throw std::runtime_error("Fixture context must be initialized"); },
                                thread_token<Literal, Image, WorldState>,
                                [](auto&, auto, auto) { throw std::runtime_error("Unexpected context service"); });
                        });
                    });
            };
            if (collect_parser_conversion<Literal, Image>(state, convert) != stop)
                throw std::runtime_error("Wrong native CRT conversion continuation");
            throw Interrupted{};
        }
#endif
#if defined(HALO2_TEST_CRT_PARSER_EMISSION)
        else if (entry == pc(0x32d8a8u) || entry == pc(0x32d997u) || row.value("invalid_parser_entry", false)) {
            constexpr auto xapi = Address::xapi;
            constexpr auto frame_offset = Image == SourcePhysicsContactImage::MapPack11 ? 0u : 0x3b70u;
            const auto r = [&](std::uint32_t address) { return physics_step_detail::r(memory, address); };
            const auto repeat = [&](WorldState& child) {
                parser_calls.push_back({r(child.gp[4]), pc(0x32d1fdu)});
                emit_repeat<Literal, Image>(child, emit);
            };
            const auto span = [&](WorldState& child) {
                parser_calls.push_back({r(child.gp[4]), pc(0x32d221u)});
                emit_span<Literal, Image>(child, emit);
            };
            const auto convert = [&](WorldState& child) {
                parser_calls.push_back({r(child.gp[4]), pc(0x3305b9u)});
                native_tu15_crt_character_conversion::to_byte<Literal, Image>(child,
                    [&](WorldState&, auto target, auto) {
                        if (target != pc(0x32f1e5u) || target != stop)
                            throw std::runtime_error("Unexpected parser errno boundary");
                        throw Interrupted{};
                    });
            };
            const auto release = [&](WorldState& child) {
                parser_calls.push_back({r(child.gp[4]), pc(0x32ed91u)});
                if (stop == pc(0x32ed91u)) throw Interrupted{};
                native_tu15_crt_exit::free_crt_block<Literal, Image>(child,
                    [&](WorldState& frame, auto target, auto) {
                        if (target == pc(0x32a6e4u))
                            native_process_startup::enter_exception_frame<frame_offset>(frame, [](auto v){ return v+frame_offset; });
                        else if (target == pc(0x32a71fu))
                            native_process_startup::leave_exception_frame<frame_offset>(frame);
                        else if (target == xapi(0x2db419u) && target == stop)
                            throw Interrupted{};
                        else
                            throw std::runtime_error("Unexpected parser free boundary");
                    });
            };
            try {
                const auto resume = emit_parsed_conversion<Literal, Image>(state, entry, repeat, span, convert, release);
                if (resume != pc(0x32d9aau) || resume != stop)
                    throw std::runtime_error("Wrong CRT parser continuation");
            } catch (const std::runtime_error& e) {
                if (!row.value("invalid_parser_entry", false) ||
                    std::string_view(e.what()) != "Unverified CRT formatting emission entry") throw;
                throw Interrupted{};
            }
            throw Interrupted{};
        }
#endif
        else if (entry == pc(0x32a970u))
            native_tu15_crt_string::length_utf16<Literal, Image>(state);
        else if (entry == pc(0x32bdc2u))
            native_crt_utf16_find::run<Literal, Image>(state);
        else if (entry == pc(0x32a8edu))
#if defined(HALO2_TEST_BOUNDED_UTF16_PUBLIC_PROVIDER)
        {
            try {
                HALO2_TEST_BOUNDED_UTF16_PUBLIC_PROVIDER(memory, entry, abi, *abi.floating_point, services, observe);
            } catch (...) {
                state.load(abi);
                throw;
            }
            state.load(abi);
        }
#else
            copy_bounded_utf16<Literal, Image>(state);
#endif
        else if (entry == pc(0x3334e7u))
            native_tu15_crt_exit::missing_float_support<Literal, Image>(state, [&](WorldState& child) {
                constexpr auto target = pc(0x32ed75u);
                const auto sp = child.gp[4];
                const auto resume = physics_step_detail::r(memory, sp);
                const auto reason = physics_step_detail::r(memory, sp + 4u);
                fatal_frame = {{"target", target}, {"resume", resume}, {"reason", reason}, {"stack_pointer", sp}};
                if (reason != 2 || resume != pc(0x3334eeu) || stop != target)
                    throw std::runtime_error("Cold formatter entered the wrong fatal frame");
                throw Interrupted{};
            });
#if defined(HALO2_TEST_BOUNDED_FORMATTER)
        else if (entry == pc(0x32ba80u)) {
            const auto repeat = [&](WorldState& child) { emit_repeat<Literal, Image>(child, emit); };
            const auto span = [&](WorldState& child) { emit_span<Literal, Image>(child, emit); };
            const auto parse = [&](WorldState& child) {
                run_original_formatter_parser<Image>(child, emit, repeat, span);
            };
            format_bounded_buffer<Literal, Image>(state, parse, flush);
        }
#endif
        else
            throw std::runtime_error("Unexpected formatter entry");
    } catch (const Interrupted&) { interrupted = true; }
    catch (const AccessFault& error) {
        if (instructions.empty() || instructions.back() != stop || error.width != memory.fault_width)
            throw std::runtime_error("Wrong UTF-16 access fault");
        access_fault = {{"instruction", stop}, {"address", error.address}, {"width", error.width},
                        {"write", error.write}, {"instruction_retired", false}};
        interrupted = true;
        memory.fault_width = 0;
    }
    if (interrupted == (stop == return_address))
        throw std::runtime_error("Wrong formatter observation boundary");

    const auto exit = state.save();
    Json live = Json::array(), xmm = Json::array(), banks = Json::array();
    for (unsigned lane = 0; lane < exit.x87_depth; ++lane) {
        const auto* data = reinterpret_cast<const std::byte*>(&exit.x87[lane]);
        live.push_back(encode(std::span(data, 10)));
    }
    for (const auto& lane : exit.xmm) {
        std::array<std::byte, 16> bytes{};
        std::memcpy(bytes.data(), lane.data(), bytes.size());
        std::reverse(bytes.begin(), bytes.end());
        xmm.push_back(encode(bytes));
    }
    for (const auto& bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<std::uint32_t>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string&>().size() / 2);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    return {{"gp", exit.gp}, {"eflags", exit.eflags}, {"mxcsr", exit.floating_point->mxcsr},
            {"x87_control_word", exit.floating_point->x87_control_word},
            {"x87_status", exit.x87_status}, {"x87_values", live}, {"xmm", xmm},
            {"instructions", instructions}, {"writes", writes}, {"final_banks", banks},
#if defined(HALO2_TEST_CRT_PARSER_EMISSION)
            {"parser_calls", parser_calls},
#endif
#if defined(HALO2_TEST_CRT_PARSER_EMISSION) || defined(HALO2_TEST_CRT_PARSER_FRAME) || \
    defined(HALO2_TEST_CRT_PARSER_GRAMMAR) || defined(HALO2_TEST_CRT_PARSER_COUNT) || \
    defined(HALO2_TEST_CRT_PARSER_INTEGER) || defined(HALO2_TEST_CRT_PARSER_FLOAT) || \
    defined(HALO2_TEST_CRT_PARSER_TEXT_FINALIZE) || defined(HALO2_TEST_CRT_PARSER_RADIX) || \
    defined(HALO2_TEST_CRT_PARSER_CONVERSION)
            {"x87_tag", (1u << (2u * (8u - exit.x87_depth))) - 1u},
#endif
            {"fatal_frame", fatal_frame}, {"access_fault", access_fault}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) throw std::runtime_error("Supply an image and request path");
    const std::string_view image(argv[1]);
    if (image != "tu15" && image != "mappack11") throw std::runtime_error("Unknown CRT image");
    std::ifstream stream(argv[2]);
    const auto requests = Json::parse(stream);
    Json results = Json::array();
    for (const auto& row : requests) {
        if (image == "tu15")
            results.push_back({run<false, SourcePhysicsContactImage::TitleUpdate15>(row),
                               run<true, SourcePhysicsContactImage::TitleUpdate15>(row)});
        else
            results.push_back({run<false, SourcePhysicsContactImage::MapPack11>(row),
                               run<true, SourcePhysicsContactImage::MapPack11>(row)});
    }
    std::cout << results.dump() << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
