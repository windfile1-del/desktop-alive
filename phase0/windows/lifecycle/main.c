#include "policy.h"
#include <stdio.h>

int main(int argc, char **argv) {
    Options o;
    const bool valid = parse_options(argc, argv, &o);
    if (!valid || o.mode == HELP) {
        puts("Lifecycle probe (60-second run timer)\n"
             "  [--window [--simulate-renderer-failure]]  ordinary window (default)\n"
             "  --inspect [--monitor=N]                  inspect only; default primary\n"
             "  --desktop [--monitor=N] [--simulate-renderer-failure]\n"
             "      opt-in; existing validated classic WorkerW only; never a fallback overlay\n"
             "  --self-test                              simulated policy tests only");
        return valid ? 0 : 2;
    }
    if (o.mode == SELF_TEST) return self_test();
#ifdef _WIN32
    return run_windows(o);
#else
    fputs("Requires Windows. Use --self-test for simulated checks.\n", stderr);
    return 3;
#endif
}
