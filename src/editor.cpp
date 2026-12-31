// Editor de layout (320 x 240): a pessoa arrasta os dados para onde quiser
//
//  | MEU 1             Canto: tamanho  Fora: tirar |
//  +--------+--------+--------+--------+  +---------+
//  | AGUA                     |  RPM   |  | LAMBDA  |
//  +--------+--------+-------_|+-------+  | OLEO    |  <- dados para arrastar
//  |        |        |        |        |  | AGUA    |     (apagado = ja esta na grade)
//  +--------+--------+--------+--------+  | AR      |
//  |        |        |        |        |  | RPM     |
//  +--------+--------+--------+--------+  +---------+
//  |    VOLTAR    |    LIMPAR    |       MAIS       |  <- MAIS: outros dados
//
// Arrastar um quadrado pelo canto de baixo, a direita, muda o tamanho dele.
//
// A area do meio e desenhada inteira em uma sprite a cada movimento do dedo,
// para nada piscar. Com 16 cores ela ocupa so ~26 KB.

#include <Arduino.h>
#include "dados.h"
#include "diario.h"
#include "layouts.h"
#include "toque.h"
#include "ui.h"

// Area da sprite: entre o cabecalho e os botoes. As posicoes dentro dela comecam em 0.
static const int16_t AREA_Y = 26, AREA_H = 162;
static const int16_t LUG_X = 4, LUG_W = 60, LUG_H = 54, VAO = 4;       // cada lugar da grade, ja com o vao
static const int16_t LISTA_X = 246, LISTA_W = 70, LISTA_H = 29;
static const int16_t CANTO = 28;        // area do canto que muda o tamanho (com o vao)
static const uint8_t POR_PAGINA = 5;

static const Botao ED_VOLTAR = {   4, 192, 100, 44, "VOLTAR" };
static const Botao ED_LIMPAR = { 110, 192, 100, 44, "LIMPAR" };
static const Botao ED_MAIS   = { 216, 192, 100, 44, "MAIS" };

// A sprite de 16 cores usa o numero da cor nesta paleta
enum { P_FUNDO, P_CARTAO, P_BORDA, P_ROTULO, P_BRANCO, P_VERDE };

static TFT_eSprite spr = TFT_eSprite(&tft);
static Peca* pecas;           // o layout em edicao
static uint8_t pagina;

// Lugar da grade debaixo do dedo, ou -1
static int8_t lugarEm(int16_t x, int16_t y) {
  const int16_t c = x - LUG_X, l = y - AREA_Y;
  if (c < 0 || l < 0 || c >= MEU_COLUNAS * LUG_W || l >= MEU_LINHAS * LUG_H) return -1;
  return l / LUG_H * MEU_COLUNAS + c / LUG_W;
}

// Dado da lista debaixo do dedo (1 = primeiro), ou 0
static uint8_t dadoEm(int16_t x, int16_t y) {
  if (x < LISTA_X || y < AREA_Y) return 0;
  const int16_t linha = (y - AREA_Y) / (LISTA_H + VAO);
  const uint8_t dado = pagina * POR_PAGINA + linha + 1;
  return (linha < POR_PAGINA && dado <= NUM_DADOS) ? dado : 0;
}

static bool naGrade(uint8_t dado) {
  for (uint8_t i = 0; i < NUM_LUGARES; i++) if (pecas[i].dado == dado) return true;
  return false;
}

// ---------------------------------------------------------------------------
// Desenho (posicoes dentro da sprite)
// ---------------------------------------------------------------------------
static int16_t lugarX(uint8_t lugar) { return LUG_X + lugar % MEU_COLUNAS * LUG_W; }
static int16_t lugarY(uint8_t lugar) { return lugar / MEU_COLUNAS * LUG_H; }

static void bloco(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t dado, uint8_t fundo, uint8_t borda, uint8_t texto) {
  spr.fillRoundRect(x, y, w, h, 6, fundo);
  spr.drawRoundRect(x, y, w, h, 6, borda);
  spr.setTextColor(texto);
  spr.drawString(DADOS[dado - 1].nome, x + w / 2, y + h / 2, 2);
}

