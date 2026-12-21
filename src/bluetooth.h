// Bluetooth: procura aparelhos por perto e pareia com o escolhido.
// O simulador (Wokwi) nao tem Bluetooth; la a lista e de mentira.
#pragma once
#include <Arduino.h>

struct AparelhoBt {
  char    nome[25];       // vazio se o aparelho ainda nao disse o nome
  uint8_t endereco[6];
  int8_t  sinal;          // em dBm: -40 = perto, -90 = longe
};

static const uint8_t MAX_APARELHOS = 12;

bool btIniciarBusca();               // liga o Bluetooth e comeca a procurar (~13 s)
bool btBuscando();
uint8_t btQuantidade();              // aparelhos achados ate agora
AparelhoBt btAparelho(uint8_t i);    // copia do aparelho i
bool btParear(uint8_t i);            // pareia e conecta; trava ate terminar
void btDesligar();                   // desconecta e devolve a memoria
