// Painel principal (tela em paisagem, 320 x 240): o cabecalho, comum a todos
// os layouts, e o layout CLASSICO. Os outros layouts estao em layouts.h.
//
//  +--------------------------------------------------+
//  | [< CONEXAO] [LAYOUTS] [LOGS]          SIMULADO   |  <- cabecalho
//  +--------------------------------------------------+
//  | LAMBDA                               [ IDEAL ]   |
//  |  1.00                          AFR    14.7       |  <- cartao lambda
//  |  [rica=====|==ideal==|=====pobre]                |
//  +------------------------+-------------------------+
//  | OLEO              OK   | AGUA              OK    |
//  |       98 C             |       90 C              |  <- cartoes de temperatura
//  |  [=========       ]    |  [=========       ]     |
//  +------------------------+-------------------------+
//
// No modo ao vivo, se o carro nao informa o oleo, o cartao dele mostra a
// temperatura do AR da admissao. O que nao tem dado aparece como "--".
//
// Para a tela nao "piscar" ao atualizar, cada cartao e desenhado primeiro
// numa SPRITE (uma imagem na RAM) e so depois enviado inteiro para a tela.

#include <Arduino.h>
#include "diario.h"
#include "painel.h"
#include "ajustes_tela.h"
#include "config.h"   // limites de lambda e temperatura
#include "dados.h"
#include "layouts.h"
#include "ui.h"

// ---------------------------------------------------------------------------
// Cores e geometria
// ---------------------------------------------------------------------------
static const uint16_t COR_TRILHO = 0x2945;   // fundo das barras

// Posicoes dos cartoes na tela
static const int16_t LAMBDA_X = 4,   LAMBDA_Y = 28,  LAMBDA_W = 312, LAMBDA_H = 104;
static const int16_t OLEO_X   = 4,   TEMP_Y   = 136, TEMP_W   = 154, TEMP_H   = 100;
static const int16_t AGUA_X   = 162;

// Faixa da barra do lambda
static const float LAMBDA_MIN = 0.70f, LAMBDA_MAX = 1.30f;
static const float AR_MAXIMO = 100.0f;     // fim de escala da barra do ar
static const float AFR_GASOLINA = 14.7f;   // lambda 1.00 = 14,7 partes de ar para 1 de gasolina

// Botoes do cabecalho (no canto direito fica o SIMULADO / AO VIVO, a partir de x = 204)
static const Botao BT_CONEXAO = { 4, 2, 80, 19, "< CONEXAO" };
static const Botao BT_LAYOUTS = { 88, 2, 66, 19, "LAYOUTS" };
static const Botao BT_LOGS    = { 158, 2, 44, 19, "LOGS" };

static TFT_eSprite sprLambda = TFT_eSprite(&tft);
static TFT_eSprite sprTemp   = TFT_eSprite(&tft);   // reaproveitada para oleo e agua

// ---------------------------------------------------------------------------
// Pecas pequenas
// ---------------------------------------------------------------------------
static void fundoCartao(TFT_eSprite& s) {
  s.fillSprite(COR_FUNDO);
  s.fillRoundRect(0, 0, s.width(), s.height(), 8, COR_CARTAO);
  s.drawRoundRect(0, 0, s.width(), s.height(), 8, COR_BORDA);
}

// Etiqueta colorida com texto escuro (ex.: [ IDEAL ])
static void etiqueta(TFT_eSprite& s, int16_t xDireita, int16_t y, const char* texto, uint16_t cor) {
  s.setTextFont(2);
  int16_t w = s.textWidth(texto) + 12;
  s.fillRoundRect(xDireita - w, y, w, 20, 5, cor);
  s.setTextDatum(MC_DATUM);
  s.setTextColor(TFT_BLACK);
  s.drawString(texto, xDireita - w / 2, y + 10);
}

static int16_t mapear(float v, float vMin, float vMax, int16_t pMin, int16_t pMax) {
  if (v < vMin) v = vMin;
  if (v > vMax) v = vMax;
  return pMin + (int16_t)((v - vMin) / (vMax - vMin) * (pMax - pMin));
}