static void desenharPeca(uint8_t lugar, uint8_t borda) {
  const Peca& p = pecas[lugar];
  const int16_t x = lugarX(lugar), y = lugarY(lugar), w = p.largura * LUG_W - VAO, h = p.altura * LUG_H - VAO;
  bloco(x, y, w, h, p.dado, P_CARTAO, borda, P_BRANCO);
  spr.fillTriangle(x + w - 4, y + h - 13, x + w - 4, y + h - 4, x + w - 13, y + h - 4, P_ROTULO);   // canto
  if (p.dado == DADO_TURBO + 1 && p.largura * p.altura > 1) {   // vai ter manometro
    spr.drawCircle(x + w / 2, y + h / 2 + 16, 7, P_VERDE);
    spr.drawLine(x + w / 2, y + h / 2 + 16, x + w / 2 + 4, y + h / 2 + 12, P_VERDE);
  } else if (p.largura * p.altura > 1) {   // vai ter grafico
    const int16_t gx = x + w / 2 - 15, gy = y + h / 2 + 15;
    spr.drawLine(gx, gy, gx + 10, gy - 6, P_VERDE);
    spr.drawLine(gx + 10, gy - 6, gx + 18, gy - 1, P_VERDE);
    spr.drawLine(gx + 18, gy - 1, gx + 30, gy - 8, P_VERDE);
  }
}

static void desenharFundo() {
  spr.fillSprite(P_FUNDO);
  spr.setTextDatum(MC_DATUM);
  for (uint8_t i = 0; i < NUM_LUGARES; i++) {
    if (pecas[i].dado) desenharPeca(i, P_BORDA);
    else if (pecaNoLugar(pecas, i) < 0) spr.drawRoundRect(lugarX(i), lugarY(i), LUG_W - VAO, LUG_H - VAO, 6, P_BORDA);
  }
  for (uint8_t i = 0; i < POR_PAGINA; i++) {
    const uint8_t dado = pagina * POR_PAGINA + i + 1;
    if (dado > NUM_DADOS) break;
    bloco(LISTA_X, i * (LISTA_H + VAO), LISTA_W, LISTA_H, dado, naGrade(dado) ? P_FUNDO : P_CARTAO, P_BORDA,
          naGrade(dado) ? P_BORDA : P_BRANCO);
  }
}

static void desenhar() {
  desenharFundo();
  spr.pushSprite(0, AREA_Y);
}

// ---------------------------------------------------------------------------
// Arrastar. Os dois devolvem quando o dedo solta.
// ---------------------------------------------------------------------------

// Espera o dedo andar. false = soltou; x e y ficam onde ele estava.
static bool dedoAndou(int16_t& x, int16_t& y) {
  const int16_t xAntes = x, yAntes = y;
  while (toqueSegurando(x, y)) {
    if (x != xAntes || y != yAntes) return true;
    sensoresAtualizar();   // a conversa com o carro continua
    delay(5);
  }
  return false;
}

static void mudarTamanho(uint8_t lugar, int16_t x, int16_t y) {
  Peca& p = pecas[lugar];
  do {
    const int16_t coluna = lugar % MEU_COLUNAS, linha = lugar / MEU_COLUNAS;
    const int16_t largura = constrain((x - LUG_X) / LUG_W - coluna + 1, 1, MEU_COLUNAS - coluna);
    const int16_t altura = constrain((y - AREA_Y) / LUG_H - linha + 1, 1, MEU_LINHAS - linha);
    if (pecaCabe(pecas, lugar, largura, altura, lugar)) {   // senao fica no ultimo que coube
      p.largura = largura;
      p.altura = altura;
    }
    desenharFundo();
    desenharPeca(lugar, P_VERDE);
    spr.pushSprite(0, AREA_Y);
  } while (dedoAndou(x, y));
  desenhar();
}

