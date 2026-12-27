# Super-Lang

一门支持自动推导所有权、显式错误处理、内置构建工具链的现代系统级编程语言。

## 特性

- **自动所有权推导**：编译期自动管理内存，无需手写生命周期
- **显式错误处理**：`return err` 模式，强制处理错误
- **内置工具链**：`super init/run/build/tidy/mod/file` 一站式开发
- **C 互操作**：直接生成 C 代码，零依赖编译
- **并发原语**：内置 CSP 风格通道 (`say`/`listen`)
- **泛型支持**：编译期单态化，零运行时开销

## 快速开始

```bash
# 构建编译器
make -j4

# 创建新项目
./build/bin/superc init myproj
cd myproj

# 编写代码 (main.super)
# main.super:
# #main
# fn main() -> int {
#     out("Hello, Super!")
#     return 0
# }

# 运行
./build/bin/superc run main.super

# 构建可执行文件
./build/bin/superc build main.super
```

## 语法示例

```super
#main

include fmt

struct Point {
    x int
    y int
}

fn distance(p Point) -> float {
    return math_sqrt(p.x * p.x + p.y * p.y)
}

pub fn main() -> int {
    p Point = {3, 4}
    d float = distance(p)
    fmt_printf("Distance: %f\n", d)
    return 0
}
```

## 项目结构

```
Super-Lang/
├── src/
│   ├── compiler/         # 编译器核心
│   │   ├── arena/        # Arena 内存池
│   │   ├── lexer/        # 词法分析（Token / 关键字 / Lexer）
│   │   ├── ast/          # 抽象语法树（构造与打印分离）
│   │   ├── parser/       # 语法分析（入口 + 内部职责模块）
│   │   ├── sema/         # 语义分析
│   │   ├── codegen/      # C 代码生成
│   │   └── driver/       # 编译驱动、文件读取与诊断
│   ├── runtime/          # 运行时（super_runtime.h 为对外 ABI）
│   ├── stdlib/           # 标准库（fmt/os/sys/stk/math）
│   ├── cli/              # super 工具链应用层
│   └── cmd/              # 可执行入口（superc / super）
├── tests/                # 测试套件
├── docs/                 # 语言文档
├── AI docs/              # 内部设计文档（ROADMAP.md / REFACTORING.md）
└── Makefile              # 分层构建系统
```

> 当前实现状态、结构变更说明与迭代优先级详见 [AI docs/REFACTORING.md](AI docs/REFACTORING.md)。

## 开发路线图

详见 [AI docs/ROADMAP.md](AI docs/ROADMAP.md)

- P0: 语言规范冻结
- P1: C 引导编译器
- P2: 标准库与工具链
- P3: 自举编译器
- P4: Go 重写与生产化

## 贡献

请阅读 [CONTRIBUTING.txt](CONTRIBUTING.txt) 和 [SECURITY.md](SECURITY.md)

## 许可证

[MIT License](LICENSE.txt)