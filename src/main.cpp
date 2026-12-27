#include "app.h"
#include "core/json_reader.h"
#include "core/log.h"
#include "platform/files.h"

#include <charconv>
#include <cstdlib>
#include <exception>
#include <format>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

// --frames <n>          exit after n frames
// --screenshot <file>   save the last of those frames as a PNG
ns::RunOptions parseArguments(int argc, char** argv) {
    ns::RunOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view name = argv[i];
        if ((name != "--frames" && name != "--screenshot") || i + 1 >= argc) {
            throw std::runtime_error(std::format("Unknown or incomplete argument: {}", name));
        }
        const std::string_view value = argv[++i];
        if (name == "--screenshot") {
            options.screenshot = value;
            continue;
        }
        int frames = 0;
        const auto [end, error] =
            std::from_chars(value.data(), value.data() + value.size(), frames);
        if (error != std::errc() || end != value.data() + value.size() || frames <= 0) {
            throw std::runtime_error("--frames needs a positive whole number");
        }
        options.maxFrames = frames;
    }
    if (options.screenshot && !options.maxFrames) {
        throw std::runtime_error("--screenshot needs --frames");
    }
    return options;
}

std::filesystem::path locateProjectRoot() {
    if (auto root = ns::platform::findProjectRoot(std::filesystem::current_path())) {
        return *root;
    }
    if (auto root = ns::platform::findProjectRoot(ns::platform::executableDirectory())) {
        return *root;
    }
    throw std::runtime_error("Could not find the data/ and shaders/ folders");
}

} // namespace

int main(int argc, char** argv) {
    ns::core::Logger log(&std::cout);
    try {
        const ns::RunOptions options = parseArguments(argc, argv);
        const std::filesystem::path root = locateProjectRoot();
        if (!log.openFile(root / "logs" / "nightshift.log")) {
            log.warn("Could not open logs/nightshift.log, logging to the console only");
        }
        log.info("NIGHTSHIFT starting");

        std::vector<std::string> warnings;
        const auto json = ns::core::loadJsonFile(root / "data" / "app.json");
        const auto config = ns::game::parseAppConfig(json, "data/app.json", warnings);
        for (const std::string& warning : warnings) {
            log.warn("{}", warning);
        }

        ns::App app(log, config, root);
        const int result = app.run(options);
        log.info("NIGHTSHIFT closing");
        return result;
    } catch (const std::exception& e) {
        log.error("Fatal: {}", e.what());
        return EXIT_FAILURE;
    }
}
