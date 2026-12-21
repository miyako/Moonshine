#include "moonshine/jsonl_reader.hpp"

#include <chrono>
#include <iostream>
#include <string>

namespace moonshine {
namespace {
constexpr size_t kMaxQueuedLines = 256;
constexpr size_t kMaxLineLength = 1u << 20;  // 1 MiB per command line
}

JsonlReader::JsonlReader() = default;

JsonlReader::~JsonlReader() { Stop(); }

void JsonlReader::Start() {
    if (thread_.joinable()) return;
    thread_ = std::thread([this] { Loop(); });
}

void JsonlReader::Loop() {
    std::string line;
    std::ios::sync_with_stdio(false);
    while (true) {
        if (!std::getline(std::cin, line)) break;
        if (line.size() > kMaxLineLength) {
            // Oversized input is reported as a single invalid protocol line,
            // never buffered without bound.
            line.resize(kMaxLineLength);
            line += " [truncated]";
        }
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            while (lines_.size() >= kMaxQueuedLines && !stop_) {
                // Back-pressure: wait until the consumer drains one line.
                has_line_.wait_for(lock, std::chrono::milliseconds(50));
            }
            if (stop_) break;
            lines_.push_back(line);
        }
        has_line_.notify_all();
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }
    has_line_.notify_all();
}

bool JsonlReader::Pop(std::string *line) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (lines_.empty()) return false;
    *line = std::move(lines_.front());
    lines_.pop_front();
    has_line_.notify_all();
    return true;
}

bool JsonlReader::closed() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return closed_ && lines_.empty();
}

void JsonlReader::Stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    has_line_.notify_all();
    if (thread_.joinable()) thread_.detach();
}

}  // namespace moonshine
