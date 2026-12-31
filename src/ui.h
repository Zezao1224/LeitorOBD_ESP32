// Cores e botao usados por todas as telas, para terem a mesma cara.
#pragma once
#include "tela.h"

static const uint16_t COR_FUNDO  = TFT_BLACK;
static const uint16_t COR_CARTAO = 0x18E3;   // cinza azulado escuro
static const uint16_t COR_BORDA  = 0x39E7;   // cinza medio
static const uint16_t COR_ROTULO = 0x9CF3;   // cinza claro

// Estas mudam com a saturacao (os cinzas nao). Os valores ficam em ajustes_tela.cpp.
// Nao copie para tabelas "static const": a copia nao acompanharia o ajuste.
extern uint16_t COR_OK;        // verde
extern uint16_t COR_RICA;      // laranja
extern uint16_t COR_ALERTA;    // vermelho
extern uint16_t COR_AMARELO;
extern uint16_t COR_AZUL;

struct Botao {
  int16_t x, y, w, h;
  const char* texto;

  bool contem(int16_t tx, int16_t ty) const {
    return tx >= x && tx < x + w && ty >= y && ty < y + h;
  }
  void desenhar(uint16_t fundo = COR_CARTAO, uint16_t corTexto = TFT_WHITE, uint8_t fonte = 2) const {
    tft.fillRoundRect(x, y, w, h, 6, fundo);
    tft.drawRoundRect(x, y, w, h, 6, COR_BORDA);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(corTexto, fundo);
    tft.drawString(texto, x + w / 2, y + h / 2, fonte);
  }
};
