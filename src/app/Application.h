#pragma once

#include "core/Config.h"

#include <memory>

struct GLFWwindow;

namespace el {

class IndexService;
class SearchController;

namespace ui {
class SearchView;
}

class Application
{
public:
    Application();
    ~Application();

    int run(int argc, char** argv);

private:
    bool initialize();
    void frame();
    void shutdown();
    void printHelp() const;
    void printVersion() const;

    Config config_;
    GLFWwindow* window_ = nullptr;
    std::unique_ptr<IndexService> index_;
    std::unique_ptr<SearchController> search_;
    std::unique_ptr<ui::SearchView> view_;
    bool imguiReady_ = false;
    bool glfwReady_ = false;
};

} // namespace el
