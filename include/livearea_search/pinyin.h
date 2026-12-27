#pragma once

#include <livearea_search/types.h>

namespace livearea_search {

// 由 UTF-8 标题生成拼音检索键：
//   full     —— 连续小写全拼，例如「游戏」-> youxi
//   initials —— 每字首字母，例如「游戏」-> yx
// 汉字按 GB2312 主读音展开，ASCII 字母数字原样保留（小写），
// 其余标点与符号忽略。
void BuildPinyinKeys(const String& utf8_text, String& full, String& initials);

// 判断字符串是否只由小写 ASCII 字母与数字组成（归一化后的查询串适用）。
bool IsAsciiAlnum(const String& text);

} // namespace livearea_search
