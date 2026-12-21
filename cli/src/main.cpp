// moonshine-cli entry point (DESIGN.md sections 5 and 11).
#include <cstdio>
#include <cstring>
#include <exception>
#include <iostream>
#include <string>

#include "moonshine/cli.hpp"
#include "moonshine/config.hpp"
#include "moonshine/error.hpp"
#include "moonshine/jsonl_writer.hpp"
#include "moonshine/platform.hpp"
#include "moonshine/version.hpp"

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>

namespace {

// The CLI protocol is LF-framed on every platform: JSON Lines consumers split on
// "\n" and compare exact bytes, so a text-mode stdout would emit CRLF on Windows
// and break the contract vectors and the 4D adapter's line handling.
void UseBinaryStreams() {
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
}

}  // namespace
#else
namespace {

void UseBinaryStreams() {}

}  // namespace
#endif

int main(int argc, char **argv) {
    using namespace moonshine;

    UseBinaryStreams();

    auto config = ParseConfig(argc, argv);
    if (!config.ok()) {
        const Error &error = config.error();
        std::cerr << "{\"protocol\":" << kProtocolVersion
                  << ",\"kind\":\"error\",\"error\":{\"code\":\""
                  << ErrorCodeName(error.code) << "\",\"message\":";
        std::cerr << JsonString(error.message);
        if (!error.details.empty()) {
            std::cerr << ",\"details\":" << JsonString(error.details);
        }
        std::cerr << "}}\n";
        std::cerr.flush();
        return ExitCodeFor(error.code);
    }

    try {
        return RunCommand(config.value());
    } catch (const std::exception &error) {
        std::cerr << "{\"protocol\":" << kProtocolVersion
                  << ",\"kind\":\"error\",\"error\":{\"code\":\"internal_error\""
                  << ",\"message\":" << JsonString(error.what()) << "}}\n";
        std::cerr.flush();
        return 1;
    } catch (...) {
        std::cerr << "{\"protocol\":" << kProtocolVersion
                  << ",\"kind\":\"error\",\"error\":{\"code\":\"internal_error\""
                  << ",\"message\":\"unexpected failure\"}}\n";
        std::cerr.flush();
        return 1;
    }
}
