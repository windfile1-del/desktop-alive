#include "session.hpp"
#include <cstdio>

namespace desktop {

namespace {
#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "SELF_TEST FAIL line=%d\n", __LINE__); return false; \
} } while (false)

Target local(std::wstring parsing, unsigned char id, Kind kind = Kind::file) {
    FileEvidence f;
    f.key.first = 7;
    f.key.second[15] = id; // exercise the high half of the 128-bit file ID
    f.links = 1;
    f.created = 10;
    f.modified = 20;
    f.size = 30;
    return {kind, std::move(parsing), f, {}};
}

const auto document = local(L"C:\\Private\\Notes.txt", 4);
const auto folder = local(L"C:\\Private\\Books", 5, Kind::folder);
const Target bin{Kind::virtual_item, L"::{demo-bin}", {}, {4, 0, 1, 2, 0, 0}};

bool shortcuts() {
    // Synthetic labels/commands deliberately live outside the identity model.
    struct Shortcut {
        std::wstring label, executable, arguments;
        Target entry;
    };
    const Shortcut a{L"Browser", L"demo.exe", L"--profile A",
                     local(L"C:\\Private\\Browser.lnk", 1, Kind::shortcut)};
    const Shortcut b{L"Browser", L"demo.exe", L"--profile B",
                     local(L"C:\\Public\\Browser.lnk", 2, Kind::shortcut)};
    CHECK(a.label == b.label && a.executable == b.executable && a.arguments != b.arguments);
    Session s;
    s.refresh({1, {a.entry, b.entry}});
    const auto rows = s.residents();
    CHECK(rows.size() == 2 && rows[0].id != rows[1].id);
    unsigned reads{};
    auto observe = [&] { ++reads; return Observation{1, {b.entry, a.entry}}; };
    const Request click{s.generation(), rows[1].id, 10};
    CHECK(s.simulate(click, observe) == Result::simulated);
    CHECK(s.residents()[0].id == click.resident && s.retained() == 2);
    CHECK(s.last_simulation().resident == click.resident && s.last_simulation().gesture == 10);
    CHECK(s.simulate(click, observe) == Result::duplicate);
    CHECK(s.simulate({s.generation(), rows[0].id, 9}, observe) == Result::duplicate);
    CHECK(s.simulate({click.generation, rows[0].id, 11}, observe) == Result::stale);
    CHECK(s.simulate({s.generation(), 999, 12}, observe) == Result::missing);
    CHECK(s.simulated() == 1 && reads == 1);
    CHECK(s.simulate({s.generation(), rows[0].id, 13}, observe) == Result::simulated);
    CHECK(s.simulated() == 2 && s.last_simulation().resident == rows[0].id && reads == 2);
    return true;
}

bool rejects_change(const Target& original, std::vector<Target> next) {
    Session s;
    s.refresh({1, {original}});
    const Request click{s.generation(), s.residents()[0].id, 1};
    CHECK(s.simulate(click, [&] { return Observation{1, next}; }) == Result::changed);
    for (const auto& row : s.residents()) CHECK(row.id != click.resident);
    CHECK(s.simulated() == 0 && s.connected() && s.retained() == 0);
    s.refresh({1, {original}});
    CHECK(s.residents()[0].id != click.resident); // no resurrection after a gap
    return true;
}

bool identity_changes() {
    auto renamed = document;
    renamed.parsing = L"C:\\Private\\Renamed.txt";
    CHECK(rejects_change(document, {renamed}));
    CHECK(rejects_change(document, {})); // deletion
    auto replacement = local(document.parsing, 6);
    CHECK(rejects_change(document, {replacement})); // same path, label, size and timestamps
    CHECK(rejects_change(document, {document, replacement})); // duplicate parsing name
    CHECK(rejects_change(document, {document, renamed})); // duplicate ID under two paths
    auto different_volume = document;
    different_volume.file->key.first++;
    CHECK(rejects_change(document, {different_volume}));
    auto link = local(L"C:\\Private\\Notes.lnk", 3, Kind::shortcut);
    auto edited = link;
    ++edited.file->modified;
    CHECK(rejects_change(link, {edited}));
    auto alias = document;
    alias.file->links = 2; // the other hard link may not be on the desktop
    CHECK(rejects_change(document, {alias}));
    auto other_bin = bin;
    other_bin.virtual_pidl[3]++;
    CHECK(rejects_change(bin, {other_bin}));
    other_bin = bin;
    other_bin.parsing = L"::{alias}";
    CHECK(rejects_change(bin, {bin, other_bin}));
    return true;
}

