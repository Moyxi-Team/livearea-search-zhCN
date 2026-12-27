#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成 src/core/pinyin_table.h。

数据来源：GB2312 汉字集（一级 3755 + 二级 3008 = 6763 字）+ pypinyin 主读音（无声调）。
输出内容与 LiveArea Search 简体中文版内置表语义一致：
  kDeltas        每个汉字相对前一汉字码点的增量
  kSyllableIndex 每个汉字对应 kSyllables 的下标
  kSyllables     按「GB2312 遍历顺序首次出现」编号的音节表

用法：
  python tools/gen_pinyin_table.py > src/core/pinyin_table.h
依赖：
  pip install pypinyin
"""

from pypinyin import pinyin, Style


def gb2312_hanzi():
    """枚举 GB2312 区全部汉字（6763 个），按 Unicode 码点升序返回。

    表中按码点单调递增存放，运行时用「码点增量」定位，
    因此这里必须排序，否则 delta 会出现负数。
    """
    out = set()
    for hi in range(0xB0, 0xF8):
        for lo in range(0xA1, 0xFF):
            try:
                ch = bytes((hi, lo)).decode("gb2312")
            except UnicodeDecodeError:
                continue
            out.add(ch)
    return sorted(out, key=ord)


def main():
    hanzi = gb2312_hanzi()

    syllables = []
    index_of = {}
    entries = []  # (codepoint, syllable_index)

    for ch in hanzi:
        cp = ord(ch)
        reading = pinyin(ch, style=Style.NORMAL, heteronym=False)[0][0]
        si = index_of.get(reading)
        if si is None:
            si = len(syllables)
            index_of[reading] = si
            syllables.append(reading)
        entries.append((cp, si))

    deltas = []
    prev = entries[0][0]
    for cp, _ in entries:
        deltas.append(cp - prev)
        prev = cp

    lines = []
    w = lines.append
    w("// 由 tools/gen_pinyin_table.py 自动生成，请勿手工编辑。")
    w("// 数据来源：GB2312 汉字集 + pypinyin 主读音（无调）。")
    w("#pragma once")
    w("")
    w("namespace livearea_search {")
    w("namespace pinyin_data {")
    w("")
    w("const unsigned int kFirstCodepoint = 0x%04XU;" % entries[0][0])
    w("const unsigned int kEntryCount = %dU;" % len(entries))
    w("const unsigned int kSyllableCount = %dU;" % len(syllables))
    w("")

    w("// 每个条目：码点相对前一个码点的增量 + 音节下标")
    w("const unsigned short kDeltas[kEntryCount] = {")
    for i in range(0, len(deltas), 32):
        w("    " + ", ".join(str(v) for v in deltas[i:i + 32]) + ",")
    w("};")
    w("")

    w("const unsigned short kSyllableIndex[kEntryCount] = {")
    idx = [si for _, si in entries]
    for i in range(0, len(idx), 32):
        w("    " + ", ".join(str(v) for v in idx[i:i + 32]) + ",")
    w("};")
    w("")

    w("const char* const kSyllables[kSyllableCount] = {")
    for i in range(0, len(syllables), 12):
        w("    " + ", ".join('"%s"' % s for s in syllables[i:i + 12]) + ",")
    w("};")
    w("")
    w("} // namespace pinyin_data")
    w("} // namespace livearea_search")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
