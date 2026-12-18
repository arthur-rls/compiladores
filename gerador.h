#ifndef GERADOR_H
#define GERADOR_H

// Inicializa o arquivo de saída .mepa a partir do nome do  .slac
int gerador_init(const char *filename_base);
// instrução MEPA formatada
void gera_instr_mepa(const char *rotulo, const char *mnemonico, const char *parametro1, const char *parametro2);
// Atalho para emitir instrução com argumentos inteiros
void gera_instr_mepa_int(const char *rotulo, const char *mnemonico, int num_params, int p1, int p2);
// Gera e preenche um novo rótulo único no buffer fornecido
void novo_rotulo(char *destino, int tamanho);
// Fecha o arquivo .mepa (se houve_erro != 0, descarta o buffer sem gravar o arquivo)
void gerador_close(int houve_erro);

#endif