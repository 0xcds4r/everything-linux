#pragma once

#include "core/Types.h"
#include "search/Matcher.h"

#include <memory>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

namespace el {

enum class QueryField : uint8_t
{
    Any = 0,
    Name,
    Path,
    Parent,
    Extension,
    Size,
    Modified,
    Kind
};

struct QueryTerm
{
    QueryField field = QueryField::Any;
    std::string text;        // lower-cased when the term is case-insensitive
    std::string raw;
    std::vector<std::string> extensions;
    matcher::NumericCondition numeric;
    EntryKind kind = EntryKind::Other;
    bool negated = false;
    bool caseSensitive = false;
    bool wholeWord = false;
    bool wildcard = false;
    bool regex = false;
    std::shared_ptr<std::regex> compiled;

    bool matches(const FileRecord& record) const;
    bool matchesText(std::string_view haystack) const;

private:
    bool baseMatch(const FileRecord& record) const;
};

class Query
{
public:
    std::vector<std::vector<QueryTerm>> alternatives;
    uint32_t limit = 0;
    bool valid = true;
    std::string error;

    bool empty() const
    {
        if (alternatives.empty())
            return true;
        if (alternatives.size() == 1 && alternatives.front().empty())
            return true;
        return false;
    }

    bool matches(const FileRecord& record) const
    {
        if (alternatives.empty())
            return true;
        for (const auto& alternative : alternatives)
        {
            bool all = true;
            for (const auto& term : alternative)
            {
                if (!term.matches(record))
                {
                    all = false;
                    break;
                }
            }
            if (all)
                return true;
        }
        return false;
    }
};

} // namespace el
