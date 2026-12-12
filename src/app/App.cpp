#include "App.hpp"

#include "MainWindow.h"
#include "core/Directory/Directory.hpp"

#include <algorithm>
#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_events.h>
#include <chrono>
#include <future>
#include <optional>

namespace Nexora {

namespace {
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

    auto select = [&](int index) {
        if (index < 0 || static_cast<size_t>(index) >= roots.size()) return;
        std::error_code error;
        auto versions = std::make_shared<Strings>();
        for (const auto& id : Directory::scan(roots[index], error))
            versions->push_back(slint::SharedString(id));
        window->set_directory_index(index);
        window->set_versions(versions);
        window->set_version_index(0);
        window->set_directory_error(error ? "Cannot read this game directory." : "");
    };
    window->on_scan_directory(select);
    auto addDirectory = [&](const std::string& input) {
        auto path = fs::path(std::u8string_view(
            reinterpret_cast<const char8_t*>(input.data()), input.size()));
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
    window->run();
    return 0;
}

} // namespace Nexora
