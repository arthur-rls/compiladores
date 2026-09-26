#include "diag.h"
#include <stdio.h>
#include <stdlib.h>
#include "opt.h"

void diag_error(int linha, const char *esperado, const char *encontrado) {
    fprintf(stderr, "Erro na linha %d: Esperado [%s], mas encontrou [%s]\n", linha, esperado, encontrado);
    exit(EXIT_FAILURE);
}

void diag_info(const char *mensagem) {
    // Usado para o modo --trace
    if(opts_get()->flag_trace){
        printf("[TRACE] %s\n", mensagem);
    }
}