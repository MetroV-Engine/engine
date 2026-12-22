#include <boost/ut.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "LoggerTestSupport.hpp"

using namespace boost::ut;
namespace fs = std::filesystem;

namespace {
    // A fresh, empty directory for one test, removed when the test ends.
    class TempDir {
    public:
        TempDir() {
            static int counter = 0;
            _path = fs::temp_directory_path() / ("metrov_logger_test_" + std::to_string(++counter));
            fs::remove_all(_path);
            fs::create_directories(_path);
        }
        ~TempDir() {
            Log::Logger::closeFile();
            std::error_code ignored;
            fs::remove_all(_path, ignored);
        }
        TempDir(const TempDir&) = delete;
        TempDir& operator=(const TempDir&) = delete;

        const fs::path& path() const { return _path; }

    private:
        fs::path _path;
    };

    std::string readFile(const fs::path& path) {
        std::ifstream in(path, std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::vector<std::string> lines(const std::string& text) {
        std::vector<std::string> result;
        std::istringstream in(text);
        for (std::string line; std::getline(in, line);) {
            result.push_back(line);
        }
        return result;
    }

    // "[12.345][Info][ECS] hi" -> "[Info][ECS] hi", or "" when the time prefix is malformed.
    std::string withoutTime(const std::string& line) {
        if (line.empty() || line[0] != '[') {
            return "";
        }
        const auto close = line.find(']');
        if (close == std::string::npos) {
            return "";
        }
        const std::string time = line.substr(1, close - 1);
        const auto dot = time.find('.');
        const bool digits = std::all_of(time.begin(), time.end(), [](char c) { return c == '.' || (c >= '0' && c <= '9'); });
        if (!digits || dot == std::string::npos || dot == 0 || time.size() - dot - 1 != 3) {
            return "";
        }
        return line.substr(close + 1);
    }

    std::vector<std::string> logFileNames(const fs::path& directory) {
        std::vector<std::string> names;
        for (const auto& entry : fs::directory_iterator(directory)) {
            names.push_back(entry.path().filename().string());
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    void touch(const fs::path& path) {
        // Binary, like the logger: in text mode Windows would write "\r\n".
        std::ofstream(path, std::ios::binary) << "old\n";
    }
}

void run_logger_file_tests() {
    "openFile writes each line with its time, and the console still prints"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        const fs::path file = dir.path() / "run.log";

        expect(Log::Logger::openFile(file) >> fatal);
        Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "entity spawned");
        Log::Logger::send(Log::Section{"Renderer"}, Log::Level::Error, "crash");

        // Read while the file is still open: each line is flushed at once.
        const auto written = lines(readFile(file));
        expect((written.size() == 2_u) >> fatal);
        expect(withoutTime(written[0]) == "[Info][ECS] entity spawned");
        expect(withoutTime(written[1]) == "[Error][Renderer] crash");
        expect(scope.stdoutText() == "[Info][ECS] entity spawned\n");
        expect(scope.stderrText() == "[Error][Renderer] crash\n");
    };

    "a filtered message is not written to the file"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        const fs::path file = dir.path() / "run.log";
        Log::Logger::setMinLevel(Log::Level::Warning);

        expect(Log::Logger::openFile(file) >> fatal);
        Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "hidden");
        Log::Logger::send(Log::Section{"ECS"}, Log::Level::Warning, "shown");

        const auto written = lines(readFile(file));
        expect((written.size() == 1_u) >> fatal);
        expect(withoutTime(written[0]) == "[Warning][ECS] shown");
    };

    "openFile appends to an existing file"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        const fs::path file = dir.path() / "run.log";
        touch(file);

