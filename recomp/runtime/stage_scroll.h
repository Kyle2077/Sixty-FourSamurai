#pragma once
#include <cstdint>
#include <cstdlib>

// SS64 sends camera-dependent tilemaps 1..3 through 8010A0F0. Their
// priorities vary by area, so select by the same bits as draw_back_line.
namespace stage_scroll {
constexpr int pixel = 1 << 16;

inline bool background(unsigned tm, unsigned regs) {
    // Enabled, non-line mode, behind 3D, no mosaic.
    return tm >= 1 && tm <= 3 && (regs & 0xf850) == 0x0850;
}

struct Layer {
    unsigned regs = 0, base = 0;
    int32_t x = 0, y = 0;
    int stepX = 0, stepY = 0;  // before the rasterizer doubles the increments
};
struct Sample {
    uint32_t frame = 0, area = 0, round = 0, mode = 0;
    Layer layer[4]{};
};
struct Shift {
    int x = 0, y = 0, stepX = 0, stepY = 0;
    bool changed() const { return x || y || stepX || stepY; }
};

// All offsets are relative to the current tilemap. Keep each layer's own
// parallax. A strip change in one atlas must not disable another layer.
inline bool halfway(const Layer& a, const Layer& b, Shift& shift) {
    if (!a.regs || a.regs != b.regs || a.base != b.base) return false;
    const int64_t dx = int64_t(a.x) - b.x, dy = int64_t(a.y) - b.y;
    if (std::abs(dx) > 160 * pixel || std::abs(dy) > 32 * pixel) return false;
    const int sx = a.stepX - b.stepX, sy = a.stepY - b.stepY;
    if (std::abs(sx) > pixel / 16 || std::abs(sy) > pixel / 16) return false;
    shift = {int(dx / 2), int(dy / 2), sx / 2, sy / 2};
    return true;
}

struct History {
    Sample previous{};
    bool valid = false;

    bool update(const Sample& now, bool mid, Shift (&shift)[4]) {
        for (auto& s : shift) s = {};
        if (!mid) {
            previous = now;
            valid = true;
            return false;
        }
        if (!valid || now.frame - previous.frame != 1 || now.area != previous.area ||
            now.round != previous.round || now.mode != previous.mode) return false;
        bool matched[4]{};
        for (unsigned tm = 1; tm <= 3; ++tm)
            if (background(tm, now.layer[tm].regs))
                matched[tm] = halfway(previous.layer[tm], now.layer[tm], shift[tm]);

        // Only the maple village pair has a measured one-refresh-late write.
        // Never use a moving neighbour to displace a static sky elsewhere.
        if ((now.area & 15) == 1 && matched[2] && matched[3] &&
            now.layer[2].regs == 0x0ff6 && now.layer[3].regs == 0x0fff &&
            !shift[3].x && std::abs(shift[2].x) >= 2 * pixel)
            shift[3].x = -shift[2].x;
        return shift[1].changed() || shift[2].changed() || shift[3].changed();
    }
};
} // namespace stage_scroll
