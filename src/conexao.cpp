// Tela inicial / de conexao (320 x 240), entre a abertura e o painel
//
//   Inicio:                          Bluetooth:
//  +---------------------------+    +---------------------------+
//  | CONEXAO                   |    | BLUETOOTH OBD2 Procurando |
//  +--------+---------+--------+    +---------------------------+
//  |  (B)   |   (>)   |  [##]  |    | OBDII               perto |
//  | BLUET. | SIMULADO| LAYOUT |    | Celular             medio |  <- tocar pareia
//  +--------+---------+--------+    | Fone                longe |
//  |  -o-   |   (*)   |  /!\   |    | Ja pareado     [ESQUECER] |
//  | AJUSTES| CONFIG  |  LOGS  |    +---------------------------+
//  +--------+---------+--------+    | VOLTAR | BUSCAR  |  MAIS  |
//                                   +---------------------------+
//
// Ao tocar em um aparelho novo, um teclado numerico pede a senha dele.
//
// So se redesenha o que mudou, para nao piscar.

#include <Arduino.h>
#include "ajustes_tela.h"
#include "bluetooth.h"
#include "conexao.h"
#include "diario.h"
#include "icones.h"
#include "layouts.h"
#include "logs.h"
#include "parametros.h"
#include "toque.h"
#include "ui.h"

//                                    x    y    w    h
static const Botao BOTAO_VOLTAR     = {  4, 192, 312,  44, "VOLTAR" };

// Embaixo da lista de aparelhos
static const Botao BT_SAIR   = {   4, 192, 100, 44, "VOLTAR" };
static const Botao BT_BUSCAR = { 110, 192, 100, 44, "BUSCAR" };
static const Botao BT_MAIS   = { 216, 192, 100, 44, "MAIS" };
static const uint8_t POR_PAGINA = 4;

// Teclado da senha: 3 colunas x 4 linhas, na direita da tela
static const char* const TECLAS[] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "<", "0", "OK" };
static const uint8_t NUM_TECLAS = 12, TECLA_APAGAR = 9, TECLA_OK = 11;
static const Botao SENHA_VOLTAR = { 4, 184, 116, 48, "VOLTAR" };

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

// ---------------------------------------------------------------------------
// Telas
// ---------------------------------------------------------------------------
// Texto pequeno no canto direito do cabecalho
static void status(const char* txt, uint16_t cor) {
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(cor, COR_FUNDO);
  tft.setTextPadding(110);
  tft.drawString(txt, 312, 4, 2);
  tft.setTextPadding(0);
}

static void statusBusca() {
  char txt[24];
  if (btBuscando()) snprintf(txt, sizeof(txt), "Procurando...");
  else              snprintf(txt, sizeof(txt), "%d achado(s)", btQuantidade());
  status(txt, btBuscando() ? COR_RICA : COR_OK);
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

// Na direita da linha, so nos aparelhos ja pareados
static Botao botaoEsquecer(uint8_t linha, const char* texto = "ESQUECER") {
  return { 220, (int16_t)(28 + linha * 40), 96, 36, texto };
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
    if (btJaPareado(i)) {
      botaoEsquecer(linha).desenhar();
      continue;
    }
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

static Botao tecla(uint8_t i) {
  return { (int16_t)(128 + (i % 3) * 64), (int16_t)(28 + (i / 3) * 52), 60, 48, TECLAS[i] };
}

static void desenharSenha(const char* senha) {
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.setTextPadding(118);
  tft.drawString(senha[0] ? senha : "----", 62, 64, 4);
  tft.setTextPadding(0);
}

// Teclado numerico. Devolve false se a pessoa desistiu (VOLTAR).
static bool telaSenha(const char* nome, bool recusada, char (&senha)[MAX_SENHA + 1]) {
  char titulo[40];
  snprintf(titulo, sizeof(titulo), "SENHA DE %s", nome);
  cabecalho(titulo);
  for (uint8_t i = 0; i < NUM_TECLAS; i++) tecla(i).desenhar(COR_CARTAO, i == TECLA_OK ? COR_OK : TFT_WHITE, 4);
  SENHA_VOLTAR.desenhar();

  tft.setTextDatum(MC_DATUM);
  if (recusada) {
    tft.setTextColor(COR_ALERTA, COR_FUNDO);
    tft.drawString("Senha recusada", 62, 100, 2);
  }
  tft.setTextColor(COR_ROTULO, COR_FUNDO);
  tft.drawString("Mais comuns:", 62, 130, 2);
  tft.drawString("1234 ou 0000", 62, 150, 2);

  uint8_t n = 0;
  senha[0] = '\0';
  desenharSenha(senha);

  while (true) {
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y)) continue;
    if (SENHA_VOLTAR.contem(x, y)) return false;
    for (uint8_t i = 0; i < NUM_TECLAS; i++) {
      if (!tecla(i).contem(x, y)) continue;
      if (i == TECLA_OK) {
        if (n > 0) return true;
      } else if (i == TECLA_APAGAR) {
        if (n > 0) n--;
      } else if (n < MAX_SENHA) {
        senha[n++] = TECLAS[i][0];
      }
      senha[n] = '\0';
      desenharSenha(senha);
    }
  }
}

