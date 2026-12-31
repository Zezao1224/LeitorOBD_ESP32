// Tela de parametros (320 x 240)
//
//  [ LAMBDA ] [  OLEO  ] [  AGUA  ] [  LOGO  ]   <- abas
//
//  FRIO abaixo de      [ - ]     80 C    [ + ]
//  OK ate              [ - ]    120 C    [ + ]   <- ate 3 linhas por aba
//  ATENCAO ate         [ - ]    135 C    [ + ]
//
//                 [   VOLTAR   ]                 <- grava e sai

#include <Arduino.h>
#include "parametros.h"
#include "config.h"
#include "envio.h"
#include "imagem.h"
#include "toque.h"
#include "ui.h"

// ---------------------------------------------------------------------------
// O que cada aba edita
// ---------------------------------------------------------------------------
struct Linha {
  const char* rotulo;
  float* valor;        // aponta direto para o campo dentro de "config"
};

enum { ABA_LAMBDA, ABA_OLEO, ABA_AGUA, ABA_LOGO, NUM_ABAS };
static const uint8_t MAX_LINHAS = 3;

// rotulo nullptr = linha vazia. A aba LOGO nao tem linhas, so os botoes.
static const Linha LINHAS[NUM_ABAS][MAX_LINHAS] = {
  { { "RICA abaixo de", &config.lambdaRica },
    { "POBRE acima de", &config.lambdaPobre },
    { nullptr, nullptr } },
  { { "FRIO abaixo de", &config.oleo.frio },
    { "OK ate",         &config.oleo.ok },
    { "ATENCAO ate",    &config.oleo.atencao } },
  { { "FRIO abaixo de", &config.agua.frio },
    { "OK ate",         &config.agua.ok },
    { "ATENCAO ate",    &config.agua.atencao } },
  { { nullptr, nullptr }, { nullptr, nullptr }, { nullptr, nullptr } },
};

// ---------------------------------------------------------------------------
// Botoes (x, y, largura, altura, texto)
// ---------------------------------------------------------------------------
static const Botao BT_ABAS[NUM_ABAS] = {
  {   4, 4, 75, 38, "LAMBDA" },
  {  83, 4, 75, 38, "OLEO" },
  { 162, 4, 75, 38, "AGUA" },
  { 241, 4, 75, 38, "LOGO" },
};
// Na mesma ordem das logos em abertura.cpp
static const Botao BT_LOGO[NUM_LOGOS] = {
  {   4, 80, 75, 56, "OBDSP2" },
  {  83, 80, 75, 56, "LOGO 1" },
  { 162, 80, 75, 56, "LOGO 2" },
  { 241, 80, 75, 56, "MINHA" },
};
static const Botao BT_ENVIAR = { 4, 146, 312, 42, "ENVIAR IMAGEM DO CELULAR" };
static const Botao BT_VOLTAR = { 80, 198, 160, 38, "VOLTAR" };

static const int16_t VALOR_X = 226;   // centro do numero, entre [-] e [+]

static int16_t linhaY(uint8_t i)      { return 50 + i * 48; }
static Botao   botaoMenos(uint8_t i)  { return { 136, linhaY(i), 48, 40, "-" }; }
static Botao   botaoMais(uint8_t i)   { return { 268, linhaY(i), 48, 40, "+" }; }

// ---------------------------------------------------------------------------
// Desenho
// ---------------------------------------------------------------------------
static void desenharAbas(uint8_t aba) {
  for (uint8_t i = 0; i < NUM_ABAS; i++) {
    if (i == aba) BT_ABAS[i].desenhar(TFT_WHITE, TFT_BLACK);
    else          BT_ABAS[i].desenhar();
  }
}

// So o numero: o fundo do texto apaga o valor antigo, sem piscar
static void desenharValor(uint8_t aba, uint8_t i, uint16_t cor = TFT_WHITE) {
  char txt[12];
  const float v = *LINHAS[aba][i].valor;
  if (aba == ABA_LAMBDA) snprintf(txt, sizeof(txt), "%.2f", v);
  else                   snprintf(txt, sizeof(txt), "%.0f C", v);

  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(cor, COR_FUNDO);
  tft.setTextPadding(80);
  tft.drawString(txt, VALOR_X, linhaY(i) + 20, 4);
  tft.setTextPadding(0);
}

