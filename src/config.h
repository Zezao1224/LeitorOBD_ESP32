// Parametros que o usuario pode mudar. Ficam salvos na memoria da placa (NVS)
// e continuam la depois de desligar.
#pragma once
#include <Arduino.h>

// Abaixo de "frio" = FRIO, ate "ok" = OK, ate "atencao" = ATENCAO, acima = ALERTA.
// Vale para qualquer dado (no RPM, por exemplo, "frio" e o minimo).
struct LimitesTemp {
  float frio, ok, atencao;
};

// Fim de escala das barras do painel; os limites ficam sempre abaixo disso
static const float OLEO_MAXIMO = 150.0f;
static const float AGUA_MAXIMO = 130.0f;

// Logos da abertura: a generica (OBDSP2) ou a que a pessoa mandou pelo celular (imagem.cpp).
// O numero 3 ja esta gravado nas placas em uso: 1 e 2 eram logos que sairam.
static const uint8_t LOGO_GENERICA = 0;
static const uint8_t LOGO_CELULAR = 3;

// Layouts do painel, na ordem da tabela em layouts.cpp:
// 0 = classico, 1 = quadrados, 2 em diante = os que a pessoa monta (MEU 1, MEU 2...)
static const uint8_t NUM_PRONTOS = 2, NUM_MEUS = 4;
static const uint8_t NUM_LAYOUTS = NUM_PRONTOS + NUM_MEUS;

static const uint8_t NUM_DADOS = 21;     // tabela DADOS em dados.cpp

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
  LimitesTemp oleo, agua;      // tambem usados pelo CLASSICO e pelos LOGS
  LimitesTemp outros[NUM_DADOS];   // os demais dados, na posicao deles em DADOS
  uint32_t ligados;            // um bit por dado: o quadrado muda de cor?
  uint8_t logoInicial = LOGO_GENERICA;     // qual logo aparece na abertura
  uint8_t layout = 0;          // qual layout o painel usa
  Peca meus[NUM_MEUS][NUM_LUGARES] = {};

  Config();                    // os limites padrao vem da tabela DADOS
};
static_assert(NUM_DADOS <= 32, "os bits de \"ligados\" acabaram");

extern Config config;

void configCarregar();   // le da memoria (ou usa os padroes acima)
void configSalvar();     // grava na memoria
bool layoutVazio(uint8_t layout);     // e um dos MEUS e ainda nao tem nada?
int8_t pecaNoLugar(const Peca* pecas, uint8_t lugar);   // qual peca cobre este lugar, ou -1
// Cabe uma peca deste tamanho ali? "ignorar" = peca que vai sair do caminho (-1 = nenhuma)
bool pecaCabe(const Peca* pecas, uint8_t lugar, uint8_t largura, uint8_t altura, int8_t ignorar);
LimitesTemp* limitesDe(Config& c, uint8_t dado);   // nullptr = LAMBDA, que tem os dele
bool lambdaValida(const Config& c);                // na ordem certa e dentro da faixa?
bool limitesValidos(const LimitesTemp& t, uint8_t dado);
