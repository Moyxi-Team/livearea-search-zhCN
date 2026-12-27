# 变更记录

## v1.0.4-zhCN.2 — 2026-12-27

源码重编版，替换原来的二进制补丁路线。

**新增**

- 拼音 / 首字母检索：`youxi`、`yx` → 游戏，`gwlr` → 怪物猎人。汉字按 GB2312 主读音展开（6763 字 / 400 音节），只对纯 ASCII 查询生效。
- 气泡名检索：读取 `ur0:shell/db/app.db` 的 `tbl_appinfo_icon.title`，与系统 `SceLsdb` 官方标题合并，显示用气泡名、官方标题保留为检索别名。
- `tools/gen_pinyin_table.py`：拼音表生成脚本，可复现 `src/core/pinyin_table.h`。

**修复**

- 中文输入无候选：`ime_param.option` 由置位 `SCE_IME_OPTION_NO_ASSISTANCE` 改为清位。
- 官方标题带换行导致结果行空白：换行／回车／制表符折叠为单个空格。
- 气泡名读取：不再依赖 `SceSqlite`（3.65 上 `SceShell` 进程解析失败，日志 `SceSqlite export resolve failed`），改为按 SQLite 文件格式只读解析，支持溢出页。

**校验值**

- `dist/livearea_search.suprx` 65616 字节，MD5 `010992D8D4233AB8EC2ABE5E97CE6BD0`
- `dist/livearea_search_plugin.rco` 9005 字节，MD5 `A3459E53F218FAA37FD65AAED5B972A5`（未改动）

## v1.0.4-zhCN.1 — 2026-12-27

- 二进制汉化 + 系统输入法候选修复（`.suprx` 段1 `0x4A66` 一字节：`orr.w r3,r3,#4` → `bic.w r3,r3,#4`）。
- 汉化：`暂无记录` / `没有匹配的应用` / `共%u项` / `最近`；`Close` 保留英文（.rco 空间不足）。
- 产物 43604 字节，MD5 `C3C384CA0DC47E195ABA7F219E488594`，现保留在 `refs/livearea_search_imefix_binaryonly.suprx`。
