#include "diag.h"
#include <stdio.h>
#include <stdlib.h>
#include "opt.h"
#include "log.h"
#include "symtab.h"
#include "lex.h"

static void cleanup_and_exit(void) {
    log_close();
    symtab_close();
    lex_close();
    exit(EXIT_FAILURE);
}

void diag_error(int linha, const char *esperado, const char *encontrado) {
    fprintf(stderr, "Erro na linha %d: Esperado [%s], mas encontrou [%s]\n", linha, esperado, encontrado);
    cleanup_and_exit();
}

void diag_error_msg(int linha, const char *tipo_erro, const char *detalhe) {
    fprintf(stderr, "Erro %s na linha %d: %s\n", tipo_erro, linha, detalhe);
    cleanup_and_exit();
}

void diag_info(const char *mensagem, int linha) {
    if (opts_get()->flag_trace) {
        log_write_trace(mensagem, linha);
    }
}