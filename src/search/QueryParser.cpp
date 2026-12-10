#include "search/QueryParser.h"

#include "core/Types.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace el {
namespace {

std::string lowerCopy(std::string_view value)
{
    std::string out(value);
    for (char& c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string trimCopy(std::string_view value)
{
    size_t begin = 0;
    while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin])))
        ++begin;
    size_t end = value.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])))
        --end;
    return std::string(value.substr(begin, end - begin));
}

bool truthy(std::string_view value)
{
    const std::string lower = lowerCopy(trimCopy(value));
    if (lower.empty())
        return true;
    return lower == "1" || lower == "true" || lower == "yes" || lower == "on";
}

bool hasWildcard(std::string_view text)
{
    return text.find('*') != std::string_view::npos || text.find('?') != std::string_view::npos;
}

} // namespace

Query QueryParser::parse(std::string_view input, const QueryOptions& defaults)
{
    Query query;
    QueryOptions options = defaults;

    std::vector<Token> tokens;
    if (!tokenize(input, tokens, query.error))
    {
        query.valid = false;
        return query;
    }

    for (auto& token : tokens)
    {
        if (token.isOr)
            continue;
        if (consumeOption(token, options, query))
            token.text.clear();
    }

    query.alternatives.emplace_back();
    for (auto& token : tokens)
    {
        if (token.isOr)
        {
            query.alternatives.emplace_back();
            continue;
        }
        if (token.text.empty())
            continue;

        QueryTerm term;
        if (!buildTerm(token, options, term, query))
            continue;
        if (query.alternatives.empty())
            query.alternatives.emplace_back();
        query.alternatives.back().push_back(std::move(term));
    }
    return query;
}

bool QueryParser::tokenize(std::string_view input, std::vector<Token>& tokens, std::string& error)
{
    size_t i = 0;
    const size_t n = input.size();
    while (i < n)
    {
        while (i < n && std::isspace(static_cast<unsigned char>(input[i])))
            ++i;
        if (i >= n)
            break;

        if (input[i] == '|')
        {
            Token orToken;
            orToken.isOr = true;
            tokens.push_back(std::move(orToken));
            ++i;
            continue;
        }

        Token token;
        if (input[i] == '!')
        {
            token.negated = true;
            ++i;
        }

        std::string text;
        char quote = 0;
        while (i < n)
        {
            const char c = input[i];
            if (quote)
            {
                if (c == quote)
                {
                    quote = 0;
                    ++i;
                    continue;
                }
                if (c == '\\' && i + 1 < n)
                {
                    text.push_back(input[i + 1]);
                    i += 2;
                    continue;
                }
                text.push_back(c);
                ++i;
                continue;
            }

            if (std::isspace(static_cast<unsigned char>(c)) || c == '|')
                break;
            if (c == '"' || c == '\'')
            {
                quote = c;
                ++i;
                continue;
            }
            if (c == '\\' && i + 1 < n)
            {
                text.push_back(input[i + 1]);
                i += 2;
                continue;
            }
            if (c == ':' && token.colon == std::string::npos)
                token.colon = text.size();
            text.push_back(c);
            ++i;
        }

        if (quote)
        {
            error = "Unterminated quote";
            return false;
        }
        token.text = std::move(text);
        if (!token.text.empty() || token.negated)
            tokens.push_back(std::move(token));
    }
    return true;
}

bool QueryParser::consumeOption(Token& token, QueryOptions& options, Query& query)
{
    if (token.colon == std::string::npos)
        return false;

    const std::string name = lowerCopy(token.text.substr(0, token.colon));
    const std::string value = token.text.substr(token.colon + 1);

    if (name == "case")
        options.caseSensitive = value.empty() ? true : truthy(value);
    else if (name == "nocase")
        options.caseSensitive = false;
    else if (name == "regex")
        options.regex = value.empty() ? true : truthy(value);
    else if (name == "noregex")
        options.regex = false;
    else if (name == "ww" || name == "wholeword")
        options.wholeWord = value.empty() ? true : truthy(value);
    else if (name == "noww" || name == "nowholeword")
        options.wholeWord = false;
    else if (name == "count" || name == "limit" || name == "max_results_count")
        query.limit = static_cast<uint32_t>(std::clamp<long long>(std::atoll(value.c_str()), 0, 1000000));
    else if (name == "sort" || name == "ascending" || name == "descending" || name == "diacritics")
    {
        // Accepted for syntax compatibility; ordering lives in the UI/config.
    }
    else
        return false;
    return true;
}

