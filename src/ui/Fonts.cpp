#include "ui/Fonts.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace el::ui {
namespace {

bool exists(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    return static_cast<bool>(file);
}

std::vector<std::string> fontDirectories()
{
    std::vector<std::string> directories;
    if (const char* env = std::getenv("EVERYTHING_FONT_DIR"); env && *env)
        directories.emplace_back(env);

    std::error_code error;
    const std::filesystem::path executable = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error && !executable.empty())
    {
        directories.push_back(
            (executable.parent_path().parent_path() / "share/everything-linux/fonts").string());
    }

    directories.emplace_back("external/fonts");
    directories.emplace_back("../external/fonts");
    if (const char* home = std::getenv("HOME"); home && *home)
        directories.push_back(std::string(home) + "/.local/share/everything-linux/fonts");
    directories.emplace_back("/usr/local/share/everything-linux/fonts");
    directories.emplace_back("/usr/share/everything-linux/fonts");
    return directories;
}

std::vector<std::string> fontCandidates(const char* filename,
                                        const std::vector<std::string>& systemFallbacks = {})
{
    std::vector<std::string> candidates;
    for (const auto& directory : fontDirectories())
        candidates.push_back(directory + "/" + filename);
    candidates.insert(candidates.end(), systemFallbacks.begin(), systemFallbacks.end());
    return candidates;
}

std::string firstExisting(const std::vector<std::string>& candidates)
{
    for (const auto& path : candidates)
    {
        if (exists(path))
            return path;
    }
    return {};
}

ImFont* addFont(ImGuiIO& io, const std::string& path, float size, const ImWchar* ranges)
{
    if (path.empty())
        return nullptr;
    ImFontConfig config;
    config.OversampleH = 2;
    config.OversampleV = 1;
    config.PixelSnapH = true;
    return io.Fonts->AddFontFromFileTTF(path.c_str(), size, &config, ranges);
}

ImFont* addFallback(ImGuiIO& io, float size)
{
    ImFontConfig config;
    config.SizePixels = size;
    config.OversampleH = 2;
    config.PixelSnapH = true;
    return io.Fonts->AddFontDefault(&config);
}

} // namespace

FontSet Fonts::load(float scale)
{
    ImGuiIO& io = ImGui::GetIO();
    const ImWchar* ranges = io.Fonts->GetGlyphRangesCyrillic();

    const std::vector<std::string> sansCandidates = fontCandidates(
        "IBMPlexSans-Regular.ttf",
        {"/usr/share/fonts/opentype/ibm-plex/IBMPlexSans-Regular.ttf",
         "/usr/share/fonts/truetype/ibm-plex/IBMPlexSans-Regular.ttf",
         "/usr/share/fonts/noto/NotoSans-Regular.ttf",
         "/usr/share/fonts/TTF/DejaVuSans.ttf"});

    const std::vector<std::string> mediumCandidates = fontCandidates(
        "IBMPlexSans-Medium.ttf",
        {"/usr/share/fonts/opentype/ibm-plex/IBMPlexSans-Medium.ttf",
         "/usr/share/fonts/truetype/ibm-plex/IBMPlexSans-Medium.ttf"});

    const std::vector<std::string> monoCandidates = fontCandidates(
        "IBMPlexMono-Regular.ttf",
        {"/usr/share/fonts/opentype/ibm-plex/IBMPlexMono-Regular.ttf",
         "/usr/share/fonts/truetype/ibm-plex/IBMPlexMono-Regular.ttf",
         "/usr/share/fonts/noto/NotoSansMono-Regular.ttf",
         "/usr/share/fonts/TTF/DejaVuSansMono.ttf"});

    const std::vector<std::string> monoMediumCandidates = fontCandidates(
        "IBMPlexMono-Medium.ttf",
        {"/usr/share/fonts/opentype/ibm-plex/IBMPlexMono-Medium.ttf",
         "/usr/share/fonts/truetype/ibm-plex/IBMPlexMono-Medium.ttf"});

    const std::string sans = firstExisting(sansCandidates);
    const std::string medium = firstExisting(mediumCandidates);
    const std::string mono = firstExisting(monoCandidates);
    const std::string monoMedium = firstExisting(monoMediumCandidates);

    FontSet fonts;
    fonts.body = addFont(io, sans, 15.0f * scale, ranges);
    fonts.bodyMedium = addFont(io, medium.empty() ? sans : medium, 15.0f * scale, ranges);
    fonts.bodySmall = addFont(io, sans, 12.0f * scale, ranges);
    fonts.heading = addFont(io, medium.empty() ? sans : medium, 21.0f * scale, ranges);
    fonts.input = addFont(io, medium.empty() ? sans : medium, 19.0f * scale, ranges);
    fonts.mono = addFont(io, mono, 12.0f * scale, ranges);
    fonts.monoSmall = addFont(io, mono, 10.5f * scale, ranges);
    fonts.title = addFont(io, medium.empty() ? sans : medium, 16.0f * scale, ranges);

    if (!fonts.body)
        fonts.body = addFallback(io, 15.0f * scale);
    if (!fonts.bodyMedium)
        fonts.bodyMedium = fonts.body;
    if (!fonts.bodySmall)
        fonts.bodySmall = fonts.body;
    if (!fonts.heading)
        fonts.heading = fonts.bodyMedium;
    if (!fonts.input)
        fonts.input = fonts.bodyMedium;
    if (!fonts.mono)
        fonts.mono = fonts.body;
    if (!fonts.monoSmall)
        fonts.monoSmall = fonts.mono;
    if (!fonts.title)
        fonts.title = fonts.bodyMedium;

    io.FontDefault = fonts.body;
    return fonts;
}

} // namespace el::ui
