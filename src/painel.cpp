// Painel principal (tela em paisagem, 320 x 240)
//
//  +--------------------------------------------------+
//  | [< CONEXAO]      [PARAMETROS]         SIMULADO   |  <- cabecalho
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
// Para a tela nao "piscar" ao atualizar, cada cartao e desenhado primeiro
// numa SPRITE (uma imagem na RAM) e so depois enviado inteiro para a tela.

#include <Arduino.h>
#include "painel.h"
#include "config.h"   // limites de lambda e temperatura
#include "ui.h"

// ---------------------------------------------------------------------------
// Cores e geometria
// ---------------------------------------------------------------------------
static const uint16_t COR_TRILHO = 0x2945;   // fundo das barras

static const uint16_t COR_FRIO    = 0x5D1F;      // azul
static const uint16_t COR_ATENCAO = TFT_YELLOW;

// Posicoes dos cartoes na tela
static const int16_t LAMBDA_X = 4,   LAMBDA_Y = 28,  LAMBDA_W = 312, LAMBDA_H = 104;
static const int16_t OLEO_X   = 4,   TEMP_Y   = 136, TEMP_W   = 154, TEMP_H   = 100;
static const int16_t AGUA_X   = 162;

// Faixa da barra do lambda
static const float LAMBDA_MIN = 0.70f, LAMBDA_MAX = 1.30f;
static const float AFR_GASOLINA = 14.7f;   // lambda 1.00 = 14,7 partes de ar para 1 de gasolina

// Botoes do cabecalho (a direita deles fica o SIMULADO / AO VIVO)
static const Botao BT_CONEXAO    = { 4, 2, 88, 19, "< CONEXAO" };
static const Botao BT_PARAMETROS = { 104, 2, 106, 19, "PARAMETROS" };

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
  const char* estado;
  uint16_t cor;
  if (lambda < config.lambdaRica)       { estado = "RICA";  cor = COR_RICA; }
  else if (lambda > config.lambdaPobre) { estado = "POBRE"; cor = COR_ALERTA; }
  else                                  { estado = "IDEAL"; cor = COR_OK; }

  // Rotulo
  s.setTextDatum(TL_DATUM);
  s.setTextColor(COR_ROTULO);
  s.drawString("LAMBDA", 12, 8, 2);

  // Valor grande (fonte 7 = estilo display de 7 segmentos, 48 px de altura)
  char txt[8];
  snprintf(txt, sizeof(txt), "%.2f", lambda);
  s.setTextColor(cor);
  s.drawString(txt, 12, 28, 7);

  // Lado direito: estado e AFR
  etiqueta(s, LAMBDA_W - 10, 8, estado, cor);
  s.setTextColor(COR_ROTULO);
  s.drawString("AFR", 186, 46, 2);
  snprintf(txt, sizeof(txt), "%.1f", lambda * AFR_GASOLINA);
  s.setTextDatum(TR_DATUM);
  s.setTextColor(TFT_WHITE);
  s.drawString(txt, LAMBDA_W - 12, 40, 4);

  // Barra: zona rica | ideal | pobre, com um marcador no valor atual
  const int16_t bx = 12, bw = LAMBDA_W - 24, by = 82, bh = 8;
  const int16_t xRica  = mapear(config.lambdaRica,  LAMBDA_MIN, LAMBDA_MAX, bx, bx + bw);
  const int16_t xPobre = mapear(config.lambdaPobre, LAMBDA_MIN, LAMBDA_MAX, bx, bx + bw);
  s.fillRect(bx,     by, xRica - bx,      bh, 0x6200);   // laranja escuro
  s.fillRect(xRica,  by, xPobre - xRica,  bh, 0x0300);   // verde escuro
  s.fillRect(xPobre, by, bx + bw - xPobre, bh, 0x6000);  // vermelho escuro

  const int16_t xv = mapear(lambda, LAMBDA_MIN, LAMBDA_MAX, bx, bx + bw);
  s.fillRect(xv - 2, by - 4, 5, bh + 8, TFT_WHITE);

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
// Cartao de temperatura (o mesmo desenho serve para oleo e agua)
// ---------------------------------------------------------------------------
static void desenharTemp(const char* nome, const LimitesTemp& lim, float maximo, float tempC, int16_t xTela) {
  TFT_eSprite& s = sprTemp;
  fundoCartao(s);

  const char* estado;
  uint16_t cor;
  if (tempC < lim.frio)          { estado = "FRIO";    cor = COR_FRIO; }
  else if (tempC <= lim.ok)      { estado = "OK";      cor = COR_OK; }
  else if (tempC <= lim.atencao) { estado = "ATENCAO"; cor = COR_ATENCAO; }
  else                           { estado = "ALERTA";  cor = COR_ALERTA; }

  s.setTextDatum(TL_DATUM);
  s.setTextColor(COR_ROTULO);
  s.drawString(nome, 10, 8, 2);
  s.setTextDatum(TR_DATUM);
  s.setTextColor(cor);
  s.drawString(estado, TEMP_W - 10, 8, 2);

  // Valor: numero grande + simbolo de grau + C
  char txt[6];
  snprintf(txt, sizeof(txt), "%d", (int)lroundf(tempC));
  s.setTextColor(TFT_WHITE);
  s.drawString(txt, 104, 30, 7);
  s.drawCircle(112, 34, 3, TFT_WHITE);
  s.setTextDatum(TL_DATUM);
  s.drawString("C", 118, 30, 4);

  // Barra de 0 ate o maximo
  const int16_t bx = 10, bw = TEMP_W - 20, by = 84, bh = 8;
  s.fillRoundRect(bx, by, bw, bh, 3, COR_TRILHO);
  const int16_t preenchido = mapear(tempC, 0, maximo, 0, bw);
  if (preenchido > 0) s.fillRoundRect(bx, by, preenchido, bh, 3, cor);

  s.pushSprite(xTela, TEMP_Y);
}

// ---------------------------------------------------------------------------
void painelIniciar() {
  tft.fillScreen(COR_FUNDO);

  // Cabecalho fixo
  BT_CONEXAO.desenhar();
  BT_PARAMETROS.desenhar();
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);

  // As sprites ocupam RAM: 312x104 + 154x100 pixels x 2 bytes = ~95 KB
  // Na volta das outras telas elas ja existem e createSprite so as reaproveita.
  if (!sprLambda.createSprite(LAMBDA_W, LAMBDA_H) || !sprTemp.createSprite(TEMP_W, TEMP_H)) {
    Serial.println("ERRO: sem RAM para as sprites do painel");
  }
}

void painelAtualizar(const Leituras& l) {
  // Aviso de dados de teste no canto do cabecalho
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(l.simulado ? COR_RICA : COR_OK, COR_FUNDO);
  tft.setTextPadding(90);
  tft.drawString(l.simulado ? "SIMULADO" : "AO VIVO", tft.width() - 8, 4, 2);
  tft.setTextPadding(0);

  desenharLambda(l.lambda);
  desenharTemp("OLEO", config.oleo, OLEO_MAXIMO, l.oleoC, OLEO_X);
  desenharTemp("AGUA", config.agua, AGUA_MAXIMO, l.aguaC, AGUA_X);
}

// A area de toque e maior que o desenho: os botoes sao baixos para acertar com o dedo
bool painelTocouConexao(int16_t x, int16_t y) {
  return x < 92 && y < 40;
}

bool painelTocouParametros(int16_t x, int16_t y) {
  return x >= 92 && x < 222 && y < 40;
}
