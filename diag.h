#ifndef DIAG_H
#define DIAG_H

void diag_error(int linha, const char *esperado, const char *encontrado);
void diag_error_msg(int linha, const char *tipo_erro, const char *detalhe);
void diag_info(const char *mensagem, int linha);

#endif