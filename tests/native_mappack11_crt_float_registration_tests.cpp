#include "native_tu15_frame_misc_harness.hpp"
#include "halo2/detail/native_crt_memmove.hpp"
#include "physics/runtime/native_tu15_crt_character_conversion.hpp"
#include "physics/runtime/native_tu15_crt_divide.hpp"
#include "physics/runtime/native_tu15_crt_formatter_output.hpp"
#include "physics/runtime/native_tu15_crt_formatter_parser.hpp"
#include "physics/runtime/native_tu15_crt_bounded_formatter.hpp"
#include "physics/runtime/native_tu15_crt_formatter_flush.hpp"
#include "physics/runtime/native_tu15_crt_exit.hpp"
#include "platform/native_mappack11_crt_float_format.hpp"
#include "platform/native_mappack11_crt_float_initialize.hpp"
#include "platform/native_mappack11_crt_narrow.hpp"
#include "platform/native_mappack11_crt_startup_format.hpp"
#if defined(HALO2_TEST_LEGACY_LINKED_STARTUP)
#include "halo2/death_startup_native.hpp"
#endif
#include "platform/native_mappack11_crt_float_parse.hpp"
#include "platform/native_mappack11_crt_float_registration.hpp"
#include "platform/native_tu15_crt_character.hpp"
#if defined(HALO2_TEST_LEGACY_NARROW_HEAP)
#include "halo2/detail/native_crt_allocation.hpp"
#include "halo2/detail/native_tu15_heap_growth.hpp"
#include "halo2/detail/native_tu15_heap_free.hpp"
#include "halo2/detail/native_world_heap_allocation.hpp"
#endif

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
using Json = nlohmann::json;
namespace registration = native_mappack11_crt_float;

std::vector<std::byte> decode(const std::string& text) {
    std::vector<std::byte> result;
    for (std::size_t index = 0; index < text.size(); index += 2)
        result.push_back(std::byte(std::stoul(text.substr(index, 2), nullptr, 16)));
    return result;
}

std::string encode(std::span<const std::byte> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string result;
    for (const auto raw : bytes) {
        const auto value = std::to_integer<unsigned>(raw);
        result.push_back(digits[value >> 4u]);
        result.push_back(digits[value & 15u]);
    }
    return result;
}

struct Stopped {};

#if defined(HALO2_TEST_LEGACY_NARROW_CALLERS)
using State = WorldState;
void dispatch(State& state, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x327f10u || tail || (site != 0x11e0ffu && site != 0x1c7eadu) ||
        physics_step_detail::r(state.memory,state.gp[4]) != site+5u)
        throw std::runtime_error("Unexpected retained legacy formatter caller");
    SourceUnitAnimationRuntimeAbi abi{};
    static_cast<SourcePhysicsContactRuntimeAbi&>(abi) = state.save();
    SourceUnitAnimationRuntimeServices startup;
    startup.instruction = state.services.instruction;
    native_mappack11_crt_float::format_startup_buffer(state.memory,{site,target,tail},abi,*abi.floating_point,
        startup,state.observe,[&](auto& bank, const auto& call, auto& incoming, const auto& observe) {
            if (call.target != 0x326e20u)
                throw std::runtime_error("Unexpected selected legacy formatter child " + std::to_string(call.target));
            // The registered test case supplies the real selected Process copy
            // owner. The guarded production compatibility formats need no child.
            State child{bank,observe,state.services,SourcePhysicsContactImage::MapPack11};
            child.load(incoming);
            native_crt_memmove::run(child,{0u,0u});
            static_cast<SourcePhysicsContactRuntimeAbi&>(incoming) = child.save();
        });
    state.load(abi);
}
#include "legacy_narrow_callers.inc"
#endif

#if defined(HALO2_TEST_LEGACY_NARROW_HEAP)
#include "crt_parser_float_heap.inc"

