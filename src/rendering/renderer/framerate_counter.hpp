#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vulkan/vulkan.h>

namespace halo2 {

class FramerateCounter {
public:
    void presented(std::chrono::steady_clock::time_point now=std::chrono::steady_clock::now()) {
        if (sample_start_ == Clock::time_point{}) {
            sample_start_ = now;
            return;
        }
        ++frames_;
        const auto elapsed = now - sample_start_;
        if (elapsed >= std::chrono::milliseconds(500)) {
            const double rate = frames_ / std::chrono::duration<double>(elapsed).count();
            label_ = std::to_string(std::lround(std::min(rate, 9999.0))) + " FPS";
            sample_start_ = now;
            frames_ = 0;
        }
    }

    void draw(VkCommandBuffer command, VkExtent2D extent) const {
        // Use the same solid attachment rectangles as the workbench reticle.
        // These fixed glyphs need no map fonts, descriptors, or uploads.
        static constexpr std::string_view alphabet = "0123456789FPS- ";
        static constexpr std::uint8_t glyphs[][7] = {
            {14, 17, 19, 21, 25, 17, 14}, // 0
            { 4, 12,  4,  4,  4,  4, 14},
            {14, 17,  1,  2,  4,  8, 31},
            {30,  1,  1, 14,  1,  1, 30},
            { 2,  6, 10, 18, 31,  2,  2},
            {31, 16, 16, 30,  1,  1, 30},
            {14, 16, 16, 30, 17, 17, 14},
            {31,  1,  2,  4,  8,  8,  8},
            {14, 17, 17, 14, 17, 17, 14},
            {14, 17, 17, 15,  1,  1, 14}, // 9
            {31, 16, 16, 30, 16, 16, 16}, // F
            {30, 17, 17, 30, 16, 16, 16}, // P
            {15, 16, 16, 14,  1,  1, 30}, // S
            { 0,  0,  0, 14,  0,  0,  0}, // -
            {},
        };
        const auto scale = std::max(1u, (extent.height + 200) / 400);
        const std::string_view label = label_.empty() ? "-- FPS" : std::string_view(label_);
        const auto margin = 6 * scale;
        const auto padding = 3 * scale;
        const auto width = unsigned(label.size() * 6 - 1) * scale + 2 * padding;
        const auto height = 7 * scale + 2 * padding;
        if (extent.width < width + 2 * margin || extent.height < height + 2 * margin)
            return;

        const auto left = extent.width - margin - width;
        VkClearAttachment color{};
        color.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        color.clearValue.color = {{.025f, .038f, .055f, 1.f}};
        const VkClearRect panel{{{int(left), int(margin)}, {width, height}}, 0, 1};
        vkCmdClearAttachments(command, 1, &color, 1, &panel);

        // At most three solid runs per five-pixel row and eight glyphs.
        std::array<VkClearRect, 8 * 7 * 3> runs;
        unsigned count = 0;
        auto x = left + padding;
        for (const char character : label) {
            const auto &glyph = glyphs[alphabet.find(character)];
            for (unsigned y = 0; y < 7; ++y) {
                unsigned column = 0;
                while (column < 5) {
                    const auto start = column++;
                    if (!(glyph[y] & (16u >> start)))
                        continue;
                    while (column < 5 && (glyph[y] & (16u >> column)))
                        ++column;
                    runs[count++] = {{{int(x + start * scale), int(margin + padding + y * scale)},
                                      {(column - start) * scale, scale}}, 0, 1};
                }
            }
            x += 6 * scale;
        }
        color.clearValue.color = {{.94f, .97f, 1.f, 1.f}};
        vkCmdClearAttachments(command, 1, &color, count, runs.data());
    }

private:
    using Clock = std::chrono::steady_clock;
    Clock::time_point sample_start_{};
    unsigned frames_{};
    std::string label_;
};

} // namespace halo2
