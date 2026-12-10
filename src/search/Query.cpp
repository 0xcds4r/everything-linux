#include "search/Query.h"

namespace el {

bool QueryTerm::matchesText(std::string_view haystack) const
{
    if (regex && compiled)
    {
        try
        {
            return std::regex_search(haystack.begin(), haystack.end(), *compiled);
        }
        catch (const std::regex_error&)
        {
            return false;
        }
    }
    if (wildcard)
        return matcher::wildcardMatch(text, haystack, caseSensitive);
    if (wholeWord)
        return matcher::wholeWordContains(haystack, text, caseSensitive);
    return matcher::contains(haystack, text, caseSensitive);
}

bool QueryTerm::baseMatch(const FileRecord& record) const
{
    switch (field)
    {
    case QueryField::Any:
    case QueryField::Name:
        return matchesText(caseSensitive ? record.name() : record.lowerName());

    case QueryField::Path:
        return matchesText(caseSensitive ? std::string_view(record.path) : std::string_view(record.lowerPath));

    case QueryField::Parent:
    {
        const std::string_view parent = record.parentPath();
        return caseSensitive ? matcher::equals(parent, text, true)
                             : matcher::equals(parent, text, false);
    }

    case QueryField::Extension:
    {
        const std::string_view ext = record.lowerExtension();
        for (const auto& allowed : extensions)
        {
            if (ext == allowed)
                return true;
        }
        return false;
    }

    case QueryField::Size:
        return numeric.matches(static_cast<int64_t>(record.size));

    case QueryField::Modified:
        return numeric.matches(record.modified);

    case QueryField::Kind:
        return record.kind == kind;
    }
    return false;
}

bool QueryTerm::matches(const FileRecord& record) const
{
    const bool result = baseMatch(record);
    return negated ? !result : result;
}

} // namespace el
