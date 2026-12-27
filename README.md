# LiveArea Search 简体中文版（源码重编 · 中文输入修复 · 拼音检索 · 气泡名检索）

基于 [devnoname120/livearea-search](https://github.com/devnoname120/livearea-search) **v1.0.4** 的简体中文加强版。

与之前的二进制汉化版不同，**本版是从上游源码重新编译**，因此可以做二进制补丁做不到的事：中文输入候选、拼音／首字母检索、气泡名（改名后的名字）与官方标题双来源检索。

- 适用机型：PS Vita / PS TV，3.60 / 3.65 系列（实机在 3.65 + enso_ex v5.0 上验证）
- 安装位置：`ur0:/tai/livearea_search/`，需要 taiHEN（`*main` 注入）

---

## 一、和官方英文原版有什么不同

| 项目 | 官方英文原版 v1.0.4 | 本版 |
| --- | --- | --- |
| 界面语言 | 英文 | 简体中文 |
| 输入中文 | 拼音键盘能切出来，但**没有任何候选汉字**，等于打不出中文 | 候选汉字正常出现，可上屏、可搜 |
| 中文搜索 | 必须先上屏才能搜，且只能搜官方标题 | 上屏可搜，**未上屏的拼音串也能搜**（`youxi` → 游戏） |
| 拼音／首字母 | 无 | 全拼与首字母都能命中（`youxi`、`yx` → 游戏；`gwlr` → 怪物猎人） |
| 检索名称来源 | 只有系统 `SceLsdb` 的官方标题 | 官方标题 **+** `app.db` 里气泡显示名（气泡改名工具改过的名字也能搜到） |
| 名字显示 | 官方标题原样输出，标题内带换行时**结果行整行空白** | 换行／回车／制表符折叠成空格，显示气泡名优先，不再空白 |
| 文件大小 | 43604 字节 | 65616 字节（多了拼音表与 SQLite 解析代码） |

一句话：原版是「英文界面 + 打不出中文」；本版是「中文界面 + 能打中文 + 能用拼音找 + 改过名的气泡也能找」。

---

## 二、具体改了什么

所有改动都在本插件自身，**不修改任何系统文件**：不动 `app.db`、不动 `iconlayout.ini`、不动 `boot_config.txt`。

### 1. 界面汉化

| 原文 | 本版 |
| --- | --- |
| `No recent apps` | `暂无记录` |
| `No matching apps` | `没有匹配的应用` |
| `%u entries` | `共%u项` |
| `Recent` | `最近` |

`Close` 保留英文：该位置在 `.rco` 里可用空间只有 6 字节，中文 UTF-8 序列更长，硬改会破坏相邻数据。

### 2. 中文输入修复（重点）

上游源码在弹出键盘时主动关掉了系统输入法的「输入辅助」：

```cpp
// src/vita/search_overlay.cpp
const int kImeOptionNoAssistance = 0x04;   // = SCE_IME_OPTION_NO_ASSISTANCE

// BeginImeEdit() 内
ime_param.option |= kImeOptionNoAssistance;   // 原版：置位 → 关闭候选词
```

结果就是：键盘布局能切到中文拼音，但候选汉字列表被关闭，怎么打都上不了屏。本版改成清位：

```cpp
ime_param.option &= ~kImeOptionNoAssistance;  // 本版：保持候选词与联想
```

> 早期版本是用二进制补丁实现同样的效果：段1 解压后 `0x4A66` 处 `43 F0 04 03`（`orr.w r3,r3,#4`）改成 `23 F0 04 03`（`bic.w r3,r3,#4`），整份文件只差 1 个字节。本版是源码改，效果一致。脚本仍留在 `tools/patch_input_fix.py`，供只想打补丁不想重编的人使用。

### 3. 拼音与首字母检索

新增拼音检索层，源码级三处：

| 文件 | 作用 |
| --- | --- |
| `src/core/pinyin_table.h` | 6763 个汉字、400 个音节的主读音表（无调），由 `tools/gen_pinyin_table.py` 生成 |
| `src/core/pinyin.cpp` | `BuildPinyinKeys()`：把 UTF-8 标题展开成「全拼」与「首字母」两个检索键 |
| `include/livearea_search/pinyin.h` | 对外接口 |

规则：

- 只有查询串是**纯 ASCII 字母数字**时才走拼音匹配（中文查询不影响原有匹配）；
- 全拼前缀、首字母前缀优先，随后是全拼／首字母的包含匹配；
- 汉字按 GB2312 主读音（多音字取主读音），ASCII 字母数字原样保留，标点符号忽略；
- 生效时间点在「未上屏」阶段也算：输入 `youxi` 但还没选字，列表已经能出结果。

主机侧算例（构建时自动跑）：

| 输入 | 命中 |
| --- | --- |
| `youxi` | 游戏 |
| `yx` | 游戏 |
| `zzhx` | 最终幻想X |
| `wdsj` | 我的世界 |
| `gwlr` | 怪物猎人 携带版3 |

### 4. 两个名称来源：官方标题 + 气泡名

PS Vita 上的应用名有两个来源，原版只用了第一个：

| 来源 | 读取方式 | 谁改的 |
| --- | --- | --- |
| 官方标题 | 系统 `SceLsdb` 的 `GetTitle`（`title` / `short_title` / `name` 依次回退） | 游戏本体 PARAM.SFO |
| 气泡名 | `ur0:shell/db/app.db` → `tbl_appinfo_icon.title` | 气泡改名工具（如 [FakeName-Changer](https://github.com/Moyxi-Team/FakeName-Changer-For-PSVita-zhCN)） |

本版把两者合并：**显示优先用气泡名**（和桌面上看到的一致），官方标题作为检索别名保留；反之若某个应用只有官方标题，也只影响显示、不影响检索。两个来源的名字都能搜到。

副作用修复：官方标题常带换行，例如 `刀劍神域\n―虛空斷章―`，原版直接把带换行的字符串塞进单行结果，整行渲染成空白。本版在 `catalog_record.cpp` 里把换行、回车、制表符折叠成单个空格并去首尾空格。

### 5. 气泡名的读取方式：不依赖系统 `SceSqlite`

这一点花了不少时间。最初设想是调用系统 SQLite 模块去查 `app.db`，实机日志直接给出答案：

```
appdb names: SceSqlite export resolve failed
```

在 3.65 的 `SceShell` 进程里，按 SDK 的库 NID 解析 `SceSqlite` 导出会失败，气泡名一条都读不到。所以本版改为**按 SQLite 文件格式直接只读解析** `ur0:shell/db/app.db`：

- 只读页 1（`sqlite_master`），找到 `tbl_appinfo_icon` 的根页号；
- 遍历该表的 B-tree 叶子页，只取 `titleId` 与 `title` 两列；
- 支持大字段的溢出页（payload 跨页拼接）；
- 全程只读文件，不写、不改、不建临时文件；任何一步失败就静默降级回只用官方标题，绝不影响插件加载。

开发时用设备导出的同一份 `app.db` 做了逐字对照：`tbl_appinfo_icon` 共 270 行（242 个游戏标题 + 28 个分类文件夹），解析结果与 `sqlite3` 查询 242 条游戏标题完全一致。解析成功时日志会写 `appdb names: parsed 242`。

---

## 三、文件与校验值

### 成品（放到设备就能用）

| 文件 | 大小 | MD5 |
| --- | --- | --- |
| `dist/livearea_search.suprx` | 65616 | `010992D8D4233AB8EC2ABE5E97CE6BD0` |
| `dist/livearea_search_plugin.rco` | 9005 | `A3459E53F218FAA37FD65AAED5B972A5` |

`.rco` 与官方 v1.0.4 完全一致，未作任何改动，随包提供只为安装方便。

### 参照版本（仅供比对与回退）

| 文件 | 大小 | MD5 | 说明 |
| --- | --- | --- | --- |
| `refs/livearea_search_v1.0.4_original.suprx` | 43604 | `1496EB35FEF146FDC9E9760898409A68` | 上游官方原版 |
| `refs/livearea_search_zh_no_imefix.suprx` | 43604 | `CB363C1189A3280E659EB7655F7495FE` | 只有汉化，没修输入法（中间版本） |
| `refs/livearea_search_imefix_binaryonly.suprx` | 43604 | `C3C384CA0DC47E195ABA7F219E488594` | 二进制汉化 + IME 修复（无拼音、无气泡名，本版的前身） |

---

## 四、安装

1. 把 `dist/` 下两个文件放进设备：

   ```
   ur0:/tai/livearea_search/livearea_search.suprx
   ur0:/tai/livearea_search/livearea_search_plugin.rco
   ```

   `.rco` 必须和 `.suprx` 同目录。装过旧版的话，只替换 `.suprx` 即可，`.rco` 不用换。

2. `ur0:/tai/config.txt` 的 `*main` 段确认有这一行（已装过则无需重复添加）：

   ```
   *main
   ur0:tai/livearea_search/livearea_search.suprx
   ```

3. 重启设备，或重新载入 taiHEN 配置。

4. 调出搜索（默认 `L` + `R` + `Select`）：键盘里切到中文，候选汉字应正常出现；打 `youxi` 不上屏也能看到「游戏」。

---

## 五、已验证 / 未验证

实机：3.65 + enso_ex v5.0，`ur0:/tai/livearea_search/`。

- 已验证：插件正常加载进主界面；中文输入候选可上屏；拼音与首字母检索命中；气泡名被读取，「刀剑」可同时命中多款改名后的刀剑神域；官方标题带换行不再出现空白行；未上屏拼音可搜。
- 已验证：写入设备后回读 MD5 与本地一致，导入库表未新增系统依赖。
- 未验证：3.60 真机、PS TV、其他固件组合；非 GB2312 汉字（生僻字、繁体异体字）的拼音检索会走不到，按 Unicode 原文匹配仍然有效。

出问题请附：系统版本、插件目录列表、`ur0:/data/livearea_search/` 下的日志（含 `appdb_names.log`）。

---

## 六、回退

| 目标 | 操作 |
| --- | --- |
| 退回二进制汉化 + IME 修复版 | 用 `refs/livearea_search_imefix_binaryonly.suprx` 覆盖设备上的 `.suprx` |
| 退回纯汉化版 | 用 `refs/livearea_search_zh_no_imefix.suprx` 覆盖 |
| 退回官方英文原版 | 用 `refs/livearea_search_v1.0.4_original.suprx` 覆盖 |

覆盖后重启生效。`.rco` 各版本通用，不用换。若插件异常导致无法进主界面，按住 `L` 启动可跳过 taiHEN 插件进入系统，再用 FTP/文件管理器换回旧文件。

---

## 七、从源码构建

本仓库 `src/` `include/` `core` 目录为本分支改动过与新增的源文件，完整可编译源码树见 Release 附件的源码包。

依赖：

- [VitaSDK](https://vitasdk.org/)（`arm-vita-eabi` 工具链）
- `ScePaf` 相关头与 stub（上游同款依赖）

构建时注意一点：本分支新增了 `ScePafStdc`、`ScePafThread` 两个导入库，如果本地 stub 的变量都指向 `.vitalink.vstubs.ScePaf`，链接出的 `.suprx` 会在启动时崩溃（进不去主界面）。判断方法是检查生成物导入表的库名是否与设备可用版一致。本分支的产物已核对：14 条导入库逐条一致，槽位 02 为 `ScePafStdc`、槽位 07 为 `ScePafThread`。

拼音表不需要手工维护：

```bash
python tools/gen_pinyin_table.py > src/core/pinyin_table.h
```

脚本用 GB2312 汉字集 + `pypinyin` 主读音生成 6763 条记录、400 个音节，可重复生成，输出与原表逐条一致。

---

## 八、致谢与授权

- 上游：[devnoname120/livearea-search](https://github.com/devnoname120/livearea-search)（作者 devnoname120），版权归原作者。
- 气泡名思路与中文输入参考：[Moyxi-Team/FakeName-Changer-For-PSVita-zhCN](https://github.com/Moyxi-Team/FakeName-Changer-For-PSVita-zhCN)。
- 本仓库只做简体中文本地化与缺陷修复，遵循上游授权条款；上游若无明确协议，使用前请自行确认。
