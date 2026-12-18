// Animacao de abertura
//
// "Imagem 1" e a logo escolhida na tela de parametros; "imagem 2" e a outra.
//
//   1. Imagem 1 aparece suavemente (fade-in)
//   2. Fica 1 s em 100%
//   3. Comeca a piscar com a imagem 2, que vai ganhando espaco ate assumir
//   4. Imagem 2 some suavemente (fade-out)

#include <Arduino.h>
#include "abertura.h"
#include "config.h"
#include "tela.h"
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

static const Imagem LOGO_1 = { logo,  LOGO_W,  LOGO_H  };
static const Imagem LOGO_2 = { logo2, LOGO2_W, LOGO2_H };

// Tempos da abertura (em milissegundos) - ajuste a vontade
static const uint32_t FADE_IN_MS  = 1200;   // imagem 1 acendendo
static const uint32_t LOGO_MS     = 1000;   // imagem 1 parada em 100%
static const uint32_t PISCAR_MS   = 2000;   // piscando entre as duas (2 a 3 s)
static const uint32_t LOGO2_MS    = 400;    // imagem 2 parada antes de apagar
static const uint32_t FADE_OUT_MS = 1000;   // imagem 2 apagando

// ---------------------------------------------------------------------------
// Desenha uma imagem no centro da tela com um "brilho" de 0 a 256.
//   256 = cores originais, 0 = tudo preto.
//
// Como funciona o fade: a tela nao tem transparencia, entao a cada quadro
// redesenhamos a imagem inteira com cada cor multiplicada pelo brilho.
// Cada pixel e RGB565: 5 bits de vermelho, 6 de verde, 5 de azul.
// ---------------------------------------------------------------------------
static void desenharImagem(const Imagem& img, uint16_t brilho = 256) {
  static uint16_t linha[240];   // uma linha da imagem por vez (economiza RAM)

  const int16_t x0 = (tft.width()  - img.w) / 2;
  const int16_t y0 = (tft.height() - img.h) / 2;

  tft.startWrite();
  tft.setAddrWindow(x0, y0, img.w, img.h);   // "janela" onde os pixels vao cair
  for (uint16_t y = 0; y < img.h; y++) {
    for (uint16_t x = 0; x < img.w; x++) {
      uint16_t c = pgm_read_word(&img.pixels[y * img.w + x]);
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

// Faz a transicao de brilho ao longo de "duracaoMs".
// "acendendo" = true para fade-in, false para fade-out.
static void fade(const Imagem& img, uint32_t duracaoMs, bool acendendo) {
  uint32_t inicio = millis();
  while (true) {
    float t = (millis() - inicio) / (float)duracaoMs;   // 0.0 -> 1.0
    if (t > 1.0f) t = 1.0f;
    if (!acendendo) t = 1.0f - t;

    // O olho nao percebe brilho de forma linear: elevar ao quadrado
    // deixa a transicao com cara de "suave" do comeco ao fim.
    desenharImagem(img, (uint16_t)(t * t * 256));

    if (millis() - inicio >= duracaoMs) break;
  }
}

// Mostra uma imagem e espera "ms" (o proprio desenho ja leva ~15 ms)
static void mostrarPor(const Imagem& img, uint32_t ms) {
  uint32_t inicio = millis();
  desenharImagem(img);
  while (millis() - inicio < ms) { /* espera */ }
}

// ---------------------------------------------------------------------------
// Pisca entre "de" e "para" ate "para" assumir de vez.
//
// A animacao e feita de "ciclos" curtos e irregulares (60 a 160 ms).
// Em cada ciclo, uma parte do tempo mostra "para" e o resto mostra "de".
// Essa parte cresce com o tempo:
//   inicio -> quase so "de", com flashes rapidos de "para"
//   meio   -> metade/metade, pisca bastante
//   fim    -> quase so "para", com flashes rapidos de "de"
// ---------------------------------------------------------------------------
static void piscarAte(const Imagem& de, const Imagem& para, uint32_t duracaoMs) {
  const uint32_t MINIMO_MS = 20;   // menos que isso o olho nem percebe
  uint32_t inicio = millis();

  while (millis() - inicio < duracaoMs) {
    float t = (millis() - inicio) / (float)duracaoMs;   // 0.0 -> 1.0
    float p = t * t * (3 - 2 * t);                      // curva "S": comeca e termina devagar

    uint32_t ciclo  = random(60, 161);                  // irregular = cara de "falha"
    uint32_t tPara  = ciclo * p;
    uint32_t tDe    = ciclo - tPara;

    if (tPara >= MINIMO_MS) mostrarPor(para, tPara);
    if (tDe   >= MINIMO_MS) mostrarPor(de,   tDe);
  }
  desenharImagem(para);   // termina sempre na imagem nova
}

void mostrarAbertura() {
  // A logo escolhida comeca; a outra assume no final
  const bool trocar = (config.logoInicial == 2);
  const Imagem& img1 = trocar ? LOGO_2 : LOGO_1;
  const Imagem& img2 = trocar ? LOGO_1 : LOGO_2;

  randomSeed(esp_random());   // piscadas diferentes a cada vez que liga
  tft.fillScreen(TFT_BLACK);

  fade(img1, FADE_IN_MS, true);        // 1. imagem 1 acende
  delay(LOGO_MS);                      // 2. fica 100%
  piscarAte(img1, img2, PISCAR_MS);    // 3. pisca ate a imagem 2 assumir
  delay(LOGO2_MS);                     // 4. imagem 2 parada um instante
  fade(img2, FADE_OUT_MS, false);      // 5. imagem 2 apaga

  tft.fillScreen(TFT_BLACK);
}
