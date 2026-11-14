#include <stdio.h>
#include <stdlib.h>
#include "opt.h"
#include "log.h"
#include "lex.h"
#include "symtab.h"
#include "parser.h"
#include "diag.h"

int main(int argc, char *argv[]) {
    //Processa a linha de comandos
    opts_parse(argc, argv);
    TOptions *opts = opts_get();

    //Inicializa as estruturas da Tabela de Símbolos
    ts_init();
    //Inicializa o analisador léxico e abre o arquivo
    if (!lex_init(opts->filename)) {
        fprintf(stderr, "ERRO CRÍTICO: Nao foi possivel encontrar ou abrir o ficheiro '%s'\n", opts->filename);
        return EXIT_FAILURE;
    }

    //Inicializa os ficheiros de log passando os dados da estrutura
    log_init(opts->filename, opts->flag_tokens, opts->flag_symtab, opts->flag_trace);

    printf("A iniciar a compilacao de '%s'...\n", opts->filename);

    //análise sintática
    parser_parse();

    //finaliza os módulos
    log_close();
    symtab_close();
    lex_close();

    printf("Compilacao concluida com sucesso.\n");
    return EXIT_SUCCESS;
}