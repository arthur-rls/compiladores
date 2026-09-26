#include <stdio.h>
#include <stdlib.h>
#include "opt.h"
#include "log.h"
#include "lex.h"
#include "symtab.h"
#include "parser.h"
#include "diag.h"

int main(int argc, char *argv[]) {
    // 1. Inicialização e opções: Processa a linha de comandos
    opts_parse(argc, argv);
    TOptions *opts = opts_get();

    // Inicializa as estruturas da Tabela de Símbolos
    ts_init();
    // Inicializa o analisador léxico e abre o ficheiro fonte
    if (!lex_init(opts->filename)) {
        fprintf(stderr, "ERRO CRITICO: Nao foi possivel encontrar ou abrir o ficheiro '%s'\n", opts->filename);
        return EXIT_FAILURE;
    }

    // Inicializa os ficheiros de log passando os dados da estrutura
    log_init(opts->filename, opts->flag_tokens, opts->flag_symtab, opts->flag_trace);

    printf("A iniciar a compilacao de '%s'...\n", opts->filename);

    // 2. e 3. Ciclo de análise sintática e gestão de escopos
    parser_parse();

    // 6. Encerramento ordenado: Concluída a análise, finaliza os módulos
    log_close();
    symtab_close();
    lex_close();

    printf("Compilacao concluida com sucesso.\n");
    return EXIT_SUCCESS;
}