static void desenharLogos() {
  for (uint8_t i = 0; i < NUM_LOGOS; i++) {
    if (config.logoInicial == i) BT_LOGO[i].desenhar(COR_OK, TFT_BLACK);
    else if (i == LOGO_CELULAR && !imagemPixels()) BT_LOGO[i].desenhar(COR_FUNDO, COR_BORDA);   // ainda nao ha
    else                         BT_LOGO[i].desenhar(COR_CARTAO, COR_ROTULO);
  }
}

// Parte do meio da tela, que muda inteira ao trocar de aba
static void desenharConteudo(uint8_t aba) {
  tft.fillRect(0, 44, 320, 152, COR_FUNDO);

  if (aba == ABA_LOGO) {
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(COR_ROTULO, COR_FUNDO);
    tft.drawString("Qual logo aparece ao ligar?", 160, 62, 2);
    desenharLogos();
    BT_ENVIAR.desenhar();
    return;
  }

  for (uint8_t i = 0; i < MAX_LINHAS; i++) {
    if (!LINHAS[aba][i].rotulo) continue;
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(COR_ROTULO, COR_FUNDO);
    tft.drawString(LINHAS[aba][i].rotulo, 8, linhaY(i) + 20, 2);
    botaoMenos(i).desenhar(COR_CARTAO, TFT_WHITE, 4);
    botaoMais(i).desenhar(COR_CARTAO, TFT_WHITE, 4);
    desenharValor(aba, i);
  }
}

// ---------------------------------------------------------------------------
// Toques. As duas funcoes devolvem true se algum parametro mudou.
// ---------------------------------------------------------------------------
static bool tocouLinhas(uint8_t aba, int16_t x, int16_t y) {
  for (uint8_t i = 0; i < MAX_LINHAS; i++) {
    if (!LINHAS[aba][i].rotulo) continue;

    int sentido = 0;
    if (botaoMenos(i).contem(x, y)) sentido = -1;
    if (botaoMais(i).contem(x, y))  sentido = +1;
    if (sentido == 0) continue;

    float& valor = *LINHAS[aba][i].valor;
    const float antes = valor;
    // Lambda anda de 0.01 em 0.01; temperatura, de 1 em 1 grau.
    // O arredondamento evita acumular erro (0.9500001...).
    if (aba == ABA_LAMBDA) valor = roundf(valor * 100 + sentido) / 100;
    else                   valor = roundf(valor + sentido);

    // Passou do limite ou do valor vizinho: desfaz e avisa em vermelho
    const bool aceito = configValida(config);
    if (!aceito) valor = antes;
    desenharValor(aba, i, aceito ? TFT_WHITE : COR_ALERTA);
    return aceito;
  }
  return false;
}

static bool tocouLogos(int16_t x, int16_t y) {
  for (uint8_t i = 0; i < NUM_LOGOS; i++) {
    if (i == LOGO_CELULAR && !imagemPixels()) continue;
    if (BT_LOGO[i].contem(x, y) && config.logoInicial != i) {
      config.logoInicial = i;
      desenharLogos();
      return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------------------
static void desenharTela(uint8_t aba) {
  tft.fillScreen(COR_FUNDO);
  desenharAbas(aba);
  desenharConteudo(aba);
  BT_VOLTAR.desenhar();
}

void mostrarParametros() {
  uint8_t aba = ABA_LAMBDA;
  bool mudou = false;
  desenharTela(aba);

  while (true) {
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y)) continue;

    if (BT_VOLTAR.contem(x, y)) break;

    for (uint8_t i = 0; i < NUM_ABAS; i++) {
      if (BT_ABAS[i].contem(x, y) && i != aba) {
        aba = i;
        desenharAbas(aba);
        desenharConteudo(aba);
      }
    }

    if (aba == ABA_LOGO && BT_ENVIAR.contem(x, y)) {
      if (receberImagem()) {
        config.logoInicial = LOGO_CELULAR;
        configSalvar();
        ESP.restart();         // ja mostra a imagem nova e volta sozinha para o carro
      }
      desenharTela(aba);
      continue;
    }

    if (aba == ABA_LOGO) mudou |= tocouLogos(x, y);
    else                 mudou |= tocouLinhas(aba, x, y);
  }

  // Grava uma vez so, na saida, e apenas se mudou algo (poupa a flash)
  if (mudou) configSalvar();
}
