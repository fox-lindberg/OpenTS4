// src/render/ui_overlay.cpp
//
// Compact 5x7 bitmap ASCII font and screen-space triangle builder for UiBatch.

#include "render/ui_overlay.hpp"

#include <cctype>

namespace opents4::render {

namespace {

// Minimal clean 5x7 glyph rows (upper/lower folded to upper, plus digits & punctuation).
const uint8_t* glyph_5x7(char ch) noexcept {
    const unsigned char u = static_cast<unsigned char>(std::toupper(static_cast<unsigned char>(ch)));
    static const uint8_t G_SPACE[7] = {0,0,0,0,0,0,0};
    static const uint8_t G_A[7] = {14,17,17,31,17,17,17};
    static const uint8_t G_B[7] = {30,17,17,30,17,17,30};
    static const uint8_t G_C[7] = {14,17,16,16,16,17,14};
    static const uint8_t G_D[7] = {30,17,17,17,17,17,30};
    static const uint8_t G_E[7] = {31,16,16,30,16,16,31};
    static const uint8_t G_F[7] = {31,16,16,30,16,16,16};
    static const uint8_t G_G[7] = {14,17,16,23,17,17,15};
    static const uint8_t G_H[7] = {17,17,17,31,17,17,17};
    static const uint8_t G_I[7] = {14,4,4,4,4,4,14};
    static const uint8_t G_J[7] = {7,2,2,2,18,18,12};
    static const uint8_t G_K[7] = {17,18,20,24,20,18,17};
    static const uint8_t G_L[7] = {16,16,16,16,16,16,31};
    static const uint8_t G_M[7] = {17,27,21,21,17,17,17};
    static const uint8_t G_N[7] = {17,25,21,19,17,17,17};
    static const uint8_t G_O[7] = {14,17,17,17,17,17,14};
    static const uint8_t G_P[7] = {30,17,17,30,16,16,16};
    static const uint8_t G_Q[7] = {14,17,17,17,21,18,13};
    static const uint8_t G_R[7] = {30,17,17,30,20,18,17};
    static const uint8_t G_S[7] = {15,16,16,14,1,1,30};
    static const uint8_t G_T[7] = {31,4,4,4,4,4,4};
    static const uint8_t G_U[7] = {17,17,17,17,17,17,14};
    static const uint8_t G_V[7] = {17,17,17,17,17,10,4};
    static const uint8_t G_W[7] = {17,17,17,21,21,27,17};
    static const uint8_t G_X[7] = {17,17,10,4,10,17,17};
    static const uint8_t G_Y[7] = {17,17,10,4,4,4,4};
    static const uint8_t G_Z[7] = {31,1,2,4,8,16,31};
    static const uint8_t G_0[7] = {14,17,19,21,25,17,14};
    static const uint8_t G_1[7] = {4,12,4,4,4,4,14};
    static const uint8_t G_2[7] = {14,17,1,6,8,16,31};
    static const uint8_t G_3[7] = {30,1,1,14,1,1,30};
    static const uint8_t G_4[7] = {2,6,10,18,31,2,2};
    static const uint8_t G_5[7] = {31,16,30,1,1,17,14};
    static const uint8_t G_6[7] = {6,8,16,30,17,17,14};
    static const uint8_t G_7[7] = {31,1,2,4,8,8,8};
    static const uint8_t G_8[7] = {14,17,17,14,17,17,14};
    static const uint8_t G_9[7] = {14,17,17,15,1,2,12};
    static const uint8_t G_COLON[7] = {0,4,4,0,4,4,0};
    static const uint8_t G_DOT[7]   = {0,0,0,0,0,12,12};
    static const uint8_t G_COMMA[7] = {0,0,0,0,4,4,8};
    static const uint8_t G_DASH[7]  = {0,0,0,31,0,0,0};
    static const uint8_t G_SLASH[7] = {1,2,2,4,8,8,16};
    static const uint8_t G_EXCL[7]  = {4,4,4,4,4,0,4};
    static const uint8_t G_DOLLAR[7]= {4,15,20,14,5,30,4};
    static const uint8_t G_LPAR[7]  = {2,4,8,8,8,4,2};
    static const uint8_t G_RPAR[7]  = {8,4,2,2,2,4,8};
    static const uint8_t G_PIPE[7]  = {4,4,4,4,4,4,4};
    static const uint8_t G_EQ[7]    = {0,0,31,0,31,0,0};
    static const uint8_t G_PLUS[7]  = {0,4,4,31,4,4,0};
    static const uint8_t G_QUEST[7] = {14,17,2,4,4,0,4};

    if (u >= 'A' && u <= 'Z') {
        static const uint8_t* const alpha[26] = {
            G_A,G_B,G_C,G_D,G_E,G_F,G_G,G_H,G_I,G_J,G_K,G_L,G_M,
            G_N,G_O,G_P,G_Q,G_R,G_S,G_T,G_U,G_V,G_W,G_X,G_Y,G_Z
        };
        return alpha[u - 'A'];
    }
    if (u >= '0' && u <= '9') {
        static const uint8_t* const digits[10] = {
            G_0,G_1,G_2,G_3,G_4,G_5,G_6,G_7,G_8,G_9
        };
        return digits[u - '0'];
    }
    switch (ch) {
        case ':': return G_COLON;
        case '.': return G_DOT;
        case ',': return G_COMMA;
        case '-': return G_DASH;
        case '/': return G_SLASH;
        case '!': return G_EXCL;
        case '$': return G_DOLLAR;
        case '(': return G_LPAR;
        case ')': return G_RPAR;
        case '|': return G_PIPE;
        case '=': return G_EQ;
        case '+': return G_PLUS;
        case '?': return G_QUEST;
        default:  return G_SPACE;
    }
}

} // namespace

void UiBatch::begin(float viewport_w, float viewport_h) noexcept {
    width = (viewport_w > 1.0f) ? viewport_w : 1280.0f;
    height = (viewport_h > 1.0f) ? viewport_h : 860.0f;
    vertices.clear();
}

void UiBatch::rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    if (w <= 0.0f || h <= 0.0f) return;
    const float x0 = (x / width) * 2.0f - 1.0f;
    const float y0 = 1.0f - (y / height) * 2.0f;
    const float x1 = ((x + w) / width) * 2.0f - 1.0f;
    const float y1 = 1.0f - ((y + h) / height) * 2.0f;

