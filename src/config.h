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

struct Config {
  float lambdaRica  = 0.95f;   // abaixo = RICA
  float lambdaPobre = 1.05f;   // acima = POBRE; entre os dois = IDEAL
  LimitesTemp oleo = { 80.0f, 120.0f, 135.0f };
  LimitesTemp agua = { 70.0f, 100.0f, 108.0f };
  uint8_t logoInicial = 1;     // 1 ou 2: qual logo comeca a abertura
};

extern Config config;

void configCarregar();   // le da memoria (ou usa os padroes acima)
void configSalvar();     // grava na memoria
bool configValida(const Config& c);   // limites na ordem certa e dentro da faixa?