bool eligibility() {
    auto no_name = local(L"", 8);
    auto no_id = local(L"C:\\Private\\Cloud", 0);
    auto denied = local(L"C:\\Private\\Denied", 7);
    denied.file.reset();
    auto no_pidl = bin;
    no_pidl.parsing = L"::{unsupported}";
    no_pidl.virtual_pidl.clear();
    auto hardlink = local(L"C:\\Private\\Alias", 9);
    hardlink.file->links = 2;

    Session s;
    const Observation scan{1, {no_name, no_id, denied, no_pidl, hardlink, {}, bin, folder}};
    s.refresh(scan);
    const auto rows = s.residents();
    unsigned reads{};
    auto observe = [&] { ++reads; return scan; };
    for (std::size_t i = 0; i < 6; ++i)
        CHECK(s.simulate({s.generation(), rows[i].id, i + 1}, observe) == Result::blocked);
    CHECK(s.simulated() == 0 && reads == 0);
    CHECK(s.simulate({s.generation(), rows[6].id, 7}, observe) == Result::simulated);
    CHECK(s.last_simulation().resident == rows[6].id && s.simulated() == 1);
    CHECK(s.simulate({s.generation(), rows[7].id, 8}, observe) == Result::simulated);
    CHECK(reads == 2 && s.simulated() == 2 && s.retained() == 2);
    // Same output path as --inventory; verify.sh checks the entire line.
    std::fputs("SYNTHETIC ", stdout);
    report(s);
    return true;
}

bool inventory_pair() {
    unsigned reads{};
    CHECK(!take_inventory([&] { ++reads; return Observation{}; }));
    CHECK(reads == 1);
    for (const Serial next_view : {0U, 2U}) {
        reads = 0;
        CHECK(!take_inventory([&] {
            return Observation{++reads == 1 ? 1 : next_view, {document}};
        }));
        CHECK(reads == 2);
    }
    auto empty = take_inventory([] { return Observation{1, {}}; });
    CHECK(empty && empty->connected() && empty->residents().empty());
    reads = 0;
    auto valid = take_inventory([&] {
        return ++reads == 1 ? Observation{1, {document, bin}} : Observation{1, {bin, folder}};
    });
    CHECK(valid && valid->generation() == 2 && valid->retained() == 1);
    CHECK(valid->residents().size() == 2 && valid->simulated() == 0);
    return true;
}

bool disconnects() {
    Session s;
    const Observation scan{1, {document}};
    auto read = [&] { return scan; };
    s.refresh(scan);
    const auto first = s.residents()[0].id;
    CHECK(s.simulate({s.generation(), first, 1}, [] {
        return Observation{0, {document}}; // observer died with partial data
    }) == Result::disconnected);
    CHECK(!s.connected() && s.residents().empty());
    CHECK(s.simulate({s.generation(), first, 2}, read) == Result::disconnected);
    s.refresh(scan);
    const auto second = s.residents()[0].id;
    CHECK(first != second);
    CHECK(s.simulate({s.generation(), second, 3}, [] {
        return Observation{2, {document}}; // new Explorer view, identical entries
    }) == Result::disconnected);
    CHECK(s.residents()[0].id != second && s.retained() == 0);
    CHECK(s.simulate({s.generation(), s.residents()[0].id, 4}, [&] {
        s.refresh({});
        return scan;
    }) == Result::stale);
    CHECK(!s.connected() && s.simulated() == 0);
    s.refresh({3, {}});
    CHECK(s.connected() && s.residents().empty());
    return true;
}
} // namespace

bool self_test() {
    CHECK(shortcuts());
    CHECK(identity_changes());
    CHECK(eligibility());
    CHECK(inventory_pair());
    CHECK(disconnects());
    std::puts("SELF_TEST PASS inventory,shortcuts,virtual,rename,replacement,aliases,metadata,"
              "observer_loss,explorer_restart,stale,replay,exactly_once");
    return true;
}
} // namespace desktop
