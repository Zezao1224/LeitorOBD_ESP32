// Os dados que sabemos mostrar e o historico deles (para os graficos).
#pragma once
#include "config.h"
#include "sensores.h"

struct Dado {
  const char* nome;            // ate uns 6 caracteres: precisa caber em 55 pixels na fonte 2
  const char* unidade;
  float Leituras::*campo;
  uint8_t casas;               // casas decimais
  // Limites na tela de parametros (o LAMBDA tem os dele e so usa "ligado")
  float minimo, maximo, passo; // faixa que da para ajustar e de quanto em quanto
  bool ligado;                 // o quadrado ja nasce mudando de cor?
  LimitesTemp padrao;          // minimo, OK ate, ATENCAO ate
  bool baixoRuim;              // abaixo do minimo fica vermelho em vez de azul (pode faltar: false)
};
extern const Dado DADOS[NUM_DADOS];
static const uint8_t DADO_COLETOR = 8, DADO_TURBO = 20;   // posicao deles na tabela

// Historico: um valor por segundo, os ultimos 2 minutos. Guardado como inteiro
// (0.98 com 2 casas vira 98) para gastar menos memoria: ~5 KB ao todo.
static const uint8_t PONTOS = 120;
static const int16_t SEM_PONTO = INT16_MIN;

void     historicoLimpar();                       // os dados vao vir de outro lugar
void     historicoGuardar(const Leituras& l);     // chamar sempre: ele mesmo conta o segundo
int16_t  historicoPonto(uint8_t dado, uint8_t i); // i = 0 o mais velho, PONTOS - 1 o mais novo
uint32_t historicoVersao();                       // muda a cada ponto novo
