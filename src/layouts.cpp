// Tela LAYOUTS (320 x 240): um cartao com miniatura para cada layout do painel
//
//  | LAYOUTS                                 |
//  +-------------+-------------+-------------+
//  |  CLASSICO   |  QUADRADOS  |    MEU 1    |  <- tocar escolhe e volta
//  +-------------+-------------+-------------+
//  |    CRIAR    |    CRIAR    |    CRIAR    |  <- vaga: tocar abre o editor
//  +-------------+-------------+-------------+
//  |       VOLTAR       |       EDITAR       |  <- EDITAR: so quando o atual e da pessoa
//

#include <Arduino.h>
#include "layouts.h"
#include "toque.h"
#include "ui.h"

static const uint16_t COR_FRIO    = 0x5D1F;      // azul
static const uint16_t COR_ATENCAO = TFT_YELLOW;

static const Botao BOTAO_VOLTAR = { 4, 192, 154, 44, "VOLTAR" };
static const Botao BOTAO_EDITAR = { 162, 192, 154, 44, "EDITAR" };
static const int16_t MINI_W = 78, MINI_H = 50;

// ---------------------------------------------------------------------------
// Limites -> estado e cor (a mesma regra para todos os layouts)
// ---------------------------------------------------------------------------
Estado estadoLambda(float lambda) {
  if (isnan(lambda))               return { "SEM DADO", COR_ROTULO };
  if (lambda < config.lambdaRica)  return { "RICA",  COR_RICA };
  if (lambda > config.lambdaPobre) return { "POBRE", COR_ALERTA };
  return { "IDEAL", COR_OK };
}

Estado estadoTemp(const LimitesTemp* lim, float tempC) {
  if (isnan(tempC))          return { "SEM DADO", COR_ROTULO };
  if (!lim)                  return { "",        COR_ROTULO };
  if (tempC < lim->frio)     return { "FRIO",    COR_FRIO };
  if (tempC <= lim->ok)      return { "OK",      COR_OK };
  if (tempC <= lim->atencao) return { "ATENCAO", COR_ATENCAO };
  return { "ALERTA", COR_ALERTA };
}

// ---------------------------------------------------------------------------
// Miniaturas
// ---------------------------------------------------------------------------
static void miniaturaClassico(int16_t x, int16_t y, uint8_t) {
  tft.fillRect(x, y, MINI_W, MINI_H, COR_FUNDO);
  tft.fillRoundRect(x + 2, y + 2, 74, 23, 3, COR_BORDA);     // lambda
  tft.fillRect(x + 6, y + 6, 24, 8, COR_OK);
  tft.fillRect(x + 6, y + 18, 66, 3, COR_OK);
  for (int16_t i = 0; i < 2; i++) {                          // oleo e agua
    const int16_t cx = x + 2 + i * 38;
    tft.fillRoundRect(cx, y + 27, 36, 21, 3, COR_BORDA);
    tft.fillRect(cx + 10, y + 31, 16, 7, TFT_WHITE);
    tft.fillRect(cx + 4, y + 42, 28, 3, i == 0 ? COR_ATENCAO : COR_OK);
  }
}

static void miniaturaQuadrados(int16_t x, int16_t y, uint8_t) {
  tft.fillRect(x, y, MINI_W, MINI_H, COR_FUNDO);
  for (int16_t i = 0; i < 20; i++) {
    const uint16_t cor = (i == 0 || i == 2) ? COR_OK : (i == 1) ? COR_ATENCAO : COR_BORDA;
    tft.fillRoundRect(x + 2 + (i % 5) * 15, y + 2 + (i / 5) * 12, 13, 10, 2, cor);
  }
}