// ---------------------------------------------------------------------------
// Cartao do lambda
// ---------------------------------------------------------------------------
static void desenharLambda(float lambda) {
  TFT_eSprite& s = sprLambda;
  fundoCartao(s);

  // Estado da mistura
  const Estado estado = estadoLambda(lambda);
  const bool semDado = isnan(lambda);

  // Rotulo
  s.setTextDatum(TL_DATUM);
  s.setTextColor(COR_ROTULO);
  s.drawString("LAMBDA", 12, 8, 2);

  // Valor grande (fonte 7 = estilo display de 7 segmentos, 48 px de altura)
  char txt[8];
  if (semDado) strcpy(txt, "--");
  else         snprintf(txt, sizeof(txt), "%.2f", lambda);
  s.setTextColor(estado.cor);
  s.drawString(txt, 12, 28, 7);

  // Lado direito: estado e AFR
  etiqueta(s, LAMBDA_W - 10, 8, estado.nome, estado.cor);
  s.setTextColor(COR_ROTULO);
  s.drawString("AFR", 186, 46, 2);
  if (!semDado) snprintf(txt, sizeof(txt), "%.1f", lambda * AFR_GASOLINA);
  s.setTextDatum(TR_DATUM);
  s.setTextColor(TFT_WHITE);
  s.drawString(txt, LAMBDA_W - 12, 40, 4);

  // Barra: zona rica | ideal | pobre, com um marcador no valor atual
  const int16_t bx = 12, bw = LAMBDA_W - 24, by = 82, bh = 8;
  const int16_t xRica  = mapear(config.lambdaRica,  LAMBDA_MIN, LAMBDA_MAX, bx, bx + bw);
  const int16_t xPobre = mapear(config.lambdaPobre, LAMBDA_MIN, LAMBDA_MAX, bx, bx + bw);
  s.fillRect(bx,     by, xRica - bx,      bh, corAjustada(0x6200));   // laranja escuro
  s.fillRect(xRica,  by, xPobre - xRica,  bh, corAjustada(0x0300));   // verde escuro
  s.fillRect(xPobre, by, bx + bw - xPobre, bh, corAjustada(0x6000));  // vermelho escuro

  if (!semDado) {
    const int16_t xv = mapear(lambda, LAMBDA_MIN, LAMBDA_MAX, bx, bx + bw);
    s.fillRect(xv - 2, by - 4, 5, bh + 8, TFT_WHITE);
  }

  // Escala embaixo da barra
  s.setTextColor(COR_ROTULO);
  s.setTextDatum(TL_DATUM);
  s.drawString("0.70", bx, by + bh + 3, 1);
  s.setTextDatum(TC_DATUM);
  s.drawString("1.00", mapear(1.0f, LAMBDA_MIN, LAMBDA_MAX, bx, bx + bw), by + bh + 3, 1);
  s.setTextDatum(TR_DATUM);
  s.drawString("1.30", bx + bw, by + bh + 3, 1);

  s.pushSprite(LAMBDA_X, LAMBDA_Y);
}

