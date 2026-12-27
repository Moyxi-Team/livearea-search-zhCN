#pragma once

#include <cstdint>

#include <livearea_search/app_index.h>

namespace livearea_search {

struct CatalogMetadataView {
    const char* title_id;
    const char* title;
    const char* short_title;
    const char* app_name;
    const char* category;
    const char* icon_path;
    bool has_home_bubble;
    std::int64_t bootable;
    // app.db 中 tbl_appinfo_icon.title，即 LiveArea 气泡显示名；无则为空字符串。
    const char* bubble_title;
};

bool BuildCatalogRecord(const CatalogMetadataView& metadata, AppRecord& record);

} // namespace livearea_search