template<SourcePhysicsContactImage Image>
void release_test_heap(WorldState& state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto xapi = Address::xapi;
    constexpr auto frame_offset = Image == SourcePhysicsContactImage::MapPack11 ? 0u : 0x3b70u;
    const auto enter = [](auto& owner) {
        native_process_startup::enter_exception_frame<frame_offset>(owner,[](auto address) { return address+frame_offset; });
    };
    const auto leave = [](auto& owner) { native_process_startup::leave_exception_frame<frame_offset>(owner); };
    const auto heap_route = [&](auto& owner, auto target, auto) {
        using namespace native_tu15_heap_growth;
        const auto unsupported = [](auto&, auto target, auto site) {
            throw std::runtime_error("Unexpected heap release child " + std::to_string(target) + " at " + std::to_string(site));
        };
        if (target == pc(0x32a6e4u)) enter(owner);
        else if (target == pc(0x32a71fu)) leave(owner);
        else if (target == xapi(0x2dd524u)) coalesce_free_blocks<Image>(owner,unsupported);
        else if (target == xapi(0x2df06au)) leave_free_heap_lock<Image>(owner,unsupported);
        else throw std::runtime_error("Unexpected standalone heap release dependency " + std::to_string(target));
    };
    const auto route = [&](auto& owner, auto target, auto) {
        using namespace native_tu15_crt_exit;
        if (target == pc(0x32a6e4u)) enter(owner);
        else if (target == pc(0x32a71fu)) leave(owner);
        else if (target == xapi(0x2db419u)) native_crt_allocation::process_heap<
            Image == SourcePhysicsContactImage::MapPack11 ? 0u : 0x3ab0u>(owner, [](auto addr) {
            return Address::data(0x56ee28u,addr);
        });
        else if (target == xapi(0x2db402u)) free_heap_allocation<false,Image>(owner,[&](auto& inner, auto target, auto) {
            if (target != xapi(0x2dee89u)) throw std::runtime_error("Unexpected native HeapFree target");
            native_tu15_heap_growth::free_heap_block<Image>(inner,heap_route);
        });
        else throw std::runtime_error("Unexpected standalone CRT free service " + std::to_string(target));
    };
    native_tu15_crt_exit::free_crt_block<false,Image>(state,route);
}
#endif

template<SourcePhysicsContactImage Image, bool Literal>
Json run(const Json& row) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
#if defined(HALO2_TEST_LEGACY_LINKED_STARTUP)
    SourceRuntimeMemory memory;
#else
    Memory memory;
