#include "icones.h"
#include "ui.h"

static const uint16_t COR_BLUETOOTH = 0x5D1F;   // azul

void iconeBluetooth(int16_t x, int16_t y) {
  for (int16_t i = -1; i <= 1; i++) {   // 3 vezes, lado a lado, para o traco ficar grosso
    tft.drawLine(x + i, y - 20, x + i, y + 20, COR_BLUETOOTH);
    tft.drawLine(x + i, y - 20, x + i + 10, y - 10, COR_BLUETOOTH);
    tft.drawLine(x + i + 10, y - 10, x + i - 10, y + 10, COR_BLUETOOTH);
    tft.drawLine(x + i, y + 20, x + i + 10, y + 10, COR_BLUETOOTH);
    tft.drawLine(x + i + 10, y + 10, x + i - 10, y - 10, COR_BLUETOOTH);
  }
}

void iconeSimulado(int16_t x, int16_t y) {
  tft.fillCircle(x, y, 20, COR_OK);
  tft.fillCircle(x, y, 17, COR_CARTAO);   // sobra um aro de 3 px
  tft.fillTriangle(x - 6, y - 10, x - 6, y + 10, x + 11, y, COR_OK);
}

void iconeLayout(int16_t x, int16_t y) {
  tft.fillRoundRect(x - 20, y - 20, 18, 40, 3, TFT_YELLOW);
  tft.fillRoundRect(x + 2,  y - 20, 18, 18, 3, TFT_YELLOW);
  tft.fillRoundRect(x + 2,  y + 2,  18, 18, 3, TFT_YELLOW);
}

void iconeParametros(int16_t x, int16_t y) {
  static const int8_t BOTOES[3] = { 7, -9, 2 };   // posicao de cada controle
  for (int16_t i = 0; i < 3; i++) {
    const int16_t linha = y - 14 + i * 14;
    tft.fillRect(x - 20, linha - 1, 40, 3, COR_ROTULO);
    tft.fillCircle(x + BOTOES[i], linha, 6, COR_RICA);
  }
}

void iconeLogs(int16_t x, int16_t y) {
  tft.fillTriangle(x, y - 20, x - 22, y + 18, x + 22, y + 18, COR_ALERTA);
  tft.fillRect(x - 2, y - 6, 5, 13, TFT_WHITE);   // "!"
  tft.fillRect(x - 2, y + 10, 5, 5, TFT_WHITE);
}
