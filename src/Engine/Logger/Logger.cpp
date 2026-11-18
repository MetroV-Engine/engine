#include "Engine/Logger/Logger.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <mutex>
#include <system_error>

// The logger with logging on. Builds without ENGINE_LOG_ENABLED compile
// LoggerDisabled.cpp instead; CMake picks one of the two.
#ifndef ENGINE_LOG_ENABLED
#error "Logger.cpp needs ENGINE_LOG_ENABLED; compile LoggerDisabled.cpp instead"
#endif

namespace Log {
    namespace {
        constexpr std::size_t kDefaultCapacity = 1024;

        // Indexed by Level, in declaration order.
        constexpr std::string_view kLevelNames[] = {"Debug", "Info", "Success", "Warning", "Error"};

        // "[Level][Section] message\n", built whole so it can be written in one call.
        std::string formatLine(Section section, Level level, std::string_view message) {
            const std::string_view name = kLevelNames[static_cast<int>(level)];
            std::string line;
            line.reserve(name.size() + section.name.size() + message.size() + 5);
            line += '[';
            line += name;
            line += "][";
            line += section.name;
            line += "] ";
            line += message;
            line += '\n';
            return line;
        }

        // "[12.345]": seconds since the logger was first used, prefixed to file lines.
        std::string formatTime(std::chrono::steady_clock::duration timestamp) {
            const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(timestamp).count();
            char text[32];
            std::snprintf(text, sizeof(text), "[%lld.%03lld]", static_cast<long long>(millis / 1000),
                          static_cast<long long>(millis % 1000));
            return text;
        }

        // "YYYY-MM-DD_HH-MM-SS.log" for the current UTC time. Sorting these names sorts them by date.
        std::string runFileName() {
            using namespace std::chrono;
            const auto now = floor<seconds>(system_clock::now());
            const auto day = floor<days>(now);
            const year_month_day date{day};
            const hh_mm_ss time{now - day};
            char name[64];
            std::snprintf(name, sizeof(name), "%04d-%02u-%02u_%02d-%02d-%02d.log", static_cast<int>(date.year()),
                          static_cast<unsigned>(date.month()), static_cast<unsigned>(date.day()),
                          static_cast<int>(time.hours().count()), static_cast<int>(time.minutes().count()),
                          static_cast<int>(time.seconds().count()));
            return name;
        }

        // True for names made by runFileName, so openRunFile only ever deletes its own files.
        bool isRunFileName(const std::string& name) {
            constexpr std::string_view pattern = "0000-00-00_00-00-00.log";
            if (name.size() != pattern.size()) {
                return false;
            }
            for (std::size_t i = 0; i < pattern.size(); ++i) {
                const bool matches = pattern[i] == '0' ? (name[i] >= '0' && name[i] <= '9') : name[i] == pattern[i];
                if (!matches) {
                    return false;
                }
            }
            return true;
        }

        struct State {
            std::mutex mutex;        // guards the buffer
            std::mutex outputMutex;  // keeps each printed line whole, guards file
            std::ofstream file;      // open when a log file is set
            std::vector<Entry> ring = std::vector<Entry>(kDefaultCapacity);
            std::size_t head = 0;     // next slot to write
            std::size_t count = 0;    // stored entries, at most ring.size()
            std::size_t dropped = 0;  // entries overwritten since the last clear
            std::atomic<Level> minLevel{Level::Debug};
            std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        };

        // Created on first use and never destroyed, on purpose: a global
        // destructor may still log after main returns, after every other
        // static is gone. Leak checkers see it as still reachable.
        State& state() {
            static State* const instance = new State;
            return *instance;
        }
    }

