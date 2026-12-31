// Tela CONFIG (320 x 240)
//
//  CONFIG
//  BRILHO              [ - ]    100%     [ + ]
//  SATURACAO           [ - ]    100%     [ + ]
//  INVERTER CORES      [      DESLIGADO      ]
//  [verde|amarelo|laranja|vermelho|azul|branco|cinzas]   <- amostra
//  [  VOLTAR  ]  [   LOGO   ]  [  PADRAO  ]              <- VOLTAR grava e sai
//
//   Brilho:    PWM na luz de fundo.
//   Saturacao: o ILI9341 nao tem esse ajuste, entao a conta e feita na cor,
//              antes de desenhar.
//   Inverter:  comando do proprio ILI9341.

#include <Arduino.h>
#include <Preferences.h>
#include "ajustes_tela.h"
#include "diario.h"
#include "escolha_logo.h"
#include "toque.h"
#include "ui.h"

struct Ajustes {
  uint8_t brilho = 100;       // %
  uint8_t saturacao = 100;    // %; 0 = cinza, 100 = cor original
  bool inverter = false;
};
static Ajustes ajustes;

static const char* PASTA = "tela";   // na memoria da placa (NVS)

// Com menos que isso a tela fica preta e ninguem acha o caminho de volta
static const uint8_t BRILHO_MIN = 10, BRILHO_MAX = 100;
static const uint8_t SATURACAO_MAX = 200;

static const uint8_t CANAL_LUZ = 0;  // PWM; nada mais no projeto usa

// ---------------------------------------------------------------------------
// Cores
// ---------------------------------------------------------------------------
uint16_t COR_OK      = 0x2E89;
uint16_t COR_RICA    = 0xFD20;
uint16_t COR_ALERTA  = 0xF8A2;
uint16_t COR_AMARELO = TFT_YELLOW;
uint16_t COR_AZUL    = 0x5D1F;

// Guarda a cor original de cada uma, montada ao ligar, antes de qualquer ajuste
static const struct { uint16_t* cor; uint16_t original; } CORES[] = {
  { &COR_OK, COR_OK }, { &COR_RICA, COR_RICA }, { &COR_ALERTA, COR_ALERTA },
  { &COR_AMARELO, COR_AMARELO }, { &COR_AZUL, COR_AZUL },
};

// Afasta (ou aproxima) cada componente do cinza de mesma luminosidade
static int saturar(int v, int cinza) {
  return constrain(cinza + (v - cinza) * ajustes.saturacao / 100, 0, 63);
}

uint16_t corAjustada(uint16_t cor) {
  if (ajustes.saturacao == 100) return cor;

  int r = cor >> 11, g = (cor >> 5) & 0x3F, b = cor & 0x1F;
  if (r == b && (g >> 1) == r) return cor;   // ja e cinza
  r = (r << 1) | (r >> 4);                   // os tres em 6 bits, como o verde
  b = (b << 1) | (b >> 4);

  const int cinza = (77 * r + 150 * g + 29 * b) >> 8;   // o olho ve mais o verde
  r = saturar(r, cinza);
  g = saturar(g, cinza);
  b = saturar(b, cinza);
  return ((r >> 1) << 11) | (g << 5) | (b >> 1);
}

static void aplicar() {
  ledcWrite(CANAL_LUZ, ajustes.brilho * 255 / 100);
  // A placa mostra as cores em negativo, e a inversao desfaz isso.
  // No simulador as cores ja saem certas.
  tft.invertDisplay(ajustes.inverter == noSimulador());
  for (const auto& c : CORES) *c.cor = corAjustada(c.original);
}

// ---------------------------------------------------------------------------
// Memoria da placa
// ---------------------------------------------------------------------------
void ajustesTelaCarregar() {
  const Ajustes padrao;
  Preferences p;
  p.begin(PASTA);
  ajustes.brilho    = constrain(p.getUChar("brilho", padrao.brilho), BRILHO_MIN, BRILHO_MAX);
  ajustes.saturacao = min(p.getUChar("saturacao", padrao.saturacao), SATURACAO_MAX);
  ajustes.inverter  = p.getBool("inverter", padrao.inverter);
  p.end();

  ledcSetup(CANAL_LUZ, 5000, 8);     // 5 kHz: o olho nao ve piscar
  ledcAttachPin(TFT_BL, CANAL_LUZ);
  aplicar();
}

static void salvar() {
  Preferences p;
  if (!p.begin(PASTA)) {
    diario(D_ERRO, "Nao consegui gravar os ajustes da tela");
    return;
  }
  p.putUChar("brilho", ajustes.brilho);
  p.putUChar("saturacao", ajustes.saturacao);
  p.putBool("inverter", ajustes.inverter);
  p.end();
}

