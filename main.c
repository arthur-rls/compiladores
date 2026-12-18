#include <stdio.h>
#include <stdlib.h>
#include "opt.h"
#include "log.h"
#include "lex.h"
#include "symtab.h"
#include "parser.h"
#include "diag.h"
#include "gerador.h"

int main(int argc, char *argv[]) {
    opts_parse(argc, argv);
    TOptions *opts = opts_get();

    ts_init();

    if (!lex_init(opts->filename)) {
        fprintf(stderr, "ERRO CRITICO: Nao foi possivel encontrar ou abrir o arquivo '%s'\n", opts->filename);
        return EXIT_FAILURE;
    }

    log_init(opts->filename, opts->flag_tokens, opts->flag_symtab, opts->flag_trace);

    if (!gerador_init(opts->filename)) {
        fprintf(stderr, "ERRO CRITICO: Nao foi possivel criar o arquivo de saida .mepa\n");
        log_close();
        symtab_close();
        lex_close();
        return EXIT_FAILURE;
    }

    printf("Iniciando a compilacao de '%s'...\n", opts->filename);

    parser_parse();

    gerador_close(0);
    log_close();
    symtab_close();
    lex_close();

    printf("Compilacao concluida com sucesso.\n");
    return EXIT_SUCCESS;
}