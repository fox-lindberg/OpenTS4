// src/render/ui_overlay.hpp
//
// Zero-dependency 2D screen-space UI batch builder (colored alpha-blended rects
// + crisp 5x7 bitmap ASCII text) rendered directly inside the Metal SDL_GPU pass.
// Powers OpenTS4's Boot/Loading/Main Menu, Live HUD, Needs bars, Skewer,
// Notification Wall, Options Modal, Pause/Save Dialog, and Build/Buy bar (P5-P7).

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace opents4::render {

struct UiVertex {
    float x = 0.0f; // Normalized device coords [-1, 1]
    float y = 0.0f;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

struct UiBatch {
    float width = 1280.0f;
    float height = 860.0f;
    std::vector<UiVertex> vertices; // Triangle list (3 verts per tri)

    void begin(float viewport_w, float viewport_h) noexcept;

    void rect(float x, float y, float w, float h, float r, float g, float b, float a = 1.0f);
    void border(float x, float y, float w, float h, float t, float r, float g, float b, float a = 1.0f);
    void text(float x, float y, float scale, const std::string& str, float r, float g, float b, float a = 1.0f);

    [[nodiscard]] bool hit_test(float mx, float my, float x, float y, float w, float h) const noexcept {
        return mx >= x && mx <= x + w && my >= y && my <= y + h;
    }
};

} // namespace opents4::render