        expect(Log::Logger::openFile(file) >> fatal);
        Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "new");

        const auto written = lines(readFile(file));
        expect((written.size() == 2_u) >> fatal);
        expect(written[0] == "old");
        expect(withoutTime(written[1]) == "[Info][ECS] new");
    };

    "closeFile stops writing to the file"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        const fs::path file = dir.path() / "run.log";

        expect(Log::Logger::openFile(file) >> fatal);
        Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "before");
        Log::Logger::closeFile();
        Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "after");

        const auto written = lines(readFile(file));
        expect((written.size() == 1_u) >> fatal);
        expect(withoutTime(written[0]) == "[Info][ECS] before");
        expect(scope.stdoutText() == "[Info][ECS] before\n[Info][ECS] after\n");
    };

    "opening a second file closes the first"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        const fs::path first = dir.path() / "first.log";
        const fs::path second = dir.path() / "second.log";

        expect(Log::Logger::openFile(first) >> fatal);
        Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "one");
        expect(Log::Logger::openFile(second) >> fatal);
        Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "two");

        expect(lines(readFile(first)).size() == 1_u);
        const auto written = lines(readFile(second));
        expect((written.size() == 1_u) >> fatal);
        expect(withoutTime(written[0]) == "[Info][ECS] two");
    };

    "openFile returns false when the file cannot be opened, and logging goes on"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        // A directory cannot be opened as a file.
        expect(!Log::Logger::openFile(dir.path()));
        expect(nothrow([] { Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "still here"); }));
        expect(scope.stdoutText() == "[Info][ECS] still here\n");
        expect(Log::Logger::snapshot().size() == 1_u);
    };

    "openRunFile creates the directory and a dated file in it"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        const fs::path logs = dir.path() / "nested" / "logs";

        const fs::path file = Log::Logger::openRunFile(logs);
        expect((!file.empty()) >> fatal);
        expect(file.parent_path() == logs);
        // YYYY-MM-DD_HH-MM-SS.log
        const std::string name = file.filename().string();
        expect((name.size() == 23_u) >> fatal);
        expect(name.substr(19) == ".log");
        expect(name[4] == '-' && name[7] == '-' && name[10] == '_' && name[13] == '-' && name[16] == '-');

        Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "hello");
        const auto written = lines(readFile(file));
        expect((written.size() == 1_u) >> fatal);
        expect(withoutTime(written[0]) == "[Info][ECS] hello");
    };

    "openRunFile keeps only the newest run files, and leaves other files alone"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        touch(dir.path() / "2000-01-01_00-00-01.log");
        touch(dir.path() / "2000-01-01_00-00-02.log");
        touch(dir.path() / "2000-01-01_00-00-03.log");
        touch(dir.path() / "notes.log");
        touch(dir.path() / "2000-01-01_00-00-0x.log");  // same length, not a run file
        touch(dir.path() / "readme.txt");

        const fs::path file = Log::Logger::openRunFile(dir.path(), 2);
        expect((!file.empty()) >> fatal);

        const std::vector<std::string> expected{
            "2000-01-01_00-00-03.log", "2000-01-01_00-00-0x.log", file.filename().string(), "notes.log",
            "readme.txt"};
        auto sortedExpected = expected;
        std::sort(sortedExpected.begin(), sortedExpected.end());
        expect(logFileNames(dir.path()) == sortedExpected);
    };

    "openRunFile with keep 0 still keeps the current file"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        touch(dir.path() / "2000-01-01_00-00-01.log");

        const fs::path file = Log::Logger::openRunFile(dir.path(), 0);
        expect((!file.empty()) >> fatal);
        expect(logFileNames(dir.path()) == std::vector<std::string>{file.filename().string()});
    };

    "openRunFile returns an empty path when the directory cannot be created"_test = [] {
        ScopedLoggerTest scope;
        TempDir dir;
        const fs::path blocker = dir.path() / "file";
        touch(blocker);

        expect(Log::Logger::openRunFile(blocker / "logs").empty());
        expect(nothrow([] { Log::Logger::send(Log::Section{"ECS"}, Log::Level::Info, "still here"); }));
        expect(scope.stdoutText() == "[Info][ECS] still here\n");
    };
}
