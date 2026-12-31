// Dois chips de toque, um unico firmware:
//   - Placa CYD real:  XPT2046 (resistivo), em um SPI separado do da tela
//   - Simulador Wokwi: FT6206 (capacitivo), por I2C
// Ao ligar, procuramos o FT6206; se ele nao responder, estamos na placa real.
//
// A leitura roda em uma tarefa separada, no outro nucleo do ESP32. Assim um
// toque rapido nao se perde enquanto o painel esta ocupado desenhando.

#include <SPI.h>
#include <Wire.h>
#include <XPT2046_Touchscreen.h>
#include "diario.h"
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
static const uint8_t PINO_REINICIAR = 4;   // botao vermelho do diagram.json
static bool simulador = false;

struct Toque { int16_t x, y; uint32_t quando; };
static QueueHandle_t fila;                  // guarda so o ultimo toque
static const uint32_t VALIDADE_MS = 300;    // toque mais velho que isso e ignorado
static volatile uint32_t dedo = 0;          // x e y juntos, para nunca ler um novo e outro velho
static volatile bool encostado = false;
static void tarefaToque(void*);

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
  diario(D_INFO, simulador ? "Toque: simulador (FT6206)" : "Toque: placa (XPT2046)");

  if (simulador) pinMode(PINO_REINICIAR, INPUT_PULLUP);

  fila = xQueueCreate(1, sizeof(Toque));
  xTaskCreatePinnedToCore(tarefaToque, "toque", 4096, nullptr, 1, nullptr, 0);
}

bool noSimulador() { return simulador; }

static bool lerSimulador(int16_t& x, int16_t& y) {
  Wire.beginTransmission(FT_ENDERECO);
  Wire.write(0x02);   // registrador: quantidade de toques, seguido de X e Y
  if (Wire.endTransmission() != 0 || Wire.requestFrom(FT_ENDERECO, (uint8_t)5) != 5) return false;
  uint8_t d[5];
  for (uint8_t& b : d) b = Wire.read();
  if ((d[0] & 0x0F) == 0) return false;

  // O chip conta em retrato (240x320); aqui vira paisagem (320x240)
  const int16_t cruX = ((d[1] & 0x0F) << 8) | d[2];
  const int16_t cruY = ((d[3] & 0x0F) << 8) | d[4];
  x = cruY;
  y = 239 - cruX;
  return true;
}

static bool lerPlaca(int16_t& x, int16_t& y) {
  if (!xpt.touched()) return false;
  TS_Point p = xpt.getPoint();
  x = map(p.x, CRU_X_MIN, CRU_X_MAX, 0, 319);
  y = map(p.y, CRU_Y_MIN, CRU_Y_MAX, 0, 239);
  return true;
}

// Fica para sempre olhando a tela, a cada 5 ms
static void tarefaToque(void*) {
  uint32_t ultimoContato = 0;

  while (true) {
    // So no simulador: o EN dele nao funciona, entao o botao REINICIAR faz esse papel
    if (simulador && digitalRead(PINO_REINICIAR) == LOW) {
      diario(D_INFO, "Botao REINICIAR do simulador");
      Serial.flush();
      ESP.restart();
    }

    int16_t x, y;
    if (simulador ? lerSimulador(x, y) : lerPlaca(x, y)) {
      ultimoContato = millis();
      x = constrain(x, 0, 319);
      y = constrain(y, 0, 239);
      dedo = ((uint32_t)x << 16) | (uint32_t)y;
      if (!encostado) {            // segurar o dedo nao repete o toque
        encostado = true;
        const Toque t = { x, y, millis() };
        Serial.printf("Toque em x=%d y=%d\n", t.x, t.y);
        xQueueOverwrite(fila, &t);
      }
    } else if (millis() - ultimoContato > 30) {
      encostado = false;           // 30 ms sem contato = soltou (evita toque duplo falso)
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

bool toqueNovo(int16_t& x, int16_t& y) {
  diarioAtualizar();   // aqui porque toda tela passa por esta funcao, sempre na tarefa principal
  Toque t;
  if (!xQueueReceive(fila, &t, 0)) return false;
  // Toque antigo (ex.: dado durante a abertura) nao pode valer na tela seguinte
  if (millis() - t.quando > VALIDADE_MS) return false;
  x = t.x;
  y = t.y;
  return true;
}

bool toqueSegurando(int16_t& x, int16_t& y) {
  if (!encostado) return false;
  const uint32_t d = dedo;
  x = d >> 16;
  y = d & 0xFFFF;
  return true;
}
