#include "halo2/mcc_runtime_delivery.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

int main(int argc, char **argv) try {
    const auto *scratch = std::getenv("HALO2_TEST_SCRATCH");
    if (argc != 2 || !scratch) throw std::invalid_argument("Supply the prepared map and owned test scratch");
    constexpr std::uint32_t base = 0x90000000u;
    const halo2::Cache cache(argv[1]);
    constexpr std::uint32_t carbine = 0xf7341501u;
    const auto *weapon = cache.find_tag(halo2::TagHandle{carbine}, halo2::tag_groups::weapon);
    if (!weapon || weapon->name != "objects\\weapons\\rifle\\covenant_carbine\\covenant_carbine")
        throw std::runtime_error("Canonical cache did not contain the authored Forerunnership Carbine");
    const auto plan = halo2::MccRuntimeCacheDelivery::plan(cache, base, 0x30000000u);
    auto image = plan.tag_image();
    const std::array expected{0xf7341501u, 0xf7351502u, 0xf7361503u, 0xf7461513u};
    auto ranges = nlohmann::json::array();
    for (const auto datum : expected) {
        const auto *tag = cache.find_tag(halo2::TagHandle{datum});
        if (!tag || !tag->size) throw std::runtime_error("Carbine dependency is absent from the canonical cache");
        const auto address = plan.runtime_address(tag->address, tag->size);
        ranges.push_back({{"definition", datum}, {"address", address}, {"bytes", tag->size}});
    }
    const auto directory = std::filesystem::path(scratch);
    auto regions = nlohmann::json::array();
    for (std::size_t i = 0; i < image.regions.size(); ++i) {
        const auto &region = image.regions[i];
        const auto filename = "carbine-canonical-region-" + std::to_string(i) + ".bin";
        std::ofstream output(directory / filename, std::ios::binary);
        if (!output.write(reinterpret_cast<const char *>(region.bytes.data()), region.bytes.size()))
            throw std::runtime_error("Could not export the canonical Carbine region to test scratch");
        regions.push_back({{"address", region.address}, {"path", filename}, {"bytes", region.bytes.size()}});
    }
    std::cout << nlohmann::json{{"base", base}, {"reservation_bytes", image.reservation_bytes},
        {"table", image.table}, {"regions", regions}, {"ranges", ranges}}.dump() << '\n';
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
