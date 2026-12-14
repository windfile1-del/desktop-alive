#include "policy.h"

#include <limits.h>
#include <string.h>

bool parse_options(int argc, char **argv, Options *out) {
    Options o = {ORDINARY, -1, false};
    if (argc > 1) {
        if (!strcmp(argv[1], "--desktop")) o.mode = DESKTOP;
        else if (!strcmp(argv[1], "--inspect")) o.mode = INSPECT;
        else if (!strcmp(argv[1], "--self-test")) o.mode = SELF_TEST;
        else if (!strcmp(argv[1], "--help")) o.mode = HELP;
        else if (strcmp(argv[1], "--window")) return false;
    }
    for (int i = 2; i < argc; ++i) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--simulate-renderer-failure") && !o.simulate_fault &&
            (o.mode == DESKTOP || o.mode == ORDINARY)) {
            o.simulate_fault = true;
        } else if (!strncmp(arg, "--monitor=", 10) && o.monitor == -1 &&
                   (o.mode == DESKTOP || o.mode == INSPECT)) {
            const char *s = arg + 10;
            if (!*s) return false;
            o.monitor = 0;
            for (; *s; ++s) {
                if (*s < '0' || *s > '9') return false;
                o.monitor = o.monitor * 10 + (*s - '0');
                if (o.monitor >= MAX_SCREENS) return false;
            }
        } else return false;
    }
    *out = o;
    return true;
}

bool equal_box(Box a, Box b) {
    return a.left == b.left && a.top == b.top &&
           a.right == b.right && a.bottom == b.bottom;
}

/* Signed physical-pixel rectangles, exclusive right/bottom. Scale only the
   192x120 DIP dimensions. Never rescale the virtual desktop's origin. */
bool place_marker(Box work, Box parent, unsigned dpi, Placement *out) {
    if (dpi < 96 || dpi > 480) return false;
    const int32_t w = (int32_t)((192u * dpi + 48u) / 96u);
    const int32_t h = (int32_t)((120u * dpi + 48u) / 96u);
    const int64_t dw = (int64_t)work.right - work.left - w;
    const int64_t dh = (int64_t)work.bottom - work.top - h;
    if (dw < 0 || dh < 0) return false;
    const int64_t x = work.left + dw / 2, y = work.top + dh / 2;
    if (x < parent.left || y < parent.top || x + w > parent.right || y + h > parent.bottom ||
        x + w - parent.left > INT32_MAX || y + h - parent.top > INT32_MAX) return false;
    const Placement p = {{(int32_t)x, (int32_t)y, (int32_t)(x+w), (int32_t)(y+h)},
                         (int32_t)(x-parent.left), (int32_t)(y-parent.top), w, h};
    *out = p;
    return true;
}

Reason check_host(const Observation *obs) {
    const Identity *id = &obs->id;
    if (!(obs->checks & OWNER_OK) || !id->pid || !id->shell || !id->taskbar) return OWNER_LOST;
    if (!(obs->checks & CLASSIC)) return UNSUPPORTED;
    if (!(obs->checks & ICONS_OK) || !id->icons_root || !id->view || !id->list) return ICONS_CHANGED;
    if (!(obs->checks & LAYER_OK) || !id->worker || id->worker == id->icons_root ||
        id->worker == id->shell || id->worker == id->taskbar) return LAYER_CHANGED;
    if (!(obs->checks & VISIBLE)) return HIDDEN;
    if (!(obs->checks & TOPOLOGY_OK) || id->parent.left >= id->parent.right ||
        id->parent.top >= id->parent.bottom) return TOPOLOGY_CHANGED;
    return OK;
}

Reason stop(Lifecycle *life, Reason why) {
    if (life->stage != STOPPED) {
        life->stage = STOPPED;
        life->reason = why == OK ? BAD_STATE : why;
    }
    return life->reason;
}

Reason check_lease(const Lifecycle *life, const Observation *obs) {
    if (life->stage == STOPPED) return life->reason;
    const Reason r = check_host(obs);
    if (r != OK || life->stage == NEW) return r;
    const Identity *a = &life->id, *b = &obs->id;
    if (a->pid != b->pid || a->shell != b->shell || a->taskbar != b->taskbar ||
        a->icons_root != b->icons_root || a->view != b->view ||
        a->list != b->list || a->worker != b->worker) return GENERATION_CHANGED;
    return equal_box(a->parent, b->parent) ? OK : TOPOLOGY_CHANGED;
}

/* NO reconnect in this process. A new explicit run obtains a new lease. */
Reason advance(Lifecycle *life, const Observation *obs) {
    const Reason r = check_lease(life, obs);
    if (r != OK) return stop(life, r);
    if (life->stage == NEW) {
        if (obs->checks & (CHILD_OK | SHOWN)) return stop(life, BAD_STATE);
        life->id = obs->id;
        life->stage = PREPARED;
        return OK;
    }
    if (!(obs->checks & CHILD_OK)) return stop(life, CHILD_LOST);
    if (life->stage == PREPARED) {
        if (obs->checks & SHOWN) return stop(life, BAD_STATE);
        life->stage = VERIFIED_HIDDEN;
    } else if (life->stage == VERIFIED_HIDDEN || life->stage == ACTIVE) {
        if (!(obs->checks & SHOWN)) return stop(life, HIDDEN);
        life->stage = ACTIVE;
    } else return stop(life, BAD_STATE);
    return OK;
}

const char *reason_name(Reason why) {
    static const char *const names[] = {
        "ok", "owner-lost", "unsupported-layout", "icons-changed", "layer-changed",
        "not-visible", "topology-changed", "generation-changed", "child-lost",
        "render-failed", "unexpected-input", "closed", "timeout", "bad-state"
    };
    return (unsigned)why < sizeof names / sizeof names[0] ? names[why] : "unknown";
}
