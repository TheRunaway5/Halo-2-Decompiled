#include "halo2/native_tu15_lens_query_slots.hpp"
#include "halo2/source_lens_retirement_tu15.hpp"
#include <algorithm>
#include <array>
#include <functional>
#include <future>
#include <iostream>
#include <semaphore>
#include <stdexcept>
#include <string_view>
#include <thread>

using namespace halo2;
namespace {
constexpr std::uint32_t base = 0x52dfd8u;
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
class Memory final : public SourcePhysicsContactMemory {
public:
    std::array<std::byte, 0x40c0> bytes{};
    std::optional<std::uint32_t> reject_write;
    std::function<void(std::uint32_t)> after_write;
    void read(std::uint32_t address, std::span<std::byte> output) const override {
        check(address >= base && address - base <= bytes.size() &&
            output.size() <= bytes.size() - (address - base), "Query read escapes its owner");
        std::copy_n(bytes.begin() + (address - base), output.size(), output.begin());
    }
    void write(std::uint32_t address, std::span<const std::byte> input) override {
        check(address >= base && address - base <= bytes.size() &&
            input.size() <= bytes.size() - (address - base), "Query write escapes its owner");
        if (reject_write == address) throw std::runtime_error("Declared rejected query store");
        std::copy(input.begin(), input.end(), bytes.begin() + (address - base));
        if (after_write) after_write(address);
    }
    std::uint32_t word(std::uint32_t address) const {
        std::array<std::byte, 4> value{}; read(address, value);
        std::uint32_t result{};
        for (unsigned i = 0; i < 4; ++i) result |= std::to_integer<unsigned>(value[i]) << (i * 8);
        return result;
    }
    void word(std::uint32_t address, std::uint32_t value) {
        std::array<std::byte, 4> result{};
        for (unsigned i = 0; i < 4; ++i) result[i] = std::byte(value >> (i * 8));
        write(address, result);
    }
};
template<class F> void rejects(F&& action) {
    bool rejected = false;
    try { action(); } catch (const std::exception&) { rejected = true; }
    check(rejected, "Declared invalid query operation was accepted");
}
void functional() {
    for (unsigned fill : {0u, 0x5au, 0xa5u, 0xffu}) {
        for (std::uint32_t slot = 0; slot < native_tu15_lens_query_slot_count; ++slot) {
            Memory memory; memory.bytes.fill(std::byte(fill));
            const auto original = memory.bytes;
            std::vector<SourcePhysicsContactRecordStore> stores;
            const auto flags = native_tu15_retire_lens_query_slot(memory, slot,
                [&](const auto& event) { stores.push_back(event); });
            check(flags == 0xff80u && stores.size() == 12, "Query retirement result/store count differs");
            const auto record = base + 4 + slot * 32;
            for (unsigned n = 0; n < 8; ++n)
                check(memory.word(record + n * 4) == (n == 1 ? 0xff80u : 0), "Retired query fields differ");
            for (unsigned bank = 0; bank < 3; ++bank) {
                const auto address = 0x531fc0u + bank * 64 + (slot / 32) * 4;
                check(memory.word(address) == ((fill * 0x01010101u) & ~(1u << (slot % 32))),
                    "Retirement changed other visibility bits");
                check(stores[bank].address == address && stores[bank].instruction == 0x20e60u,
                    "Retirement changed ordered visibility stores");
            }
            auto changed = original;
            for (const auto& event : stores) {
                check(event.before.size() == 4 && event.written.size() == 4 &&
                    std::equal(event.before.begin(), event.before.end(), changed.begin() + event.address - base),
                    "Observer lost the actual preceding store bytes");
                std::copy(event.written.begin(), event.written.end(), changed.begin() + event.address - base);
            }
            check(changed == memory.bytes, "Retirement changed unobserved bytes");
        }
    }
    Memory memory; memory.bytes.fill(std::byte{0xa5});
    const auto initial = memory.bytes;
    for (auto slot : {511u, 512u, 0xffffffffu}) {
        rejects([&] { native_tu15_retire_lens_query_slot(memory, slot); });
        check(memory.bytes == initial, "Rejected slot changed the bank");
    }
    memory.reject_write = 0x532000u;
    unsigned observed{};
    rejects([&] { native_tu15_retire_lens_query_slot(memory, 0, [&](const auto&) { ++observed; }); });
    check(observed == 1 && memory.word(0x531fc0u) == 0xa5a5a5a4u &&
        memory.word(0x532000u) == 0xa5a5a5a5u && memory.word(base + 4) == 0xa5a5a5a5u,
        "Rejected store lost its real committed prefix");
    memory.reject_write.reset(); memory.bytes = initial;
    rejects([&] { native_tu15_retire_lens_query_slot(memory, 0,
        [&](const auto&) { throw std::runtime_error("Declared observer rejection"); }); });
    check(memory.word(0x531fc0u) == 0xa5a5a5a4u && memory.word(0x532000u) == 0xa5a5a5a5u,
        "Observer rejection preceded its committed store");
    memory.bytes = initial;
    const auto result = native_tu15_retire_lens_query_slot(memory, 0, [&](const auto& event) {
        if (event.instruction == 0x20e80u) memory.word(base + 8, 0x12340001u);
    });
    check(result == 0x1234ff81u && memory.word(base + 8) == result,
        "Final query flags lost the actual post-store reread");
}
void object_retirement() {
    constexpr std::uint32_t count = 0x531fbcu, masks = 0x531fc0u;
    const auto row = [](unsigned slot) { return 0x52dfdcu + slot * 32; };
    const auto key = [](unsigned index) { return 0x80000010u | (index << 6); };
    Memory command, display, other;
    display.bytes.fill(std::byte{0xa5});
    display.word(count, 41);
    for (unsigned n = 0; n < 41; ++n) display.word(row(n), key(3));
    display.word(row(1), key(7));
    display.word(row(2), key(7) & ~0x10u);
    display.word(row(5), key(7));
    display.word(row(33), key(9));
    display.word(row(41), key(7)); // outside the published count
    const auto original = display.bytes;
    rejects([&] { SourceLensRetirementTu15 alias(command, command); });
    SourceLensRetirementTu15::completed(command, 3); // inactive
    {
        SourceLensRetirementTu15 events(command, display);
        rejects([&] { SourceLensRetirementTu15 duplicate(command, other); });
        rejects([&] { events.replay(events.publish(0)); });
        SourceLensRetirementTu15::completed(other, 3);
        SourceLensRetirementTu15::completed(display, 3);
        SourceLensRetirementTu15::completed(command, 0x12341003u); // low 16, not low 12
        auto first = events.publish(1);
        rejects([&] { (void)events.publish(2); });
        SourceLensRetirementTu15::completed(command, 9);
        events.replay(std::move(first));
        rejects([&] { events.replay(std::move(first)); });
        check(display.bytes == original, "Unrelated command or display retired a live query");
        // No command queries exist. A nested factory has its own caller
        // scratch but reports to the same command as the direct ABI owner.
        halo2::detail::retire_object_lens_queries_tu15(command, 0x71230009u, command);
        halo2::detail::retire_object_lens_queries_tu15(other, 0x81230007u, command);
        SourceLensRetirementTu15::completed(command, 0x91230007u);
        rejects([&] { events.replay(events.publish(1)); });
        check(display.bytes == original, "Command event mutated a display before the barrier");
        // Previous submit rolled back an unrelated query in the same word.
        display.word(masks, 0x123456ffu);
        display.word(row(4) + 4, 0x0012ff80u);
        auto expected = display;
        for (auto slot : {33u, 1u, 5u}) native_tu15_retire_lens_query_slot(expected, slot);
        std::vector<unsigned> retired;
        display.after_write = [&](std::uint32_t at) {
            if (at >= row(0) && at < count && (at - row(0)) % 32 == 0)
                retired.push_back((at - row(0)) / 32);
        };
        auto skipped = events.publish(4); // two commands skipped without a display
        events.replay(std::move(skipped));
        check(display.bytes == expected.bytes && retired == std::vector<unsigned>{33, 1, 5},
              "Lens replay lost call order, slot order, or previous submission rollback");
        display.after_write = {};
        display.word(row(1), key(7));
        const auto reused = display.bytes;
        rejects([&] { events.replay(events.publish(2)); });
        events.replay(events.publish(5));
        check(display.bytes == reused, "Previously drained event retired a newly allocated query");
        SourceLensRetirementTu15::completed(command, 7); // unconsumed at shutdown
    }
    auto orphan = [&] {
        SourceLensRetirementTu15 events(command, display);
        SourceLensRetirementTu15::completed(command, 7);
        return events.publish(1);
    }();
    {
        SourceLensRetirementTu15 events(command, display);
        const auto before = display.bytes;
        rejects([&] { events.replay(std::move(orphan)); });
        command.word(count, 1);
        command.word(row(0), key(7));
        command.reject_write = masks;
        rejects([&] { halo2::detail::retire_object_lens_queries_tu15(command, 7, command); });
        events.replay(events.publish(1));
        check(display.bytes == before, "Failed or previous activation's retirement leaked to the display");
        command.reject_write.reset();
        halo2::detail::retire_object_lens_queries_tu15(command, 7, command);
        check(command.word(row(0)) == 0 && command.word(row(0) + 4) == 0xff80u,
              "An active display suppressed the original command's query retirement");
        display.word(masks, 0x123456ffu);
        display.reject_write = masks + 64;
        rejects([&] { events.replay(events.publish(2)); });
        check(display.word(masks) == (0x123456ffu & ~2u) && display.word(row(1)) == key(7),
              "Failed display replay did not preserve its exact committed prefix");
        display.reject_write.reset();
        rejects([&] { events.replay(events.publish(3)); });
    }
    {
        SourceLensRetirementTu15 events(command, display);
        display.word(count, 2);
        display.word(row(0), key(7));
        display.word(row(1), key(7));
        display.after_write = [&](std::uint32_t at) {
            if (at == row(0)) display.word(count, 1);
        };
        SourceLensRetirementTu15::completed(command, 7);
        events.replay(events.publish(1));
        check(display.word(row(0)) == 0 && display.word(row(1)) == key(7),
              "Lens retirement did not reload the signed count after the first slot");
        display.after_write = {};
        display.word(count, 0xffffffffu);
        SourceLensRetirementTu15::completed(command, 7);
        events.replay(events.publish(2));
        check(display.word(row(1)) == key(7), "Negative count scanned the query table");
    }
}
// The executor stays alive across command generations. Each call joins its
// packet before the sender can reuse the mailbox, including on exceptions.
class DisplayExecutor {
    std::binary_semaphore requested{0};
    std::packaged_task<void()> pending;
    std::thread worker{[this] {
        for (;;) {
            requested.acquire();
            if (!pending.valid()) return;
            auto run = std::move(pending);
            run();
        }
    }};
public:
    ~DisplayExecutor() { requested.release(); worker.join(); }
    std::thread::id id() const { return worker.get_id(); }
    template<class F> void run(F action) {
        pending = std::packaged_task<void()>(std::move(action));
        auto completed = pending.get_future();
        requested.release();
        completed.get();
    }
};

void recipient_retirement() {
    constexpr std::uint32_t count = 0x531fbcu, first = 0x52dfdcu, second = first + 32;
    const auto key = [](unsigned index) { return 0x80000010u | (index << 6); };
    Memory command, display, other;
    display.word(count, 2);
    display.word(first, key(7));
    display.word(second, key(9));
    const auto initial = display.bytes;
    DisplayExecutor recipient;
    rejects([&] { SourceLensRetirementTu15 invalid(command, display, std::thread::id{}); });
    auto orphan = [&] {
        SourceLensRetirementTu15 old(command, display, recipient.id());
        SourceLensRetirementTu15::completed(command, 9);
        return old.publish(3);
    }();
    SourceLensRetirementTu15 events(command, display, recipient.id());
    recipient.run([&] { rejects([&] { (void)events.publish(3); }); });
    SourceLensRetirementTu15::completed(command, 0x12340007u);
    auto packet = events.publish(3);
    SourceLensRetirementTu15::completed(command, 0x56780009u);
    rejects([&] { events.replay(std::move(packet)); });
    recipient.run([&] {
        rejects([&] { events.replay(std::move(orphan)); });
        SourceLensRetirementTu15 occupied(other, display);
        rejects([&] { events.replay(std::move(packet)); });
        occupied.replay(occupied.publish(1));
    });
    check(initial == display.bytes, "Rejected recipient modified a lens slot");
    bool entered = false;
    display.after_write = [&](std::uint32_t at) {
        check(std::this_thread::get_id() == recipient.id(), "Lens stores left the recipient executor");
        if (at != first) return;
        entered = true;
        rejects([&] { SourceLensRetirementTu15 nested(other, display); });
        rejects([&] { SourceLensRetirementTu15::completed(command, 7); });
        rejects([&] { (void)events.publish(4); });
    };
    recipient.run([&] {
        events.replay(std::move(packet));
        rejects([&] { events.replay(std::move(packet)); });
    });
    check(entered && !display.word(first) && display.word(second) == key(9),
          "Recipient changed the published retirement prefix");
    display.after_write = {};
    rejects([&] { (void)events.publish(3); });
    rejects([&] { (void)events.publish(2); });
    auto next = events.publish(8);
    recipient.run([&] { events.replay(std::move(next)); });
    check(!display.word(second), "Later completion escaped the next generation");

    display.word(first, key(7));
    display.reject_write = first;
    SourceLensRetirementTu15::completed(command, 7);
    auto failed = events.publish(9);
    rejects([&] { recipient.run([&] { events.replay(std::move(failed)); }); });
    rejects([&] { (void)events.publish(10); });
    recipient.run([&] {
        // The failed activation stays poisoned, but its recipient released
        // the executor. An independent command can now activate there.
        SourceLensRetirementTu15 fresh(other, display);
        fresh.replay(fresh.publish(1));
    });
}

// Binary protocol used only by the independent unchanged-XBE oracle. All
// bytes stay in the CTest owner's scratch/pipes; no capture is retained.
void probe() {
    for (;;) {
        std::array<unsigned char, 4> index{};
        std::cin.read(reinterpret_cast<char*>(index.data()), index.size());
        if (std::cin.eof() && std::cin.gcount() == 0) break;
        check(bool(std::cin), "Truncated oracle slot");
        const auto slot = unsigned(index[0]) | (unsigned(index[1]) << 8) |
            (unsigned(index[2]) << 16) | (unsigned(index[3]) << 24);
        Memory memory;
        std::cin.read(reinterpret_cast<char*>(memory.bytes.data()), memory.bytes.size());
        check(bool(std::cin), "Truncated oracle query bank");
        std::vector<SourcePhysicsContactRecordStore> stores;
        native_tu15_retire_lens_query_slot(memory, slot, [&](const auto& event) { stores.push_back(event); });
        std::cout.write(reinterpret_cast<const char*>(memory.bytes.data()), memory.bytes.size());
        const auto emit = [](std::uint32_t value) {
            for (unsigned i = 0; i < 4; ++i) std::cout.put(char(value >> (i * 8)));
        };
        emit(stores.size());
        for (const auto& event : stores) {
            emit(event.instruction); emit(event.address);
            std::cout.write(reinterpret_cast<const char*>(event.before.data()), 4);
            std::cout.write(reinterpret_cast<const char*>(event.written.data()), 4);
        }
        check(bool(std::cout), "Cannot publish native query result");
    }
}
}
int main(int argc, char** argv) try {
    if (argc == 2 && std::string_view(argv[1]) == "--probe") probe();
    else {
        check(argc == 1, "Expected optional --probe"); functional(); object_retirement(); recipient_retirement();
        std::cout << "PASS all 511 lens slots, four bank patterns, bounds, failure/store ordering and executor handoffs\n";
    }
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n'; return 1;
}