// nova: a peca que esta no dedo. origem: de onde ela saiu, ou -1 se veio da lista.
static void mover(Peca nova, int8_t origem, int16_t x, int16_t y) {
  // Em que parte da peca o dedo pegou (as grandes cobrem varios lugares)
  const int8_t pegou = lugarEm(x, y);
  const int8_t dc = origem < 0 ? 0 : pegou % MEU_COLUNAS - origem % MEU_COLUNAS;
  const int8_t dl = origem < 0 ? 0 : pegou / MEU_COLUNAS - origem / MEU_COLUNAS;

  int8_t dedo, ocupante, destino;
  do {
    dedo = lugarEm(x, y);
    ocupante = dedo < 0 ? -1 : pecaNoLugar(pecas, dedo);
    if (ocupante == origem) ocupante = -1;
    destino = -1;
    if (dedo >= 0 && ocupante < 0) {
      const int8_t c = constrain(dedo % MEU_COLUNAS - dc, 0, MEU_COLUNAS - nova.largura);
      const int8_t l = constrain(dedo / MEU_COLUNAS - dl, 0, MEU_LINHAS - nova.altura);
      if (pecaCabe(pecas, l * MEU_COLUNAS + c, nova.largura, nova.altura, origem)) destino = l * MEU_COLUNAS + c;
    }

    // Verde = onde vai cair. Um pouco acima do dedo, para ele nao tampar.
    desenharFundo();
    if (ocupante >= 0) desenharPeca(ocupante, P_VERDE);
    if (destino >= 0) {
      spr.drawRoundRect(lugarX(destino), lugarY(destino), nova.largura * LUG_W - VAO, nova.altura * LUG_H - VAO, 6, P_VERDE);
    }
    bloco(x - LISTA_W / 2, max(0, y - AREA_Y - 40), LISTA_W, LISTA_H, nova.dado, P_VERDE, P_BRANCO, P_FUNDO);
    spr.pushSprite(0, AREA_Y);
  } while (dedoAndou(x, y));

  if (ocupante >= 0) {               // em cima de outra: trocam os dados, e os tamanhos ficam
    if (origem >= 0) pecas[origem].dado = pecas[ocupante].dado;
    pecas[ocupante].dado = nova.dado;
  } else if (destino >= 0) {
    if (origem >= 0) pecas[origem] = {};
    pecas[destino] = nova;
  } else if (dedo < 0 && origem >= 0) {   // soltou fora da grade: tira
    pecas[origem] = {};
  }
  desenhar();
}

// ---------------------------------------------------------------------------
void editarLayout(uint8_t meu) {
  pecas = config.meus[meu];
  pagina = 0;
  spr.setColorDepth(4);
  if (!spr.createSprite(tft.width(), AREA_H)) {
    diario(D_ERRO, "Sem RAM para o editor de layouts");
    return;
  }
  const uint16_t paleta[] = { COR_FUNDO, COR_CARTAO, COR_BORDA, COR_ROTULO, TFT_WHITE, COR_OK };   // ordem dos P_...
  spr.createPalette(paleta, sizeof(paleta) / sizeof(paleta[0]));

  tft.fillScreen(COR_FUNDO);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.setTextDatum(TL_DATUM);
  tft.drawString(LAYOUTS[NUM_PRONTOS + meu].nome, 8, 4, 2);
  tft.setTextColor(COR_ROTULO, COR_FUNDO);
  tft.setTextDatum(TR_DATUM);
  tft.drawString("Canto: tamanho   Fora: tirar", 312, 4, 2);
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);
  ED_VOLTAR.desenhar();
  ED_LIMPAR.desenhar();
  ED_MAIS.desenhar();
  desenhar();

  while (true) {
    sensoresAtualizar();
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y)) continue;

    if (ED_VOLTAR.contem(x, y)) break;       // quem chamou grava
    if (ED_LIMPAR.contem(x, y)) {
      memset(pecas, 0, sizeof(config.meus[0]));
      desenhar();
    }
    if (ED_MAIS.contem(x, y)) {              // depois da ultima pagina volta para a primeira
      pagina = ((pagina + 1) * POR_PAGINA < NUM_DADOS) ? pagina + 1 : 0;
      desenhar();
    }

    const int8_t lugar = lugarEm(x, y);
    const int8_t peca = lugar < 0 ? -1 : pecaNoLugar(pecas, lugar);
    if (peca >= 0) {
      const int16_t direita = lugarX(peca) + pecas[peca].largura * LUG_W;
      const int16_t baixo = AREA_Y + lugarY(peca) + pecas[peca].altura * LUG_H;
      if (x >= direita - CANTO && y >= baixo - CANTO) mudarTamanho(peca, x, y);
      else                                            mover(pecas[peca], peca, x, y);
    }
    const uint8_t dado = dadoEm(x, y);
    if (dado && !naGrade(dado)) mover({ dado, 1, 1 }, -1, x, y);
  }
  spr.deleteSprite();
}
