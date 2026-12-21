// Tela inicial / de conexao (320 x 240), entre a abertura e o painel
//
//   Opcoes:                          Bluetooth:
//  +---------------------------+    +---------------------------+
//  | CONEXAO                   |    | BLUETOOTH OBD2 Procurando |
//  +---------------------------+    +---------------------------+
//  | (B)  BLUETOOTH OBD2       |    | OBDII               perto |
//  |      Adaptador do carro   |    | Celular             medio |  <- tocar pareia
//  +---------------------------+    | Fone                longe |
//  | (>)  SIMULADO             |    | ...                       |
//  |      Valores de teste     |    +---------------------------+
//  +---------------------------+    | VOLTAR | BUSCAR  |  MAIS  |
//  |        PARAMETROS         |    +---------------------------+
//  +---------------------------+
//
// So se redesenha o que mudou, para nao piscar.

#include <Arduino.h>
#include "bluetooth.h"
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

// Embaixo da lista de aparelhos
static const Botao BT_SAIR   = {   4, 192, 100, 44, "VOLTAR" };
static const Botao BT_BUSCAR = { 110, 192, 100, 44, "BUSCAR" };
static const Botao BT_MAIS   = { 216, 192, 100, 44, "MAIS" };
static const uint8_t POR_PAGINA = 4;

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

// Texto pequeno no canto direito do cabecalho
static void statusBusca() {
  char txt[24];
  if (btBuscando()) snprintf(txt, sizeof(txt), "Procurando...");
  else              snprintf(txt, sizeof(txt), "%d achado(s)", btQuantidade());
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(btBuscando() ? COR_RICA : COR_OK, COR_FUNDO);
  tft.setTextPadding(110);
  tft.drawString(txt, 312, 4, 2);
  tft.setTextPadding(0);
}

// Nome do aparelho, ou o endereco se ele nao disse o nome
static void nomeOuEndereco(const AparelhoBt& a, char* txt, size_t tamanho) {
  const uint8_t* e = a.endereco;
  if (a.nome[0]) snprintf(txt, tamanho, "%s", a.nome);
  else snprintf(txt, tamanho, "%02X:%02X:%02X:%02X:%02X:%02X", e[0], e[1], e[2], e[3], e[4], e[5]);
}

static Botao linhaAparelho(uint8_t linha) {
  return { 4, (int16_t)(28 + linha * 40), 312, 36, "" };
}

static void desenharLista(uint8_t pagina) {
  for (uint8_t linha = 0; linha < POR_PAGINA; linha++) {
    const Botao b = linhaAparelho(linha);
    const uint8_t i = pagina * POR_PAGINA + linha;
    if (i >= btQuantidade()) {
      tft.fillRect(b.x, b.y, b.w, b.h, COR_FUNDO);
      continue;
    }
    const AparelhoBt a = btAparelho(i);
    char txt[25];
    nomeOuEndereco(a, txt, sizeof(txt));
    cartao(b.x, b.y, b.w, b.h);
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(TFT_WHITE, COR_CARTAO);
    tft.drawString(txt, b.x + 12, b.y + b.h / 2, 2);
    tft.setTextDatum(MR_DATUM);
    tft.setTextColor(COR_ROTULO, COR_CARTAO);
    tft.drawString(a.sinal > -60 ? "perto" : a.sinal > -75 ? "medio" : "longe", b.x + b.w - 12, b.y + b.h / 2, 2);
  }
  if (btQuantidade() == 0 && !btBuscando()) {
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(COR_ROTULO, COR_FUNDO);
    tft.drawString("Nenhum aparelho achado", 160, 90, 2);
    tft.drawString("Ligue a chave do carro e toque em BUSCAR", 160, 114, 2);
  }
}