// Mostra quais lugares a pessoa preencheu; "+" se ainda nao tem nenhum
static void miniaturaMeu(int16_t x, int16_t y, uint8_t layout) {
  tft.fillRect(x, y, MINI_W, MINI_H, COR_FUNDO);
  if (layoutVazio(layout)) {
    tft.fillRect(x + 27, y + 23, 24, 4, COR_ROTULO);
    tft.fillRect(x + 37, y + 13, 4, 24, COR_ROTULO);
    return;
  }
  const Peca* pecas = config.meus[layout - NUM_PRONTOS];
  for (int16_t i = 0; i < NUM_LUGARES; i++) {
    const int16_t cx = x + 2 + (i % MEU_COLUNAS) * 19, cy = y + 2 + (i / MEU_COLUNAS) * 16;
    const Peca& p = pecas[i];
    if (p.dado) tft.fillRoundRect(cx, cy, p.largura * 19 - 2, p.altura * 16 - 2, 3, COR_FRIO);
    else if (pecaNoLugar(pecas, i) < 0) tft.drawRoundRect(cx, cy, 17, 14, 3, COR_BORDA);
  }
}

const Layout LAYOUTS[NUM_LAYOUTS] = {
  { "CLASSICO",  classicoIniciar,  classicoAtualizar,  classicoEncerrar,  miniaturaClassico },
  { "QUADRADOS", quadradosIniciar, quadradosAtualizar, quadradosEncerrar, miniaturaQuadrados },
  { "MEU 1", meuIniciar, quadradosAtualizar, quadradosEncerrar, miniaturaMeu },
  { "MEU 2", meuIniciar, quadradosAtualizar, quadradosEncerrar, miniaturaMeu },
  { "MEU 3", meuIniciar, quadradosAtualizar, quadradosEncerrar, miniaturaMeu },
  { "MEU 4", meuIniciar, quadradosAtualizar, quadradosEncerrar, miniaturaMeu },
};

// ---------------------------------------------------------------------------
// Tela de escolha
// ---------------------------------------------------------------------------
static_assert(NUM_LAYOUTS <= 6, "a tela LAYOUTS so tem lugar para 6 cartoes");

static Botao cartaoLayout(uint8_t i) {
  return { (int16_t)(4 + (i % 3) * 105), (int16_t)(28 + (i / 3) * 82), 101, 78,
           layoutVazio(i) ? "CRIAR" : LAYOUTS[i].nome };
}

static void desenharCartao(uint8_t i) {
  const Botao b = cartaoLayout(i);
  const bool atual = (i == config.layout);
  const uint16_t fundo = atual ? COR_OK : COR_CARTAO;
  tft.fillRoundRect(b.x, b.y, b.w, b.h, 8, fundo);
  tft.drawRoundRect(b.x, b.y, b.w, b.h, 8, COR_BORDA);
  LAYOUTS[i].miniatura(b.x + (b.w - MINI_W) / 2, b.y + 6, i);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(atual ? TFT_BLACK : TFT_WHITE, fundo);
  tft.drawString(b.texto, b.x + b.w / 2, b.y + 59, 2);
}

static void desenharTela() {
  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.drawString("LAYOUTS", 8, 4, 2);
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);
  for (uint8_t i = 0; i < NUM_LAYOUTS; i++) desenharCartao(i);
  BOTAO_VOLTAR.desenhar();
  if (config.layout >= NUM_PRONTOS) BOTAO_EDITAR.desenhar();
}

// O que a pessoa montou ja vira o layout atual
static void editar(uint8_t layout) {
  editarLayout(layout - NUM_PRONTOS);
  if (!layoutVazio(layout))         config.layout = layout;
  else if (config.layout == layout) config.layout = 0;   // apagou tudo: volta ao CLASSICO
  configSalvar();
  desenharTela();
}

void escolherLayout() {
  desenharTela();
  while (true) {
    sensoresAtualizar();   // a conversa com o carro continua com esta tela aberta
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y)) continue;
    if (BOTAO_VOLTAR.contem(x, y)) return;
    if (config.layout >= NUM_PRONTOS && BOTAO_EDITAR.contem(x, y)) {
      editar(config.layout);
      continue;
    }
    for (uint8_t i = 0; i < NUM_LAYOUTS; i++) {
      if (!cartaoLayout(i).contem(x, y)) continue;
      if (layoutVazio(i)) {
        editar(i);
        break;
      }
      if (i != config.layout) {   // so grava se mudou (poupa a flash)
        config.layout = i;
        configSalvar();
      }
      return;
    }
  }
}
