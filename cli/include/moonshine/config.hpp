// moonshine/config.hpp
//
// Command-line contract (DESIGN.md sections 5.2 - 5.6).
#pragma once

#include <string>
#include <vector>

#include "moonshine/error.hpp"
#include "moonshine/result.hpp"

namespace moonshine {

enum class Command {
    Help,
    Version,
    Devices,
    Permission,
    Backends,
    ModelsList,
    ModelsInfo,
    ModelsValidate,
    Check,
    Transcribe,
    Serve,
    Doctor,
};

enum class LogLevel { Error, Warn, Info, Debug };

struct Config {
    Command command = Command::Help;

    bool verbose = false;
    bool json = false;
    LogLevel log_level = LogLevel::Warn;

    std::string model;      // --model PATH
    std::string model_id;   // --model-id
    std::string model_type = "auto";
    std::string encoder;
    std::string decoder;
    std::string tokens;
    std::string language;
    std::string backend = "cpu";
    int threads = 2;
    bool debug = false;

    std::string source = "mic";
    std::string input;
    std::string device = "default";
    int sample_rate = 0;
    int channels = 0;
    int chunk_ms = 100;
    std::string vad = "energy";
    double vad_threshold_db = -45.0;
    int vad_hangover_ms = 600;
    int pre_roll_ms = 300;
    int min_utterance_ms = 200;
    int max_utterance_ms = 20000;
    int max_queue_ms = 5000;
    std::string timestamps = "none";
    int partial_interval_ms = 0;
    int stats_interval_ms = 0;

    std::string format = "jsonl";
    std::string output;
    std::string cache_dir;
    bool offline = true;
    bool overwrite = false;
    bool no_progress = false;

    std::string registry;  // --registry PATH
    bool permission_request = false;
};

Result<Config, Error> ParseConfig(int argc, const char *const *argv);

const char *CommandName(Command command);

std::string HelpText();
std::string UsageText();

}  // namespace moonshine
