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

void iconeTela(int16_t x, int16_t y) {
  tft.fillCircle(x, y, 9, COR_AMARELO);
  for (int16_t i = -1; i <= 1; i++) {     // raios com 3 px de espessura
    tft.drawFastHLine(x - 20, y + i, 7, COR_AMARELO);
    tft.drawFastHLine(x + 14, y + i, 7, COR_AMARELO);
    tft.drawFastVLine(x + i, y - 20, 7, COR_AMARELO);
    tft.drawFastVLine(x + i, y + 14, 7, COR_AMARELO);
    tft.drawLine(x - 14 + i, y - 14, x - 10 + i, y - 10, COR_AMARELO);
    tft.drawLine(x + 14 + i, y - 14, x + 10 + i, y - 10, COR_AMARELO);
    tft.drawLine(x - 14 + i, y + 14, x - 10 + i, y + 10, COR_AMARELO);
    tft.drawLine(x + 14 + i, y + 14, x + 10 + i, y + 10, COR_AMARELO);
  }
}

void iconeLogs(int16_t x, int16_t y) {
  tft.fillTriangle(x, y - 20, x - 22, y + 18, x + 22, y + 18, COR_ALERTA);
  tft.fillRect(x - 2, y - 6, 5, 13, TFT_WHITE);   // "!"
  tft.fillRect(x - 2, y + 10, 5, 5, TFT_WHITE);
}
