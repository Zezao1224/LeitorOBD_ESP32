// Tela de parametros (320 x 240), em tres partes:
//
//  | AJUSTES             verde = ligado |     | RPM            [ LIGADO ] |
//  | [LAMBDA][OLEO][AGUA][ AR ][ RPM ]  |     | MINIMO       [-]  600 [+] |
//  | [ ...  um botao para cada dado   ] | ->  | OK ate       [-] 4500 [+] |
//  | [      LOGO      ][    VOLTAR    ] |     | ATENCAO ate  [-] 6000 [+] |
//                                             |         [ VOLTAR ]        |
//
// LOGO abre a escolha da logo de abertura. Grava ao sair de cada parte.

#include <Arduino.h>
#include "parametros.h"
#include "config.h"
#include "dados.h"
#include "envio.h"
#include "imagem.h"
#include "toque.h"
#include "ui.h"

// ---------------------------------------------------------------------------
// Botoes (x, y, largura, altura, texto)
// ---------------------------------------------------------------------------
static_assert(NUM_DADOS <= 20, "a lista so tem lugar para 20 dados");

static const Botao BT_LOGOS  = {   4, 196, 154, 40, "LOGO" };
static const Botao BT_SAIR   = { 162, 196, 154, 40, "VOLTAR" };
static const Botao BT_LIGADO = { 184, 4, 132, 38, "LIGADO" };       // o texto muda
static const Botao BT_VOLTAR = { 80, 198, 160, 38, "VOLTAR" };
// Na mesma ordem das logos em abertura.cpp
static const Botao BT_LOGO[NUM_LOGOS] = {
  {   4, 80, 75, 56, "OBDSP2" },
  {  83, 80, 75, 56, "LOGO 1" },
  { 162, 80, 75, 56, "LOGO 2" },
  { 241, 80, 75, 56, "MINHA" },
};
static const Botao BT_ENVIAR = { 4, 146, 312, 42, "ENVIAR IMAGEM DO CELULAR" };

static const int16_t VALOR_X = 226;   // centro do numero, entre [-] e [+]
static const uint8_t MAX_LINHAS = 3;

static Botao botaoDado(uint8_t i) {
  return { (int16_t)(4 + (i % 5) * 63), (int16_t)(28 + (i / 5) * 42), 59, 38, DADOS[i].nome };
}
static int16_t linhaY(uint8_t i)    { return 50 + i * 48; }
static Botao   botaoMenos(uint8_t i) { return { 136, linhaY(i), 48, 40, "-" }; }
static Botao   botaoMais(uint8_t i)  { return { 268, linhaY(i), 48, 40, "+" }; }

// ---------------------------------------------------------------------------
// O que a tela de um dado edita: 2 linhas no lambda, 3 nos outros
// ---------------------------------------------------------------------------
static uint8_t numLinhas(uint8_t dado) { return dado == 0 ? 2 : MAX_LINHAS; }

static float& valorDaLinha(uint8_t dado, uint8_t i) {
  if (dado == 0) return i == 0 ? config.lambdaRica : config.lambdaPobre;
  LimitesTemp* t = limitesDe(config, dado);
  return i == 0 ? t->frio : i == 1 ? t->ok : t->atencao;
}

static bool ligado(uint8_t dado) { return config.ligados & (1UL << dado); }

// ---------------------------------------------------------------------------
// Desenho
// ---------------------------------------------------------------------------
static void desenharLista() {
  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.drawString("AJUSTES", 8, 4, 2);
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(COR_OK, COR_FUNDO);
  tft.drawString("verde = ligado", 312, 4, 2);
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);

  for (uint8_t i = 0; i < NUM_DADOS; i++) {
    const Botao b = botaoDado(i);
    b.desenhar(COR_CARTAO, ligado(i) ? TFT_WHITE : COR_ROTULO);
    if (ligado(i)) tft.fillRect(b.x + 8, b.y + b.h - 7, b.w - 16, 4, COR_OK);
  }
  BT_LOGOS.desenhar();
  BT_SAIR.desenhar();
}

static void desenharLigado(uint8_t dado) {
  Botao b = BT_LIGADO;
  if (ligado(dado)) b.desenhar(COR_OK, TFT_BLACK);
  else {
    b.texto = "DESLIGADO";
    b.desenhar(COR_CARTAO, COR_ROTULO);
  }
}

// So o numero: o fundo do texto apaga o valor antigo, sem piscar
static void desenharValor(uint8_t dado, uint8_t i, uint16_t cor = TFT_WHITE) {
  char txt[12];
  snprintf(txt, sizeof(txt), "%.*f", DADOS[dado].casas, valorDaLinha(dado, i));

  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(cor, COR_FUNDO);
  tft.setTextPadding(80);
  tft.drawString(txt, VALOR_X, linhaY(i) + 20, 4);
  tft.setTextPadding(0);
}

