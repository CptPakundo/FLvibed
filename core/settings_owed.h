// FLvibed - what the player kept and the disk has not taken (a file read-only, held open, no rights): owed, by key, the newest value
// wins, and tried again until it is written: at the next save, as the options page is left and once at the game's normal exit
// (core\host\fixes.cpp). One store, in the settings bus (core\settings_bus.h Owe, SaveOwed); the options page names its files.
// A section with owners on the bus is owed as a whole: they hold its newest values and write them. A row no module owns now (its
// module is off) is owed with its value, for its file.
#pragma once
#include "settings.h"

namespace settings
{
class OwedWrites
{
  public:
    void Section(const std::string& section) { rows_[section] = {section, "", "", "", false}; }
    // (`value` null: the key leaves the file)
    void Row(const std::string& ini, const std::string& section, const std::string& key, const char* value)
    {
        rows_[section + "." + key] = {section, key, ini, value ? value : "", !value};
    }
    void Paid(const std::string& section) { rows_.erase(section); }

    // A row owed with its value; "" for one that leaves the file.
    bool Holds(const std::string& section, const std::string& key, std::string& value) const
    {
        const auto at = rows_.find(section + "." + key);
        if (at != rows_.end())
            value = at->second.value;
        return at != rows_.end();
    }
    // The section of the i-th thing owed, or null.
    const char* At(int i) const
    {
        for (const auto& r : rows_)
            if (i-- == 0)
                return r.second.section.c_str();
        return nullptr;
    }

    // All of it tried again, one write a file; what is written is owed no more. `save`(section): its owners write it, false when one
    // could not. `say`(line): a failure's line for the log. True: nothing is owed.
    template <class Save, class Say> bool Pay(const Save& save, const Say& say)
    {
        const std::map<std::string, One> all = rows_;
        std::map<std::string, iniwrite::Edit> files;
        for (const auto& r : all)
        {
            const One& one = r.second;
            if (one.key.empty())
            {
                if (save(one.section.c_str()))
                    rows_.erase(r.first);
                continue;
            }
            iniwrite::Edit& edit = files.try_emplace(one.ini, one.ini).first->second;
            if (one.gone)
                edit.Remove(one.section, one.key);
            else
                edit.Set(one.section, one.key, one.value);
        }
        const auto tell = [&say](const char* fmt, const char* why)
        {
            char line[600];
            _snprintf_s(line, _TRUNCATE, fmt, why);
            say(line);
        };
        for (auto& f : files)
            if (Commit(f.second, tell))
                for (const auto& r : all)
                    if (r.second.ini == f.first)
                        rows_.erase(r.first);
        return rows_.empty();
    }

  private:
    struct One
    {
        std::string section, key, ini, value; // (no key: the section, through its owners)
        bool gone = false;
    };
    std::map<std::string, One> rows_; // by "section" or "section.key"
};
} // namespace settings