// ---------------------------------------------------------------------------
// Cartao de temperatura (o mesmo desenho serve para oleo, agua e ar).
// lim nullptr = sem faixas de alerta.
// ---------------------------------------------------------------------------
static void desenharTemp(const char* nome, const LimitesTemp* lim, float maximo, float tempC, int16_t xTela) {
  TFT_eSprite& s = sprTemp;
  fundoCartao(s);

  const Estado estado = estadoTemp(lim, tempC);
  const bool semDado = isnan(tempC);

  s.setTextDatum(TL_DATUM);
  s.setTextColor(COR_ROTULO);
  s.drawString(nome, 10, 8, 2);
  s.setTextDatum(TR_DATUM);
  s.setTextColor(estado.cor);
  s.drawString(estado.nome, TEMP_W - 10, 8, 2);

  // Valor: numero grande + simbolo de grau + C
  char txt[6];
  if (semDado) strcpy(txt, "--");
  else         snprintf(txt, sizeof(txt), "%d", (int)lroundf(tempC));
  s.setTextColor(TFT_WHITE);
  s.drawString(txt, 104, 30, 7);
  s.drawCircle(112, 34, 3, TFT_WHITE);
  s.setTextDatum(TL_DATUM);
  s.drawString("C", 118, 30, 4);

  // Barra de 0 ate o maximo
  const int16_t bx = 10, bw = TEMP_W - 20, by = 84, bh = 8;
  s.fillRoundRect(bx, by, bw, bh, 3, COR_TRILHO);
  const int16_t preenchido = semDado ? 0 : mapear(tempC, 0, maximo, 0, bw);
  if (preenchido > 0) s.fillRoundRect(bx, by, preenchido, bh, 3, estado.cor);

  s.pushSprite(xTela, TEMP_Y);
}

// ---------------------------------------------------------------------------
static bool criarSprites(uint8_t bitsDeCor) {
  classicoEncerrar();
  sprLambda.setColorDepth(bitsDeCor);
  sprTemp.setColorDepth(bitsDeCor);
  return sprLambda.createSprite(LAMBDA_W, LAMBDA_H) && sprTemp.createSprite(TEMP_W, TEMP_H) &&
         ESP.getFreeHeap() >= RAM_DE_FOLGA;
}

void classicoIniciar() {
  // As sprites ocupam RAM: 312x104 + 154x100 pixels x 2 bytes = ~95 KB
  // Com o Bluetooth ligado pode nao caber: ai usa menos cores e metade da RAM.
  if (!criarSprites(16) && !criarSprites(8)) {
    diario(D_ERRO, "Sem RAM para desenhar o painel");
  }
  diario(D_INFO, "Painel com %d bits de cor, RAM livre %u KB", sprTemp.getColorDepth(),
         (unsigned)ESP.getFreeHeap() / 1024);
}

void classicoEncerrar() {
  sprLambda.deleteSprite();
  sprTemp.deleteSprite();
}

void classicoAtualizar(const Leituras& l) {
  desenharLambda(l.lambda);
  if (l.simulado || !isnan(l.oleoC)) desenharTemp("OLEO", &config.oleo, OLEO_MAXIMO, l.oleoC, OLEO_X);
  else                               desenharTemp("AR", nullptr, AR_MAXIMO, l.arC, OLEO_X);
  desenharTemp("AGUA", &config.agua, AGUA_MAXIMO, l.aguaC, AGUA_X);
}

// ---------------------------------------------------------------------------
// Cabecalho + layout escolhido
// ---------------------------------------------------------------------------
void painelIniciar() {
  tft.fillScreen(COR_FUNDO);
  BT_CONEXAO.desenhar();
  BT_LAYOUTS.desenhar();
  BT_LOGS.desenhar();
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);
  LAYOUTS[config.layout].iniciar();
}

void painelEncerrar() {
  LAYOUTS[config.layout].encerrar();
}

void painelAtualizar(const Leituras& l) {
  // De onde vem os dados, no canto do cabecalho (verde = lendo o carro)
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(strcmp(l.aviso, "AO VIVO") == 0 ? COR_OK : COR_RICA, COR_FUNDO);
  tft.setTextPadding(108);
  tft.drawString(l.aviso, tft.width() - 8, 4, 2);
  tft.setTextPadding(0);

  historicoGuardar(l);   // em qualquer layout, para o grafico ja nascer cheio
  LAYOUTS[config.layout].atualizar(l);
}

// A area de toque e maior que o desenho: os botoes sao baixos para acertar com o dedo
bool painelTocouConexao(int16_t x, int16_t y) {
  return x < 86 && y < 40;
}

bool painelTocouLayouts(int16_t x, int16_t y) {
  return x >= 86 && x < 156 && y < 40;
}

bool painelTocouLogs(int16_t x, int16_t y) {
  return x >= 156 && x < 212 && y < 40;
}
