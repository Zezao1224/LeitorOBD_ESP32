// Painel principal: cabecalho e, embaixo, o layout escolhido (layouts.h).
#pragma once
#include "sensores.h"

void painelIniciar();                      // desenha o fundo fixo (uma vez)
void painelAtualizar(const Leituras& l);   // redesenha os valores (varias vezes por segundo)
void painelEncerrar();                     // libera a memoria ao sair do painel
bool painelTocouConexao(int16_t x, int16_t y);   // o toque caiu no botao CONEXAO?
bool painelTocouLayouts(int16_t x, int16_t y);   // ou no botao LAYOUTS?
bool painelTocouLogs(int16_t x, int16_t y);      // ou no botao LOGS?
