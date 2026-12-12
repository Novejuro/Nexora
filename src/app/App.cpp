#include "App.hpp"

#include "MainWindow.h"
#include "core/Directory/Directory.hpp"

#include <algorithm>

namespace Nexora {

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
    window->on_add_directory([&](slint::SharedString input) {
        auto path = fs::path(std::u8string_view(
            reinterpret_cast<const char8_t*>(input.data()), input.size()));
        std::error_code error;
        if (!path.is_absolute() || !fs::is_directory(path, error)) {
            window->set_directory_error("Enter the full path to an existing directory.");
            return;
        }
        auto match = std::find_if(roots.begin(), roots.end(), [&](const auto& root) {
            return fs::equivalent(root, path, error);
        });
        int index = static_cast<int>(match - roots.begin());
        if (match == roots.end()) {
            roots.push_back(path);
            names->push_back(input);
        }
        window->set_adding(false);
        select(index);
    });

    std::error_code error;
    if (!roots[1].empty()) fs::create_directories(roots[1] / "versions", error);
    select(1);
    if (error) window->set_directory_error("Cannot create the Nexora game directory.");
    window->run();
    return 0;
}

} // namespace Nexora
