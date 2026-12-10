#include "search/Matcher.h"

#include "core/Types.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <strings.h>

namespace el::matcher {
namespace {

inline unsigned char lowerAscii(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<unsigned char>(c + ('a' - 'A')) : c;
}

inline bool isWordByte(unsigned char c)
{
    return std::isalnum(c) || c == '_' || c >= 0x80;
}

std::string_view trimView(std::string_view text)
{
    size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])))
        ++begin;
    size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])))
        --end;
    return text.substr(begin, end - begin);
}

bool parseAmount(std::string_view text, int64_t& value)
{
    if (text.empty())
        return false;
    std::string copy(text);
    char* end = nullptr;
    const double amount = std::strtod(copy.c_str(), &end);
    if (end == copy.c_str() || amount < 0)
        return false;

    std::string suffix;
    while (*end && std::isspace(static_cast<unsigned char>(*end)))
        ++end;
    suffix = end;
    for (char& c : suffix)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    double scale = 1.0;
    if (suffix == "k" || suffix == "kb" || suffix == "kib") scale = 1024.0;
    else if (suffix == "m" || suffix == "mb" || suffix == "mib") scale = 1024.0 * 1024.0;
    else if (suffix == "g" || suffix == "gb" || suffix == "gib") scale = 1024.0 * 1024.0 * 1024.0;
    else if (suffix == "t" || suffix == "tb" || suffix == "tib") scale = 1024.0 * 1024.0 * 1024.0 * 1024.0;
    else if (!suffix.empty() && suffix != "b")
        return false;

    value = static_cast<int64_t>(amount * scale);
    return true;
}

bool parseOperator(std::string_view& text, int& mode)
{
    text = trimView(text);
    if (text.size() >= 2 && text.substr(0, 2) == ">=") { mode = 2; text.remove_prefix(2); return true; }
    if (text.size() >= 2 && text.substr(0, 2) == "<=") { mode = 4; text.remove_prefix(2); return true; }
    if (!text.empty() && text.front() == '>') { mode = 1; text.remove_prefix(1); return true; }
    if (!text.empty() && text.front() == '<') { mode = 3; text.remove_prefix(1); return true; }
    if (!text.empty() && text.front() == '=') { mode = 0; text.remove_prefix(1); return true; }
    mode = 0;
    return false;
}

bool parseDateValue(std::string_view text, int64_t& midnight)
{
    std::string value(text);
    for (char& c : value)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (value == "today") value = "0";
    else if (value == "yesterday") value = "-1";

    const std::time_t now = std::time(nullptr);
    if (value == "0" || value == "-1")
    {
        std::tm tm {};
        ::localtime_r(&now, &tm);
        tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
        midnight = static_cast<int64_t>(std::mktime(&tm)) + (value == "-1" ? -86400 : 0);
        return true;
    }

    std::tm tm {};
    int year = 0, month = 0, day = 0;
    if (std::sscanf(value.c_str(), "%d-%d-%d", &year, &month, &day) != 3 &&
        std::sscanf(value.c_str(), "%d/%d/%d", &year, &month, &day) != 3)
    {
        if (value.size() == 8)
        {
            year = std::atoi(value.substr(0, 4).c_str());
            month = std::atoi(value.substr(4, 2).c_str());
            day = std::atoi(value.substr(6, 2).c_str());
        }
        else
            return false;
    }
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31)
        return false;

    tm.tm_year = year - 1900;
    tm.tm_mon = month - 1;
    tm.tm_mday = day;
    tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
    tm.tm_isdst = -1;
    const std::time_t stamp = std::mktime(&tm);
    if (stamp == static_cast<std::time_t>(-1))
        return false;
    midnight = static_cast<int64_t>(stamp);
    return true;
}

void applyOperator(int mode, int64_t low, int64_t high, NumericCondition& out)
{
    out = NumericCondition {};
    switch (mode)
    {
    case 0: // =
        out.hasMin = out.hasMax = true;
        out.min = low;
        out.max = high;
        break;
    case 1: // >
        out.hasMin = true;
        out.min = high + 1;
        break;
    case 2: // >=
        out.hasMin = true;
        out.min = low;
        break;
    case 3: // <
        out.hasMax = true;
        out.max = low - 1;
        break;
    case 4: // <=
        out.hasMax = true;
        out.max = high;
        break;
    default:
        break;
    }
}

} // namespace

