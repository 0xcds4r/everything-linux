#include "ui/RenderUtils.h"

#include "platform/Platform.h"

#include <cctype>
#include <cfloat>
#include <ctime>
#include <unordered_set>

namespace el::ui::render {
namespace {

const std::unordered_set<std::string>& codeExtensions()
{
    static const std::unordered_set<std::string> values = {
        "c", "h", "hpp", "cpp", "cc", "cxx", "py", "js", "jsx", "ts", "tsx",
        "rs", "go", "java", "kt", "sh", "zsh", "fish", "lua", "rb", "php",
        "toml", "json", "yaml", "yml", "ini", "conf", "cfg", "cmake", "mk",
        "html", "css", "scss", "sql", "xml", "vim", "el", "asm", "s", "swift"};
    return values;
}

const std::unordered_set<std::string>& documentExtensions()
{
    static const std::unordered_set<std::string> values = {
        "md", "txt", "pdf", "doc", "docx", "odt", "rtf", "csv", "xls", "xlsx",
        "ppt", "pptx", "odp", "ods", "epub", "tex", "org"};
    return values;
}

} // namespace

float textWidth(ImFont* font, float size, std::string_view text)
{
    if (!font || text.empty())
        return 0.0f;
    return font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.data(), text.data() + text.size()).x;
}

void drawClippedText(ImDrawList* drawList, ImFont* font, float size, ImVec2 position,
                     float maxWidth, ImU32 color, std::string_view text)
{
    if (!font || text.empty() || maxWidth <= 0.0f)
        return;
    const char* begin = text.data();
    const char* end = begin + text.size();
    const float width = font->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, end).x;
    if (width <= maxWidth)
    {
        drawList->AddText(font, size, position, color, begin, end);
        return;
    }

    static const char* ellipsis = "...";
    const float ellipsisWidth = font->CalcTextSizeA(size, FLT_MAX, 0.0f, ellipsis).x;
    const char* cut = end;
    while (cut > begin)
    {
        const float candidate = font->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, cut).x;
        if (candidate + ellipsisWidth <= maxWidth)
            break;
        --cut;
    }
    while (cut > begin && (static_cast<unsigned char>(*(cut - 1)) & 0xC0) == 0x80)
        --cut;
    drawList->AddText(font, size, position, color, begin, cut);
    if (cut > begin)
    {
        const float used = font->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, cut).x;
        drawList->AddText(font, size, ImVec2(position.x + used, position.y), color, ellipsis);
    }
}

void drawRightAligned(ImDrawList* drawList, ImFont* font, float size, float right, float centerY,
                      ImU32 color, std::string_view text)
{
    const float width = textWidth(font, size, text);
    drawList->AddText(font, size, ImVec2(right - width, centerY - size * 0.5f + 1.0f), color,
                      text.data(), text.data() + text.size());
}

std::string upperAscii(std::string_view value)
{
    std::string out(value);
    for (char& c : out)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

std::string relativeTime(int64_t timestamp)
{
    const int64_t now = nowUnixSeconds();
    int64_t delta = now - timestamp;
    if (delta < 0)
        delta = 0;
    if (delta < 60)
        return "now";
    if (delta < 3600)
        return std::to_string(delta / 60) + "m";
    if (delta < 86400)
        return std::to_string(delta / 3600) + "h";
    if (delta < 2 * 86400)
        return "yesterday";
    if (delta < 7 * 86400)
        return std::to_string(delta / 86400) + "d";
    if (delta < 365 * 86400)
    {
        std::time_t value = static_cast<std::time_t>(timestamp);
        std::tm tm {};
        ::localtime_r(&value, &tm);
        static const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        return std::to_string(tm.tm_mday) + " " + months[tm.tm_mon % 12];
    }
    std::time_t value = static_cast<std::time_t>(timestamp);
    std::tm tm {};
    ::localtime_r(&value, &tm);
    return std::to_string(tm.tm_year + 1900);
}

std::string displayPath(const FileRecord& record)
{
    std::string path(record.parentPath());
    if (path.empty())
        path = "/";
    static const std::string home = platform::homeDirectory();
    if (path == home)
        return "~";
    if (path.size() > home.size() && path.compare(0, home.size(), home) == 0 &&
        path[home.size()] == '/')
        return "~" + path.substr(home.size());
    return path;
}

bool isCodeExtension(std::string_view extension)
{
    return codeExtensions().find(std::string(extension)) != codeExtensions().end();
}

bool isDocumentExtension(std::string_view extension)
{
    return documentExtensions().find(std::string(extension)) != documentExtensions().end();
}

} // namespace el::ui::render
