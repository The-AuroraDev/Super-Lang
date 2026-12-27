# Super-Lang 结构重构说明与迭代规划（v0.0.1）

> 基线提交：`3cfe43b`；重构完成提交：`7ef297b`
> 约束：不改变核心功能与对外行为（CLI 命令/输出、词法与语法解析结果、安装产物路径、运行时 `super_*` 导出符号与 `super_runtime.h`）。

---

## 一、重构目标与行为不变量

本次为**结构性重构**，目标是解决目录扁平、职责混杂、单文件过大、跨层依赖随意、占位文件冲突等问题。明确保持以下对外契约不变：

| 不变量 | 验证方式 |
|--------|----------|
| `build/bin/superc`、`build/bin/super` 及全部 Makefile 目标 | `make clean all test`、`make install`（含 `super_runtime.h` 安装路径） |
| 词法/语法解析结构与错误输出 | 6 组语料黄金 AST dump 对比完全一致；`make test` 全通过 |
| CLI 帮助、版本、错误提示文本 | 重构前后 69 行 CLI 输出逐行 diff 一致 |
| 运行时 C ABI | `nm -g` 核对 13 个 `super_*` 导出符号集合一致，`super_runtime.h` 字节不变 |
| 编译选项与 CI 覆盖 | `-Isrc`、`-DVERSION`、`CFLAGS/LDFLAGS` 覆写、四平台构建保持不变 |

---

## 二、目录结构变更

### 重构前

```
src/
├── cmd/superc/main.c          # 词法转储入口
├── cmd/super/{main,cli}.c     # 工具链入口 + CLI 逻辑混放，cli.o 被打入 libsuperc.a
├── super/                     # 编译器核心（路径名与语言名冲突，非语义分层）
│   ├── arena/ ast/ lexer/ parser/ sema/ codegen/ driver/
├── runtime/                   # runtime.c 混装内存/IO/通道
├── fmt/ os/ sys/ stk/ math/   # 标准库平铺在 src 根下
```

### 重构后

```
src/
├── compiler/                  # 编译器核心（依赖单向流动，无 CLI/标准库反向依赖）
│   ├── arena/                 # 内存 Arena（公共基础设施）
│   ├── lexer/                 # token / keywords / lexer
│   ├── ast/                   # ast.h / ast.c(构造) / ast_print.c(打印)
│   ├── parser/                # parser.c(入口) + parser_internal.h + 5 个职责模块
│   ├── sema/                  # sema / symbol_table / type_check / ownership
│   ├── codegen/               # cgen / cgen_types / cgen_expr / cgen_stmt
│   └── driver/                # driver / file_util / diagnostics
├── runtime/                   # 目标语言运行时（独立，ABI 头 super_runtime.h 不变）
│   ├── super_runtime.h        # 对外安装头
│   ├── memory.c / io.c / channel.c / interface.c
├── stdlib/                    # 标准库 C 实现（独立，无编译器依赖）
│   └── fmt/ os/ sys/ stk/ math/
├── cli/                       # 工具链应用层（仅依赖 compiler/driver）
│   ├── cli.h / cli_internal.h
│   └── cli_parse.c / cli_execute.c / cli_help.c
└── cmd/                       # 可执行入口（仅做参数透传）
    ├── superc/main.c
    └── super/main.c
```

---

## 三、分层关系与依赖规则

```
              cmd/superc ──────────────┐
                                       ▼
              cmd/super ──► cli ──► driver ──► parser ──► ast ──► lexer ──► arena
                                       ├──► sema ────────► ast
                                       └──► codegen ─────► ast

  runtime (super_runtime.h ABI)      stdlib (fmt/os/sys/stk/math)
      独立于 compiler，无相互依赖
```

