# COMPLAC - Compilador para a Linguagem SLAC²

**Autores:**
Arthur Rodrigues Lourenço Soares- 10434424
Luiz Alberto Silva Mota - 10436776

## Sobre o Projeto
Este projeto implementa a Fase 1 do compilador COMPLAC para a linguagem de programação SLAC². Esta etapa contempla a frente de análise do compilador, incluindo:
- **Analisador Léxico:** Varredura e tokenização.
- **Analisador Sintático:** Analisador Descendente Recursivo (ASDR) estrito baseado na EBNF oficial.
- **Tabela de Símbolos:** Registo de identificadores, categorias, tipos e gestão de escopos globais e locais.

## Requisitos
- GCC (Compilador C)
- GNU Make

## Como Compilar

```bash
make

./complac <arquivo.slac> [--tokens | --symtab | --trace]