    vertices.push_back({x0, y0, r, g, b, a});
    vertices.push_back({x1, y0, r, g, b, a});
    vertices.push_back({x1, y1, r, g, b, a});

    vertices.push_back({x0, y0, r, g, b, a});
    vertices.push_back({x1, y1, r, g, b, a});
    vertices.push_back({x0, y1, r, g, b, a});
}

void UiBatch::border(float x, float y, float w, float h, float t, float r, float g, float b, float a) {
    rect(x, y, w, t, r, g, b, a);
    rect(x, y + h - t, w, t, r, g, b, a);
    rect(x, y, t, h, r, g, b, a);
    rect(x + w - t, y, t, h, r, g, b, a);
}

void UiBatch::text(float x, float y, float scale, const std::string& str, float r, float g, float b, float a) {
    float cx = x;
    const float step = 6.0f * scale;
    for (char ch : str) {
        if (ch == '\n') {
            y += 9.0f * scale;
            cx = x;
            continue;
        }
        const uint8_t* rows = glyph_5x7(ch);
        for (int row = 0; row < 7; ++row) {
            const uint8_t bits = rows[row];
            for (int col = 0; col < 5; ++col) {
                if (bits & (1u << (4 - col))) {
                    rect(cx + col * scale, y + row * scale, scale, scale, r, g, b, a);
                }
            }
        }
        cx += step;
    }
}

} // namespace opents4::render