依赖约束（构建层已体现）：
- `libsuperc.a`（compiler + runtime + stdlib）不再包含 `cli.o`；CLI 单独构建为 `libsupercli.a`，仅 `super` 链接它。
- `cmd/superc` 仅使用 `compiler/lexer` 与 `compiler/driver/file_util`。
- `cli` 只 include `compiler/driver/driver.h`，不再直接依赖 lexer/parser/sema/codegen/arena。
- 静态库链接顺序：`super` → `libsupercli.a` → `libsuperc.a`，无循环依赖。

---

## 四、主要结构变更明细

| 变更项 | 重构前 | 重构后 | 收益 |
|--------|--------|--------|------|
| 目录重组 | `src/super/*`、`src/{fmt,os,...}` 平铺 | `src/compiler/*`、`src/stdlib/*`、`src/cli/*` | 与 `AI docs/ROADMAP.md` 的 `compiler/stdlib/cli` 规划对齐 |
| 构建分层 | 所有 `.c` 混入 `libsuperc.a`（含 CLI） | 按层分组源变量，`libsuperc.a` + `libsupercli.a` | 编译核心与工具链解耦，依赖方向显式 |
| Parser 拆分 | `parser.c` 单文件 1686 行 | `parser.c`(27) + `parser_core/type/decl/stmt/expr.c` + `parser_internal.h` | 每个模块 < 470 行，语法职责边界清晰 |
| AST 打印 | `ast.c` 同时承载构造与打印，`ast_print.c` 是冲突的 TODO 存根 | `ast.c` 仅 `ast_new`，`ast_print.c` 承载完整打印（含 `ast_kind_name`） | 消除重复符号存根风险 |
| 文件读取 | `driver.c` 与 `cmd/superc/main.c` 各写一份 | `driver/file_util.c` 统一 `source_file_read` | 去除重复 I/O 且补齐错误检查 |
| 诊断 | `diagnostics.c` 重复前缀 switch | 抽取 `diag_prefix()`；输出格式不变 | 消除重复逻辑，为后续统一诊断留接口 |
| 语义/代码生成占位接口 | 混用 `Arena *`、`CGen` 无上下文 | 统一为 `Sema *` / `CGen *` 上下文参数 | 分层签名一致，便于后续实现填充 |
| CLI 拆分 | `cli.c` 单文件 315 行 | `cli_parse.c` / `cli_execute.c` / `cli_help.c` + `cli_internal.h` | 解析、执行、呈现分离；补齐 `cli_set_language` 声明与 Windows `<direct.h>` |
| 运行时拆分 | `runtime.c` 混装内存/IO/通道，`channel.c` 仅空函数 | `memory.c` / `io.c` / `channel.c` / `interface.c` | 按职责单一化，`super_runtime.h` 与 13 个符号不变 |
| 忽略规则 | 基础条目 | 追加覆盖率/CI 打包产物忽略项 | 避免分析产物入库 |

---

## 五、验证结论

1. `make clean all test`：`lexer_test`（20 组）、`parser_test`（7 组）全部通过，零警告（`-Werror`）。
2. 黄金 AST 对比：6 组语料（声明、数组、控制流、运算符、SuperFile、错误恢复）共 242 行 dump 与重构前完全一致。
3. CLI 行为对比：`--version`、`--help`、`version`、未知命令、缺失文件等 69 行输出完全一致；`super init`、`super build`、`super run` 的文件生成与提示一致。
4. 导出符号：`nm -g` 确认 13 个 `super_*` 符号齐全，`src/runtime/super_runtime.h` 未改动。

---

## 六、后续迭代路线与优先级

优先级按「阻断正确性 → 打通编译链路 → 补齐语言能力 → 工具链产品化 → 自举/重写」排列。

### P0（立即处理：风险与一致性修复）

