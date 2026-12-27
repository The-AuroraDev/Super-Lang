#include "cli/cli.h"
#include <stdlib.h>
#include <string.h>

CliConfig *cli_parse(int argc, char **argv) {
    CliConfig *config = calloc(1, sizeof(CliConfig));
    config->command = CLI_UNKNOWN;
    config->args = argv;
    config->argc = argc;

    if (argc < 2) {
        config->command = CLI_HELP;
        return config;
    }

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            config->help = true;
        } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            config->verbose = true;
        } else if (strcmp(argv[i], "--proxy") == 0 && i + 1 < argc) {
            config->proxy = argv[++i];
        } else if (strcmp(argv[i], "--makefile") == 0) {
            config->makefile = true;
        } else if (argv[i][0] != '-') {
            if (config->command == CLI_UNKNOWN) {
                if (strcmp(argv[i], "init") == 0) config->command = CLI_INIT;
                else if (strcmp(argv[i], "run") == 0) config->command = CLI_RUN;
                else if (strcmp(argv[i], "build") == 0) config->command = CLI_BUILD;
                else if (strcmp(argv[i], "tidy") == 0) config->command = CLI_TIDY;
                else if (strcmp(argv[i], "version") == 0) config->command = CLI_VERSION;
                else if (strcmp(argv[i], "update") == 0) config->command = CLI_UPDATE;
                else if (strcmp(argv[i], "docs") == 0) config->command = CLI_DOCS;
                else if (strcmp(argv[i], "error") == 0) config->command = CLI_ERROR;
                else if (strcmp(argv[i], "mod") == 0) {
                    if (i + 1 < argc) {
                        if (strcmp(argv[i+1], "tidy") == 0) { config->command = CLI_MOD_TIDY; i++; }
                        else if (strcmp(argv[i+1], "map") == 0) { config->command = CLI_MOD_MAP; i++; }
                        else { config->command = CLI_UNKNOWN; }
                    } else { config->command = CLI_UNKNOWN; }
                }
                else if (strcmp(argv[i], "file") == 0) config->command = CLI_FILE;
                else if (strcmp(argv[i], "help") == 0) config->command = CLI_HELP;
                else config->command = CLI_UNKNOWN;
            } else {
                if (!config->input_file) config->input_file = argv[i];
                else if (!config->output_file) config->output_file = argv[i];
                else if (!config->package) config->package = argv[i];
                else if (!config->function) config->function = argv[i];
                else if (!config->error_code) config->error_code = argv[i];
            }
        }
    }

    return config;
}

void cli_free(CliConfig *config) {
    free(config);
}
