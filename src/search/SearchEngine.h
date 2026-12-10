#pragma once

#include "core/Types.h"
#include "search/Query.h"

#include <vector>

namespace el {

class SearchEngine
{
public:
    static SearchResponse execute(const std::vector<FileRecord>& records,
                                  const Query& query,
                                  uint32_t requestedLimit,
                                  SortKey sortKey,
                                  SortOrder sortOrder);

    static bool lessThan(const FileRecord& a, const FileRecord& b, SortKey key, SortOrder order);

private:
    static int comparePrimary(const FileRecord& a, const FileRecord& b, SortKey key);
};

} // namespace el
