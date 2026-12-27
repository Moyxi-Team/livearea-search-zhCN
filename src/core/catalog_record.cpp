#include <livearea_search/catalog_record.h>
#include <livearea_search/launch_uri.h>

namespace livearea_search {

namespace {

const char* NonNull(const char* value) {
    return value == NULL ? "" : value;
}

// 官方标题里常带换行（例如「刀劍神域\n―虛空斷章―」），单行结果行渲染时会整行空白。
// 这里统一把换行、回车、制表符折叠成单个空格，并去掉首尾空格。
String SanitizeSingleLine(const char* value) {
    String result;
    const char* text = NonNull(value);
    bool pending_space = false;
    for (std::size_t index = 0; text[index] != '\0'; ++index) {
        const char raw = text[index];
        const bool is_separator =
            raw == '\n' || raw == '\r' || raw == '\t' || raw == ' ';
        if (is_separator) {
            pending_space = !result.empty();
            continue;
        }
        if (pending_space) {
            result.push_back(' ');
            pending_space = false;
        }
        result.push_back(raw);
    }
    return result;
}

String FirstUsable(const char* primary, const char* secondary, const char* tertiary) {
    String value = SanitizeSingleLine(primary);
    if (!NormalizeForSearch(value).empty()) {
        return value;
    }
    value = SanitizeSingleLine(secondary);
    if (!NormalizeForSearch(value).empty()) {
        return value;
    }
    value = SanitizeSingleLine(tertiary);
    if (!NormalizeForSearch(value).empty()) {
        return value;
    }
    return String();
}

} // namespace

bool BuildCatalogRecord(const CatalogMetadataView& metadata, AppRecord& record) {
    const String title_id(NonNull(metadata.title_id));
    if (!metadata.has_home_bubble ||
        metadata.bootable == 0 ||
        !IsValidTitleId(title_id)) {
        return false;
    }

    // 来源一：系统 SceLsdb 的官方标题（title / short_title / name 依次回退）。
    const String official_title = FirstUsable(
        metadata.title,
        metadata.short_title,
        metadata.app_name);
    // 来源二：app.db 里 tbl_appinfo_icon.title，即 LiveArea 气泡上显示的名字（气泡改名工具改的就是它）。
    const String bubble_title = SanitizeSingleLine(metadata.bubble_title);

    String display_title = bubble_title;
    if (NormalizeForSearch(display_title).empty()) {
        display_title = official_title;
    }
    if (NormalizeForSearch(display_title).empty()) {
        display_title = title_id;
    }

    record.title_id = title_id;
    record.display_title = display_title;
    record.app_name = SanitizeSingleLine(metadata.app_name);
    record.category = NonNull(metadata.category);
    record.icon_path = NonNull(metadata.icon_path);
    record.launchable = true;

    // 显示用气泡名（与桌面看到的一致），官方标题作为检索别名保留，
    // 这样两个来源的名字都能被搜到。
    if (!NormalizeForSearch(bubble_title).empty() &&
        !NormalizeForSearch(official_title).empty() &&
        bubble_title != official_title) {
        record.alias_title = official_title;
    } else {
        record.alias_title.clear();
    }
    return true;
}

} // namespace livearea_search
