#pragma once

#include "core/Types.h"
#include "search/Query.h"
#include "ui/Fonts.h"
#include "ui/RenderUtils.h"
#include "ui/RowRenderer.h"

#include <functional>
#include <string>

namespace el {
class Config;
}

namespace el::ui {

struct ResultTableContext
{
    const SearchResponse& response;
    const Query& query;
    const FontSet& fonts;
    Config& config;
    int& selected;
    int& contextRow;
    float maxSizeLog = 1.0f;
    bool scanning = false;
    uint64_t scannedRecords = 0;
    std::string submittedText;

    std::function<void(int index, bool reveal)> onOpen;
    std::function<void(int index, bool folder)> onCopy;
    std::function<void(SortKey key, SortOrder order)> onSort;
};

class ResultTable
{
public:
    explicit ResultTable(const FontSet& fonts)
        : rowRenderer_(fonts)
        , fonts_(fonts)
    {
    }

    void render(const ResultTableContext& context, ImVec2 origin, float width, float height);
    void scrollToSelection() { scrollToSelected_ = true; }

private:
    ResultColumns computeColumns(ImVec2 origin, float width) const;
    void renderHeader(const ResultTableContext& context, const ResultColumns& columns,
                      ImVec2 origin);
    void renderRows(const ResultTableContext& context, const ResultColumns& columns,
                    ImVec2 origin, float width, float height);

    RowRenderer rowRenderer_;
    const FontSet& fonts_;
    bool scrollToSelected_ = false;
};

} // namespace el::ui
