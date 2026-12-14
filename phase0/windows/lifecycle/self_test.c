#include "policy.h"

#include <stdio.h>
#include <string.h>

static unsigned checks;
#define REQUIRE(test) do {                                           \
    ++checks;                                                         \
    if (!(test)) {                                                    \
        fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #test);       \
        return false;                                                 \
    }                                                                 \
} while (0)

static bool cli_cases(void) {
    Options o;
    char *args[] = {"probe", "--desktop", "--monitor=1", "--simulate-renderer-failure"};
    REQUIRE(parse_options(1, args, &o) && o.mode == ORDINARY && !o.simulate_fault);
    REQUIRE(parse_options(4, args, &o) && o.mode == DESKTOP && o.monitor == 1 && o.simulate_fault);
    args[1] = "--inspect";
    REQUIRE(parse_options(3, args, &o) && o.mode == INSPECT && !o.simulate_fault);
    REQUIRE(!parse_options(4, args, &o));
    args[1] = "--desktop";
    char *invalid[] = {"--desktop", "--window", "--monitor=", "--monitor=-1", "--monitor=+2",
                       "--monitor=1.5", "--monitor=16", "--monitor=9999999999999999999", "--other"};
    for (unsigned i = 0; i < sizeof invalid / sizeof invalid[0]; i++) {
        args[2] = invalid[i];
        REQUIRE(!parse_options(3, args, &o));
    }
    args[1] = "--window";
    args[2] = "--simulate-renderer-failure";
    REQUIRE(parse_options(3, args, &o) && o.mode == ORDINARY && o.simulate_fault);
    REQUIRE(!parse_options(4, args, &o));
    return true;
}

static bool coordinates(void) {
    const Box virtual_space = {-2560, -1200, 1920, 1080};
    const Box left = {-2560, 0, 0, 1400}, primary = {0, 0, 1920, 1040};
    const Box above = {0, -1200, 1920, -40};
    Placement p;
    REQUIRE(place_marker(left, virtual_space, 144, &p));
    REQUIRE(p.screen.left == -1424 && p.screen.top == 610 && p.x == 1136 && p.y == 1810);
    REQUIRE(p.width == 288 && p.height == 180);
    REQUIRE(place_marker(primary, virtual_space, 96, &p));
    REQUIRE(p.x == 3424 && p.y == 1660 && p.width == 192 && p.height == 120);
    REQUIRE(place_marker(above, virtual_space, 120, &p));
    REQUIRE(p.screen.top == -695 && p.y == 505 && p.x == 3400 && p.height == 150);
    REQUIRE(!place_marker(left, primary, 144, &p));    /* impossible clipping */
    REQUIRE(!place_marker(left, virtual_space, 0, &p));
    REQUIRE(!place_marker(left, virtual_space, UINT32_MAX, &p));
    const Box tiny = {0, 0, 191, 119};
    REQUIRE(!place_marker(tiny, virtual_space, 96, &p));
    const Box reversed = {120, 200, -800, -600};
    REQUIRE(!place_marker(reversed, virtual_space, 96, &p));
    const Box extreme = {INT32_MIN, INT32_MIN, INT32_MAX, INT32_MAX};
    REQUIRE(!place_marker(primary, extreme, 96, &p));
    for (unsigned dpi = 96; dpi <= 480; ++dpi) {
        REQUIRE(place_marker(left, virtual_space, dpi, &p));
        REQUIRE(p.x + virtual_space.left == p.screen.left && p.y + virtual_space.top == p.screen.top);
        REQUIRE(p.screen.right - p.screen.left == p.width && p.screen.bottom - p.screen.top == p.height);
    }
    return true;
}

static bool lifecycle_cases(void) {
    Observation o = {HOST_CHECKS, {31, 1, 2, 3, 4, 5, 6, {-1920, 0, 1920, 1080}}};
    Lifecycle life = {0};
    REQUIRE(advance(&life, &o) == OK && life.stage == PREPARED);
    const Lifecycle before_show = life;
    REQUIRE(check_lease(&life, &o) == OK && life.stage == PREPARED);
    o.checks |= CHILD_OK;
    REQUIRE(advance(&life, &o) == OK && life.stage == VERIFIED_HIDDEN);
    o.checks |= SHOWN;
    REQUIRE(advance(&life, &o) == OK && life.stage == ACTIVE);
    const Lifecycle mounted = life;
    /* A stable Show Desktop or changing foreground leaves the input policy
       unchanged. Hiding either host or child is a terminal safety exit. */
    REQUIRE(advance(&life, &o) == OK && life.stage == ACTIVE);
    const Reason failures[] = {OWNER_LOST, UNSUPPORTED, ICONS_CHANGED, LAYER_CHANGED,
                               HIDDEN, TOPOLOGY_CHANGED, CHILD_LOST, HIDDEN};
    for (unsigned bit = 0; bit < 8; ++bit) {
        Observation bad = o;
        bad.checks &= ~(1u << bit);
        life = mounted;
        REQUIRE(advance(&life, &bad) == failures[bit] && life.stage == STOPPED);
        REQUIRE(advance(&life, &o) == failures[bit] && life.stage == STOPPED);
        if (bit < 6) {
            Lifecycle cold = {0};
            bad.checks &= HOST_CHECKS;
            REQUIRE(advance(&cold, &bad) == failures[bit] && cold.stage == STOPPED);
        }
    }
    Lifecycle race = before_show;
    REQUIRE(advance(&race, &o) == BAD_STATE && race.stage == STOPPED);
    /* Replacement with the same PID, and replacement reusing an HWND. */
    for (int i = 0; i < 8; ++i) {
        Observation changed = o;
        switch (i) {
        case 0: changed.id.pid++; break;
        case 1: changed.id.shell = 9; break;
        case 2: changed.id.taskbar = 9; break;
        case 3: changed.id.icons_root = 9; break;
        case 4: changed.id.view = 9; break;
        case 5: changed.id.list = 9; break;
        case 6: changed.id.worker = 9; break;
        case 7: changed.id.parent.left++; break;
        }
        life = mounted;
        REQUIRE(advance(&life, &changed) == (i == 7 ? TOPOLOGY_CHANGED : GENERATION_CHANGED));
        REQUIRE(life.stage == STOPPED && advance(&life, &o) != OK);
        life = before_show;
        changed.checks = HOST_CHECKS;
        REQUIRE(check_lease(&life, &changed) != OK);
        changed.checks = HOST_CHECKS | CHILD_OK;
        REQUIRE(advance(&life, &changed) != OK && life.stage == STOPPED);
    }
    const Reason terminal[] = {INPUT_RECEIVED, RENDER_FAILED, USER_CLOSE, EXPIRED};
    for (unsigned i = 0; i < sizeof terminal / sizeof terminal[0]; ++i) {
        life = mounted;
        REQUIRE(stop(&life, terminal[i]) == terminal[i]);
        REQUIRE(stop(&life, USER_CLOSE) == terminal[i]);
        REQUIRE(advance(&life, &o) == terminal[i] && life.stage == STOPPED);
    }
    Observation alias = o;
    alias.id.worker = alias.id.icons_root;
    REQUIRE(check_host(&alias) == LAYER_CHANGED);
    alias.id.worker = 0;
    REQUIRE(check_host(&alias) == LAYER_CHANGED);
    return true;
}

int self_test(void) {
    checks = 0;
    if (!cli_cases() || !coordinates() || !lifecycle_cases()) return 1;
    printf("PASS simulated-only checks=%u cli, mixed-DPI placement, host replacement, "
           "visibility, fault, input, teardown policy. No Windows GUI test.\n", checks);
    return 0;
}
