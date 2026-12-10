#pragma once

#include "search/Query.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace el {

struct QueryOptions
{
    bool matchPath = false;
    bool caseSensitive = false;
    bool regex = false;
    bool wholeWord = false;
    uint32_t limit = 0;
};

class QueryParser
{
public:
    static Query parse(std::string_view input, const QueryOptions& defaults);

private:
    struct Token
    {
        std::string text;
        size_t colon = std::string::npos;
        bool negated = false;
        bool isOr = false;
    };

    static bool tokenize(std::string_view input, std::vector<Token>& tokens, std::string& error);
    static bool consumeOption(Token& token, QueryOptions& options, Query& query);
    static bool buildTerm(Token& token, const QueryOptions& options, QueryTerm& term, Query& query);
    static void appendTypeExtensions(std::string_view type, std::vector<std::string>& out);
    static std::vector<std::string> splitList(std::string_view value, char separator);
};

} // namespace el
