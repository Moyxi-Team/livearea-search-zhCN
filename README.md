# LiveArea Search 简体中文汉化版（含中文输入修复）

基于 [devnoname120/livearea-search](https://github.com/devnoname120/livearea-search) **v1.0.4** 的二进制汉化补丁，并修复 PS Vita 系统输入法打不出中文的问题。

> 本项目只修改 `.suprx` 内部字符串与一处 IME 选项位，不涉及上游源码构建，也不改动任何系统文件。

---

## 一、这个版本解决了什么

原版 LiveArea Search 在中文系统下有两个明显问题：

| 问题 | 表现 | 本版处理 |
| --- | --- | --- |
| 界面是英文 | 列表为空、无匹配、计数、时间分组全是英文 | 已汉化（`Close` 因字节空间不足保留英文） |
| 输入中文没候选 | 弹出键盘能切中文拼音，但没有任何候选汉字，打不出中文 | 已修复 |

第二个问题是本分支的重点。上游源码主动关闭了系统输入法的「输入辅助」：

```cpp
// src/vita/search_overlay.cpp:25
const int kImeOptionNoAssistance = 0x04;

// src/vita/search_overlay.cpp:728（BeginImeEdit 内）
ime_param.option |= kImeOptionNoAssistance;
```

`0x04` 即 PSV SDK 的 `SCE_IME_OPTION_NO_ASSISTANCE`，作用是关闭候选词与联想输入。副作用是：键盘布局仍可切到中文拼音，但缺少候选字列表，等于无法真正输入中文。

本版把这一位置位改为清位（`orr` → `bic`），系统输入法恢复候选词。

---

## 二、文件与校验值

### 成品（放进设备即可用）

| 文件 | 大小 | MD5 |
| --- | --- | --- |
| `dist/livearea_search.suprx` | 43604 | `C3C384CA0DC47E195ABA7F219E488594` |
| `dist/livearea_search_plugin.rco` | 9005 | `A3459E53F218FAA37FD65AAED5B972A5` |

`.rco` 与官方 v1.0.4 完全一致，未作任何改动，仅随包提供便于安装。

### 对照版本（仅供比对与回退，不必安装）

| 文件 | 大小 | MD5 | 说明 |
| --- | --- | --- | --- |
| `refs/livearea_search_v1.0.4_original.suprx` | 43604 | `1496EB35FEF146FDC9E9760898409A68` | 上游 v1.0.4 原始文件 |
| `refs/livearea_search_zh_no_imefix.suprx` | 43604 | `CB363C1189A3280E659EB7655F7495FE` | 只有汉化、未修输入（中间版本） |

三个 `.suprx` 都保持相同的文件大小 43604 字节，区别仅在压缩数据段内容。

---

## 三、安装

1. 把 `dist/` 下两个文件放进设备目录 `ur0:/tai/livearea_search/`

   ```
   ur0:/tai/livearea_search/livearea_search.suprx
   ur0:/tai/livearea_search/livearea_search_plugin.rco
   ```

   `.rco` 是界面资源，必须与 `.suprx` 放在同一目录。若你已经装过官方版，把目录里的 `.suprx` 替换掉即可，`.rco` 不用动。

2. 在 `ur0:/tai/config.txt` 的 `*main` 段加入一行（已装过则核对即可，无需重复添加）：

   ```
   *main
   ur0:tai/livearea_search/livearea_search.suprx
   ```

3. 重启设备；或在不重启的情况下重新载入 taiHEN 配置。

4. 打开 LiveArea 搜索（默认 `L` + `R` + `Select`，可在设置中确认），弹出键盘后切到中文，应能看到候选汉字并可正常搜索中文应用名。

---

## 四、中文输入的修复原理

### 补丁位置

PS Vita 的 `.suprx` 是 SCE SELF 容器，本文件结构：

| 段 | 物理偏移 | 压缩长度（段表登记） | 解压后长度 | 内容 |
| --- | --- | --- | --- | --- |
| 段1 | `0x1000` | 30356 | 46684 | 主代码（纯 Thumb-2，无 ELF 头） |
| 段2 | `0x86B0` | 9123 | 28524 | 数据段 |

段1 解压后偏移 `0x4A66` 处，对应源码 `BeginImeEdit()` 中的选项置位指令：

| | 字节 | 反汇编 | 含义 |
| --- | --- | --- | --- |
| 修改前 | `43 F0 04 03` | `orr.w r3, r3, #4` | 打开「关闭辅助」标志 |
| 修改后 | `23 F0 04 03` | `bic.w r3, r3, #4` | 清除「关闭辅助」标志 |

Thumb-2 数据操作编码为 `1111 0i0 OOOO S Rn 0 imm3 Rd imm8`，其中 `OOOO` 为操作码：`0100` 是 `ORR`（`0xF040 | Rn`），`0001` 是 `BIC`（`0xF020 | Rn`）。因此 `0xF043 → 0xF023`，小端字节序下只需把首字节 `0x43` 改成 `0x23`。

**整份文件只差这 1 个字节。** 段2、压缩段表、汉化字符串均未变动。

### 重压缩

修改后按上游相同参数重压段1，结果 30334 字节，未超过段表登记的 30356 字节容量，因此段表无需修改：

```python
zlib.compressobj(6, zlib.DEFLATED, 15, 7, zlib.Z_DEFAULT_STRATEGY)
```

完整可复现脚本见 `tools/patch_input_fix.py`，带补丁点内容校验，输入不对会直接中止，不会误伤其它文件。

```bash
python tools/patch_input_fix.py refs/livearea_search_zh_no_imefix.suprx out.suprx
# 输出 MD5 应为 C3C384CA0DC47E195ABA7F219E488594
```

### 编码层本来就是正常的

排查时专门确认过，本插件的 UTF-8 链路没有问题，不需要另做修复：

- 读取输入框：`src/vita/search_overlay.cpp` 用 `search_box_->GetString(query_wide)` 拿到 UTF-16，再经 `paf::common::Utf16ToUtf8()` 转 UTF-8。
- 匹配：`src/core/app_index.cpp` 的 `NormalizeForSearch()` 按 Unicode 码点处理，`AppendUtf8(codepoint, output)` 保留中日韩码点，匹配用字节串 `find()`。

也就是说：只要键盘能吐出候选汉字，搜索就能命中中文标题。唯一卡点就是那个被主动关掉的 IME 辅助选项。

---

## 五、与「气泡改名助手」中文输入修复的关系

本修复参考了同组织的 [FakeName-Changer-For-PSVita-zhCN](https://github.com/Moyxi-Team/FakeName-Changer-For-PSVita-zhCN)（气泡改名助手汉化版）中「系统输入法修复」的思路，但两者的病因并不相同：

| 项目 | 根因 | 修复方式 |
| --- | --- | --- |
| 气泡改名助手 | lpp-vita 引擎层：`utf2ascii` / `ascii2utf` 不是标准 UTF-8↔UTF-16 转换；`lua_input()` 回传缓冲区按字节数分配（2049），中文会溢出截断 | 改引擎源码：标准 UTF-8↔UTF-16 转换、缓冲区扩到 `2048*3+1`，并设 `supportedLanguages = 0x0001FFFF` |
| LiveArea Search | 应用层：主动 `option |= 0x04` 关闭候选词 | 二进制里把置位改清位 |

结论：改名项目的问题在「有候选词但回传乱码」，LiveArea Search 的问题在「根本没有候选词」。所以本分支不需要扩缓冲区、也不需要改语言支持位。

---

## 六、汉化范围

已汉化的字符串（在段2 数据段）：

| 原文 | 译文 |
| --- | --- |
| `No recent apps` | `暂无记录` |
| `No matching apps` | `没有匹配的应用` |
| `%u entries` | `共%u项` |
| `Recent` | `最近` |

`Close` 保留英文原样：该位置可用空间只有 6 字节，中文替换需要更长的 UTF-8 序列，强行改写会破坏相邻数据。

---

## 七、回退

出任何异常都可以退回**纯汉化版**或**官方原版**，两者都在 `refs/` 里：

| 目标 | 操作 | 恢复后 MD5 |
| --- | --- | --- |
| 退回纯汉化（只是又打不出中文） | 用 `refs/livearea_search_zh_no_imefix.suprx` 覆盖设备上的 `.suprx` | `CB363C1189A3280E659EB7655F7495FE` |
| 退回官方原版 | 用 `refs/livearea_search_v1.0.4_original.suprx` 覆盖 | `1496EB35FEF146FDC9E9760898409A68` |

覆盖后重启即可生效。`.rco` 两个版本通用，不用换。

---

## 八、验证状态（请务必阅读）

诚实说明当前验证程度：

- **已验证**：补丁过程可复现，脚本从纯汉化版生成的产物 MD5 与本项目发布文件一致；段1 解压后回验差异仅 `0x4A66` 一字节；段2 逐字节比对未变；文件总大小未变；成品已写入设备 `ur0:/tai/livearea_search/livearea_search.suprx` 并回读 MD5 一致（43604 字节 / `C3C384CA0DC47E195ABA7F219E488594`）。
- **未验证**：实机端到端的中文候选词与中文搜索命中。发布时尚未在设备上完成重启后的输入测试。

如果实机出现异常（键盘异常、插件不加载、界面错乱），按第七节回退并麻烦提 issue 说明现象与系统版本。

---

## 九、致谢与授权

- 上游项目：[devnoname120/livearea-search](https://github.com/devnoname120/livearea-search)（作者 devnoname120）。本项目仅做本地化与缺陷修复，版权归原作者。
- 输入法修复思路参考：[Moyxi-Team/FakeName-Changer-For-PSVita-zhCN](https://github.com/Moyxi-Team/FakeName-Changer-For-PSVita-zhCN)。
- 本项目遵循上游授权条款；若上游无明确协议，请在使用前自行确认。
