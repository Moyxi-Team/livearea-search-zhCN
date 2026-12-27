#pragma once

#include <cstddef>

#include <livearea_search/types.h>

namespace livearea_search {

// 读取 ur0:shell/db/app.db 中 tbl_appinfo_icon.title，也就是 LiveArea 气泡上显示的名字。
// 气泡改名工具改的就是这个字段；系统 SceLsdb 的 GetTitle 读的是另一处（官方标题），
// 所以两者需要合并使用。全程只读，任何一步失败都静默降级，不影响插件加载。
class AppDbNames {
public:
    AppDbNames();

    void Reset();
    bool Load(const char* db_path);
    const String* Find(const char* title_id) const;
    std::size_t size() const;

private:
    Vector<String> title_ids_;
    Vector<String> titles_;
};

} // namespace livearea_search