static void desenharDado(uint8_t dado) {
  static const char* ROTULOS_LAMBDA[] = { "RICA abaixo de", "POBRE acima de" };
  static const char* ROTULOS[] = { "MINIMO", "OK ate", "ATENCAO ate" };
  const Dado& d = DADOS[dado];

  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  const int16_t largura = tft.drawString(d.nome, 8, 23, 4);
  tft.setTextColor(COR_ROTULO, COR_FUNDO);
  tft.drawString(d.unidade, 16 + largura, 25, 2);
  desenharLigado(dado);

  for (uint8_t i = 0; i < numLinhas(dado); i++) {
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(COR_ROTULO, COR_FUNDO);
    tft.drawString(dado == 0 ? ROTULOS_LAMBDA[i] : ROTULOS[i], 8, linhaY(i) + 20, 2);
    botaoMenos(i).desenhar(COR_CARTAO, TFT_WHITE, 4);
    botaoMais(i).desenhar(COR_CARTAO, TFT_WHITE, 4);
    desenharValor(dado, i);
  }
  BT_VOLTAR.desenhar();
}

static void desenharLogos() {
  for (uint8_t i = 0; i < NUM_LOGOS; i++) {
    if (config.logoInicial == i) BT_LOGO[i].desenhar(COR_OK, TFT_BLACK);
    else if (i == LOGO_CELULAR && !imagemPixels()) BT_LOGO[i].desenhar(COR_FUNDO, COR_BORDA);   // ainda nao ha
    else                         BT_LOGO[i].desenhar(COR_CARTAO, COR_ROTULO);
  }
}

static void desenharTelaLogo() {
  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(COR_ROTULO, COR_FUNDO);
  tft.drawString("Qual logo aparece ao ligar?", 160, 62, 2);
  desenharLogos();
  BT_ENVIAR.desenhar();
  BT_VOLTAR.desenhar();
}

// ---------------------------------------------------------------------------
// Ajuste de um valor
// ---------------------------------------------------------------------------
// Um passo para cima ou para baixo. false = recusado (fica vermelho)
static bool passo(uint8_t dado, uint8_t i, int sentido) {
  float& valor = valorDaLinha(dado, i);
  const float antes = valor;
  // O arredondamento evita acumular erro (0.9500001...)
  valor = roundf((antes + sentido * (dado == 0 ? 0.01f : DADOS[dado].passo)) * 100) / 100;

  // Passou da faixa ou do valor vizinho: desfaz e avisa em vermelho
  const bool aceito = dado == 0 ? lambdaValida(config) : limitesValidos(*limitesDe(config, dado), dado);
  if (!aceito) valor = antes;
  desenharValor(dado, i, aceito ? TFT_WHITE : COR_ALERTA);
  return aceito;
}

// Anda um passo e, com o dedo parado no botao, continua andando
static bool segurar(const Botao& b, uint8_t dado, uint8_t i, int sentido) {
  bool mudou = passo(dado, i, sentido);
  uint32_t antes = millis(), espera = 400;
  int16_t x, y;
  while (toqueSegurando(x, y) && b.contem(x, y)) {
    delay(10);
    if (millis() - antes < espera) continue;
    antes = millis();
    espera = 80;
    mudou |= passo(dado, i, sentido);
  }
  return mudou;
}

// ---------------------------------------------------------------------------
// As duas partes de dentro. So voltam no VOLTAR.
// ---------------------------------------------------------------------------
static void telaDado(uint8_t dado) {
  bool mudou = false;
  desenharDado(dado);

  while (true) {
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y)) continue;
    if (BT_VOLTAR.contem(x, y)) break;

    if (BT_LIGADO.contem(x, y)) {
      config.ligados ^= 1UL << dado;
      desenharLigado(dado);
      mudou = true;
    }
    for (uint8_t i = 0; i < numLinhas(dado); i++) {
      if (botaoMenos(i).contem(x, y)) mudou |= segurar(botaoMenos(i), dado, i, -1);
      if (botaoMais(i).contem(x, y))  mudou |= segurar(botaoMais(i), dado, i, +1);
    }
  }

  // Grava uma vez so, na saida, e apenas se mudou algo (poupa a flash)
  if (mudou) configSalvar();
}

static void telaLogo() {
  bool mudou = false;
  desenharTelaLogo();

  while (true) {
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y)) continue;
    if (BT_VOLTAR.contem(x, y)) break;

    if (BT_ENVIAR.contem(x, y)) {
      if (receberImagem()) {
        config.logoInicial = LOGO_CELULAR;
        configSalvar();
        ESP.restart();         // ja mostra a imagem nova e volta sozinha para o carro
      }
      desenharTelaLogo();
      continue;
    }

    for (uint8_t i = 0; i < NUM_LOGOS; i++) {
      if (i == LOGO_CELULAR && !imagemPixels()) continue;
      if (BT_LOGO[i].contem(x, y) && config.logoInicial != i) {
        config.logoInicial = i;
        desenharLogos();
        mudou = true;
      }
    }
  }

  if (mudou) configSalvar();
}

// ---------------------------------------------------------------------------
void mostrarParametros() {
  desenharLista();

  while (true) {
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y)) continue;
    if (BT_SAIR.contem(x, y)) return;

    if (BT_LOGOS.contem(x, y)) {
      telaLogo();
      desenharLista();
      continue;
    }
    for (uint8_t i = 0; i < NUM_DADOS; i++) {
      if (!botaoDado(i).contem(x, y)) continue;
      telaDado(i);
      desenharLista();
      break;
    }
  }
}
