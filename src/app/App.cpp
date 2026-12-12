#include "App.hpp"

#include "MainWindow.h"
#include "core/Directory/Directory.hpp"
#include "core/Java/Java.hpp"
#include "core/Launch/Launch.hpp"
#include <SDL3/SDL_process.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_messagebox.h>

#include <algorithm>
#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_events.h>
#include <chrono>
#include <future>
#include <mutex>
#include <optional>

namespace Nexora {

namespace {
std::filesystem::path fromUtf8(std::string_view text) {
    return std::filesystem::path(std::u8string_view(
        reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

using FolderResult = std::optional<std::string>;

// SDL may deliver the result on another thread and frees the paths on return.
void SDLCALL folderChosen(void* data, const char* const* files, int) {
    std::unique_ptr<std::promise<FolderResult>> result(
        static_cast<std::promise<FolderResult>*>(data));
    if (!files) result->set_value(std::nullopt);
    else result->set_value(files[0] ? files[0] : "");
}
} // namespace

int App::run() {
    namespace fs = std::filesystem;
    using Strings = slint::VectorModel<slint::SharedString>;
    auto window = MainWindow::create();
    std::vector<fs::path> roots{Directory::official(), Directory::portable()};
    auto names = std::make_shared<Strings>();
    names->push_back(slint::SharedString("Official  |  " + Directory::utf8(roots[0])));
    names->push_back(slint::SharedString("Nexora  |  " + Directory::utf8(roots[1])));
    window->set_directories(names);

    fs::path config;
    if (char* base = SDL_GetPrefPath("", "Nexora")) {
        config = fromUtf8(base) / "config.json";
        SDL_free(base);
    }
    bool configReady = false;
    auto settings = Java::Settings::read(config, configReady);
    if (!configReady) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Nexora",
        "Could not load or create config.json. Settings will only apply to this session.", nullptr);
    auto showArguments = [&](const Java::Settings& values) {
        window->set_jvm(slint::SharedString(values.jvm));
        window->set_game(slint::SharedString(values.game));
    };
    showArguments(settings);
    window->on_reset_arguments([&] { showArguments(Java::Settings{}); });
    auto save = [&] {
        window->set_feedback(configReady && settings.save(config) ? "Saved" : "Could not save settings.");
    };
    window->on_save_arguments([&] {
        settings.jvm = std::string_view(window->get_jvm());
        settings.game = std::string_view(window->get_game());
        save();
    });

    std::vector<Directory::Version> games;
    std::vector<Java::Runtime> runtimes;
    auto updateJava = [&](int index) {
        window->set_launch_error("");
        int required = index >= 0 && static_cast<size_t>(index) < games.size()
            ? games[index].java : 0;
        auto runtime = Java::resolve(runtimes, required, fromUtf8(settings.executable));
        std::string status = required ? "Required Java " + std::to_string(required) : "No game selected";
        if (runtime) {
            status += "   |   Java " + runtime->version;
            if (required && runtime->major != required) status += " (version mismatch)";
        } else {
            status += "   |   No matching runtime";
        }
        window->set_java_status(slint::SharedString(status));
        window->set_java_path(slint::SharedString(runtime
            ? Directory::utf8(runtime->executable) : settings.executable));
    };
    window->on_select_version(updateJava);
    auto refresh = [&] {
        auto manual = fromUtf8(settings.executable);
        runtimes = Java::discover(manual);
        auto labels = std::make_shared<Strings>();
        labels->push_back("Automatic");
        int selected = 0;
        auto pinned = manual.empty() ? nullptr : Java::resolve(runtimes, 0, manual);
        for (const auto& runtime : runtimes) {
            labels->push_back(slint::SharedString("Java " + runtime.version + "  |  "
                + Directory::utf8(runtime.executable)));
            if (&runtime == pinned) selected = static_cast<int>(labels->row_count()) - 1;
        }
        if (!manual.empty() && !pinned) {
            selected = static_cast<int>(labels->row_count());
            labels->push_back("Unavailable runtime");
        }
        window->set_runtimes(labels);
        window->set_runtime_index(selected);
        updateJava(window->get_version_index());
    };
    window->on_refresh_java(refresh);
    window->on_choose_java([&](int index) {
        if (index < 0 || static_cast<size_t>(index) > runtimes.size()) return;
        settings.executable = index ? Directory::utf8(runtimes[index - 1].executable) : "";
        save();
        refresh();
    });
    refresh();

    auto select = [&](int index) {
        if (index < 0 || static_cast<size_t>(index) >= roots.size()) return;
        std::error_code error;
        auto versions = std::make_shared<Strings>();
        games = Directory::scan(roots[index], error);
        for (const auto& game : games)
            versions->push_back(slint::SharedString(game.id));
        window->set_directory_index(index);
        window->set_versions(versions);
        window->set_version_index(0);
        updateJava(0);
        window->set_directory_error(error ? "Cannot read this game directory." : "");
    };
    window->on_scan_directory(select);
    auto addDirectory = [&](const std::string& input) {
        auto path = fromUtf8(input);
        std::error_code error;
        if (!path.is_absolute() || !fs::is_directory(path, error)) {
            window->set_directory_error("The selected directory is unavailable.");
            return;
        }
        auto match = std::find_if(roots.begin(), roots.end(), [&](const auto& root) {
            return fs::equivalent(root, path, error);
        });
        int index = static_cast<int>(match - roots.begin());
        if (match == roots.end()) {
            roots.push_back(path);
            names->push_back(slint::SharedString(input));
        }
        select(index);
    };

    slint::Timer poll;
    std::future<FolderResult> folder;
    window->on_add_directory([&] {
        using namespace std::chrono_literals;
        if (folder.valid()) return;
        window->set_picking_directory(true);
        auto result = std::make_unique<std::promise<FolderResult>>();
        folder = result->get_future();
        SDL_ShowOpenFolderDialog(folderChosen, result.release(), nullptr, nullptr, false);
        poll.start(slint::TimerMode::Repeated, 40ms, [&] {
#ifdef __linux__
            SDL_PumpEvents();
#endif
            if (folder.wait_for(0ms) != std::future_status::ready) return;
            poll.stop();
            window->set_picking_directory(false);
            auto path = folder.get();
            if (!path) window->set_directory_error("Could not open the folder picker.");
            else if (!path->empty()) addDirectory(*path);
        });
    });

    std::error_code error;
    if (!roots[1].empty()) fs::create_directories(roots[1] / "versions", error);
    select(1);
    if (error) window->set_directory_error("Cannot create the Nexora game directory.");
    std::unique_ptr<SDL_Process, decltype(&SDL_DestroyProcess)> client(nullptr, SDL_DestroyProcess);
    slint::Timer monitor;
    slint::Timer preparation;
    std::mutex progressMutex;
    float fraction = -1;
    std::string activity;
    std::future<std::vector<std::string>> pending;
    std::stop_source cancel;
    auto startClient = [&](const fs::path& root, const Directory::Version& game,
                           const std::vector<std::string>& args) {
        fs::create_directories(root / "versions" / game.id / "nexora-natives");
        std::vector<const char*> argv;
        for (const auto& arg : args) argv.push_back(arg.c_str());
        argv.push_back(nullptr);
        auto props = SDL_CreateProperties();
#ifdef _WIN32
        auto gui = fromUtf8(args.front()).parent_path() / "javaw.exe";
        auto guiPath = Directory::utf8(gui);
        if (fs::is_regular_file(gui)) argv.front() = guiPath.c_str();
        else SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
#endif
        if (props && SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, argv.data())
            && SDL_SetStringProperty(props, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING,
                                     Directory::utf8(root).c_str()))
            client.reset(SDL_CreateProcessWithProperties(props));
        SDL_DestroyProperties(props);
        if (!client) throw std::runtime_error(SDL_GetError());
        window->set_launch_error("");
        window->set_running(true);
        monitor.start(slint::TimerMode::Repeated, std::chrono::milliseconds(500), [&] {
            int code = 0;
            if (!SDL_WaitProcess(client.get(), false, &code)) return;
            monitor.stop();
            client.reset();
            window->set_running(false);
            if (code) window->set_launch_error(slint::SharedString(
                "Minecraft exited with code " + std::to_string(code) + ". Check logs/latest.log."));
        });
    };
    window->on_launch([&] {
        int index = window->get_version_index();
        if (pending.valid() || client || index < 0 || static_cast<size_t>(index) >= games.size()) return;
        auto game = games[index];
        auto java = Java::resolve(runtimes, game.java, fromUtf8(settings.executable));
        if (!java || java->major != game.java) {
            window->set_launch_error(slint::SharedString("Select Java " + std::to_string(game.java) + " in Settings."));
            return;
        }
        auto root = roots.at(window->get_directory_index());
        window->set_launch_error("");
        fraction = -1;
        activity = "Checking installation";
        window->set_launch_progress(fraction);
        window->set_launch_activity(slint::SharedString(activity));
        window->set_preparing(true);
        Launch::Progress progress{cancel.get_token(), [&](float value, std::string label) {
            std::lock_guard lock(progressMutex);
            fraction = value;
            activity = std::move(label);
        }};
        pending = std::async(std::launch::async, Launch::prepare, root, game, *java, settings,
                             std::move(progress));
        using namespace std::chrono_literals;
        preparation.start(slint::TimerMode::Repeated, 100ms, [&, root, game] {
            {
                std::lock_guard lock(progressMutex);
                window->set_launch_progress(fraction);
                window->set_launch_activity(slint::SharedString(activity));
            }
            if (pending.wait_for(0ms) != std::future_status::ready) return;
            preparation.stop();
            window->set_preparing(false);
            try {
                startClient(root, game, pending.get());
            } catch (const std::exception& e) {
                window->set_launch_error(slint::SharedString(e.what()));
            }
        });
    });
    window->run();
    cancel.request_stop();
    return 0;
}

} // namespace Nexora
