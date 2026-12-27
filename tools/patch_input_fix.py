#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
LiveArea Search 中文输入修复补丁
=================================

作用
----
把 `ime_param.option |= SCE_IME_OPTION_NO_ASSISTANCE`(0x04) 改成
`ime_param.option &= ~SCE_IME_OPTION_NO_ASSISTANCE`，
让系统输入法恢复候选词/联想，从而可以输入中文。

背景
----
上游源码 `src/vita/search_overlay.cpp`:
    第 25 行  const int kImeOptionNoAssistance = 0x04;
    第 728 行 ime_param.option |= kImeOptionNoAssistance;

0x04 是 PSV SDK 的 SCE_IME_OPTION_NO_ASSISTANCE「关闭输入辅助」。
关掉后键盘仍有中文拼音布局，但没有任何候选汉字可选，等于打不出中文。

补丁点
------
SELF 段1 解压后（46684 字节）偏移 0x4A66：
    修改前  43 F0 04 03   ->  orr.w r3, r3, #4     (置位)
    修改后  23 F0 04 03   ->  bic.w r3, r3, #4     (清位)

ARM Thumb-2 立即数数据操作编码:
    1111 0i0 OOOO S Rn 0 imm3 Rd imm8
    OOOO = 0100 (ORR) -> 0xF040 | Rn
    OOOO = 0001 (BIC) -> 0xF020 | Rn
因此 0xF043 -> 0xF023，小端字节 0x43 -> 0x23，只需改 1 个字节。

用法
----
    python patch_input_fix.py <输入.suprx> <输出.suprx>

输入应为未打过本补丁的版本（纯汉化版或官方原版）。
脚本会自动校验补丁点内容，不符合则中止，不会误伤。
"""

import zlib
import sys
import os
import hashlib

# SELF 布局（v1.0.4）
SEG1_OFF = 0x1000        # 段1 物理偏移
SEG1_CLEN = 30356        # 段1 压缩长度（段表登记值）
SEG2_OFF = 0x86B0        # 段2 物理偏移
SEG2_CLEN = 9123

PATCH_OFF = 0x4A66                      # 段1 解压后的补丁偏移
ORIG_BYTES = bytes.fromhex("43f00403")  # orr.w r3, r3, #4
PATCHED_BYTES = bytes.fromhex("23f00403")  # bic.w r3, r3, #4

# 重压缩参数：与上游产物一致，level=6 / memLevel=7 / strategy=default
ZLIB_LEVEL = 6
ZLIB_MEMLEVEL = 7
ZLIB_STRATEGY = zlib.Z_DEFAULT_STRATEGY


def md5(b):
    return hashlib.md5(b).hexdigest().upper()


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        print("用法: python patch_input_fix.py <输入.suprx> <输出.suprx>")
        return 2

    src, dst = sys.argv[1], sys.argv[2]
    data = bytearray(open(src, "rb").read())
    print("输入: %s" % src)
    print("  大小: %d 字节   MD5=%s" % (len(data), md5(bytes(data))))

    if data[:4] != b"SCE\x00":
        print("错误: 不是 SCE SELF 文件")
        return 1

    raw = zlib.decompress(bytes(data[SEG1_OFF:SEG1_OFF + SEG1_CLEN]))
    print("  段1 解压: %d 字节" % len(raw))
    if len(raw) != 46684:
        print("警告: 段1 解压长度不是预期的 46684，仍继续校验补丁点")

    cur = raw[PATCH_OFF:PATCH_OFF + 4]
    print("  补丁点 0x%X 当前内容: %s" % (PATCH_OFF, cur.hex()))

    if cur == PATCHED_BYTES:
        print("  该文件已经打过本补丁，无需重复处理")
        return 0
    if cur != ORIG_BYTES:
        print("错误: 补丁点内容与预期不符（期望 %s），为避免误伤已中止"
              % ORIG_BYTES.hex())
        return 1

    new_raw = bytearray(raw)
    new_raw[PATCH_OFF] = 0x23
    print("  写入补丁: %s -> %s  (orr.w #4 -> bic.w #4)"
          % (ORIG_BYTES.hex(), PATCHED_BYTES.hex()))

    co = zlib.compressobj(ZLIB_LEVEL, zlib.DEFLATED, 15,
                          ZLIB_MEMLEVEL, ZLIB_STRATEGY)
    comp = co.compress(bytes(new_raw)) + co.flush()
    print("  重压缩: %d 字节 / 段容量 %d" % (len(comp), SEG1_CLEN))
    if len(comp) > SEG1_CLEN:
        print("错误: 压缩后超出段容量，中止")
        return 1

    out = bytearray(data)
    out[SEG1_OFF:SEG1_OFF + SEG1_CLEN] = comp + b"\x00" * (SEG1_CLEN - len(comp))

    # ---- 自校验 ----
    chk = zlib.decompress(bytes(out[SEG1_OFF:SEG1_OFF + SEG1_CLEN]))
    assert bytes(chk) == bytes(new_raw), "回验失败: 解压内容不一致"

    diff = [i for i in range(len(raw)) if raw[i] != chk[i]]
    print("  回验: 解压长度 %d，与原版差异 %d 字节 %s"
          % (len(chk), len(diff), [hex(x) for x in diff]))
    assert diff == [PATCH_OFF], "回验失败: 差异范围超出补丁点"

    s2a = zlib.decompress(bytes(data[SEG2_OFF:SEG2_OFF + SEG2_CLEN]))
    s2b = zlib.decompress(bytes(out[SEG2_OFF:SEG2_OFF + SEG2_CLEN]))
    assert s2a == s2b, "回验失败: 段2 被意外修改"
    print("  段2 未变动")

    assert len(out) == len(data), "回验失败: 文件总大小改变"

    open(dst, "wb").write(bytes(out))
    print("\n输出: %s" % dst)
    print("  大小: %d 字节   MD5=%s" % (len(out), md5(bytes(out))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
