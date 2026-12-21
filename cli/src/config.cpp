#include "moonshine/config.hpp"

#include <cstdlib>
#include <string>
#include <vector>

#include "moonshine/version.hpp"

namespace moonshine {
namespace {

bool NeedsValue(const std::string &name);
bool IsBooleanFlag(const std::string &name);

struct Argument {
    std::string name;
    std::string value;
    bool has_value = false;
};

std::vector<Argument> Tokenize(int argc, const char *const *argv, size_t start,
                               Error *error) {
    std::vector<Argument> arguments;
    for (int i = static_cast<int>(start); i < argc; ++i) {
        std::string token = argv[i];
        if (token.rfind("--", 0) != 0) {
            *error = MakeError(ErrorCode::InvalidArguments,
                               "unexpected positional argument: " + token);
            return {};
        }
        Argument argument;
        const size_t equals = token.find('=');
        if (equals != std::string::npos) {
            argument.name = token.substr(2, equals - 2);
            argument.value = token.substr(equals + 1);
            argument.has_value = true;
        } else {
            argument.name = token.substr(2);
            if (!NeedsValue(argument.name) && !IsBooleanFlag(argument.name)) {
                *error = MakeError(ErrorCode::InvalidArguments,
                                   "unknown option: --" + argument.name +
                                       "\n" + UsageText());
                return {};
            }
            if (NeedsValue(argument.name)) {
                if (i + 1 >= argc) {
                    *error = MakeError(ErrorCode::InvalidArguments,
                                       "option --" + argument.name +
                                           " requires a value");
                    return {};
                }
                argument.value = argv[++i];
                argument.has_value = true;
            }
        }
        arguments.push_back(std::move(argument));
    }
    return arguments;
}

bool NeedsValue(const std::string &name) {
    static const char *kWithValue[] = {
        "model",        "model-id",     "model-type",  "registry",
        "encoder",      "decoder",      "tokens",      "language",
        "backend",      "threads",      "log-level",   "source",
        "input",        "device",       "sample-rate", "channels",
        "chunk-ms",     "vad",          "vad-threshold-db",
        "vad-hangover-ms", "pre-roll-ms", "min-utterance-ms",
        "max-utterance-ms", "max-queue-ms", "timestamps",
        "partial-interval-ms", "stats-interval-ms", "format",
        "output",       "cache-dir"};
    for (const char *candidate : kWithValue) {
        if (name == candidate) return true;
    }
    return false;
}

bool IsBooleanFlag(const std::string &name) {
    static const char *kFlags[] = {"verbose", "json",   "debug",
                                   "offline", "overwrite", "no-progress",
                                   "request", "help"};
    for (const char *candidate : kFlags) {
        if (name == candidate) return true;
    }
    return false;
}

bool ParseInt(const std::string &value, int *out) {
    if (value.empty()) return false;
    char *end = nullptr;
    const long parsed = std::strtol(value.c_str(), &end, 10);
    if (end == nullptr || *end != '\0') return false;
    if (parsed < -1000000 || parsed > 1000000) return false;
    *out = static_cast<int>(parsed);
    return true;
}

bool ParseDouble(const std::string &value, double *out) {
    if (value.empty()) return false;
    char *end = nullptr;
    const double parsed = std::strtod(value.c_str(), &end);
    if (end == nullptr || *end != '\0') return false;
    *out = parsed;
    return true;
}

Error RangeError(const std::string &field, const std::string &value,
                 const std::string &range) {
    return MakeError(ErrorCode::InvalidArguments,
                     "invalid value for --" + field + ": " + value,
                     "expected " + range);
}

}  // namespace

const char *CommandName(Command command) {
    switch (command) {
        case Command::Help:
            return "help";
        case Command::Version:
            return "version";
        case Command::Devices:
            return "devices";
        case Command::Permission:
            return "permission";
        case Command::Backends:
            return "backends";
        case Command::ModelsList:
            return "models list";
        case Command::ModelsInfo:
            return "models info";
        case Command::ModelsValidate:
            return "models validate";
        case Command::Check:
            return "check";
        case Command::Transcribe:
            return "transcribe";
        case Command::Serve:
            return "serve";
        case Command::Doctor:
            return "doctor";
    }
    return "unknown";
}

std::string UsageText() {
    return "usage: moonshine-cli <command> [options]\n"
           "\n"
           "commands:\n"
           "  transcribe --model DIR --input FILE [options]\n"
           "  serve --model DIR [options]\n"
           "  check --model DIR\n"
           "  models list | info --model DIR | validate --model DIR\n"
           "  devices\n"
           "  permission [--request]\n"
           "  backends\n"
           "  doctor\n"
           "  --version\n"
           "  --help\n";
}

std::string HelpText() {
    return UsageText() +
           "\nglobal options:\n"
           "  --verbose               increase diagnostic output on stderr\n"
           "  --json                  emit one JSON document instead of text\n"
           "  --log-level error|warn|info|debug\n"
           "  --registry PATH         model registry to resolve --model-id\n"
           "\n"
           "model options:\n"
           "  --model DIR             model directory containing model.json\n"
           "  --model-id ID           registry entry to use\n"
           "  --model-type NAME       expected model family (default: auto)\n"
           "  --encoder PATH          override the encoder model path\n"
           "  --decoder PATH          override the merged decoder path\n"
           "  --tokens PATH           override the tokens path\n"
           "  --language CODE         expected language, e.g. en\n"
           "  --backend cpu|coreml|auto\n"
           "  --threads N             inference threads (1..32, default 2)\n"
           "  --debug                 enable engine diagnostics\n"
           "\n"
           "audio options:\n"
           "  --source mic|file       audio source (default: mic)\n"
           "  --input FILE            WAV file for transcribe\n"
           "  --device ID|default     capture device\n"
           "  --sample-rate HZ        capture sample rate (8000..192000)\n"
           "  --channels N            capture channels (1..8)\n"
           "  --chunk-ms N            processing chunk (20..1000, default 100)\n"
           "  --vad energy|off        voice activity detection (default: energy)\n"
           "  --vad-threshold-db DB   VAD threshold (-100..0, default -45)\n"
           "  --vad-hangover-ms N     silence before an utterance ends (600)\n"
           "  --pre-roll-ms N         audio kept before speech starts (300)\n"
           "  --min-utterance-ms N    shortest accepted utterance (200)\n"
           "  --max-utterance-ms N    forced boundary (20000)\n"
           "  --max-queue-ms N        buffered audio bound (5000)\n"
           "  --timestamps none|segment|word   (segment only at protocol 1)\n"
           "  --partial-interval-ms N  reserved; partial results are unsupported\n"
           "  --stats-interval-ms N   emit stats events periodically\n"
           "\n"
           "runtime options:\n"
           "  --format jsonl|json|text  output format for transcribe\n"
           "  --output PATH           write results to a file (not logs)\n"
           "  --cache-dir PATH        reserved; models are never downloaded\n"
           "  --offline               refuse network access (always on)\n"
           "  --overwrite             truncate --output instead of appending\n"
           "  --no-progress           suppress progress events\n"
           "\n"
           "exit codes:\n"
           "  0 success, 2 invalid arguments, 3 model error, 4 audio error,\n"
           "  5 inference error, 6 protocol error, 7 output error, 1 internal\n";
}

Result<Config, Error> ParseConfig(int argc, const char *const *argv) {
    Config config;
    if (argc < 2) {
        return MakeError(ErrorCode::InvalidArguments,
                         "no command given\n" + UsageText());
    }

    const std::string first = argv[1];
    size_t index = 2;
    if (first == "--help" || first == "-h" || first == "help") {
        config.command = Command::Help;
        return config;
    }
    if (first == "--version") {
        config.command = Command::Version;
    } else if (first == "devices") {
        config.command = Command::Devices;
    } else if (first == "permission") {
        config.command = Command::Permission;
    } else if (first == "backends") {
        config.command = Command::Backends;
    } else if (first == "check") {
        config.command = Command::Check;
    } else if (first == "transcribe") {
        config.command = Command::Transcribe;
    } else if (first == "serve") {
        config.command = Command::Serve;
    } else if (first == "doctor") {
        config.command = Command::Doctor;
    } else if (first == "models") {
        if (argc < 3) {
            return MakeError(ErrorCode::InvalidArguments,
                             "models requires a subcommand: list, info, validate\n" +
                                 UsageText());
        }
        const std::string sub = argv[2];
        index = 3;
        if (sub == "list") {
            config.command = Command::ModelsList;
        } else if (sub == "info") {
            config.command = Command::ModelsInfo;
        } else if (sub == "validate") {
            config.command = Command::ModelsValidate;
        } else {
            return MakeError(ErrorCode::InvalidArguments,
                             "unknown models subcommand: " + sub,
                             "accepted: list, info, validate");
        }
    } else {
        return MakeError(ErrorCode::InvalidArguments,
                         "unknown command: " + first + "\n" + UsageText());
    }

    Error error;
    const std::vector<Argument> arguments = Tokenize(argc, argv, index, &error);
    if (!error.message.empty()) return error;

    for (const Argument &argument : arguments) {
        if (!NeedsValue(argument.name) && argument.has_value) {
            return MakeError(ErrorCode::InvalidArguments,
                             "option --" + argument.name +
                                 " does not take a value");
        }
        if (NeedsValue(argument.name) && !argument.has_value) {
            return MakeError(ErrorCode::InvalidArguments,
                             "option --" + argument.name +
                                 " requires a value");
        }
        const std::string &name = argument.name;
        const std::string &value = argument.value;

        auto read_int = [&](int *target, const char *range) -> Result<void, Error> {
            if (!ParseInt(value, target)) {
                return RangeError(name, value, range);
            }
            return Ok();
        };

        if (name == "verbose") {
            config.verbose = true;
            config.log_level = LogLevel::Debug;
        } else if (name == "json") {
            config.json = true;
        } else if (name == "log-level") {
            if (value == "error") {
                config.log_level = LogLevel::Error;
            } else if (value == "warn") {
                config.log_level = LogLevel::Warn;
            } else if (value == "info") {
                config.log_level = LogLevel::Info;
            } else if (value == "debug") {
                config.log_level = LogLevel::Debug;
            } else {
                return RangeError(name, value, "error, warn, info or debug");
            }
        } else if (name == "registry") {
            config.registry = value;
        } else if (name == "model") {
            config.model = value;
        } else if (name == "model-id") {
            config.model_id = value;
        } else if (name == "model-type") {
            config.model_type = value;
        } else if (name == "encoder") {
            config.encoder = value;
        } else if (name == "decoder") {
            config.decoder = value;
        } else if (name == "tokens") {
            config.tokens = value;
        } else if (name == "language") {
            config.language = value;
        } else if (name == "backend") {
            if (value != "cpu" && value != "coreml" && value != "auto") {
                return RangeError(name, value, "cpu, coreml or auto");
            }
            config.backend = value;
        } else if (name == "threads") {
            auto result = read_int(&config.threads, "an integer in 1..32");
            if (!result.ok()) return result.error();
            if (config.threads < 1 || config.threads > 32) {
                return RangeError(name, value, "an integer in 1..32");
            }
        } else if (name == "debug") {
            config.debug = true;
        } else if (name == "source") {
            if (value != "mic" && value != "file") {
                return RangeError(name, value, "mic or file");
            }
            config.source = value;
        } else if (name == "input") {
            config.input = value;
        } else if (name == "device") {
            config.device = value;
        } else if (name == "sample-rate") {
            auto result = read_int(&config.sample_rate, "an integer in 8000..192000");
            if (!result.ok()) return result.error();
            if (config.sample_rate < 8000 || config.sample_rate > 192000) {
                return RangeError(name, value, "an integer in 8000..192000");
            }
        } else if (name == "channels") {
            auto result = read_int(&config.channels, "an integer in 1..8");
            if (!result.ok()) return result.error();
            if (config.channels < 1 || config.channels > 8) {
                return RangeError(name, value, "an integer in 1..8");
            }
        } else if (name == "chunk-ms") {
            auto result = read_int(&config.chunk_ms, "an integer in 20..1000");
            if (!result.ok()) return result.error();
            if (config.chunk_ms < 20 || config.chunk_ms > 1000) {
                return RangeError(name, value, "an integer in 20..1000");
            }
        } else if (name == "vad") {
            if (value != "energy" && value != "off") {
                return RangeError(name, value, "energy or off");
            }
            config.vad = value;
        } else if (name == "vad-threshold-db") {
            if (!ParseDouble(value, &config.vad_threshold_db)) {
                return RangeError(name, value, "a number in -100..0");
            }
            if (config.vad_threshold_db < -100.0 ||
                config.vad_threshold_db > 0.0) {
                return RangeError(name, value, "a number in -100..0");
            }
        } else if (name == "vad-hangover-ms") {
            auto result = read_int(&config.vad_hangover_ms,
                                   "an integer in 0..5000");
            if (!result.ok()) return result.error();
            if (config.vad_hangover_ms < 0 || config.vad_hangover_ms > 5000) {
                return RangeError(name, value, "an integer in 0..5000");
            }
        } else if (name == "pre-roll-ms") {
            auto result = read_int(&config.pre_roll_ms, "an integer in 0..2000");
            if (!result.ok()) return result.error();
            if (config.pre_roll_ms < 0 || config.pre_roll_ms > 2000) {
                return RangeError(name, value, "an integer in 0..2000");
            }
        } else if (name == "min-utterance-ms") {
            auto result = read_int(&config.min_utterance_ms,
                                   "an integer in 100..5000");
            if (!result.ok()) return result.error();
            if (config.min_utterance_ms < 100 || config.min_utterance_ms > 5000) {
                return RangeError(name, value, "an integer in 100..5000");
            }
        } else if (name == "max-utterance-ms") {
            auto result = read_int(&config.max_utterance_ms,
                                   "an integer in 1000..120000");
            if (!result.ok()) return result.error();
            if (config.max_utterance_ms < 1000 ||
                config.max_utterance_ms > 120000) {
                return RangeError(name, value, "an integer in 1000..120000");
            }
        } else if (name == "max-queue-ms") {
            auto result = read_int(&config.max_queue_ms,
                                   "an integer in 0..60000");
            if (!result.ok()) return result.error();
            if (config.max_queue_ms < 0 || config.max_queue_ms > 60000) {
                return RangeError(name, value, "an integer in 0..60000");
            }
        } else if (name == "timestamps") {
            if (value != "none" && value != "segment" && value != "word") {
                return RangeError(name, value, "none, segment or word");
            }
            config.timestamps = value;
        } else if (name == "partial-interval-ms") {
            auto result = read_int(&config.partial_interval_ms,
                                   "0 or an integer in 200..10000");
            if (!result.ok()) return result.error();
            if (config.partial_interval_ms != 0 &&
                (config.partial_interval_ms < 200 ||
                 config.partial_interval_ms > 10000)) {
                return RangeError(name, value, "0 or an integer in 200..10000");
            }
        } else if (name == "stats-interval-ms") {
            auto result = read_int(&config.stats_interval_ms,
                                   "an integer in 0..60000");
            if (!result.ok()) return result.error();
            if (config.stats_interval_ms < 0 ||
                config.stats_interval_ms > 60000) {
                return RangeError(name, value, "an integer in 0..60000");
            }
        } else if (name == "format") {
            if (value != "jsonl" && value != "json" && value != "text") {
                return RangeError(name, value, "jsonl, json or text");
            }
            config.format = value;
        } else if (name == "output") {
            config.output = value;
        } else if (name == "cache-dir") {
            config.cache_dir = value;
        } else if (name == "offline") {
            config.offline = true;
        } else if (name == "overwrite") {
            config.overwrite = true;
        } else if (name == "no-progress") {
            config.no_progress = true;
        } else if (name == "request") {
            config.permission_request = true;
        } else if (name == "help") {
            config.command = Command::Help;
            return config;
        } else {
            return MakeError(ErrorCode::InvalidArguments,
                             "unknown option: --" + name + "\n" + UsageText());
        }
    }

    if (config.min_utterance_ms >= config.max_utterance_ms) {
        return MakeError(
            ErrorCode::InvalidArguments,
            "--min-utterance-ms must be smaller than --max-utterance-ms");
    }
    if (config.timestamps == "word") {
        return MakeError(ErrorCode::UnsupportedCapability,
                         "word timestamps are not supported by the "
                         "sherpa-onnx Moonshine v2 adapter");
    }
    if (config.partial_interval_ms != 0) {
        return MakeError(ErrorCode::UnsupportedCapability,
                         "partial results are not supported by the "
                         "sherpa-onnx Moonshine v2 adapter");
    }

    const bool needs_model = config.command == Command::Transcribe ||
                             config.command == Command::Serve ||
                             config.command == Command::Check ||
                             config.command == Command::ModelsInfo ||
                             config.command == Command::ModelsValidate;
    if (needs_model && config.model.empty() && config.model_id.empty()) {
        return MakeError(ErrorCode::InvalidArguments,
                         "a model is required: pass --model PATH");
    }
    if (config.command == Command::Transcribe) {
        if (config.source == "file" && config.input.empty()) {
            return MakeError(ErrorCode::InvalidArguments,
                             "--source file requires --input FILE");
        }
        if (config.source == "mic" && config.input.empty()) {
            config.input.clear();
        }
    }
    if (config.command == Command::Serve && config.source == "file" &&
        config.input.empty()) {
        return MakeError(ErrorCode::InvalidArguments,
                         "--source file requires --input FILE");
    }

    return config;
}

}  // namespace moonshine