static void mensagem(const char* nome, const char* estado, uint16_t cor, const char* dica) {
  cabecalho("BLUETOOTH OBD2");
  cartao(4, 28, 312, 156);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, COR_CARTAO);
  tft.drawString(nome, 160, 58, 2);
  tft.setTextColor(cor, COR_CARTAO);
  tft.drawString(estado, 160, 98, 4);
  tft.setTextColor(COR_ROTULO, COR_CARTAO);
  tft.drawString(dica, 160, 142, 2);
}

// Pareia com o aparelho tocado, mostra o resultado e espera o VOLTAR
static void telaParear(uint8_t i) {
  char nome[25];
  nomeOuEndereco(btAparelho(i), nome, sizeof(nome));

  mensagem(nome, "Conectando...", COR_RICA, "Pode levar alguns segundos");
  if (btParear(i)) {
    // FUTURO: ler lambda e temperaturas pelo adaptador e abrir o painel com elas
    // (fazer escolherConexao devolver FonteDados::BLUETOOTH).
    mensagem(nome, "Conectado", COR_OK, "A leitura do carro ainda nao foi feita");
  } else {
    mensagem(nome, "Nao conectou", COR_ALERTA, "Confira se e o adaptador OBD2 e tente de novo");
  }

  BOTAO_VOLTAR.desenhar();
  int16_t x, y;
  while (!(toqueNovo(x, y) && BOTAO_VOLTAR.contem(x, y))) delay(10);
}

// Procura aparelhos e mostra a lista. So sai ao tocar em VOLTAR.
static void telaBluetooth() {
  while (true) {                     // cada volta e uma busca nova
    cabecalho("BLUETOOTH OBD2");
    BT_SAIR.desenhar();
    BT_BUSCAR.desenhar();
    BT_MAIS.desenhar();

    if (!btIniciarBusca()) {
      mensagem("", "Bluetooth falhou", COR_ALERTA, "Reinicie a placa e tente de novo");
      BOTAO_VOLTAR.desenhar();
      int16_t x, y;
      while (!(toqueNovo(x, y) && BOTAO_VOLTAR.contem(x, y))) delay(10);
      btDesligar();
      return;
    }

    uint8_t pagina = 0;
    uint32_t desenhadoEm = 0;
    bool buscarDeNovo = false, redesenhar = true, buscava = true;
    uint8_t mostrados = 0;

    while (!buscarDeNovo) {
      // Redesenha quando algo muda; durante a busca, tambem a cada 2 s,
      // porque o nome de um aparelho pode chegar depois dele
      if (btQuantidade() != mostrados || btBuscando() != buscava ||
          (btBuscando() && millis() - desenhadoEm > 2000)) redesenhar = true;
      if (redesenhar) {
        mostrados = btQuantidade();
        buscava = btBuscando();
        desenhadoEm = millis();
        redesenhar = false;
        statusBusca();
        desenharLista(pagina);
      }

      delay(10);
      int16_t x, y;
      if (!toqueNovo(x, y)) continue;

      if (BT_SAIR.contem(x, y)) {
        btDesligar();                // libera a memoria para o painel
        return;
      }
      if (BT_BUSCAR.contem(x, y)) buscarDeNovo = true;
      if (BT_MAIS.contem(x, y)) {    // depois da ultima pagina volta para a primeira
        pagina = ((pagina + 1) * POR_PAGINA < btQuantidade()) ? pagina + 1 : 0;
        redesenhar = true;
      }
      for (uint8_t linha = 0; linha < POR_PAGINA; linha++) {
        const uint8_t i = pagina * POR_PAGINA + linha;
        if (i < btQuantidade() && linhaAparelho(linha).contem(x, y)) {
          telaParear(i);
          buscarDeNovo = true;
        }
      }
    }
  }
}

FonteDados escolherConexao() {
  desenharOpcoes();
  while (true) {
    int16_t x, y;
    if (toqueNovo(x, y)) {
      if (OPCAO_SIMULADO.contem(x, y)) return FonteDados::SIMULADO;
      if (OPCAO_BLUETOOTH.contem(x, y)) {
        telaBluetooth();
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