    void Logger::send(Section section, Level level, std::string_view message) {
        if (!isEnabled(level)) {
            return;
        }
        // Nothing may escape: a message or line that cannot be built or written is dropped.
        try {
            State& s = state();
            // Built before any lock: if a copy fails, the buffer has not been touched.
            Entry entry{std::chrono::steady_clock::now() - s.start, level,
                        std::string(section.name), std::string(message)};
            const std::string line = formatLine(section, level, message);
            const std::string time = formatTime(entry.timestamp);
            {
                std::lock_guard lock(s.mutex);
                s.ring[s.head] = std::move(entry);
                s.head = (s.head + 1) % s.ring.size();
                if (s.count == s.ring.size()) {
                    ++s.dropped;
                } else {
                    ++s.count;
                }
            }

            std::ostream& out = level >= Level::Warning ? std::cerr : std::cout;
            std::lock_guard outputLock(s.outputMutex);
            // Flushed at once, so the last lines before a crash reach a pipe or file.
            // Each output has its own try: a console that fails does not stop the file.
            try {
                out << line << std::flush;
            } catch (...) {
            }
            if (s.file.is_open()) {
                s.file << time << line << std::flush;
            }
        } catch (...) {
        }
    }

    bool Logger::isEnabled(Level level) {
        return level >= state().minLevel.load(std::memory_order_relaxed);
    }

    void Logger::setMinLevel(Level level) {
        state().minLevel.store(level, std::memory_order_relaxed);
    }

    void Logger::setCapacity(std::size_t entries) {
        // Allocated before the lock: an impossible size throws with the buffer untouched.
        std::vector<Entry> fresh(entries == 0 ? 1 : entries);
        State& s = state();
        std::lock_guard lock(s.mutex);
        s.ring.swap(fresh);
        s.head = 0;
        s.count = 0;
        s.dropped = 0;
    }

    std::size_t Logger::droppedCount() {
        State& s = state();
        std::lock_guard lock(s.mutex);
        return s.dropped;
    }

    std::vector<Entry> Logger::snapshot() {
        State& s = state();
        std::lock_guard lock(s.mutex);
        std::vector<Entry> entries;
        entries.reserve(s.count);
        const std::size_t oldest = (s.head + s.ring.size() - s.count) % s.ring.size();
        for (std::size_t i = 0; i < s.count; ++i) {
            entries.push_back(s.ring[(oldest + i) % s.ring.size()]);
        }
        return entries;
    }

    void Logger::clear() {
        State& s = state();
        std::lock_guard lock(s.mutex);
        s.head = 0;
        s.count = 0;
        s.dropped = 0;
    }

    bool Logger::openFile(const std::filesystem::path& path) {
        try {
            State& s = state();
            std::lock_guard lock(s.outputMutex);
            s.file.close();
            s.file.clear();
            s.file.open(path, std::ios::out | std::ios::app | std::ios::binary);
            return s.file.is_open();
        } catch (...) {
            return false;
        }
    }

    std::filesystem::path Logger::openRunFile(const std::filesystem::path& directory, std::size_t keep) {
        namespace fs = std::filesystem;
        try {
            std::error_code error;
            fs::create_directories(directory, error);
            if (error) {
                return {};
            }
            const std::string name = runFileName();
            const fs::path path = directory / name;
            if (!openFile(path)) {
                return {};
            }

            // Oldest first, without the new file: it is always kept.
            std::vector<std::string> older;
            for (fs::directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
                const std::string other = it->path().filename().string();
                std::error_code statError;  // an unreadable entry is skipped, not the whole listing
                if (other != name && isRunFileName(other) && it->is_regular_file(statError)) {
                    older.push_back(other);
                }
            }
            std::sort(older.begin(), older.end());
            const std::size_t olderToKeep = (keep == 0 ? 1 : keep) - 1;
            for (std::size_t i = 0; i + olderToKeep < older.size(); ++i) {
                fs::remove(directory / older[i], error);
            }
            return path;
        } catch (...) {
            return {};
        }
    }

    void Logger::closeFile() {
        State& s = state();
        std::lock_guard lock(s.outputMutex);
        s.file.close();
    }
}
