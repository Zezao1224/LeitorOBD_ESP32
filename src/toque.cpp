// Dois chips de toque, um unico firmware:
//   - Placa CYD real:  XPT2046 (resistivo), em um SPI separado do da tela
//   - Simulador Wokwi: FT6206 (capacitivo), por I2C
// Ao ligar, procuramos o FT6206; se ele nao responder, estamos na placa real.

#include <SPI.h>
#include <Wire.h>
#include <XPT2046_Touchscreen.h>
#include "toque.h"

// Placa real (CYD)
static const uint8_t XPT_CLK = 25, XPT_MISO = 39, XPT_MOSI = 32, XPT_CS = 33;
static SPIClass spiToque(VSPI);
static XPT2046_Touchscreen xpt(XPT_CS);

// Valores crus nas bordas da tela. Se o toque cair fora do lugar, ajuste aqui.
static const int16_t CRU_X_MIN = 200, CRU_X_MAX = 3700;
static const int16_t CRU_Y_MIN = 240, CRU_Y_MAX = 3800;

// Simulador
static const uint8_t FT_SDA = 27, FT_SCL = 22, FT_ENDERECO = 0x38;
static bool simulador = false;

void toqueIniciar() {
  Wire.begin(FT_SDA, FT_SCL);
  Wire.beginTransmission(FT_ENDERECO);
  simulador = (Wire.endTransmission() == 0);

  if (!simulador) {
    Wire.end();
    spiToque.begin(XPT_CLK, XPT_MISO, XPT_MOSI, XPT_CS);
    xpt.begin(spiToque);
    xpt.setRotation(1);   // mesma rotacao da tela
  }
  Serial.println(simulador ? "Toque: simulador (FT6206)" : "Toque: placa (XPT2046)");
}

static bool lerSimulador(int16_t& x, int16_t& y) {
  Wire.beginTransmission(FT_ENDERECO);
  Wire.write(0x02);   // registrador: quantidade de toques, seguido de X e Y
  if (Wire.endTransmission() != 0 || Wire.requestFrom(FT_ENDERECO, (uint8_t)5) != 5) return false;
  uint8_t d[5];
  for (uint8_t& b : d) b = Wire.read();
  if ((d[0] & 0x0F) == 0) return false;

  // O chip conta em retrato e de cabeca para baixo; aqui vira paisagem
  const int16_t cruX = ((d[1] & 0x0F) << 8) | d[2];
  const int16_t cruY = ((d[3] & 0x0F) << 8) | d[4];
  x = 319 - cruY;
  y = cruX;
  return true;
}

static bool lerPlaca(int16_t& x, int16_t& y) {
  if (!xpt.touched()) return false;
  TS_Point p = xpt.getPoint();
  x = map(p.x, CRU_X_MIN, CRU_X_MAX, 0, 319);
  y = map(p.y, CRU_Y_MIN, CRU_Y_MAX, 0, 239);
  return true;
}

bool toqueNovo(int16_t& x, int16_t& y) {
  static bool encostado = false;
  static uint32_t ultimoContato = 0;

  if (simulador ? lerSimulador(x, y) : lerPlaca(x, y)) {
    ultimoContato = millis();
    if (encostado) return false;   // mesmo toque de antes
    encostado = true;
    x = constrain(x, 0, 319);
    y = constrain(y, 0, 239);
    Serial.printf("Toque em x=%d y=%d\n", x, y);
    return true;
  }
  // So considera que soltou depois de 60 ms sem contato (evita toque duplo falso)
  if (millis() - ultimoContato > 60) encostado = false;
  return false;
}
