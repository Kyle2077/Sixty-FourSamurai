// Exercise the real controls.ini, remapping and arcade input paths with simulated Windows devices.
#include <cassert>
#include "../recomp/runtime/frontend/fe_internal.h"
static bool held[256];
#define GetAsyncKeyState(vk) (held[vk] ? 0x8000 : 0)
#include "../recomp/runtime/frontend/fe_input.cpp"
#undef GetAsyncKeyState

const GameInfo g_game = {"sams64", "Samurai Shodown 64", "sams64"};
int g_test_pulse = 0;
bool g_no_save = false;
void fe_log(const char*, ...) {}
std::string fe_path(const char*) { return "lab/combo-test.ini"; }
bool video_focused() { return true; }
bool fe_window_active() { return true; }
int menu_host_input_blocked() { return 0; }
bool hw_fight_in_progress() { return true; }
uint32_t hw_frame_number() { return 0; }

static XPad pads[2];
static DWORD WINAPI sample(DWORD i, XState* state) {
    if (i >= 2) return ERROR_DEVICE_NOT_CONNECTED;
    state->Gamepad = pads[i];
    return ERROR_SUCCESS;
}

static void check(int p1, int p2 = 0) {
    pad_poll();
    bool p[2][10] = {}, service, test;
    fe_read_host(p, &service, &test);
    assert(!service && !test);
    for (int i = 0; i < FB_ARCADE; ++i) {
        assert(p[0][i] == bool(p1 & (1 << i)));
        assert(p[1][i] == bool(p2 & (1 << i)));
    }
}

int main() {
    g_pad_tried = true;
    g_get = sample;
    auto path = fe_path("controls.ini");
    FILE* f = fopen(path.c_str(), "w");
    assert(f);
    fputs("p1_scheme = custom\np1_b1_key = U\np1_b4_key = K\np2_scheme = standard\n", f);
    fclose(f);
    fe_controls_load();
    const int A = 1 << FB_B1, B = 1 << FB_B2, C = 1 << FB_B3, D = 1 << FB_B4;
    const int expected[] = {A|B, C|D, B|C, A|B|C};
    const XPad buttons[] = {{0x0100}, {0, 255}, {0x0200}, {0, 0, 255}};
    for (int i = 0; i < 4; ++i) {
        int vk = "OLYH"[i];
        held[vk] = true;
        check(expected[i]);
        check(expected[i]);
        held[vk] = false;
        check(0);
        pads[0] = pads[1] = buttons[i];
        check(expected[i], expected[i]);
        pads[0] = {};
        check(0, expected[i]);
        pads[1] = {};
        check(0);
    }
    held['U'] = held['K'] = true;
    pads[0] = buttons[2];
    check(A|B|C|D);
    pads[0] = {};
    check(A|D);
    held['U'] = held['K'] = false;
    const int last = binding_action(0, FB_ABX), second = binding_action(1, FB_ABX);
    assert(bind_set_key(last, 'P') && bind_set_key(second, 'M'));
    assert(bind_toggle_pad(last, SRC_RT) == 0);
    assert(bind_toggle_pad(last, SRC_RS) == 1);
    bind_clear_pad(second);
    fe_controls_load();
    held['P'] = held['M'] = true;
    check(A|B|C, A|B|C);
    held['P'] = held['M'] = false;
    held['H'] = true;
    pads[0] = pads[1] = buttons[3];
    check(0);
    pads[0].wButtons = 0x0080;
    held['R'] = true;
    check(A|B|C, 1 << FB_UP);
    held['R'] = false;
    pads[0] = {};
    bind_defaults();
    fe_controls_load();
    check(A|B|C, A|B|C);
    puts("PASS: legacy config, 4 keyboard and XInput combos, both players, hold/release, overlap, remap, reload, reset");
}
