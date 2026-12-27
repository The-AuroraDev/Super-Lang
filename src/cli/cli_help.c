#include "cli/cli_internal.h"
#include <stdio.h>

static const char *help_text_zh = 
"Super Language Toolchain v" VERSION "\n"
"\n"
"Usage: super <command> [options]\n"
"\n"
"Commands:\n"
"  init [dir]              初始化新项目\n"
"  run <file.super>        编译并直接运行\n"
"  build <file.super> [out] 编译到目标文件 (留空输出为 文件.a)\n"
"  tidy                    整理文件结构和导入\n"
"  version                 显示版本信息\n"
"  update [--proxy <url>]  升级 super 工具链\n"
"  docs <package> [func]   查看文档\n"
"  error <code>            查看错误码说明\n"
"  mod tidy                整理依赖\n"
"  mod map                 显示依赖图\n"
"  file [--makefile]       按 SuperFile 构建\n"
"  help [command]          显示帮助\n"
"\n"
"Options:\n"
"  -v, --verbose           详细输出\n"
"  -h, --help              显示帮助\n"
"\n"
"Examples:\n"
"  super init myproj\n"
"  super run main.super\n"
"  super build main.super\n"
"  super build main.super myapp\n"
"  super mod tidy\n"
"  super docs fmt printf\n"
"  super error S001\n";

static const char *help_text_en = 
"Super Language Toolchain v" VERSION "\n"
"\n"
"Usage: super <command> [options]\n"
"\n"
"Commands:\n"
"  init [dir]              Initialize new project\n"
"  run <file.super>        Compile and run directly\n"
"  build <file.super> [out] Build to target (empty output = file.a)\n"
"  tidy                    Tidy file structure and imports\n"
"  version                 Show version info\n"
"  update [--proxy <url>]  Update super toolchain\n"
"  docs <package> [func]   View documentation\n"
"  error <code>            View error code explanation\n"
"  mod tidy                Tidy dependencies\n"
"  mod map                 Show dependency graph\n"
"  file [--makefile]       Build via SuperFile\n"
"  help [command]          Show help\n"
"\n"
"Options:\n"
"  -v, --verbose           Verbose output\n"
"  -h, --help              Show help\n";

static bool g_chinese = true;

const char *cli_help_text_zh(void) {
    return help_text_zh;
}

const char *cli_help_text_en(void) {
    return help_text_en;
}

bool cli_is_chinese(void) {
    return g_chinese;
}

void cli_set_language(bool chinese) {
    g_chinese = chinese;
}

void cli_print_help(void) {
    printf("%s", g_chinese ? help_text_zh : help_text_en);
}

void cli_print_version(void) {
    printf("super %s\n", VERSION);
}
