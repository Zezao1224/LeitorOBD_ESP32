// Animacao de abertura
//
// Mostra so uma logo: a escolhida na tela de parametros. Enquanto ninguem
// escolher, aparece a generica (OBDSP2).
//
//   1. A logo aparece suavemente (fade-in)
//   2. Fica 1 s acesa
//   3. Some suavemente (fade-out)

#include <Arduino.h>
#include "abertura.h"
#include "ajustes_tela.h"
#include "config.h"
#include "imagem.h"
#include "tela.h"
#include "padrao/obdsp2.h"   // logo generica
// Logos geradas por tools/converter_logo.py.
// Se existirem as suas (src/marca/, fora do git), usa elas;
// senao, usa as provisorias publicas (src/padrao/).
#if __has_include("marca/logo.h")
  #include "marca/logo.h"
#else
  #include "padrao/logo.h"
#endif
#if __has_include("marca/logo2.h")
  #include "marca/logo2.h"
#else
  #include "padrao/logo2.h"
#endif

// Uma imagem guardada na flash: ponteiro para os pixels + tamanho
struct Imagem {
  const uint16_t* pixels;
  uint16_t w;
  uint16_t h;
};

// Na mesma ordem dos botoes da aba LOGO (parametros.cpp)
static const Imagem LOGOS[LOGO_CELULAR] = {
  { obdsp2, OBDSP2_W, OBDSP2_H },   // 0 = generica
  { logo,   LOGO_W,   LOGO_H   },   // 1
  { logo2,  LOGO2_W,  LOGO2_H  },   // 2
};

// Tempos da abertura (em milissegundos) - ajuste a vontade
static const uint32_t FADE_IN_MS  = 1200;   // logo acendendo
static const uint32_t LOGO_MS     = 1000;   // logo parada em 100%
static const uint32_t FADE_OUT_MS = 1000;   // logo apagando

// Brilho com a imagem toda acesa: 256 = 100%. A foto do celular ocupa a tela
// inteira e em 100% ficava forte demais.
static const uint16_t BRILHO_LOGO = 256;
static const uint16_t BRILHO_FOTO = 180;    // 70%

// ---------------------------------------------------------------------------
// Desenha uma imagem no centro da tela com um "brilho" de 0 a 256.
//   256 = cores originais, 0 = tudo preto.
//
// Como funciona o fade: a tela nao tem transparencia, entao a cada quadro
// redesenhamos a imagem inteira com cada cor multiplicada pelo brilho.
// Cada pixel e RGB565: 5 bits de vermelho, 6 de verde, 5 de azul.
// ---------------------------------------------------------------------------
static void desenharImagem(const Imagem& img, uint16_t brilho) {
  static uint16_t linha[320];   // uma linha da imagem por vez (economiza RAM)

  const int16_t x0 = (tft.width()  - img.w) / 2;
  const int16_t y0 = (tft.height() - img.h) / 2;

  tft.startWrite();
  tft.setAddrWindow(x0, y0, img.w, img.h);   // "janela" onde os pixels vao cair
  for (uint16_t y = 0; y < img.h; y++) {
    for (uint16_t x = 0; x < img.w; x++) {
      uint16_t c = corAjustada(pgm_read_word(&img.pixels[y * img.w + x]));   // saturacao
      if (brilho < 256) {
        uint16_t r = ((c >> 11)         * brilho) >> 8;
        uint16_t g = (((c >> 5) & 0x3F) * brilho) >> 8;
        uint16_t b = ((c & 0x1F)        * brilho) >> 8;
        c = (r << 11) | (g << 5) | b;
      }
      linha[x] = c;
    }
    tft.pushPixels(linha, img.w);
  }
  tft.endWrite();
}

// Faz a transicao entre o preto e o brilho "maximo" ao longo de "duracaoMs".
// "acendendo" = true para fade-in, false para fade-out.
static void fade(const Imagem& img, uint16_t maximo, uint32_t duracaoMs, bool acendendo) {
  uint32_t inicio = millis();
  while (true) {
    float t = (millis() - inicio) / (float)duracaoMs;   // 0.0 -> 1.0
    if (t > 1.0f) t = 1.0f;
    if (!acendendo) t = 1.0f - t;

    // O olho nao percebe brilho de forma linear: elevar ao quadrado
    // deixa a transicao com cara de "suave" do comeco ao fim.
    desenharImagem(img, (uint16_t)(t * t * maximo));

    if (millis() - inicio >= duracaoMs) break;
  }
}

void mostrarAbertura() {
  Imagem img = LOGOS[config.logoInicial < LOGO_CELULAR ? config.logoInicial : 0];
  const uint16_t* doCelular = imagemPixels();
  uint16_t brilho = BRILHO_LOGO;
  if (config.logoInicial == LOGO_CELULAR && doCelular) {
    img = { doCelular, IMAGEM_W, IMAGEM_H };
    brilho = BRILHO_FOTO;
  }

  tft.fillScreen(TFT_BLACK);
  fade(img, brilho, FADE_IN_MS, true);
  delay(LOGO_MS);
  fade(img, brilho, FADE_OUT_MS, false);
  tft.fillScreen(TFT_BLACK);
}
