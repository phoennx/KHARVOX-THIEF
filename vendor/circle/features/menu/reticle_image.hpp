#pragma once
// Extracted unchanged function body from Circle ui_layer/ui_settings.cpp.
// MIT: licenses/CIRCLE-MIT.txt; source fingerprint in research/alpha-menu-circle-source-hashes.json.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace circlevr::ui_layer {
inline std::vector<std::uint8_t> reticleImage(std::uint32_t size) {
    std::vector<std::uint8_t> px(static_cast<std::size_t>(size) * size * 4, 0);
    const float centre = static_cast<float>(size) / 2.0f;
    const float outer = centre;         // the ring's outer edge
    const float inner = centre * 0.62f; // the ring's inner edge = the dot's edge
    for (std::uint32_t y = 0; y < size; ++y) {
        for (std::uint32_t x = 0; x < size; ++x) {
            const float dx = static_cast<float>(x) + 0.5f - centre;
            const float dy = static_cast<float>(y) + 0.5f - centre;
            const float r = std::sqrt(dx * dx + dy * dy);
            // One pixel of coverage falloff at each edge.
            const float dot = std::clamp(inner - r + 0.5f, 0.0f, 1.0f);
            const float ring = std::clamp(outer - r + 0.5f, 0.0f, 1.0f) - dot;
            const float alpha = dot + ring * 0.7f;
            const auto a = static_cast<std::uint8_t>(std::lround(alpha * 255.0f));
            const auto c = static_cast<std::uint8_t>(std::lround(dot * 255.0f)); // premultiplied white
            std::uint8_t* p = px.data() + (static_cast<std::size_t>(y) * size + x) * 4;
            p[0] = c;
            p[1] = c;
            p[2] = c;
            p[3] = a;
        }
    }
    return px;
}
}
