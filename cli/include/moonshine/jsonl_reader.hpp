// moonshine/jsonl_reader.hpp
//
// Buffered stdin reader that tolerates arbitrary fragments and delivers
// complete LF-terminated lines to a bounded queue (DESIGN.md 11.2).
#pragma once

#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

namespace moonshine {

class JsonlReader {
public:
    JsonlReader();
    ~JsonlReader();

    void Start();
    void Stop();

    // Pops one line. Returns false when the stream is closed and drained.
    bool Pop(std::string *line);

    bool closed() const;

private:
    void Loop();

    std::thread thread_;
    mutable std::mutex mutex_;
    std::condition_variable has_line_;
    std::deque<std::string> lines_;
    bool closed_ = false;
    bool stop_ = false;
};

}  // namespace moonshine