bool QueryParser::buildTerm(Token& token, const QueryOptions& options, QueryTerm& term, Query& query)
{
    const std::string lowerText = lowerCopy(token.text);
    std::string fieldName;
    std::string value;
    if (token.colon != std::string::npos)
    {
        fieldName = lowerCopy(token.text.substr(0, token.colon));
        value = token.text.substr(token.colon + 1);
    }
    else
        value = token.text;

    term.negated = token.negated;
    term.caseSensitive = options.caseSensitive;
    term.wholeWord = options.wholeWord;
    term.regex = options.regex;

    auto prepareText = [&](std::string_view raw) {
        term.raw = std::string(raw);
        if (term.regex)
            term.text = std::string(raw);
        else
            term.text = options.caseSensitive ? std::string(raw) : FileRecord::toLowerAscii(raw);
        if (!term.regex && hasWildcard(raw))
            term.wildcard = true;
    };

    auto compileRegex = [&]() -> bool {
        if (!term.regex)
            return true;
        try
        {
            auto flags = std::regex::ECMAScript;
            if (!options.caseSensitive)
                flags |= std::regex::icase;
            term.compiled = std::make_shared<std::regex>(term.text, flags);
            return true;
        }
        catch (const std::regex_error& e)
        {
            query.valid = false;
            query.error = "Invalid regex: " + std::string(e.what());
            return false;
        }
    };

    if (token.colon == std::string::npos)
    {
        prepareText(value);
        term.field = options.matchPath ? QueryField::Path : QueryField::Any;
        return compileRegex();
    }

    if (fieldName == "ext" || fieldName == "extension")
    {
        term.field = QueryField::Extension;
        for (auto& item : splitList(value, ';'))
        {
            if (item.empty())
                continue;
            if (item.front() == '.')
                item.erase(item.begin());
            term.extensions.push_back(lowerCopy(item));
        }
        if (term.extensions.empty())
            term.extensions.push_back(lowerCopy(value));
        return true;
    }

    if (fieldName == "audio" || fieldName == "video" || fieldName == "pic" || fieldName == "image" ||
        fieldName == "doc" || fieldName == "document" || fieldName == "exe" || fieldName == "zip")
    {
        term.field = QueryField::Extension;
        appendTypeExtensions(fieldName == "image" ? "pic" : fieldName == "document" ? "doc" : fieldName,
                             term.extensions);
        return true;
    }

    if (fieldName == "type")
    {
        term.field = QueryField::Extension;
        appendTypeExtensions(lowerCopy(value), term.extensions);
        if (term.extensions.empty())
        {
            query.valid = false;
            query.error = "Unknown file type: " + value;
            return false;
        }
        return true;
    }

    if (fieldName == "file")
    {
        term.field = QueryField::Kind;
        term.kind = EntryKind::Regular;
        return true;
    }
    if (fieldName == "folder" || fieldName == "dir")
    {
        term.field = QueryField::Kind;
        term.kind = EntryKind::Directory;
        return true;
    }
    if (fieldName == "symlink")
    {
        term.field = QueryField::Kind;
        term.kind = EntryKind::Symlink;
        return true;
    }
    if (fieldName == "kind")
    {
        term.field = QueryField::Kind;
        const std::string kind = lowerCopy(value);
        if (kind == "file")
            term.kind = EntryKind::Regular;
        else if (kind == "folder" || kind == "dir")
            term.kind = EntryKind::Directory;
        else if (kind == "symlink")
            term.kind = EntryKind::Symlink;
        else
        {
            query.valid = false;
            query.error = "Unknown kind: " + value;
            return false;
        }
        return true;
    }

    if (fieldName == "size")
    {
        term.field = QueryField::Size;
        if (!matcher::parseSizeCondition(value, term.numeric))
        {
            query.valid = false;
            query.error = "Invalid size: " + value;
            return false;
        }
        return true;
    }

    if (fieldName == "dm" || fieldName == "datemodified" || fieldName == "date_modified")
    {
        term.field = QueryField::Modified;
        if (!matcher::parseDateCondition(value, term.numeric))
        {
            query.valid = false;
            query.error = "Invalid date: " + value;
            return false;
        }
        return true;
    }

    if (fieldName == "name")
    {
        term.field = QueryField::Name;
        prepareText(value);
        return compileRegex();
    }
    if (fieldName == "path")
    {
        term.field = QueryField::Path;
        prepareText(value);
        return compileRegex();
    }
    if (fieldName == "parent")
    {
        term.field = QueryField::Parent;
        prepareText(value);
        return true;
    }
    if (fieldName == "infolder")
    {
        term.field = QueryField::Path;
        prepareText(value);
        return true;
    }
    if (fieldName == "startwith" || fieldName == "endwith" || fieldName == "wfn" || fieldName == "wholefilename")
    {
        term.field = options.matchPath ? QueryField::Path : QueryField::Any;
        std::string pattern = value;
        if (fieldName == "startwith")
            pattern += "*";
        else if (fieldName == "endwith")
            pattern.insert(pattern.begin(), '*');
        term.raw = token.text;
        term.text = options.caseSensitive ? pattern : FileRecord::toLowerAscii(pattern);
        term.wildcard = true;
        term.regex = false;
        term.wholeWord = false;
        return true;
    }

    // Unknown functions stay literal, which keeps URLs and filenames with a
    // colon searchable instead of silently broadening the query.
    term.field = options.matchPath ? QueryField::Path : QueryField::Any;
    prepareText(lowerText);
    return compileRegex();
}