| # | 任务 | 依据 |
|---|------|------|
| P0-1 | 修复 `arena_rewind()` 未回退到 checkpoint 而是 `arena_reset()` 的严重缺陷 | `arena.h` |
| P0-2 | 修复 CLI 固定缓冲区 `output[1024]` 的 `strncpy`/`strcat` 溢出风险与路径截断 | `cli_execute.c` |
| P0-3 | 修复 `osArgs()` 误返回 `environ`、忽略 `argc` | `stdlib/os/os.c` |
| P0-4 | 修复 `break`/`continue`/`return` 节点 token 取到分号、方法分支未解析参数列表 | `parser_stmt.c` / `parser_decl.c` |
| P0-5 | 修复 CI release job `cp install.sh release/` 早于 `mkdir -p release` 的顺序错误，统一 action 版本 | `.github/workflows/ci.yml` |
| P0-6 | 统一诊断入口（parser 接入 `diagnostics`），实现错误码分段、源码行与波浪线提示、文件名字段生效 | `parser_core.c` / `diagnostics.c` |
| P0-7 | 对齐文档与实现：README 中 `superc` 与 `super` 命令混用、链接文件名、`AGENTS.md` 路径 | `README.md` / `AGENTS.md` |

### P1（核心链路：从解析到可执行文件）

| # | 任务 | 验收 |
|---|------|------|
| P1-1 | 符号表接入 `sema_analyze`，实现作用域/声明登记/重复定义检查 | `symbol_table.c` 被真实调用 |
| P1-2 | 最小类型检查与 `error` 处理检查 | `type_check.c` 覆盖基础类型与函数签名 |
| P1-3 | 最小 C 转译后端（`fn`/`var`/字面量/算术/`if`/`for`/`return`/调用） | `cgen*.c` 产出可编译 C |
| P1-4 | driver 调用 clang/gcc 生成可执行文件与 `.a`，实现 `run_after_build` | `super run main.super` 输出 `Hello, Super!`；`super build` 产出 `.a` |
| P1-5 | 建立黄金测试框架（syntax/semantic/codegen/cli）+ CI 启用 ASan/UBSan 与 `make vet` | 四层测试入库，CI 强制通过 |

### P2（语言与运行时能力）

- 所有权/逃逸分析、`#GC` 指令生效（`ownership.c`）。
- 通道 CSP 实现：pthread + 互斥锁 + 条件变量 + 环形缓冲区（`runtime/channel.c`）。
- 接口虚表与隐式满足检查（`runtime/interface.c` + sema）。
- 数组/vec/字符串内存布局与标准库映射层（`stdlib/*` 接入生成代码）。

### P3（工具链产品化）

- `super tidy` / `mod tidy` / `mod map` / `docs` / `error` / `update` / `file --makefile` 真实实现。
- `File.super` 解析与不破坏源文件的 Makefile 生成、增量编译缓存（`~/.cache/super/`）。

### P4（自举与工程化）

- 按 `AI docs/ROADMAP.md` 推进自举编译器与 Go 重写、双版本黄金对比、LSP 与包管理器。

---

## 七、当前实现不完善、风险与待补充清单

### 7.1 未实现 / 占位（功能缺口）

1. **语义分析为空**：`sema_analyze()` 直接返回 `true`；`symbol_table.c` 已实现但未被调用；`type_check.c`、`ownership.c` 均为空实现。任何语义错误不会被拦截。
2. **代码生成为空**：`cgen_generate()`、`cgen_expr()`、`cgen_stmt()`、`cgen_type()` 均为空实现，无法输出 C 代码。
3. **驱动未调用系统编译器**：`driver.c` 只跑前端并写空输出；`DriverConfig` 的 `emit_llvm`/`emit_asm`/`run_after_build`/`arena` 均未生效，`super run` 不会执行程序，`super build` 产出的是空文件而非 `.a`。
4. **CLI 七个子命令为空壳**：`tidy`、`update`、`docs`、`error`、`mod tidy`、`mod map`、`file` 仅打印提示。
5. **运行时通道不可用**：`super_channel_send/recv/close` 为空；`Channel` 中 `mutex`/`not_empty`/`not_full` 字段从未初始化，`say`/`listen` 无实际并发语义。
6. **接口动态分发不可用**：`super_interface_vtable()` 恒返回 `NULL`，`super_interface_cast()` 为空。
7. **`superc` 与 README 不一致**：`superc` 仅做词法转储；README 中 `superc init/run/build` 示例实际对应 `super` 命令，按 README 操作会失败。

