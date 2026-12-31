#include "icones.h"
#include "ui.h"

void iconeBluetooth(int16_t x, int16_t y) {
  for (int16_t i = -1; i <= 1; i++) {   // 3 vezes, lado a lado, para o traco ficar grosso
    tft.drawLine(x + i, y - 20, x + i, y + 20, COR_AZUL);
    tft.drawLine(x + i, y - 20, x + i + 10, y - 10, COR_AZUL);
    tft.drawLine(x + i + 10, y - 10, x + i - 10, y + 10, COR_AZUL);
    tft.drawLine(x + i, y + 20, x + i + 10, y + 10, COR_AZUL);
    tft.drawLine(x + i + 10, y + 10, x + i - 10, y - 10, COR_AZUL);
  }
}

void iconeSimulado(int16_t x, int16_t y) {
  tft.fillCircle(x, y, 20, COR_OK);
  tft.fillCircle(x, y, 17, COR_CARTAO);   // sobra um aro de 3 px
  tft.fillTriangle(x - 6, y - 10, x - 6, y + 10, x + 11, y, COR_OK);
}

void iconeLayout(int16_t x, int16_t y) {
  tft.fillRoundRect(x - 20, y - 20, 18, 40, 3, COR_AMARELO);
  tft.fillRoundRect(x + 2,  y - 20, 18, 18, 3, COR_AMARELO);
  tft.fillRoundRect(x + 2,  y + 2,  18, 18, 3, COR_AMARELO);
}

void iconeParametros(int16_t x, int16_t y) {
  static const int8_t BOTOES[3] = { 7, -9, 2 };   // posicao de cada controle
  for (int16_t i = 0; i < 3; i++) {
    const int16_t linha = y - 14 + i * 14;
    tft.fillRect(x - 20, linha - 1, 40, 3, COR_ROTULO);
    tft.fillCircle(x + BOTOES[i], linha, 6, COR_RICA);
  }
}

void iconeConfig(int16_t x, int16_t y) {   // engrenagem
  tft.fillRect(x - 4, y - 20, 9, 41, COR_ROTULO);   // dentes retos
  tft.fillRect(x - 20, y - 4, 41, 9, COR_ROTULO);
  for (int16_t i = -5; i <= 5; i++) {               // dentes na diagonal
    tft.drawLine(x - 13 + i, y - 13, x + 13 + i, y + 13, COR_ROTULO);
    tft.drawLine(x + 13 + i, y - 13, x - 13 + i, y + 13, COR_ROTULO);
  }
  tft.fillCircle(x, y, 14, COR_ROTULO);
  tft.fillCircle(x, y, 6, COR_CARTAO);              // furo do meio
}

void iconeLogs(int16_t x, int16_t y) {
  tft.fillTriangle(x, y - 20, x - 22, y + 18, x + 22, y + 18, COR_ALERTA);
  tft.fillRect(x - 2, y - 6, 5, 13, TFT_WHITE);   // "!"
  tft.fillRect(x - 2, y + 10, 5, 5, TFT_WHITE);
}
