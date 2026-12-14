#ifndef DA_LIFECYCLE_POLICY_H
#define DA_LIFECYCLE_POLICY_H

#include <stdbool.h>
#include <stdint.h>

enum { MAX_SCREENS = 16, TIME_LIMIT_MS = 60000, FAULT_AT_MS = 3000 };
typedef enum { ORDINARY, INSPECT, DESKTOP, SELF_TEST, HELP } Mode;
typedef struct { Mode mode; int monitor; bool simulate_fault; } Options;
bool parse_options(int argc, char **argv, Options *out);

typedef struct { int32_t left, top, right, bottom; } Box;
typedef struct { Box screen; int32_t x, y, width, height; } Placement;
bool place_marker(Box work, Box parent, unsigned dpi, Placement *out);
bool equal_box(Box a, Box b);

/* No shell handles in ordinary mode. The live adapter must affirm every fact;
   a missing fact (including an API error) never establishes eligibility. */
enum {
    OWNER_OK = 1, CLASSIC = 2, ICONS_OK = 4, LAYER_OK = 8, VISIBLE = 16,
    TOPOLOGY_OK = 32, CHILD_OK = 64, SHOWN = 128,
    HOST_CHECKS = OWNER_OK | CLASSIC | ICONS_OK | LAYER_OK | VISIBLE | TOPOLOGY_OK,
    ALL_CHECKS = HOST_CHECKS | CHILD_OK | SHOWN
};
typedef struct {
    uint32_t pid;
    uintptr_t shell, taskbar, icons_root, view, list, worker;
    Box parent;
} Identity;
typedef struct { unsigned checks; Identity id; } Observation;
typedef enum { NEW, PREPARED, VERIFIED_HIDDEN, ACTIVE, STOPPED } Stage;
typedef enum {
    OK, OWNER_LOST, UNSUPPORTED, ICONS_CHANGED, LAYER_CHANGED, HIDDEN,
    TOPOLOGY_CHANGED, GENERATION_CHANGED, CHILD_LOST, RENDER_FAILED,
    INPUT_RECEIVED, USER_CLOSE, EXPIRED, BAD_STATE
} Reason;
typedef struct { Stage stage; Identity id; Reason reason; } Lifecycle;

Reason check_host(const Observation *obs);
Reason check_lease(const Lifecycle *life, const Observation *obs);
Reason advance(Lifecycle *life, const Observation *obs);
Reason stop(Lifecycle *life, Reason why);
const char *reason_name(Reason why);
int self_test(void);
#ifdef _WIN32
int run_windows(Options opt);
#endif
#endif
