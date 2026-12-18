#pragma once

#include <iostream>
#include <sstream>
#include <string>

// Captures what is written to std::cerr while it is alive.
class CaptureCerr {
    public:
        CaptureCerr() : _previous(std::cerr.rdbuf(_buffer.rdbuf())) {}
        ~CaptureCerr() { std::cerr.rdbuf(_previous); }

        CaptureCerr(const CaptureCerr&) = delete;
        CaptureCerr& operator=(const CaptureCerr&) = delete;

        std::string text() const { return _buffer.str(); }

        // Number of times `part` appears in the captured text.
        std::size_t count(const std::string& part) const {
            const std::string all = text();
            std::size_t found = 0;
            for (std::size_t at = all.find(part); at != std::string::npos; at = all.find(part, at + part.size()))
                ++found;
            return found;
        }

    private:
        std::ostringstream _buffer;
        std::streambuf* _previous;
};
