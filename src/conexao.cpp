// Tela inicial / de conexao (320 x 240), entre a abertura e o painel
//
//   Opcoes:                          Bluetooth:
//  +---------------------------+    +---------------------------+
//  | CONEXAO                   |    | BLUETOOTH OBD2            |
//  +---------------------------+    +---------------------------+
//  | (B)  BLUETOOTH OBD2       |    | STATUS                    |
//  |      Adaptador do carro   |    |  Em desenvolvimento       |
//  +---------------------------+    +---------------------------+
//  | (>)  SIMULADO             |    | ADAPTADOR   ELM327 / OBD2 |
//  |      Valores de teste     |    +---------------------------+
//  +---------------------------+    |          VOLTAR           |
//  |        PARAMETROS         |    +---------------------------+
//  +---------------------------+
//
// Cada tela e desenhada uma vez so, ao entrar, para nao piscar.

#include <Arduino.h>
#include "conexao.h"
#include "parametros.h"
#include "toque.h"
#include "ui.h"

static const uint16_t COR_BLUETOOTH = 0x5D1F;   // azul

//                                    x    y    w    h
static const Botao OPCAO_BLUETOOTH  = {  4,  28, 312,  80, "BLUETOOTH OBD2" };
static const Botao OPCAO_SIMULADO   = {  4, 112, 312,  80, "SIMULADO" };
static const Botao BOTAO_PARAMETROS = {  4, 196, 312,  40, "PARAMETROS" };
static const Botao BOTAO_VOLTAR     = {  4, 192, 312,  44, "VOLTAR" };

// ---------------------------------------------------------------------------
// Pecas pequenas
// ---------------------------------------------------------------------------
static void cabecalho(const char* titulo) {
  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.drawString(titulo, 8, 4, 2);
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);
}

static void cartao(int16_t x, int16_t y, int16_t w, int16_t h) {
  tft.fillRoundRect(x, y, w, h, 8, COR_CARTAO);
  tft.drawRoundRect(x, y, w, h, 8, COR_BORDA);
}

// Opcao grande: titulo e subtitulo (o icone e desenhado depois, a esquerda)
static void desenharOpcao(const Botao& b, const char* subtitulo) {
  cartao(b.x, b.y, b.w, b.h);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, COR_CARTAO);
  tft.drawString(b.texto, b.x + 72, b.y + 16, 4);
  tft.setTextColor(COR_ROTULO, COR_CARTAO);
  tft.drawString(subtitulo, b.x + 72, b.y + 48, 2);
}

// Simbolo do Bluetooth com centro em (x, y)
static void simboloBluetooth(int16_t x, int16_t y) {
  for (int16_t i = 0; i < 3; i++) {   // 3 vezes, lado a lado, para o traco ficar grosso
    tft.drawLine(x + i, y - 20, x + i, y + 20, COR_BLUETOOTH);
    tft.drawLine(x + i, y - 20, x + i + 10, y - 10, COR_BLUETOOTH);
    tft.drawLine(x + i + 10, y - 10, x + i - 10, y + 10, COR_BLUETOOTH);
    tft.drawLine(x + i, y + 20, x + i + 10, y + 10, COR_BLUETOOTH);
    tft.drawLine(x + i + 10, y + 10, x + i - 10, y - 10, COR_BLUETOOTH);
  }
}

// ---------------------------------------------------------------------------
// Telas
// ---------------------------------------------------------------------------
static void desenharOpcoes() {
  cabecalho("CONEXAO");
  desenharOpcao(OPCAO_BLUETOOTH, "Conectar ao adaptador do carro");
  simboloBluetooth(39, 68);
  desenharOpcao(OPCAO_SIMULADO, "Valores de teste, sem o carro");
  tft.fillTriangle(30, 134, 30, 170, 54, 152, COR_RICA);   // simbolo de "play"
  BOTAO_PARAMETROS.desenhar();
}

static void desenharBluetooth() {
  cabecalho("BLUETOOTH OBD2");

  cartao(4, 28, 312, 104);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(COR_ROTULO, COR_CARTAO);
  tft.drawString("STATUS", 16, 36, 2);
  tft.setTextColor(COR_RICA, COR_CARTAO);
  tft.drawString("Em desenvolvimento", 16, 62, 4);
  tft.setTextColor(TFT_WHITE, COR_CARTAO);
  tft.drawString("Use o modo SIMULADO por enquanto", 16, 100, 2);

  cartao(4, 136, 312, 52);
  tft.setTextColor(COR_ROTULO, COR_CARTAO);
  tft.drawString("ADAPTADOR", 16, 154, 2);
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(TFT_WHITE, COR_CARTAO);
  tft.drawString("ELM327 / OBD2", 304, 154, 2);

  BOTAO_VOLTAR.desenhar();
}

// Devolve true se conectou, false se a pessoa tocou em VOLTAR
static bool telaBluetooth() {
  desenharBluetooth();
  while (true) {
    // FUTURO: a conexao real com o ELM327 entra aqui.
    // Quando conectar, fazer "return true" (escolherConexao devolve BLUETOOTH).

    int16_t x, y;
    if (toqueNovo(x, y) && BOTAO_VOLTAR.contem(x, y)) return false;
    delay(10);
  }
}

FonteDados escolherConexao() {
  desenharOpcoes();
  while (true) {
    int16_t x, y;
    if (toqueNovo(x, y)) {
      if (OPCAO_SIMULADO.contem(x, y)) return FonteDados::SIMULADO;
      if (OPCAO_BLUETOOTH.contem(x, y)) {
        if (telaBluetooth()) return FonteDados::BLUETOOTH;
        desenharOpcoes();   // tocou em VOLTAR
      }
      if (BOTAO_PARAMETROS.contem(x, y)) {
        mostrarParametros();   // so volta ao tocar em VOLTAR
        desenharOpcoes();
      }
    }
    delay(10);
  }
}