// Conecta mostrando o andamento. Devolve false se a pessoa tocou em VOLTAR.
static bool telaConectando(uint8_t i, const char* nome, const char* senha, ResultadoBt& resultado) {
  mensagem(nome, "Conectando...", COR_RICA, "Pode levar alguns segundos");
  BOTAO_VOLTAR.desenhar();
  btConectar(i, senha);

  bool cancelou = false;
  while ((resultado = btResultado()) == ResultadoBt::CONECTANDO) {
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y) || cancelou || !BOTAO_VOLTAR.contem(x, y)) continue;
    cancelou = true;
    btCancelar();            // o ESP32 leva um instante para largar o aparelho
    mensagem(nome, "Cancelando...", COR_RICA, "Pode levar alguns segundos");
  }
  return !cancelou;
}

// Conecta ao aparelho tocado, pedindo a senha se a placa ainda nao a conhece.
// Devolve true se conectou.
static bool telaParear(uint8_t i) {
  char nome[25], senha[MAX_SENHA + 1] = "";
  nomeOuEndereco(btAparelho(i), nome, sizeof(nome));

  bool pedirSenha = !btJaPareado(i), recusada = false;
  while (true) {
    if (pedirSenha && !telaSenha(nome, recusada, senha)) return false;

    ResultadoBt resultado;
    if (!telaConectando(i, nome, senha, resultado)) return false;
    if (resultado == ResultadoBt::CONECTADO) return true;
    if (resultado == ResultadoBt::FALHOU) break;
    recusada = pedirSenha;     // senha guardada que deixou de valer: so pede de novo
    pedirSenha = true;
  }

  mensagem(nome, "Nao conectou", COR_ALERTA, "Confira se e o adaptador OBD2 e tente de novo");
  BOTAO_VOLTAR.desenhar();
  int16_t x, y;
  while (!(toqueNovo(x, y) && BOTAO_VOLTAR.contem(x, y))) delay(10);
  return false;
}

// Procura aparelhos e mostra a lista. Devolve true ao conectar, false no VOLTAR.
static bool telaBluetooth() {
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
      return false;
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
        return false;
      }
      if (BT_BUSCAR.contem(x, y)) buscarDeNovo = true;
      if (BT_MAIS.contem(x, y)) {    // depois da ultima pagina volta para a primeira
        pagina = ((pagina + 1) * POR_PAGINA < btQuantidade()) ? pagina + 1 : 0;
        redesenhar = true;
      }
      for (uint8_t linha = 0; linha < POR_PAGINA; linha++) {
        const uint8_t i = pagina * POR_PAGINA + linha;
        if (i < btQuantidade() && linhaAparelho(linha).contem(x, y)) {
          if (botaoEsquecer(linha).contem(x, y) && btJaPareado(i)) {
            botaoEsquecer(linha, "...").desenhar();
            const bool esqueceu = btEsquecer(i);
            desenharLista(pagina);
            if (!esqueceu) status("Nao esqueceu", COR_ALERTA);
            break;
          }
          if (telaParear(i)) return true;
          buscarDeNovo = true;
          break;
        }
      }
    }
  }
}

// ---------------------------------------------------------------------------
// Tela inicial: grade de quadrados
// ---------------------------------------------------------------------------
// O que cada quadrado faz. Devolve true para ir ao painel, dizendo em "fonte" de onde vem os dados.
static bool abrirBluetooth(FonteDados& fonte) {
  fonte = FonteDados::BLUETOOTH;
  return telaBluetooth();   // false: tocou em VOLTAR
}
static bool abrirSimulado(FonteDados& fonte) {
  fonte = FonteDados::SIMULADO;
  return true;
}
static bool abrirLayout(FonteDados&)     { escolherLayout();    return false; }
static bool abrirParametros(FonteDados&) { mostrarParametros(); return false; }
static bool abrirConfig(FonteDados&)     { mostrarAjustesTela(); return false; }
static bool abrirLogs(FonteDados&)       { mostrarLogs();       return false; }
static bool abrirDiario(FonteDados&)     { mostrarDiario();     return false; }