void QueryParser::appendTypeExtensions(std::string_view type, std::vector<std::string>& out)
{
    static const std::vector<std::string> audio = {"mp3", "flac", "wav", "ogg", "m4a", "aac", "wma", "opus", "aiff"};
    static const std::vector<std::string> video = {"mp4", "mkv", "avi", "mov", "webm", "wmv", "flv", "m4v", "mpg", "mpeg"};
    static const std::vector<std::string> pic = {"jpg", "jpeg", "png", "gif", "bmp", "webp", "svg", "tif", "tiff", "heic", "avif"};
    static const std::vector<std::string> doc = {"pdf", "doc", "docx", "xls", "xlsx", "ppt", "pptx", "odt", "ods", "odp", "txt", "md", "rtf", "csv"};
    static const std::vector<std::string> exe = {"exe", "bin", "appimage", "sh", "so", "dll", "run", "deb", "rpm"};
    static const std::vector<std::string> zip = {"zip", "tar", "gz", "bz2", "xz", "7z", "rar", "zst", "tgz", "tbz2"};

    const std::vector<std::string>* list = nullptr;
    if (type == "audio")
        list = &audio;
    else if (type == "video")
        list = &video;
    else if (type == "pic" || type == "image")
        list = &pic;
    else if (type == "doc" || type == "document")
        list = &doc;
    else if (type == "exe")
        list = &exe;
    else if (type == "zip" || type == "compressed")
        list = &zip;

    if (!list)
        return;
    out.insert(out.end(), list->begin(), list->end());
}

std::vector<std::string> QueryParser::splitList(std::string_view value, char separator)
{
    std::vector<std::string> items;
    size_t begin = 0;
    while (begin <= value.size())
    {
        const size_t sep = value.find(separator, begin);
        std::string item = trimCopy(value.substr(begin, sep == std::string_view::npos ? value.size() - begin : sep - begin));
        if (!item.empty())
            items.push_back(std::move(item));
        if (sep == std::string_view::npos)
            break;
        begin = sep + 1;
    }
    return items;
}

} // namespace el
