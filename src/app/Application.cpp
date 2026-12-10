#include "app/Application.h"

#include "app/SearchController.h"
#include "app/WindowIcon.h"
#include "core/Logger.h"
#include "index/IndexService.h"
#include "ui/SearchView.h"
#include "ui/Theme.h"

#include <GLFW/glfw3.h>
#include <GL/gl.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <cstdio>
#include <cstring>

namespace el {
namespace {

constexpr const char* kAppName = "Everything for Linux";
constexpr const char* kVersion = "0.0.4";

} // namespace

Application::Application() = default;

Application::~Application()
{
    shutdown();
}

int Application::run(int argc, char** argv)
{
    std::string explicitConfig;
    for (int i = 1; i + 1 < argc; ++i)
    {
        if (std::strcmp(argv[i], "-config") == 0)
        {
            explicitConfig = argv[i + 1];
            break;
        }
    }
    config_.load(explicitConfig);

    if (!config_.applyCommandLine(argc, argv))
    {
        std::fprintf(stderr, "%s\n", config_.lastError().c_str());
        return 2;
    }
    if (config_.showHelp())
    {
        printHelp();
        return 0;
    }
    if (config_.showVersion())
    {
        printVersion();
        return 0;
    }
    if (config_.exitRequested())
        return 0;

    if (!initialize())
    {
        shutdown();
        return 1;
    }

    while (!glfwWindowShouldClose(window_))
    {
        glfwPollEvents();
        frame();
    }

    shutdown();
    return 0;
}

bool Application::initialize()
{
    if (!glfwInit())
    {
        Logger::error("glfwInit failed");
        return false;
    }
    glfwReady_ = true;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 0);

    std::string title = std::string(kAppName) + " " + kVersion;
    window_ = glfwCreateWindow(1280, 720, title.c_str(), nullptr, nullptr);
    if (!window_)
    {
        Logger::error("glfwCreateWindow failed");
        return false;
    }
    glfwSetWindowSizeLimits(window_, 820, 520, GLFW_DONT_CARE, GLFW_DONT_CARE);
    GLFWimage icon {};
    icon.width = kWindowIconSize;
    icon.height = kWindowIconSize;
    icon.pixels = const_cast<unsigned char*>(kWindowIconPixels);
    glfwSetWindowIcon(window_, 1, &icon);
    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigWindowsMoveFromTitleBarOnly = true;

    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 150");
    imguiReady_ = true;

    ui::Theme::apply();

    index_ = std::make_unique<IndexService>(config_);
    search_ = std::make_unique<SearchController>(*index_, config_);
    index_->initialize();
    search_->start();
    view_ = std::make_unique<ui::SearchView>(*search_, *index_, config_, window_);
    return true;
}

void Application::frame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    if (view_)
        view_->render();

    ImGui::Render();
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window_, &width, &height);
    glViewport(0, 0, width, height);
    glClearColor(0.039f, 0.043f, 0.047f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window_);
}

void Application::shutdown()
{
    view_.reset();
    if (search_)
    {
        search_->stop();
        search_.reset();
    }
    if (index_)
    {
        index_->shutdown();
        index_.reset();
        config_.save();
    }
    if (imguiReady_)
    {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        imguiReady_ = false;
    }
    if (window_)
    {
        glfwDestroyWindow(window_);
        window_ = nullptr;
    }
    if (glfwReady_)
    {
        glfwTerminate();
        glfwReady_ = false;
    }
}

void Application::printHelp() const
{
    std::printf(
        "%s %s\n\n"
        "Usage: everything [options]\n\n"
        "  -s, -search <text>     Initial search\n"
        "  -p, -path <path>       Add an indexed root\n"
        "  -sort <name|path|size|modified|extension|kind>\n"
        "  -ascending | -descending\n"
        "  -case | -nocase        Case sensitivity\n"
        "  -regex | -noregex      Regular expression mode\n"
        "  -ww | -noww            Whole word mode\n"
        "  -matchpath | -nomatchpath\n"
        "  -reindex               Rebuild the index on start\n"
        "  -nodb                  Do not load or save the index cache\n"
        "  -config <file>         Alternative config file\n"
        "  -db <file>             Alternative index cache file\n"
        "  -h, -help              Show this help\n"
        "  -version               Show version\n\n"
        "Search syntax: space separated AND terms, | for OR, ! for NOT.\n"
        "Filters: ext: size: dm: path: parent: name: file: folder: type:\n"
        "Options: case: regex: ww: count:\n"
        "Commands: >> max_results_count: 500, >> sort: size, >> reindex\n",
        kAppName, kVersion);
}

void Application::printVersion() const
{
    std::printf("%s %s\n", kAppName, kVersion);
}

} // namespace el