static const char* nomeDoLayout() { return LAYOUTS[config.layout].nome; }

struct Quadrado {
  const char* nome;                        // fonte 2, ate 71 px
  void (*icone)(int16_t x, int16_t y);     // icones.h
  bool (*abrir)(FonteDados& fonte);
  const char* (*legenda)();                // letra pequena embaixo do nome; pode faltar
};

// Na ordem da tela. Para acrescentar um quadrado, basta uma linha aqui (cabem 12)
// e a grade se ajusta sozinha.
static const Quadrado QUADRADOS[] = {
  { "BLUETOOTH", iconeBluetooth,  abrirBluetooth },
  { "SIMULADO",  iconeSimulado,   abrirSimulado },
  { "LAYOUT",    iconeLayout,     abrirLayout, nomeDoLayout },
  { "AJUSTES",   iconeParametros, abrirParametros },   // PARAMETROS nao cabe na largura
  { "CONFIG",    iconeConfig,     abrirConfig },
  { "LOGS",      iconeLogs,       abrirLogs },         // do carro
  { "DIARIO",    iconeDiario,     abrirDiario },       // da placa
};
static const uint8_t NUM_QUADRADOS = sizeof(QUADRADOS) / sizeof(QUADRADOS[0]);
static_assert(NUM_QUADRADOS <= 12, "a tela inicial so tem 12 lugares");

// A grade preenche a tela, seja qual for a quantidade: 6 = 3 + 3, 7 = 4 + 3, 8 = 4 + 4...
// A ultima linha, se tiver menos quadrados, usa quadrados mais largos.
static const uint8_t LINHAS  = NUM_QUADRADOS <= 3 ? 1 : NUM_QUADRADOS <= 8 ? 2 : 3;
static const uint8_t COLUNAS = (NUM_QUADRADOS + LINHAS - 1) / LINHAS;
static const int16_t MARGEM = 4, TOPO = 28;

static Botao quadrado(uint8_t i) {
  const uint8_t linha = i / COLUNAS, coluna = i % COLUNAS;
  const uint8_t naLinha = min(COLUNAS, (uint8_t)(NUM_QUADRADOS - linha * COLUNAS));
  const int16_t largura = tft.width() - MARGEM, altura = tft.height() - TOPO;   // cada quadrado leva a sua margem
  const int16_t x = MARGEM + coluna * largura / naLinha, fimX = MARGEM + (coluna + 1) * largura / naLinha;
  const int16_t y = TOPO + linha * altura / LINHAS,      fimY = TOPO + (linha + 1) * altura / LINHAS;
  return { x, y, (int16_t)(fimX - x - MARGEM), (int16_t)(fimY - y - MARGEM), QUADRADOS[i].nome };
}

static void desenharOpcoes() {
  cabecalho("CONEXAO");
  for (uint8_t i = 0; i < NUM_QUADRADOS; i++) {
    const Botao b = quadrado(i);
    const int16_t meioX = b.x + b.w / 2, meioY = b.y + b.h / 2;
    const bool baixo = b.h < 90;          // com 3 linhas nao sobra lugar para a legenda
    cartao(b.x, b.y, b.w, b.h);
    QUADRADOS[i].icone(meioX, meioY - (baixo ? 10 : 15));
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, COR_CARTAO);
    tft.drawString(b.texto, meioX, meioY + 21, 2);
    if (baixo || !QUADRADOS[i].legenda) continue;
    tft.setTextColor(COR_ROTULO, COR_CARTAO);
    tft.drawString(QUADRADOS[i].legenda(), meioX, meioY + 38, 1);
  }
}

FonteDados escolherConexao() {
  if (btReconectando()) mensagem("Adaptador OBD2", "Cancelando...", COR_RICA, "Pode levar alguns segundos");
  btDesligar();              // larga a conexao anterior, se havia
  desenharOpcoes();
  while (true) {
    int16_t x, y;
    if (toqueNovo(x, y)) {
      for (uint8_t i = 0; i < NUM_QUADRADOS; i++) {
        if (!quadrado(i).contem(x, y)) continue;
        FonteDados fonte;
        if (QUADRADOS[i].abrir(fonte)) return fonte;
        desenharOpcoes();   // voltou da tela aberta
        break;
      }
    }
    delay(10);
  }
}
