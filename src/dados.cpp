#include <Arduino.h>
#include "dados.h"

// Os layouts salvos guardam a posicao nesta tabela: dado novo entra no FIM
const Dado DADOS[NUM_DADOS] = {
  { "LAMBDA",  "",      &Leituras::lambda,     2, nullptr },
  { "OLEO",    "C",     &Leituras::oleoC,      0, &config.oleo },
  { "AGUA",    "C",     &Leituras::aguaC,      0, &config.agua },
  { "AR",      "C",     &Leituras::arC,        0, nullptr },
  { "RPM",     "",      &Leituras::rotacao,    0, nullptr },
  { "VELOC.",  "km/h",  &Leituras::velocidade, 0, nullptr },
  { "CARGA",   "%",     &Leituras::carga,      0, nullptr },
  { "BORBOL.", "%",     &Leituras::borboleta,  0, nullptr },
  { "COLET.",  "kPa",   &Leituras::coletor,    0, nullptr },
  { "AVANCO",  "graus", &Leituras::avanco,     0, nullptr },
  { "SONDA",   "V",     &Leituras::sondaV,     2, nullptr },
  { "BATERIA", "V",     &Leituras::tensao,     1, nullptr },
  { "CORR.C",  "%",     &Leituras::correcaoCurta, 0, nullptr },
  { "CORR.L",  "%",     &Leituras::correcaoLonga, 0, nullptr },
  { "TANQUE",  "%",     &Leituras::tanque,     0, nullptr },
  { "L.ALVO",  "",      &Leituras::lambdaAlvo, 2, nullptr },
  { "FORA",    "C",     &Leituras::foraC,      0, nullptr },
  { "CATAL.",  "C",     &Leituras::catalisadorC, 0, nullptr },
  { "PEDAL",   "%",     &Leituras::pedal,      0, nullptr },
  { "GASTO",   "L/h",   &Leituras::consumo,    1, nullptr },
};

static int16_t  pontos[NUM_DADOS][PONTOS];
static uint8_t  proximo = 0;       // onde entra o ponto novo (e onde esta o mais velho)
static uint32_t versao = 0, ultimo = 0;

void historicoLimpar() {
  for (auto& dado : pontos) {
    for (int16_t& p : dado) p = SEM_PONTO;
  }
  ultimo = millis();
  versao++;
}

void historicoGuardar(const Leituras& l) {
  // Se passou mais de 1 s (outra tela aberta), os segundos perdidos ficam em branco
  while (millis() - ultimo >= 1000) {
    ultimo += 1000;
    const bool agora = millis() - ultimo < 1000;
    for (uint8_t i = 0; i < NUM_DADOS; i++) {
      float v = l.*DADOS[i].campo;
      for (uint8_t c = 0; c < DADOS[i].casas; c++) v *= 10;
      pontos[i][proximo] = (agora && !isnan(v)) ? (int16_t)constrain(lroundf(v), -32000L, 32000L) : SEM_PONTO;
    }
    proximo = (proximo + 1) % PONTOS;
    versao++;
  }
}

int16_t historicoPonto(uint8_t dado, uint8_t i) { return pontos[dado][(proximo + i) % PONTOS]; }
uint32_t historicoVersao() { return versao; }
