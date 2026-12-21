// moonshine/cli.hpp
//
// Command dispatcher. Each command is implemented independently of the 4D
// component so the CLI can be tested on its own.
#pragma once

#include "moonshine/config.hpp"
#include "moonshine/error.hpp"

namespace moonshine {

// Runs one command and returns the process exit status (DESIGN.md 5.8).
int RunCommand(const Config &config);

int RunVersion(const Config &config);
int RunDevices(const Config &config);
int RunPermission(const Config &config);
int RunBackends(const Config &config);
int RunModels(const Config &config);
int RunCheck(const Config &config);
int RunTranscribe(const Config &config);
int RunServe(const Config &config);
int RunDoctor(const Config &config);

}  // namespace moonshine
