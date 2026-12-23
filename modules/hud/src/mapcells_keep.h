// The map's influence cells kept per system for the session (GitHub 95), pure: a bounded keep of computed results by system id. When the bytes
// pass the cap the least recently used entries go first; the entry just put is never dropped. With it the background start's rule and the frame
// times' sums (option B). Its test: tests\unit\mapcells_keep_test.cpp.
#pragma once
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace mapcells
{
template <class V> class Keep
{
public:
    explicit Keep(size_t capBytes) : cap_(capBytes) {}
    // The entry for `key`, null when none; it becomes the most recently used.
    V* Find(uint32_t key)
    {
        for (Entry& e : list_)
            if (e.key == key)
            {
                e.used = ++clock_;
                return &e.value;
            }
        return nullptr;
    }
    // Puts (or replaces) the entry for `key`, `bytes` its memory, then drops the least recently used others until the total is within the cap.
    void Put(uint32_t key, V value, size_t bytes)
    {
        Entry* at = nullptr;
        for (Entry& e : list_)
            if (e.key == key)
                at = &e;
        if (!at)
            list_.push_back(Entry()), at = &list_.back();
        total_ -= at->bytes;
        at->key = key, at->value = std::move(value), at->bytes = bytes, at->used = ++clock_;
        total_ += bytes;
        while (total_ > cap_ && list_.size() > 1)
        {
            size_t old = list_.size();
            for (size_t i = 0; i < list_.size(); ++i)
                if (list_[i].key != key && (old == list_.size() || list_[i].used < list_[old].used))
                    old = i;
            total_ -= list_[old].bytes;
            list_.erase(list_.begin() + static_cast<std::ptrdiff_t>(old));
        }
    }
    void Clear() { list_.clear(), total_ = 0; }
    size_t Count() const { return list_.size(); }
    size_t Bytes() const { return total_; }

private:
    struct Entry
    {
        uint32_t key = 0;
        V value{};
        size_t bytes = 0;
        uint64_t used = 0;
    };
    std::vector<Entry> list_;
    size_t cap_ = 0, total_ = 0;
    uint64_t clock_ = 0;
};

// The background start (GitHub 95 option B): which system the cells' work should be for this frame while the map is not open, 0 = leave the work as
// it is. The player's system as soon as the player is in it (a game load, a jump or a hole, a launch: docked counts, the base's system); a system
// the map asked for keeps its work until it ends, unless the player has just changed system (that work is then cancelled for the player's).
struct BackgroundIn
{
    bool mapAsked = false;  // the map drove the work within the last moments: it decides
    bool inGame = false;    // in space with a ship, or docked
    uint32_t playerSystem = 0, lastPlayerSystem = 0; // now, and at the last frame this rule saw
    uint32_t workSystem = 0; // the system the work is for now (0 none)
    bool busy = false;       // that work is loading or computing
};
inline uint32_t BackgroundTarget(const BackgroundIn& in)
{
    if (in.mapAsked || !in.inGame || !in.playerSystem || in.playerSystem == in.workSystem)
        return 0;
    if (in.playerSystem != in.lastPlayerSystem || !in.busy)
        return in.playerSystem;
    return 0;
}

// Frame times around a background job, for the log: the mean and the longest of `n` frame intervals in ms.
struct FrameStats
{
    int n = 0;
    double mean = 0, max = 0;
};
inline FrameStats StatsOf(const float* ms, int n)
{
    FrameStats s;
    for (int i = 0; i < n; ++i)
        s.mean += ms[i], s.max = ms[i] > s.max ? ms[i] : s.max;
    s.n = n, s.mean = n ? s.mean / n : 0;
    return s;
}
} // namespace mapcells
