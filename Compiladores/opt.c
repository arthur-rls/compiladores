#include "opt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Instância global estática para armazenar as opções
static TOptions options = {NULL, 0, 0, 0};

void opts_parse(int argc, char *argv[]) {
    // Valida se o ficheiro fonte foi fornecido
    if (argc < 2) {
        fprintf(stderr, "Uso correto: complac <arquivo.slac> [--tokens | --symtab | --trace]\n");
        exit(EXIT_FAILURE); 
    }

    // O primeiro argumento após o nome do binário é o ficheiro fonte
    options.filename = argv[1];

    // Verifica as flags opcionais subsequentes
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--tokens") == 0) {
            options.flag_tokens = 1;
        } else if (strcmp(argv[i], "--symtab") == 0) {
            options.flag_symtab = 1;
        } else if (strcmp(argv[i], "--trace") == 0) {
            options.flag_trace = 1;
        } else {
            fprintf(stderr, "Erro: Parametro desconhecido '%s'\n", argv[i]);
            fprintf(stderr, "Uso correto: complac <arquivo.slac> [--tokens | --symtab | --trace]\n");
            exit(EXIT_FAILURE);
        }
    }
}

TOptions* opts_get(void) {
    return &options;
}