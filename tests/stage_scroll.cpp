// Standalone renderer math only. No game, window, ROM or graphics device.
#include "../recomp/runtime/stage_scroll.h"
#include <cassert>
#include <cstdio>
using namespace stage_scroll;

int main() {
    for (unsigned tm = 0; tm < 4; ++tm)
        for (unsigned r = 0; r <= 0xffff; ++r) {
            bool enabled = (r & 64) && (r & 2048) && !(r >> 12);
            assert(background(tm, r) == (tm != 0 && enabled && (r & 31) >= 16));
        }
    Shift d[4]{};
    History h;
    Sample a{100, 0x21, 0, 0x60000};
    a.layer[1] = {0xf41, 0x1000, 0, 0, 32768, 32768}; // front
    a.layer[2] = {0xff6, 0x2000, 1009*pixel, 212*pixel, 32768, 32768};
    a.layer[3] = {0xfff, 0x3000, 1039*pixel, 160*pixel, 32768, 32768};
    Sample b = a;
    b.frame++;
    b.layer[1].x = 24*pixel;
    b.layer[2].x -= 24*pixel;
    b.layer[2].y -= pixel;
    assert(!h.update(b, true, d));
    assert(!h.update(a, false, d));
    assert(h.update(b, true, d));
    assert(!d[0].changed() && !d[1].changed());
    assert(d[2].x == 12*pixel && d[2].y == pixel/2 && d[3].x == -12*pixel);
    assert(h.update(b, true, d) && d[3].x == -12*pixel); // repeated presentation

    a.area = b.area = 0x10;
    a.layer[1].regs = b.layer[1].regs = 0xfd5;
    assert(!h.update(a, false, d));
    assert(h.update(b, true, d));
    assert(d[1].x == -12*pixel && !d[3].changed());
    b.layer[2].x = 3*pixel; // atlas cut on just one layer
    b.layer[3].x += 7*pixel;
    b.layer[3].stepX -= 128;
    assert(h.update(b, true, d));
    assert(!d[2].changed() && d[3].x == -7*pixel/2 && d[3].stepX == 64);
    b.layer[1].base++;
    b.layer[3].regs ^= 0x100;
    assert(!h.update(b, true, d));
    for (auto s : d) assert(!s.changed());
    b = a;
    b.frame++;
    assert(!h.update(b, true, d));
    b.layer[2].y += 33*pixel;
    assert(!h.update(b, true, d));
    b.layer[2].y = a.layer[2].y;
    b.layer[2].stepY *= 2;
    assert(!h.update(b, true, d));
    b.layer[2].stepY = a.layer[2].stepY;
    b.layer[2].x += pixel;
    assert(h.update(b, true, d) && d[2].x == -pixel/2);
    auto cut = b;
    cut.area++;
    assert(!h.update(cut, true, d));
    cut = b; cut.round++;
    assert(!h.update(cut, true, d));
    cut = b; cut.mode ^= 0x01000000;
    assert(!h.update(cut, true, d));
    cut = b; cut.frame++;
    assert(!h.update(cut, true, d));
    cut = b; cut.frame -= 2;
    assert(!h.update(cut, true, d));
    assert(!h.update(b, false, d));
    for (auto s : d) assert(!s.changed());
    std::puts("Stage scroll checks passed");
}
