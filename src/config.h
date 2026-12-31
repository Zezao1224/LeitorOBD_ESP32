// Parametros que o usuario pode mudar. Ficam salvos na memoria da placa (NVS)
// e continuam la depois de desligar.
#pragma once
#include <Arduino.h>

// Abaixo de "frio" = FRIO, ate "ok" = OK, ate "atencao" = ATENCAO, acima = ALERTA
struct LimitesTemp {
  float frio, ok, atencao;
};

// Fim de escala das barras do painel; os limites ficam sempre abaixo disso
static const float OLEO_MAXIMO = 150.0f;
static const float AGUA_MAXIMO = 130.0f;

// Logos da abertura: 0 = generica (OBDSP2), 1 e 2 = compiladas no programa,
// 3 = a que a pessoa mandou pelo celular (imagem.cpp)
static const uint8_t LOGO_CELULAR = 3;
static const uint8_t NUM_LOGOS = 4;

// Layouts do painel, na ordem da tabela em layouts.cpp:
// 0 = classico, 1 = quadrados, 2 em diante = os que a pessoa monta (MEU 1, MEU 2...)
static const uint8_t NUM_PRONTOS = 2, NUM_MEUS = 4;
static const uint8_t NUM_LAYOUTS = NUM_PRONTOS + NUM_MEUS;

static const uint8_t NUM_DADOS = 20;     // tabela DADOS em dados.cpp

// Um quadrado de um layout montado pela pessoa. Fica anotado no lugar do seu canto
// de cima, a esquerda; os outros lugares que ele cobre ficam vazios.
struct Peca {
  uint8_t dado;            // 0 = vazio, 1 = primeiro dado da tabela DADOS, 2 = segundo...
  uint8_t largura, altura; // em lugares da grade
};
static const uint8_t MEU_COLUNAS = 4, MEU_LINHAS = 3;
static const uint8_t NUM_LUGARES = MEU_COLUNAS * MEU_LINHAS;

struct Config {
  float lambdaRica  = 0.95f;   // abaixo = RICA
  float lambdaPobre = 1.05f;   // acima = POBRE; entre os dois = IDEAL
  LimitesTemp oleo = { 80.0f, 120.0f, 135.0f };
  LimitesTemp agua = { 70.0f, 100.0f, 108.0f };
  uint8_t logoInicial = 0;     // qual logo aparece na abertura
  uint8_t layout = 0;          // qual layout o painel usa
  Peca meus[NUM_MEUS][NUM_LUGARES] = {};
};

extern Config config;

void configCarregar();   // le da memoria (ou usa os padroes acima)
void configSalvar();     // grava na memoria
bool layoutVazio(uint8_t layout);     // e um dos MEUS e ainda nao tem nada?
int8_t pecaNoLugar(const Peca* pecas, uint8_t lugar);   // qual peca cobre este lugar, ou -1
// Cabe uma peca deste tamanho ali? "ignorar" = peca que vai sair do caminho (-1 = nenhuma)
bool pecaCabe(const Peca* pecas, uint8_t lugar, uint8_t largura, uint8_t altura, int8_t ignorar);
bool configValida(const Config& c);   // limites na ordem certa e dentro da faixa?
