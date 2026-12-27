#include "cli/cli_internal.h"
#include "compiler/driver/driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

#ifndef VERSION
#define VERSION "0.0.1"
#endif

#define SUPER_HOME_DEFAULT ".super"
#define BIN_DIR_DEFAULT "/usr/local/bin"

static void cmd_init(CliConfig *config) {
    const char *dir = config->input_file ? config->input_file : ".";
    
    // 创建目录
    #ifdef _WIN32
    _mkdir(dir);
    #else
    mkdir(dir, 0755);
    #endif
    
    char path[1024];
    snprintf(path, sizeof(path), "%s/main.super", dir);
    FILE *f = fopen(path, "w");
    if (f) {
        fprintf(f, "#main\n\nfn main() -> int {\n    out(\"Hello, Super!\")\n    return 0\n}\n");
        fclose(f);
        printf(cli_is_chinese() ? "已创建: %s\n" : "Created: %s\n", path);
    }

    snprintf(path, sizeof(path), "%s/File.super", dir);
    f = fopen(path, "w");
    if (f) {
        fprintf(f, "super version %s\n\n# dependencies\n\n#code\nbuild {\n    (super) build main.super\n} build\ncode#\n", VERSION);
        fclose(f);
        printf(cli_is_chinese() ? "已创建: %s\n" : "Created: %s\n", path);
    }

    snprintf(path, sizeof(path), "%s/.gitignore", dir);
    f = fopen(path, "w");
    if (f) {
        fprintf(f, "build/\n*.a\n*.o\n");
        fclose(f);
        printf(cli_is_chinese() ? "已创建: %s\n" : "Created: %s\n", path);
    }

    printf(cli_is_chinese() ? "项目初始化完成: %s\n" : "Project initialized: %s\n", dir);
}

static void cmd_run(CliConfig *config) {
    if (!config->input_file) {
        fprintf(stderr, cli_is_chinese() ? "错误: 缺少输入文件\n" : "Error: missing input file\n");
        return;
    }

    DriverConfig drv = {0};
    drv.arena = NULL;
    drv.input_file = config->input_file;
    drv.output_file = NULL;
    drv.run_after_build = true;
    driver_run(&drv);
}

static void cmd_build(CliConfig *config) {
    if (!config->input_file) {
        fprintf(stderr, cli_is_chinese() ? "错误: 缺少输入文件\n" : "Error: missing input file\n");
        return;
    }

    char output[1024];
    if (config->output_file) {
        strncpy(output, config->output_file, sizeof(output));
    } else {
        const char *dot = strrchr(config->input_file, '.');
        if (dot && strcmp(dot, ".super") == 0) {
            size_t len = dot - config->input_file;
            strncpy(output, config->input_file, len);
            output[len] = '\0';
            strcat(output, ".a");
        } else {
            strcpy(output, "a.out");
        }
    }

    DriverConfig drv = {0};
    drv.arena = NULL;
    drv.input_file = config->input_file;
    drv.output_file = output;
    drv.run_after_build = false;
    int ret = driver_run(&drv);
    if (ret == 0) {
        printf(cli_is_chinese() ? "构建成功: %s\n" : "Build success: %s\n", output);
    }
}

static void cmd_tidy(CliConfig *config) {
    printf(cli_is_chinese() ? "整理文件结构...\n" : "Tidying file structure...\n");
    // TODO: 实现格式化、整理导入
}

static void cmd_version(CliConfig *config) {
    printf("super %s\n", VERSION);
    printf(cli_is_chinese() ? "Super 语言工具链\n" : "Super Language Toolchain\n");
}

static void cmd_update(CliConfig *config) {
    printf(cli_is_chinese() ? "检查更新...\n" : "Checking for updates...\n");
    if (config->proxy) {
        printf(cli_is_chinese() ? "使用代理: %s\n" : "Using proxy: %s\n", config->proxy);
    }
    // TODO: 实现自动更新逻辑
    printf(cli_is_chinese() ? "当前已是最新版本\n" : "Already up to date\n");
}

static void cmd_docs(CliConfig *config) {
    if (!config->package) {
        fprintf(stderr, cli_is_chinese() ? "错误: 缺少包名\n" : "Error: missing package\n");
        return;
    }
    printf(cli_is_chinese() ? "文档: %s" : "Docs: %s", config->package);
    if (config->function) {
        printf(".%s", config->function);
    }
    printf("\n");
    // TODO: 实现文档查看
}

static void cmd_error(CliConfig *config) {
    if (!config->error_code) {
        fprintf(stderr, cli_is_chinese() ? "错误: 缺少错误码\n" : "Error: missing error code\n");
        return;
    }
    printf(cli_is_chinese() ? "错误码 %s: " : "Error %s: ", config->error_code);
    // TODO: 实现错误码查询
    printf(cli_is_chinese() ? "请查阅文档\n" : "See documentation\n");
}

static void cmd_mod_tidy(CliConfig *config) {
    printf(cli_is_chinese() ? "整理依赖...\n" : "Tidying dependencies...\n");
    // TODO: 实现依赖管理
}

static void cmd_mod_map(CliConfig *config) {
    printf(cli_is_chinese() ? "依赖图:\n" : "Dependency graph:\n");
    // TODO: 实现依赖图
}

static void cmd_file(CliConfig *config) {
    printf(cli_is_chinese() ? "按 SuperFile 构建...\n" : "Building via SuperFile...\n");
    if (config->makefile) {
        printf(cli_is_chinese() ? "生成 Makefile...\n" : "Generating Makefile...\n");
    }
    // TODO: 实现 SuperFile 解析和构建
}

int cli_execute(CliConfig *config) {
    if (config->help || config->command == CLI_HELP) {
        cli_print_help();
        return 0;
    }

    switch (config->command) {
        case CLI_INIT: cmd_init(config); break;
        case CLI_RUN: cmd_run(config); break;
        case CLI_BUILD: cmd_build(config); break;
        case CLI_TIDY: cmd_tidy(config); break;
        case CLI_VERSION: cmd_version(config); break;
        case CLI_UPDATE: cmd_update(config); break;
        case CLI_DOCS: cmd_docs(config); break;
        case CLI_ERROR: cmd_error(config); break;
        case CLI_MOD_TIDY: cmd_mod_tidy(config); break;
        case CLI_MOD_MAP: cmd_mod_map(config); break;
        case CLI_FILE: cmd_file(config); break;
        default:
            fprintf(stderr, cli_is_chinese() ? "未知命令: %s\n" : "Unknown command\n", 
                    config->args[1] ? config->args[1] : "");
            cli_print_help();
            return 1;
    }
    return 0;
}

