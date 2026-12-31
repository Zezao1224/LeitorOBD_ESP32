#include <Arduino.h>
#include "dados.h"

// Os layouts salvos guardam a posicao nesta tabela: dado novo entra no FIM
// Padroes pensados para o Honda Fit 1.4/1.5. Um bit por dado em config.ligados.
const Dado DADOS[NUM_DADOS] = {
  //                                                  faixa do ajuste    passo ligado  MINIMO, OK ate, ATENCAO ate
  { "LAMBDA",  "",      &Leituras::lambda,        2,     0,    0,       0,     true,  {} },
  { "OLEO",    "C",     &Leituras::oleoC,         0,     1, OLEO_MAXIMO - 1, 1, true, {  80,  120,  135 } },
  { "AGUA",    "C",     &Leituras::aguaC,         0,     1, AGUA_MAXIMO - 1, 1, true, {  70,  100,  108 } },
  { "AR",      "C",     &Leituras::arC,           0,   -40,  120,       1,     false, {   0,   50,   65 } },
  { "RPM",     "",      &Leituras::rotacao,       0,     0, 8000,     100,     true,  { 600, 4500, 6000 } },
  { "VELOC.",  "km/h",  &Leituras::velocidade,    0,     0,  250,       5,     false, {   0,  110,  130 } },
  { "CARGA",   "%",     &Leituras::carga,         0,     0,  100,       5,     false, {   0,   75,   90 } },
  { "BORBOL.", "%",     &Leituras::borboleta,     0,     0,  100,       5,     false, {   0,   70,   90 } },
  { "COLET.",  "kPa",   &Leituras::coletor,       0,     0,  255,       5,     false, {  20,   90,  100 } },
  { "AVANCO",  "graus", &Leituras::avanco,        0,   -30,   60,       1,     false, {   0,   35,   45 } },
  { "SONDA",   "V",     &Leituras::sondaV,        2,     0,    1.3f,    0.05f, false, { 0.10f, 0.80f, 0.95f } },
  { "BATERIA", "V",     &Leituras::tensao,        1,     8,   18,       0.1f,  true,  { 12.0f, 14.8f, 15.3f }, true },
  { "CORR.C",  "%",     &Leituras::correcaoCurta, 0,   -50,   50,       1,     false, { -10,   10,   20 } },
  { "CORR.L",  "%",     &Leituras::correcaoLonga, 0,   -50,   50,       1,     false, { -10,   10,   20 } },
  // Vai ate 110 para o tanque cheio nao precisar virar ATENCAO
  { "TANQUE",  "%",     &Leituras::tanque,        0,     0,  110,       5,     false, {  15,  100,  110 }, true },
  { "L.ALVO",  "",      &Leituras::lambdaAlvo,    2,  0.5f,  1.5f,      0.01f, false, { 0.95f, 1.05f, 1.15f } },
  { "FORA",    "C",     &Leituras::foraC,         0,   -40,   60,       1,     false, {   5,   35,   42 } },
  { "CATAL.",  "C",     &Leituras::catalisadorC,  0,     0, 1200,      10,     false, { 300,  800,  900 } },
  { "PEDAL",   "%",     &Leituras::pedal,         0,     0,  100,       5,     false, {   0,   70,   90 } },
  { "GASTO",   "L/h",   &Leituras::consumo,       1,     0,   50,       0.5f,  false, {   0,    8,   15 } },
  // kg/cm2 e o "quilo" dos manometros. Conferir com o carro: a pressao normal muda muito de um motor para outro
  { "TURBO",   "kg/cm2", &Leituras::turbo,         2,    -1,    3,       0.05f, false, { -1, 1.0f, 1.2f } },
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
