#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace el::matcher {

bool wildcardMatch(std::string_view pattern, std::string_view text, bool caseSensitive);
bool contains(std::string_view haystack, std::string_view needle, bool caseSensitive);
bool wholeWordContains(std::string_view haystack, std::string_view needle, bool caseSensitive);
bool equals(std::string_view a, std::string_view b, bool caseSensitive);

struct NumericCondition
{
    bool hasMin = false;
    bool hasMax = false;
    int64_t min = 0;
    int64_t max = 0;

    bool matches(int64_t value) const
    {
        if (hasMin && value < min)
            return false;
        if (hasMax && value > max)
            return false;
        return true;
    }
};

// Supports ">=" "<=" ">" "<" "=" "start-end" and "start..end" with optional
// b/k/kb/kib/m/mb/g/t suffixes (case-insensitive).
bool parseSizeCondition(std::string_view text, NumericCondition& out);

// Date values accept YYYY-MM-DD, YYYY/MM/DD, YYYYMMDD, today and yesterday with
// the same comparison operators. The resulting range is expressed in local
// midnight seconds.
bool parseDateCondition(std::string_view text, NumericCondition& out);

} // namespace el::matcher
