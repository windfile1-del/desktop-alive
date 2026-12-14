#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace desktop {

// Only the observer handles Shell names. Neither the input nor the public
// resident list can carry a path, an executable or a command line.
enum class Kind { file, folder, shortcut, virtual_item, unknown };
using Serial = std::uint64_t;
using FileId = std::pair<Serial, std::array<unsigned char, 16>>; // volume + FILE_ID_128

struct FileEvidence {
    FileId key{};
    std::uint32_t links{};
    Serial created{}, modified{}, size{};

    bool operator==(const FileEvidence& b) const {
        return key == b.key && links == b.links && created == b.created &&
               modified == b.modified && size == b.size;
    }
};

struct Target {
    Kind kind{Kind::unknown};
    std::wstring parsing; // SIGDN_DESKTOPABSOLUTEPARSING; never a display label
    std::optional<FileEvidence> file; // for a shortcut: the link itself
    std::vector<unsigned char> virtual_pidl;

    bool operator==(const Target& b) const {
        return kind == b.kind && parsing == b.parsing &&
               file == b.file && virtual_pidl == b.virtual_pidl;
    }
};

struct Observation {
    Serial view{}; // zero = detached, partial or failed observation, not an empty desktop
    std::vector<Target> targets;
};

struct Resident {
    Serial id;
    Kind kind;
    bool eligible;
};

struct Request {
    Serial generation;
    Serial resident;
    Serial gesture; // one strictly increasing sequence per session, not per icon
};

enum class Result { simulated, duplicate, disconnected, stale, missing, blocked, changed };

// One owner on one thread. A refresh publishes a whole new generation; a
// simulated gesture requires a second, independent observation. No launch API.
class Session {
    struct Entry {
        Resident resident;
        Target target;
    };
    std::vector<Entry> entries_;
    Serial view_{}, generation_{}, issued_{}, gesture_{}, simulated_{};
    Request receipt_{};
    std::size_t retained_{};

    const Entry* find(Serial id) const {
        for (const auto& e : entries_) if (e.resident.id == id) return &e;
        return nullptr;
    }

public:
    Serial generation() const { return generation_; }
    bool connected() const { return view_ != 0; }
    Serial simulated() const { return simulated_; }
    std::size_t retained() const { return retained_; }
    Request last_simulation() const { return receipt_; }

    std::vector<Resident> residents() const {
        std::vector<Resident> out;
        out.reserve(entries_.size());
        for (const auto& e : entries_) out.push_back(e.resident);
        return out;
    }

    void refresh(Observation scan) {
        if (!scan.view) {
            entries_.clear();
            view_ = 0;
            retained_ = 0;
            ++generation_;
            return;
        }

        // Count both sides of a collision before considering any candidate.
        // Never let the first alias win because of enumeration order.
        std::map<std::wstring_view, std::size_t> names;
        std::map<FileId, std::size_t> files;
        std::map<std::vector<unsigned char>, std::size_t> virtuals;
        for (const auto& t : scan.targets) {
            ++names[t.parsing];
            if (t.file) ++files[t.file->key];
            if (!t.virtual_pidl.empty()) ++virtuals[t.virtual_pidl];
        }
        auto unique = [&](const Target& t) {
            if (t.kind == Kind::unknown || t.parsing.empty() || names.at(t.parsing) != 1)
                return false;
            if (t.kind == Kind::virtual_item)
                return !t.file && !t.virtual_pidl.empty() && virtuals.at(t.virtual_pidl) == 1;
            return t.file && t.virtual_pidl.empty() && t.file->links == 1 &&
                   t.file->key.second != std::array<unsigned char, 16>{} &&
                   files.at(t.file->key) == 1;
        };

        std::map<std::wstring_view, const Entry*> previous;
        if (scan.view == view_) {
            for (const auto& e : entries_) {
                if (e.resident.eligible) previous.emplace(e.target.parsing, &e);
            }
        }
        std::size_t retained{};
        std::vector<Entry> next;
        next.reserve(scan.targets.size());
        for (const auto& t : scan.targets) {
            const bool eligible = unique(t);
            const auto old = previous.find(t.parsing);
            const bool keep = eligible && old != previous.end() && old->second->target == t;
            if (keep) ++retained;
            const auto id = keep ? old->second->resident.id : ++issued_;
            next.push_back({{id, t.kind, eligible}, t});
        }
        entries_.swap(next);
        view_ = scan.view;
        retained_ = retained;
        ++generation_;
    }

    template<typename Observer>
    Result simulate(Request request, Observer&& observe) {
        if (request.gesture <= gesture_) return Result::duplicate;
        gesture_ = request.gesture; // even a rejected gesture must not be replayed
        if (!connected()) return Result::disconnected;
        if (request.generation != generation_) return Result::stale;
        const auto* current = find(request.resident);
        if (!current) return Result::missing;
        if (!current->resident.eligible) return Result::blocked;

        auto fresh = observe();
        // A nested refresh (e.g. a detach notification while inside COM) wins.
        if (request.generation != generation_) return Result::stale;
        const bool same_view = fresh.view == view_;
        refresh(std::move(fresh));
        if (!same_view) return Result::disconnected;
        // Only unchanged, unique bindings carry the same ID across generations.
        if (!find(request.resident)) return Result::changed;
        receipt_ = request;
        ++simulated_;
        return Result::simulated;
    }
};

// Keep a reader's epoch local to its own pair of observations. A failed
// second scan must never expose the first scan as a current inventory.
template<typename Observer>
std::optional<Session> take_inventory(Observer&& observe) {
    auto first = observe();
    if (!first.view) return {};
    const auto view = first.view;
    Session session;
    session.refresh(std::move(first));
    auto second = observe();
    if (second.view != view) return {};
    session.refresh(std::move(second));
    return session;
}

void report(const Session&);
bool self_test();
#ifdef _WIN32
std::optional<Session> windows_inventory();
#endif

} // namespace desktop
