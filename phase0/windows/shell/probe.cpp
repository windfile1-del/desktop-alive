#include "session.hpp"
#include <cstdio>
#include <cstring>

namespace desktop {
void report(const Session& session) {
    const auto rows = session.residents();
    std::size_t files{}, folders{}, shortcuts{}, virtuals{}, unknown{}, blocked{};
    for (const auto& row : rows) {
        switch (row.kind) {
            case Kind::file: ++files; break;
            case Kind::folder: ++folders; break;
            case Kind::shortcut: ++shortcuts; break;
            case Kind::virtual_item: ++virtuals; break;
            case Kind::unknown: ++unknown; break;
        }
        if (!row.eligible) ++blocked;
    }
    std::printf("total=%zu files=%zu folders=%zu shortcuts=%zu virtual=%zu unknown=%zu "
                "blocked=%zu retained=%zu\n",
                rows.size(), files, folders, shortcuts, virtuals, unknown, blocked, session.retained());
}
} // namespace desktop

int main(int argc, char** argv) try {
    if (argc == 2 && std::strcmp(argv[1], "--self-test") == 0)
        return desktop::self_test() ? 0 : 1;

    if (argc == 2 && std::strcmp(argv[1], "--inventory") == 0) {
#ifdef _WIN32
        const auto session = desktop::windows_inventory();
        if (!session) {
            std::fputs("INVENTORY UNAVAILABLE: desktop view disconnected, incomplete or changed.\n",
                       stderr);
            return 3;
        }
        std::fputs("INVENTORY READ_ONLY ", stdout);
        desktop::report(*session);
        return 0;
#else
        std::fputs("INVENTORY UNAVAILABLE: requires interactive Windows Explorer.\n", stderr);
        return 3;
#endif
    }

    // Do not echo command-line arguments: the user may have supplied a path.
    std::puts("desktop-alive-shell --self-test | --inventory");
    return (argc == 1 || (argc == 2 && std::strcmp(argv[1], "--help") == 0)) ? 0 : 2;
} catch (...) {
    std::fputs("Probe stopped: internal error. No dispatch.\n", stderr);
    return 1;
}