### 7.2 明确缺陷与安全风险

8. **`arena_rewind()` 严重缺陷**：`arena.h` 中 `arena_rewind(ArenaCheckpoint cp)` 调用 `arena_reset(cp.arena)` 清空整个 Arena，而非回退到 `cp.checkpoint`（该字段完全未使用），一旦使用会导致已分配对象悬垂。
9. **Arena 溢出与 OOM 未防护**：`arena_calloc()` 的 `count * size` 无溢出检查；`align_up` 依赖对齐量为 2 的幂；`arena_alloc()` 返回 `NULL` 时 `ast_new()` 等调用方直接解引用。
10. **CLI 缓冲区风险**：`cmd_build()` 中 `char output[1024]` 使用 `strncpy`（可能无终止符）与 `strcat`（无边界检查），长路径可致溢出；`cmd_init()` 路径固定 1024 字节，超长静默截断。
11. **`osArgs()` 语义错误**：`stdlib/os/os.c` 返回 `environ` 环境变量数组而非程序参数，且忽略 `argc`。
12. **AST token 位置失真**：`break`/`continue`/`return` 在 `parser_consume_semicolon()` 之后用 `parser->previous`（分号）构造节点 token；诊断位置指向分号而非关键字。
13. **方法参数丢失**：`parse_function()` 的方法分支解析了 receiver 与方法名，但没有调用 `parse_parameter_list()`，导致 `fn (a int) foo(int x)` 的形参未被记录。
14. **诊断体系分裂**：`parser_core.c` 硬编码 `Error[E000]`，无错误码分段、源码上下文与修复建议；`diagnostics.c` 另有格式且 `diag_report_at()` 忽略 `file` 参数，与 `docs/语法.md` 第 11 页规范不符。
15. **关键字占用标识符**：`in`、`out`、`err`、`GC`、`main` 等被词法器直接判为关键字，无法作为普通变量名；`parse_primary()` 又把它们当标识符接受，前后规则不一致。
16. **词法器按字节计列与 UTF-8**：`column` 按字节递增，且预先识别 `×`（2 字节）、`≠`（3 字节）但未做 UTF-8 合法性或转义序列校验；多行块注释未闭合时静默忽略。
17. **CLI 参数解析脆弱**：`cli_parse.c` 按固定槽位分配位置参数，不区分命令；未知 `-x` 选项被静默忽略；`--proxy`、`--makefile` 为全局标志而非绑定到具体子命令。

### 7.3 工程与 CI 风险

18. **CI release 顺序错误**：`.github/workflows/ci.yml` 的 `Copy install scripts from repo` 步骤先执行 `cp install.sh release/`，而 `mkdir -p release` 在下一步，缺少目录时发布失败；`softprops/action-gh-release@v2` 与历史 Dependabot 升级的 `@v3` 不一致；`publish` job 的 Homebrew 更新仍是 `echo` 占位；ARM64 job 仅构建不跑测试。
19. **文档链接与路径不一致**：`README.md` 引用 `CONTRIBUTING.md`、`LICENSE`（实际为 `.txt`）；`README.txt` 与 `docs/README.txt` 内容陈旧/为空；`AGENTS.md` 中的路径 `/home/anan/Programming project/Super-Lang/...` 与当前工作区 `/home/anan/Project/Super-Lang` 不一致。
20. **测试与安全检查覆盖不足**：仅 2 个测试文件（27 组用例），`tests/{syntax,semantic,codegen,cli}` 为空目录；无运行时/CLI 自动化测试；CI 未启用 ASan/UBSan，也未执行 `make vet`（cppcheck）。
21. **标准库未与语言层打通**：`stdlib/*` 的 `fmtPrint`/`osGetwd` 等 C 符号与 Super 语法中的 `fmt.printf`/`os.pwd()` 等尚无名称映射与调用约定；`DriverConfig.arena` 注入项未生效。
