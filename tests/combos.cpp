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
    const int last = binding_action(0, FB_ABC), second = binding_action(1, FB_ABC);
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
    held['H'] = false;
    pads[1] = {};

    // Reverse the face buttons, give P1 distinct keys, and load the old Xbox shortcut names.
    f = fopen(path.c_str(), "w");
    assert(f);
    fputs("p1_scheme = custom\np1_b1_pad = y\np1_b2_pad = x\np1_b3_pad = b\np1_b4_pad = a\n"
          "p1_b1_key = U\np1_b2_key = I\np1_b3_key = J\np1_b4_key = K\n"
          "p1_xy_pad = ls\np1_xy_key = N\np1_bx_pad = rs\np1_abx_key = P\n"
          "p2_scheme = custom\np2_xy_key = M\np2_bx_key = T\np2_abx_pad = ls\n", f);
    fclose(f);
    const WORD physical[] = {0xc000, 0x3000, 0x6000, 0xe000};
    const XPad shortcuts[] = {{0x0100}, {0x0040}, {0x0080}, {0, 0, 255}};
    for (int pass = 0; pass < 2; ++pass) {
        fe_controls_load();
        for (int i = 0; i < 4; ++i) {
            pads[0].wButtons = physical[i];
            check(expected[i]);
            pads[0] = shortcuts[i];
            check(expected[i]);
            pads[0] = {};
            for (int j = 0; j < 4; ++j) held["UIJK"[j]] = (expected[i] & (A << j)) != 0;
            check(expected[i]);
            for (int j = 0; j < 4; ++j) held["UIJK"[j]] = false;
            held["ONYP"[i]] = true;
            check(expected[i]);
            held["ONYP"[i]] = false;
            check(0);
        }
        held['M'] = true;
        check(0, C|D);
        held['M'] = false;
        held['T'] = true;
        check(0, B|C);
        held['T'] = false;
        pads[1].wButtons = 0x0040;
        check(0, A|B|C);
        pads[0].wButtons = pads[1].wButtons = 0x0020;
        check(1 << FB_COIN, 1 << FB_COIN);
        pads[0].wButtons = pads[1].wButtons = 0x0010;
        check(1 << FB_START, 1 << FB_START);
        pads[0] = pads[1] = {};
        bind_save();
    }
    // Regression: R1 was saved as both A+B and the default B+C.
    f = fopen(path.c_str(), "w");
    assert(f);
    fputs("p1_scheme = custom\np1_ab_pad = rb\np1_cd_pad = lb\np1_bc_pad = rb\np1_abc_pad = rt\n"
          "p2_scheme = custom\np2_ab_pad = lb\np2_bx_pad = lb rb\n", f);
    fclose(f);
    const int ab = binding_action(0, FB_AB), bc = binding_action(0, FB_BC);
    for (int pass = 0; pass < 2; ++pass) {
        fe_controls_load();
        assert(bind_pad_count(bc) == 0);
        pads[0] = buttons[2];
        pads[1] = buttons[0];  // P2 custom B+C wins over default A+B, even in reverse order.
        check(A|B, B|C);
        check(A|B, B|C);
        pads[0].wButtons |= 0x4000;  // Adding a real C still works.
        check(A|B|C, B|C);
        pads[0] = pads[1] = {};
        held['O'] = true;
        check(A|B);
        held['O'] = false;
        held['Y'] = true;
        check(B|C);
        held['Y'] = false;
        bind_save();
    }
    bind_defaults();
    assert(bind_toggle_pad(ab, SRC_RB) == 1);
    assert(bind_pad_count(ab) == 2 && bind_pad_count(bc) == 0);
    pads[0] = pads[1] = buttons[2];
    check(A|B, B|C);
    fe_controls_load();
    check(A|B, B|C);
    assert(bind_toggle_pad(bc, SRC_RB) == 1);
    check(B|C, B|C);
    assert(bind_toggle_pad(ab, SRC_RS) == 1);
    assert(bind_toggle_pad(ab, SRC_LS) == 1);
    assert(bind_toggle_pad(ab, SRC_RB) == -1);  // full row must not steal the binding
    check(B|C, B|C);
    assert(bind_toggle_pad(ab, SRC_LS) == 0);
    assert(bind_toggle_pad(ab, SRC_X) == 1);
    pads[0].wButtons = 0x4000;
    check(A|B, B|C);
    assert(bind_toggle_pad(binding_action(0, FB_B3), SRC_X) == 1);
    check(C, B|C);
    puts("PASS: shortcut conflicts, R1 vs O, remaps, both players, hold/release, overlap, save/reload, reset, Back and Start");
    return 0;
}
