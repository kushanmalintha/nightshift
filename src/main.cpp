#include "app.h"
#include "core/json_reader.h"
#include "core/log.h"
#include "platform/crash.h"
#include "platform/files.h"
#include "platform/system.h"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <exception>
#include <format>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

// Asks laptops with two graphics chips for the faster one. The drivers look for these names.
extern "C" {
__declspec(dllexport) extern const unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) extern const int AmdPowerXpressRequestHighPerformance = 1;
}

namespace {

int positive(std::string_view value, std::string_view name) {
    int number = 0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
    if (error != std::errc() || end != value.data() + value.size() || number <= 0) {
        throw std::runtime_error(std::format("{} needs a positive whole number", name));
    }
    return number;
}

// "x,y,z,yaw,pitch"
ns::Viewpoint parseViewpoint(std::string_view text) {
    float values[5] = {};
    const char* at = text.data();
    const char* end = text.data() + text.size();
    for (int i = 0; i < 5; ++i) {
        const auto [next, error] = std::from_chars(at, end, values[i]);
        if (error != std::errc() || (i < 4 ? (next == end || *next != ',') : next != end)) {
            throw std::runtime_error("--view needs x,y,z,yaw,pitch");
        }
        at = next + 1;
    }
    return {{values[0], values[1], values[2]}, values[3], values[4]};
}

// --frames <n>          exit after n frames
// --screenshot <file>   save the last of those frames as a PNG
// --level <file>        play only this level, with every gadget, instead of the campaign
// --no-capture          leave the mouse free at startup
// --no-vsync            draw as fast as possible, to measure performance
// --no-audio            play no sound
// --screen <name>       open on main, settings, missions, shop, briefing, loadout, play, pause,
//                       failed or debrief
// --mission <n>         with --screen, the mission of the campaign, counted from 1
// --entry <n>           with --screen, the entry point, counted from 1
// --save-dir <folder>   keep progress and settings there instead of the user's own folder
// --tab <n>             with --screen settings, the tab, counted from 1
// --difficulty <name>   easy, normal or hard, in place of the one last played on
// --view <x,y,z,yaw,pitch>  look from there, for pictures
// --crash-test          crash on purpose, to see that a report is written
ns::RunOptions parseArguments(int argc, char** argv) {
    ns::RunOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view name = argv[i];
        if (name == "--no-vsync") {
            options.vsync = false;
            continue;
        }
        if (name == "--crash-test") {
            options.crashTest = true;
            continue;
        }
        if (name == "--no-audio") {
            options.audio = false;
            continue;
        }
        if (name == "--no-capture") {
            options.captureMouse = false;
            continue;
        }
        if ((name != "--frames" && name != "--screenshot" && name != "--level" &&
             name != "--screen" && name != "--entry" && name != "--save-dir" &&
             name != "--mission" && name != "--tab" && name != "--difficulty" &&
             name != "--view") ||
            i + 1 >= argc) {
            throw std::runtime_error(std::format("Unknown or incomplete argument: {}", name));
        }
        const std::string_view value = argv[++i];
        if (name == "--screenshot") {
            options.screenshot = value;
            continue;
        }
        if (name == "--level") {
            options.level = value;
            continue;
        }
        if (name == "--screen") {
            options.screen = value;
            continue;
        }
        if (name == "--save-dir") {
            options.saveDirectory = value;
            continue;
        }
        if (name == "--view") {
            options.view = parseViewpoint(value);
            continue;
        }
        if (name == "--difficulty") {
            options.difficulty = ns::game::difficultyFromId(value);
            if (!options.difficulty) {
                throw std::runtime_error("--difficulty needs easy, normal or hard");
            }
            continue;
        }
        const int number = positive(value, name);
        if (name == "--entry") {
            options.entry = static_cast<std::size_t>(number - 1);
        } else if (name == "--tab") {
            options.tab = static_cast<std::size_t>(number - 1);
        } else if (name == "--mission") {
            options.mission = static_cast<std::size_t>(number - 1);
        } else {
            options.maxFrames = number;
        }
    }
    if (options.screenshot && !options.maxFrames) {
        throw std::runtime_error("--screenshot needs --frames");
    }
    return options;
}

std::filesystem::path locateProjectRoot() {
    if (auto root = ns::platform::findGameRoot(ns::platform::executableDirectory(),
                                               std::filesystem::current_path())) {
        return *root;
    }
    throw std::runtime_error("Could not find the data and shaders folders. If the game came as a "
                             "zip, extract all of it first");
}

} // namespace