// ---------------------------------------------------------------------------
// Tela
// ---------------------------------------------------------------------------
struct Linha {
  const char* rotulo;
  uint8_t* valor;
  uint8_t minimo, maximo, passo;
  Botao menos, mais;
};
static const Linha LINHAS[] = {
  { "BRILHO",    &ajustes.brilho,    BRILHO_MIN, BRILHO_MAX,    5,  { 136, 30, 48, 40, "-" }, { 268, 30, 48, 40, "+" } },
  { "SATURACAO", &ajustes.saturacao, 0,          SATURACAO_MAX, 10, { 136, 74, 48, 40, "-" }, { 268, 74, 48, 40, "+" } },
};
static const Botao BT_INVERTER = { 136, 118, 180, 40, "" };   // o texto muda
static const Botao BT_PADRAO   = { 216, 198, 100, 38, "PADRAO" };
static const Botao BT_LOGO     = { 110, 198, 100, 38, "LOGO" };
static const Botao BT_VOLTAR   = {   4, 198, 100, 38, "VOLTAR" };

static const uint32_t ESPERA_MS = 400, REPETE_MS = 100;       // segurar o [-] ou o [+]

static void rotulo(const char* texto, const Botao& b) {
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(COR_ROTULO, COR_FUNDO);
  tft.drawString(texto, 8, b.y + b.h / 2, 2);
}

// So o numero: o fundo do texto apaga o valor antigo, sem piscar
static void desenharValor(const Linha& l, uint16_t cor = TFT_WHITE) {
  char txt[8];
  snprintf(txt, sizeof(txt), "%u%%", *l.valor);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(cor, COR_FUNDO);
  tft.setTextPadding(80);
  tft.drawString(txt, 226, l.menos.y + 20, 4);
  tft.setTextPadding(0);
}

static void desenharInverter() {
  Botao b = BT_INVERTER;
  b.texto = ajustes.inverter ? "LIGADO" : "DESLIGADO";
  if (ajustes.inverter) b.desenhar(COR_OK, TFT_BLACK);
  else                  b.desenhar();
}

static void desenharAmostra() {
  const uint16_t cores[] = { COR_OK, COR_AMARELO, COR_RICA, COR_ALERTA, COR_AZUL, TFT_WHITE, COR_ROTULO, COR_BORDA };
  for (uint8_t i = 0; i < 8; i++) tft.fillRect(4 + i * 39, 164, 39, 28, cores[i]);
}

static void mudar(const Linha& l, int sentido) {
  const uint8_t antes = *l.valor;
  *l.valor = constrain(antes + sentido * l.passo, l.minimo, l.maximo);
  const bool mudou = (*l.valor != antes);
  if (mudou) aplicar();
  desenharValor(l, mudou ? TFT_WHITE : COR_ALERTA);   // vermelho = chegou no limite
  if (mudou && l.valor == &ajustes.saturacao) {
    desenharAmostra();
    if (ajustes.inverter) desenharInverter();         // e verde
  }
}

// Um passo por toque; segurando, repete
static void tocouLinha(const Linha& l, int16_t x, int16_t y) {
  const int sentido = l.mais.contem(x, y) ? +1 : l.menos.contem(x, y) ? -1 : 0;
  if (sentido == 0) return;
  const Botao& b = sentido > 0 ? l.mais : l.menos;

  mudar(l, sentido);
  uint32_t proximo = millis() + ESPERA_MS;
  while (toqueSegurando(x, y) && b.contem(x, y)) {
    if ((int32_t)(millis() - proximo) >= 0) {
      mudar(l, sentido);
      proximo = millis() + REPETE_MS;
    }
    delay(10);
  }
}

static void desenharTela() {
  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.drawString("CONFIG", 8, 4, 2);
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);
  for (const Linha& l : LINHAS) {
    rotulo(l.rotulo, l.menos);
    l.menos.desenhar(COR_CARTAO, TFT_WHITE, 4);
    l.mais.desenhar(COR_CARTAO, TFT_WHITE, 4);
    desenharValor(l);
  }
  rotulo("INVERTER CORES", BT_INVERTER);
  desenharInverter();
  desenharAmostra();
  BT_PADRAO.desenhar();
  BT_LOGO.desenhar();
  BT_VOLTAR.desenhar();
}

// Grava apenas se mudou algo (poupa a flash)
static void salvarSeMudou(Ajustes& gravado) {
  if (ajustes.brilho == gravado.brilho && ajustes.saturacao == gravado.saturacao && ajustes.inverter == gravado.inverter) return;
  salvar();
  gravado = ajustes;
}

void mostrarAjustesTela() {
  Ajustes gravado = ajustes;
  desenharTela();

  while (true) {
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y)) continue;

    if (BT_VOLTAR.contem(x, y)) break;
    if (BT_LOGO.contem(x, y)) {
      salvarSeMudou(gravado);      // enviar uma imagem reinicia a placa
      mostrarEscolhaLogo();
      desenharTela();
      continue;
    }
    for (const Linha& l : LINHAS) tocouLinha(l, x, y);

    const bool padrao = BT_PADRAO.contem(x, y);
    if (padrao) ajustes = Ajustes();
    if (BT_INVERTER.contem(x, y)) ajustes.inverter = !ajustes.inverter;
    else if (!padrao) continue;
    aplicar();
    for (const Linha& l : LINHAS) desenharValor(l);
    desenharInverter();
    desenharAmostra();
  }

  salvarSeMudou(gravado);
}