bool wildcardMatch(std::string_view pattern, std::string_view text, bool caseSensitive)
{
    size_t p = 0, t = 0;
    size_t star = std::string_view::npos;
    size_t mark = 0;
    while (t < text.size())
    {
        if (p < pattern.size())
        {
            unsigned char pc = static_cast<unsigned char>(pattern[p]);
            unsigned char tc = static_cast<unsigned char>(text[t]);
            if (!caseSensitive)
            {
                pc = lowerAscii(pc);
                tc = lowerAscii(tc);
            }
            if (pc == '*')
            {
                star = p++;
                mark = t;
                continue;
            }
            if (pc == '?' || pc == tc)
            {
                ++p;
                ++t;
                continue;
            }
        }
        if (star != std::string_view::npos)
        {
            p = star + 1;
            t = ++mark;
            continue;
        }
        return false;
    }
    while (p < pattern.size() && pattern[p] == '*')
        ++p;
    return p == pattern.size();
}

bool contains(std::string_view haystack, std::string_view needle, bool caseSensitive)
{
    if (needle.empty())
        return true;
    if (needle.size() > haystack.size())
        return false;
    if (caseSensitive)
        return haystack.find(needle) != std::string_view::npos;

    const size_t last = haystack.size() - needle.size();
    for (size_t i = 0; i <= last; ++i)
    {
        size_t j = 0;
        while (j < needle.size() &&
               lowerAscii(static_cast<unsigned char>(haystack[i + j])) ==
                   lowerAscii(static_cast<unsigned char>(needle[j])))
            ++j;
        if (j == needle.size())
            return true;
    }
    return false;
}

bool wholeWordContains(std::string_view haystack, std::string_view needle, bool caseSensitive)
{
    if (needle.empty())
        return true;
    const size_t last = haystack.size() >= needle.size() ? haystack.size() - needle.size() : 0;
    if (needle.size() > haystack.size())
        return false;

    for (size_t i = 0; i <= last; ++i)
    {
        bool same = true;
        for (size_t j = 0; j < needle.size(); ++j)
        {
            unsigned char h = static_cast<unsigned char>(haystack[i + j]);
            unsigned char n = static_cast<unsigned char>(needle[j]);
            if (!caseSensitive)
            {
                h = lowerAscii(h);
                n = lowerAscii(n);
            }
            if (h != n)
            {
                same = false;
                break;
            }
        }
        if (!same)
            continue;
        if (i > 0 && isWordByte(static_cast<unsigned char>(haystack[i - 1])))
            continue;
        const size_t end = i + needle.size();
        if (end < haystack.size() && isWordByte(static_cast<unsigned char>(haystack[end])))
            continue;
        return true;
    }
    return false;
}

bool equals(std::string_view a, std::string_view b, bool caseSensitive)
{
    return caseSensitive ? a == b : compareIgnoreCase(a, b) == 0;
}

bool parseSizeCondition(std::string_view text, NumericCondition& out)
{
    out = NumericCondition {};
    text = trimView(text);
    if (text.empty())
        return false;

    const size_t range = text.find("..");
    if (range != std::string_view::npos)
    {
        int64_t low = 0, high = 0;
        if (!parseAmount(trimView(text.substr(0, range)), low) ||
            !parseAmount(trimView(text.substr(range + 2)), high))
            return false;
        out.hasMin = out.hasMax = true;
        out.min = low;
        out.max = high;
        return true;
    }

    int mode = 0;
    parseOperator(text, mode);
    int64_t value = 0;
    if (!parseAmount(trimView(text), value))
        return false;
    applyOperator(mode, value, value, out);
    return true;
}

bool parseDateCondition(std::string_view text, NumericCondition& out)
{
    out = NumericCondition {};
    text = trimView(text);
    if (text.empty())
        return false;

    const size_t range = text.find("..");
    if (range != std::string_view::npos)
    {
        int64_t low = 0, high = 0;
        if (!parseDateValue(trimView(text.substr(0, range)), low) ||
            !parseDateValue(trimView(text.substr(range + 2)), high))
            return false;
        out.hasMin = out.hasMax = true;
        out.min = low;
        out.max = high + 86399;
        return true;
    }

    int mode = 0;
    parseOperator(text, mode);
    int64_t day = 0;
    if (!parseDateValue(trimView(text), day))
        return false;
    applyOperator(mode, day, day + 86399, out);
    return true;
}

} // namespace el::matcher
