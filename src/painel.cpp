// Painel principal (tela em paisagem, 320 x 240)
//
//  +--------------------------------------------------+
//  | LEITOR OBD                            SIMULADO   |  <- cabecalho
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
#include "tela.h"

// ---------------------------------------------------------------------------
// Cores e geometria
// ---------------------------------------------------------------------------
static const uint16_t COR_FUNDO = TFT_BLACK;
static const uint16_t COR_CARTAO = 0x18E3;   // cinza azulado escuro
static const uint16_t COR_BORDA  = 0x39E7;   // cinza medio
static const uint16_t COR_ROTULO = 0x9CF3;   // cinza claro
static const uint16_t COR_TRILHO = 0x2945;   // fundo das barras

static const uint16_t COR_FRIO    = 0x5D1F;      // azul
static const uint16_t COR_OK      = 0x2E89;      // verde
static const uint16_t COR_ATENCAO = TFT_YELLOW;
static const uint16_t COR_ALERTA  = 0xF8A2;      // vermelho
static const uint16_t COR_RICA    = 0xFD20;      // laranja

// Posicoes dos cartoes na tela
static const int16_t LAMBDA_X = 4,   LAMBDA_Y = 28,  LAMBDA_W = 312, LAMBDA_H = 104;
static const int16_t OLEO_X   = 4,   TEMP_Y   = 136, TEMP_W   = 154, TEMP_H   = 100;
static const int16_t AGUA_X   = 162;

// Faixa da barra do lambda
static const float LAMBDA_MIN = 0.70f, LAMBDA_MAX = 1.30f;
static const float LAMBDA_RICA = 0.95f, LAMBDA_POBRE = 1.05f;   // entre eles = ideal
static const float AFR_GASOLINA = 14.7f;   // lambda 1.00 = 14,7 partes de ar para 1 de gasolina

// Faixas das temperaturas: abaixo de "frio" = FRIO, ate "ok" = OK, ate "atencao" = ATENCAO, acima = ALERTA
struct FaixaTemp {
  const char* nome;
  float frio, ok, atencao, maximo;
};
static const FaixaTemp FAIXA_OLEO = { "OLEO", 80.0f, 120.0f, 135.0f, 150.0f };
static const FaixaTemp FAIXA_AGUA = { "AGUA", 70.0f, 100.0f, 108.0f, 130.0f };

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
  if (lambda < LAMBDA_RICA)       { estado = "RICA";  cor = COR_RICA; }
  else if (lambda > LAMBDA_POBRE) { estado = "POBRE"; cor = COR_ALERTA; }
  else                            { estado = "IDEAL"; cor = COR_OK; }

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
  const int16_t xRica  = mapear(LAMBDA_RICA,  LAMBDA_MIN, LAMBDA_MAX, bx, bx + bw);
  const int16_t xPobre = mapear(LAMBDA_POBRE, LAMBDA_MIN, LAMBDA_MAX, bx, bx + bw);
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
static void desenharTemp(const FaixaTemp& f, float tempC, int16_t xTela) {
  TFT_eSprite& s = sprTemp;
  fundoCartao(s);

  const char* estado;
  uint16_t cor;
  if (tempC < f.frio)         { estado = "FRIO";    cor = COR_FRIO; }
  else if (tempC <= f.ok)     { estado = "OK";      cor = COR_OK; }
  else if (tempC <= f.atencao){ estado = "ATENCAO"; cor = COR_ATENCAO; }
  else                        { estado = "ALERTA";  cor = COR_ALERTA; }

  s.setTextDatum(TL_DATUM);
  s.setTextColor(COR_ROTULO);
  s.drawString(f.nome, 10, 8, 2);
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

  // Barra de 0 ate o maximo da faixa
  const int16_t bx = 10, bw = TEMP_W - 20, by = 84, bh = 8;
  s.fillRoundRect(bx, by, bw, bh, 3, COR_TRILHO);
  const int16_t preenchido = mapear(tempC, 0, f.maximo, 0, bw);
  if (preenchido > 0) s.fillRoundRect(bx, by, preenchido, bh, 3, cor);

  s.pushSprite(xTela, TEMP_Y);
}

// ---------------------------------------------------------------------------
void painelIniciar() {
  tft.fillScreen(COR_FUNDO);

  // Cabecalho fixo
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.drawString("LEITOR OBD", 8, 4, 2);
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);

  // As sprites ocupam RAM: 312x104 + 154x100 pixels x 2 bytes = ~95 KB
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
  desenharTemp(FAIXA_OLEO, l.oleoC, OLEO_X);
  desenharTemp(FAIXA_AGUA, l.aguaC, AGUA_X);
}
