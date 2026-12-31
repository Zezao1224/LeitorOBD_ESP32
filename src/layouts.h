// Layouts prontos do painel e a tela para escolher um deles.
//
// Para acrescentar um layout pronto:
//   1. escreva as 3 funcoes dele (iniciar, atualizar, encerrar) e a miniatura
//   2. ponha uma linha na tabela LAYOUTS (layouts.cpp)
//   3. aumente NUM_PRONTOS (config.h); a tela de escolha tem 6 lugares
#pragma once
#include "config.h"
#include "sensores.h"

struct Layout {
  const char* nome;
  void (*iniciar)();                      // desenha o fundo, abaixo do cabecalho
  void (*atualizar)(const Leituras& l);   // redesenha os valores (varias vezes por segundo)
  void (*encerrar)();                     // libera a memoria
  void (*miniatura)(int16_t x, int16_t y, uint8_t layout);   // desenho de 78 x 50 para a tela de escolha
};

extern const Layout LAYOUTS[NUM_LAYOUTS];   // na ordem de config.layout

void escolherLayout();   // so volta depois da escolha (ja gravada) ou do VOLTAR
void editarLayout(uint8_t meu);   // editor.cpp: monta o layout MEU 1 (meu = 0), MEU 2...

// painel.cpp
void classicoIniciar();
void classicoAtualizar(const Leituras& l);
void classicoEncerrar();

// quadrados.cpp
void quadradosIniciar();
void meuIniciar();                 // o resto e igual ao QUADRADOS
void quadradosAtualizar(const Leituras& l);
void quadradosEncerrar();

// ---------------------------------------------------------------------------
// Comum a todos os layouts
// ---------------------------------------------------------------------------
static const uint32_t RAM_DE_FOLGA = 30000;   // o Bluetooth precisa de memoria para trabalhar

// O que o valor significa, pelos limites da tela de parametros.
// Sem dado ou sem limites, a cor e COR_ROTULO (neutra).
struct Estado {
  const char* nome;
  uint16_t cor;
};
Estado estadoLambda(float lambda);
Estado estadoTemp(const LimitesTemp* lim, float tempC);   // lim nullptr = sem faixas de alerta
