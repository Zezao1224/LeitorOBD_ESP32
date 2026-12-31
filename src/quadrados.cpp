// Layout QUADRADOS: um quadradinho para cada dado que sabemos pedir ao carro
//
//  +--------+--------+--------+--------+--------+
//  | LAMBDA |  OLEO  |  AGUA  |   AR   |  RPM   |
//  |  1.00  | ------ |   90   |   35   |  2100  |   5 x 4
//  |        | nao    |   C    |   C    |        |
//  |        |responde|        |        |        |
//  +--------+--------+--------+--------+--------+
//
// O fundo do quadrado tem a cor do estado; sem limites, fica neutro.
// O que o carro nao informa fica apagado, com um risco e "nao responde".

#include <Arduino.h>
#include "layouts.h"
#include "ui.h"

struct Dado {
  const char* nome;            // ate uns 6 caracteres: precisa caber em 55 pixels na fonte 2
  const char* unidade;
  float Leituras::*campo;
  uint8_t casas;               // casas decimais
  const LimitesTemp* limites;  // nullptr = sem limites (o lambda tem os dele)
};

static const Dado DADOS[] = {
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
static const uint8_t NUM_DADOS = sizeof(DADOS) / sizeof(DADOS[0]);

// Grade abaixo do cabecalho
static const uint8_t COLUNAS = 5;
static const int16_t X0 = 4, Y0 = 28, LARGURA = 59, ALTURA = 49, VAO = 4;
static_assert(NUM_DADOS <= COLUNAS * 4, "a grade so tem lugar para 20 quadrados");

static const uint16_t COR_APAGADO = 0x630C;       // cinza escuro
static const uint32_t ESPERA_MS = 30000;          // ate la, o dado ainda pode chegar

static TFT_eSprite spr = TFT_eSprite(&tft);       // um quadrado, usada para todos
static uint32_t inicio = 0;

// O que esta na tela
static char     textoNaTela[NUM_DADOS][8];        // "" = desenhar de novo
static uint16_t corNaTela[NUM_DADOS];

// texto "x" = nao responde
static void desenharQuadrado(uint8_t i, const char* texto, uint16_t cor) {
  const Dado& d = DADOS[i];
  const bool naoResponde = (texto[0] == 'x');
  const bool neutro = (cor == COR_ROTULO);
  const int16_t meio = LARGURA / 2;

  spr.fillSprite(COR_FUNDO);
  if (!naoResponde) spr.fillRoundRect(0, 0, LARGURA, ALTURA, 6, neutro ? COR_CARTAO : cor);
  spr.drawRoundRect(0, 0, LARGURA, ALTURA, 6, COR_BORDA);

  spr.setTextDatum(TC_DATUM);
  spr.setTextColor(naoResponde ? COR_APAGADO : neutro ? COR_ROTULO : TFT_BLACK);
  spr.drawString(d.nome, meio, 1, 2);
  if (naoResponde) {
    spr.drawFastHLine(meio - 14, 21, 28, COR_APAGADO);
    spr.drawString("nao", meio, 26, 1);
    spr.drawString("responde", meio, 36, 1);
  } else {
    spr.drawString(d.unidade, meio, 39, 1);
    if (neutro) spr.setTextColor(TFT_WHITE);
    spr.setTextDatum(MC_DATUM);
    spr.drawString(texto, meio, 28, 4);
  }
  spr.pushSprite(X0 + (i % COLUNAS) * (LARGURA + VAO), Y0 + (i / COLUNAS) * (ALTURA + VAO));
}

// ---------------------------------------------------------------------------
void quadradosIniciar() {
  inicio = millis();
  memset(textoNaTela, 0, sizeof(textoNaTela));
  if (!spr.createSprite(LARGURA, ALTURA)) Serial.println("ERRO: sem RAM para os quadrados");   // ~6 KB
  Serial.printf("Quadrados, RAM livre: %u\n", ESP.getFreeHeap());
}

void quadradosEncerrar() {
  spr.deleteSprite();
}

void quadradosAtualizar(const Leituras& l) {
  if (!spr.created()) return;
  for (uint8_t i = 0; i < NUM_DADOS; i++) {
    const Dado& d = DADOS[i];
    const float v = l.*d.campo;

    char texto[8];
    if (isnan(v))          strcpy(texto, millis() - inicio < ESPERA_MS ? "--" : "x");
    else if (d.casas == 0) snprintf(texto, sizeof(texto), "%d", (int)lroundf(v));   // "%.0f" mostraria "-0"
    else                   snprintf(texto, sizeof(texto), "%.*f", d.casas, v);
    const uint16_t cor = (d.campo == &Leituras::lambda) ? estadoLambda(v).cor : estadoTemp(d.limites, v).cor;

    // So redesenha o que mudou
    if (strcmp(texto, textoNaTela[i]) != 0 || cor != corNaTela[i]) {
      desenharQuadrado(i, texto, cor);
      strcpy(textoNaTela[i], texto);
      corNaTela[i] = cor;
    }
  }
}
