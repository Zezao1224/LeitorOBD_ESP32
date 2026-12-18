// Painel principal: lambda em cima, temperatura do oleo e da agua embaixo.
#pragma once
#include "sensores.h"

void painelIniciar();                      // desenha o fundo fixo (uma vez)
void painelAtualizar(const Leituras& l);   // redesenha os valores (varias vezes por segundo)
bool painelTocouConexao(int16_t x, int16_t y);      // o toque caiu no botao CONEXAO?
bool painelTocouParametros(int16_t x, int16_t y);   // o toque caiu no botao PARAMETROS?