int main(int argc, char** argv) {
    ns::platform::attachConsole();
    ns::core::Logger log(&std::cout);
    // A run that takes a picture or a measurement has nobody there to close a window.
    const bool watched = std::none_of(argv + 1, argv + argc, [](const char* argument) {
        return std::string_view(argument) == "--frames";
    });
    std::optional<ns::platform::CrashHandler> crashHandler;
    std::filesystem::path logFile;
    try {
        ns::RunOptions options = parseArguments(argc, argv);
        const std::filesystem::path root = locateProjectRoot();
        const std::optional<std::filesystem::path> userFolder =
            ns::platform::userDataDirectory();
        const auto besides = [&userFolder](const char* name) {
            return userFolder ? std::optional(*userFolder / name) : std::nullopt;
        };
        // Beside the game, or in the user's own folder if that may not be written to.
        if (const auto logs = ns::platform::writableDirectory(root / "logs", besides("logs"))) {
            logFile = *logs / "nightshift.log";
            crashHandler.emplace(
                ns::platform::CrashSettings{*logs, logFile, NIGHTSHIFT_VERSION, watched});
        }
        if (logFile.empty() || !log.openFile(logFile)) {
            log.warn("Could not open a log file, logging to the console only");
        }
        log.info("NIGHTSHIFT {} starting", NIGHTSHIFT_VERSION);
        options.pictures =
            ns::platform::writableDirectory(root, userFolder).value_or(root) / "screenshots";

        std::vector<std::string> warnings;
        const auto load = [&root](const char* file) {
            return ns::core::loadJsonFile(root / "data" / file);
        };
        ns::Settings settings;
        settings.version = NIGHTSHIFT_VERSION;
        settings.app = ns::game::parseAppConfig(load("app.json"), "data/app.json", warnings);
        ns::game::Campaign campaign = ns::game::parseCampaign(
            load(settings.app.campaign.c_str()), "data/" + settings.app.campaign, warnings);
        if (options.level) { // that one only, with everything there is
            std::vector<ns::game::Gadget> all;
            for (std::size_t i = 0; i < ns::game::gadgetCount; ++i) {
                all.push_back(static_cast<ns::game::Gadget>(i));
            }
            campaign.missions = {{options.level->string(), all}};
        }
        std::vector<ns::world::Level> levels;
        for (const ns::game::CampaignMission& mission : campaign.missions) {
            const std::filesystem::path path = options.level
                                                   ? std::filesystem::path(mission.level)
                                                   : root / "data" / mission.level;
            levels.push_back(ns::world::parseLevel(ns::core::loadJsonFile(path),
                                                   path.generic_string(), warnings));
        }
        settings.player =
            ns::game::parsePlayerConfig(load("player.json"), "data/player.json", warnings);
        settings.noise =
            ns::game::parseNoiseSettings(load("noise.json"), "data/noise.json", warnings);
        settings.hud = ns::ui::parseHudConfig(load("hud.json"), "data/hud.json", warnings);
        settings.guards =
            ns::ai::parseGuardSettings(load("guards.json"), "data/guards.json", warnings);
        settings.gadgets = ns::game::parseGadgetSettings(load("gadgets.json"),
                                                         "data/gadgets.json", warnings);
        settings.audio =
            ns::game::parseAudioSettings(load("audio.json"), "data/audio.json", warnings);
        settings.economy =
            ns::game::parseEconomy(load("economy.json"), "data/economy.json", warnings);
        settings.difficulty = ns::game::parseDifficultySettings(
            load("difficulty.json"), "data/difficulty.json", warnings);
        settings.defaults = ns::game::parseUserSettings(load("settings.json"),
                                                        "data/settings.json", warnings);
        for (const std::string& warning : warnings) {
            log.warn("{}", warning);
        }

        // A run for a picture or a measurement leaves the user's own files alone.
        if (!options.saveDirectory && !options.maxFrames) {
            options.saveDirectory = userFolder;
            if (!options.saveDirectory) {
                log.warn("No folder for saves: progress and settings are not kept");
            }
        }
        if (options.saveDirectory) {
            settings.userFile = *options.saveDirectory / "settings.json";
        }
        settings.user = ns::game::loadUserSettings(settings.userFile, settings.defaults, log);

        ns::App app(log, settings, campaign, std::move(levels), root, options.vsync);
        const int result = app.run(options);
        log.info("NIGHTSHIFT closing");
        return result;
    } catch (const std::exception& e) {
        log.error("Fatal: {}", e.what());
        if (watched) {
            ns::platform::showError(
                "NIGHTSHIFT",
                std::format("The game had to stop:\n\n{}{}", e.what(),
                            logFile.empty()
                                ? std::string()
                                : "\n\nThe log is in:\n" + logFile.string()));
        }
        return EXIT_FAILURE;
    }
}