#endif
    for (const auto& bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<std::uint32_t>();
#if defined(HALO2_TEST_LEGACY_LINKED_STARTUP)
        memory.mount(address,decode(bank.at("hex")),SourceRuntimeMemory::Access::ReadWrite,"Legacy formatter comparison");
#else
        for (const auto byte : decode(bank.at("hex")))
            memory.put(address++, std::to_integer<unsigned>(byte), 1);
#endif
    }
    const auto& initial = row.at("entry_abi");
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp = initial.at("gp");
    abi.eflags = initial.at("eflags");
    abi.fs_base = initial.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{initial.at("x87_control_word"), initial.at("mxcsr")};
    abi.x87_status = initial.at("x87_status");
    abi.x87_depth = initial.at("x87_values").size();
    for (unsigned lane = 0; lane < abi.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane]);
        std::memcpy(&abi.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned index = 0; index < abi.xmm.size(); ++index) {
        auto bytes = decode(initial.at("xmm")[index]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(abi.xmm[index].data(), bytes.data(), bytes.size());
    }

    const auto stop = row.at("exit_entry").get<std::uint32_t>();
    const auto mutation = row.value("mutation", Json{});
    Json instructions = Json::array(), stores = Json::array(), children = Json::array();
    SourcePhysicsWorldRuntimeServices services;
    const SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
        stores.push_back({{"instruction",store.instruction},{"address",store.address},
                          {"before",encode(store.before)},{"written",encode(store.written)}});
    };
    const physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{memory,observe,services,Image};
    state.load(abi);
    services.instruction = [&](std::uint32_t site) {
        if (site == stop && !row.contains("fault")) throw Stopped{};
        if (!mutation.is_null() && mutation.at("site") == site)
            for (const auto& value : mutation.at("gp"))
                state.gp[value.at(0).get<unsigned>()] = value.at(1);
        instructions.push_back(site);
        if constexpr (Image == SourcePhysicsContactImage::MapPack11) {
            if (row.at("entry") == 0x327f10u &&
                (site == 0x32e2a0u || site == 0x32def5u || site == 0x32df4du)) {
                const auto return_site = physics_step_detail::r(memory,state.gp[4]);
                children.push_back({{"target",site},{"site",return_site-6u},{"return_address",return_site}});
            }
        }
    };

    bool interrupted = false, faulted = false;
    try {
        const auto entry = row.at("entry").get<std::uint32_t>();
        if (entry == pc(0x331a65u)) {
            native_tu15_crt_float::ensure_decimal_point<Image>(state, [&](auto& child, auto target, auto site) {
                children.push_back({{"target",target},{"site",site},
                    {"return_address",physics_step_detail::r(child.memory,child.gp[4])}});
                if (target == pc(0x32b98du)) native_tu15_crt_character::lowercase<Image>(child);
                else if (target == pc(0x32f05cu)) native_tu15_crt_character::classify<Image>(child);
                else throw std::runtime_error("Unexpected numeric formatter character child");
            });
        } else if (entry == pc(0x331abdu)) {
            native_tu15_crt_float::trim_fraction<Image>(state);
        } else if (entry == pc(0x331b08u)) {
            native_tu15_crt_float::nonnegative_float<Image>(state, [](const auto& m, auto address) {
                std::array<std::byte,8> bytes;
                m.read(address,bytes);
                std::uint64_t result = 0;
                for (unsigned n = 0; n < bytes.size(); ++n)
                    result |= std::uint64_t(std::to_integer<unsigned>(bytes[n])) << (8u * n);
                return result;
            });
        } else if (entry == pc(0x331e10u)) {
            const auto move = [&](auto& child, auto target, auto site) {
                if (target != pc(0x32a990u)) throw std::runtime_error("Unexpected default formatter child");
                children.push_back({{"target",target},{"site",site},
                    {"return_address",physics_step_detail::r(child.memory,child.gp[4])}});
                constexpr auto offset = Image == SourcePhysicsContactImage::MapPack11
                    ? 0u : native_crt_memmove::title_update_offset;
                native_crt_memmove::run(child,{offset,0u});
            };
            if constexpr (Image == SourcePhysicsContactImage::MapPack11) {
                native_mappack11_crt_float::format(state,move);
            } else {
                using namespace native_tu15_crt_float;
                format_float(state,
                    [&](auto& child) { print_scientific(child,move); },
                    [&](auto& child) { print_fixed(child,move); },
                    [&](auto& child) { print_general(child,move); });
            }
        } else if (entry == pc(0x331b22u)) {
            const auto classify = [&](auto& child, auto target, auto site) {
                if (target != pc(0x32f05cu)) throw std::runtime_error("Unexpected decimal parsing child");
                children.push_back({{"target",target},{"site",site},
                    {"return_address",physics_step_detail::r(child.memory,child.gp[4])}});
                native_tu15_crt_character::classify<Image>(child);
            };
            if constexpr (Image == SourcePhysicsContactImage::MapPack11) {
                native_mappack11_crt_float::parse_result(state,classify);
            } else {
                using namespace native_tu15_crt_float;
                const auto scan = [&](WorldState& child) {
                    scan_decimal(child,classify,[](const auto&, auto target) { return target; });
                };
                const auto parse = [&]<FloatWidth Width>(WorldState& child) {
                    parse_then_convert<Width>(child,scan,[](WorldState& convert) {
                        convert_float_width<Width>(convert,encode_binary_float<Image, WorldState>);
                    });
                };
                parse_float_result(state,
                    [&](WorldState& child) { parse.template operator()<FloatWidth::binary64>(child); },
                    [&](WorldState& child) { parse.template operator()<FloatWidth::binary32>(child); });
            }
        } else if (entry == pc(0x32d258u) || entry == pc(0x32ba80u)) {
            using namespace native_tu15_crt_stdio;
            const auto unavailable = [](auto&&...) { throw std::runtime_error("Unexpected standalone CRT service"); };
            const auto flush = [&](auto& owner) {
                flush_character<false,Image>(owner,unavailable,unavailable,unavailable,unavailable);
            };
            const auto emit = [&](auto& owner) { emit_character<false,Image>(owner,flush); };
            const auto repeat = [&](auto& owner) { emit_repeat<false,Image>(owner,emit); };
            const auto span = [&](auto& owner) { emit_span<false,Image>(owner,emit); };
            const auto convert = [&](auto& owner) {
                native_tu15_crt_character_conversion::to_byte<false,Image>(owner,unavailable);
            };
            const auto divide = [](auto& owner) { native_tu15_crt_integer::divide_unsigned_64<false,Image>(owner); };
            const auto release = [&](auto& owner) {
                constexpr auto target = pc(0x32ed91u);
                children.push_back({{"target",target},{"site",pc(0x32d9a0u)},
                    {"return_address",physics_step_detail::r(owner.memory,owner.gp[4])}});
                if (target == stop) throw Stopped{};
#if defined(HALO2_TEST_LEGACY_NARROW_HEAP)
                if (row.value("native_release",false)) {
                    release_test_heap<Image>(owner);
                    return;
                }
#endif
                throw std::runtime_error("Unexpected standalone CRT release route");
            };
            const auto format = [&](auto& owner, auto target, auto site) {
                children.push_back({{"target",target},{"site",site},
                    {"return_address",physics_step_detail::r(owner.memory,owner.gp[4])}});
#if defined(HALO2_TEST_LEGACY_NARROW_HEAP)
                if (target == pc(0x32cf16u) && site == pc(0x32d653u)) {
                    allocate_test_heap<Image>(owner);
                    return;
                }
#endif
                const auto move = [](auto& child, auto target, auto) {
                    if (target != pc(0x32a990u)) throw std::runtime_error("Unexpected parser float child");
                    constexpr auto offset = Image == SourcePhysicsContactImage::MapPack11
                        ? 0u : native_crt_memmove::title_update_offset;
                    native_crt_memmove::run(child,{offset,0u});
                };
                if (target == pc(0x331e10u)) {
                    if constexpr (Image == SourcePhysicsContactImage::MapPack11) {
                        native_mappack11_crt_float::format(owner,move);
                    } else {
                        using namespace native_tu15_crt_float;
                        format_float(owner,
                            [&](auto& child) { print_scientific(child,move); },
                            [&](auto& child) { print_fixed(child,move); },
                            [&](auto& child) { print_general(child,move); });
                    }
                } else if (target == pc(0x331a65u)) {
                    native_tu15_crt_float::ensure_decimal_point<Image>(owner, [](auto& child, auto target, auto) {
                        if (target == pc(0x32b98du)) native_tu15_crt_character::lowercase<Image>(child);
                        else if (target == pc(0x32f05cu)) native_tu15_crt_character::classify<Image>(child);
                        else throw std::runtime_error("Unexpected decimal separator child");
                    });
                } else if (target == pc(0x331abdu)) {
                    native_tu15_crt_float::trim_fraction<Image>(owner);
                } else throw std::runtime_error("Unexpected standalone CRT method");
            };
            const auto parse = [&](auto& owner) {
                run_formatter_parser<false,Image>(owner,emit,repeat,span,convert,release,divide,format);
            };
            if constexpr (Image == SourcePhysicsContactImage::MapPack11) {
                if (entry == pc(0x32ba80u)) {
                    native_mappack11_crt_float::format_narrow_buffer<Literal>(state,[&](auto& owner, auto target, auto site) {
                        if (target == 0x326e20u) native_crt_memmove::run(owner,{0u,0u});
                        else if (target == 0x32b221u && site == 0x329e30u) release(owner);
                        else if (target == 0x3293a6u && site == 0x329ae3u) format(owner,target,site);
                        else throw std::runtime_error("Unexpected hosted MapPack11 narrow service");
                    });
                } else parse(state);
            } else if (entry == pc(0x32ba80u)) format_bounded_buffer<false,Image>(state,parse,flush);
            else parse(state);
        } else switch (entry) {
#if defined(HALO2_TEST_LEGACY_LINKED_STARTUP)
        case 0x11e0f0u: case 0x1c7e90u: {
            SourceDeathWorldSchedulerServices linked;
            linked.runtime.instruction = services.instruction;
            const auto test_dir = std::filesystem::path(std::getenv("HALO2_TEST_SCRATCH"));
            SourceDeathStartupNative startup{memory,{test_dir,0x61510000u,*abi.floating_point},linked,observe};
            SourceUnitAnimationRuntimeAbi call{};
            static_cast<SourcePhysicsContactRuntimeAbi&>(call) = state.save();
            if (entry == 0x11e0f0u) startup.run(entry,call);
            else source_run_death_world_scheduler_1_1(startup.memory(),entry,call,*abi.floating_point,
                                                    startup.services(),observe);
            state.load(call);
            break;
        }
#endif
#if defined(HALO2_TEST_LEGACY_NARROW_CALLERS)
        case 0x11e0f0u: run_11e0f0(state); break;
        case 0x1c7e90u: run_1c7e90(state); break;
#endif
        case 0x329050u: registration::register_formatters(state); break;
        case 0x329088u:
            if (row.value("guarded_constructor",false)) {
                native_mappack11_crt_float::construct_cold_narrow_formatters(state);
                break;
            }
            registration::construct_formatters(state, [&](auto& child, auto target, auto site) {
                children.push_back({{"target",target},{"site",site},
                    {"return_address",physics_step_detail::r(child.memory,child.gp[4])}});
                if (target == stop) throw Stopped{};
                if (!row.value("native_initialize", false) || target != 0x32b1f3u || site != 0x329094u)
                    throw std::runtime_error("Unexpected original initializer route");
                registration::initialize_float_control(child);
            });
            break;
        case 0x329099u: registration::finish_constructor(state); break;
        case 0x32b1f3u: registration::initialize_float_control(state); break;
        case 0x327898u: registration::update_precision(state); break;
        case 0x327866u: registration::update_control_word(state); break;
        case 0x3276fcu: registration::decode_control_word(state); break;
        case 0x32778eu: registration::encode_control_word(state); break;
        default: throw std::runtime_error("Unknown MapPack11 CRT registration entry");
        }
    } catch (const Stopped&) {
        interrupted = true;
    } catch (const std::runtime_error& failure) {
        if (!row.contains("fault") || instructions.back() != stop ||
            !std::string_view(failure.what()).starts_with("Access escaped the authored fixture")) throw;
        interrupted = faulted = true;
    }
    if (interrupted == (stop == row.at("return_address")))
        throw std::runtime_error("Unexpected MapPack11 registration exit");

    const auto returned = state.save();
    std::uint16_t physical_status;
    asm volatile("fnstsw %%ax" : "=a"(physical_status) :: "memory");
    if ((physical_status & 0x3fu) != (returned.x87_status & 0x3fu))
        throw std::runtime_error("Native and host x87 exception state disagree");
    Json live = Json::array(), xmm = Json::array(), banks = Json::array();
    for (unsigned lane = 0; lane < returned.x87_depth; ++lane)
        live.push_back(encode(std::span(reinterpret_cast<const std::byte*>(&returned.x87[lane]),10)));
    for (const auto& lane : returned.xmm) {
        std::array<std::byte,16> bytes{};
        std::memcpy(bytes.data(),lane.data(),bytes.size());
        std::reverse(bytes.begin(),bytes.end());
        xmm.push_back(encode(bytes));
    }
    for (const auto& bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<std::uint32_t>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string&>().size() / 2);
        memory.read(address,bytes);
        banks.push_back({{"address",address},{"hex",encode(bytes)}});
    }
    return {{"gp",returned.gp},{"eflags",returned.eflags},{"xmm",xmm},{"x87_values",live},
            {"mxcsr",returned.floating_point->mxcsr},{"x87_status",returned.x87_status},
            {"x87_control_word",returned.floating_point->x87_control_word},{"faulted",faulted},
            {"children",children},{"instructions",instructions},{"writes",stores},{"final_banks",banks}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2 && argc != 3) throw std::runtime_error("Supply the registration fixture");
    std::ifstream input(argv[1]);
    Json result = Json::array();
    for (const auto& row : Json::parse(input)) {
        if (row.value("tu15",false)) result.push_back(run<SourcePhysicsContactImage::TitleUpdate15,false>(row));
        else if (row.value("literal",false)) result.push_back(run<SourcePhysicsContactImage::MapPack11,true>(row));
        else result.push_back(run<SourcePhysicsContactImage::MapPack11,false>(row));
    }
    if (argc == 3) std::ofstream(argv[2]) << result.dump() << '\n';
    else std::cout << result.dump() << '\n';
} catch (const std::exception& failure) {
    std::cerr << failure.what() << '\n';
    return 1;
}
