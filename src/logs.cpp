// Tela LOGS (320 x 240), do mais novo para o mais velho:
//
//  | LOGS                              1/3   |
//  +-----------------------------------------+
//  | ERRO P0171              Lig. 12  03:25  |  <- 4 por pagina
//  | Mistura pobre                           |
//  +-----------------------------------------+
//  |   VOLTAR   |   LIMPAR   |     MAIS      |  <- LIMPAR pede um segundo toque
//
// A placa nao tem relogio. "Lig. 12  03:25" = na 12a vez que a placa foi ligada
// e anotou alguma coisa, 3 min e 25 s depois de ligar.

#include <Preferences.h>
#include "diario.h"
#include "layouts.h"
#include "logs.h"
#include "obd.h"
#include "sensores.h"
#include "toque.h"
#include "ui.h"

// Os numeros ficam gravados na placa: tipo novo entra sempre no fim
enum Tipo : uint8_t {
  ERRO, ERRO_PENDENTE, AGUA_ATENCAO, AGUA_ALERTA, OLEO_ATENCAO, OLEO_ALERTA, SEM_CARRO, SEM_BLUETOOTH
};

struct Registro {
  uint32_t segundos : 24;   // desde que a placa ligou
  uint32_t tipo : 8;
  uint16_t ligacao;
  uint16_t valor;           // codigo da falha ou temperatura
};

static const uint8_t MAX_LOGS = 50;
struct Logs {
  uint16_t ligacao;         // a ultima que anotou alguma coisa
  uint8_t quantidade;
  uint8_t proximo;          // onde entra o proximo; com a lista cheia, em cima do mais velho
  Registro lista[MAX_LOGS];
};
static Logs logs = {};
static uint16_t ligacaoAtual = 1;
static bool mudou = false;                // falta gravar

static const char* PASTA = "logs";        // separada dos parametros ("obd")

static const float FOLGA_TEMP = 3.0f;     // precisa esfriar isso para poder avisar de novo
static const uint32_t FOLGA_CONEXAO_MS = 60000;   // lendo sem cair, para avisar outra queda
static bool estavaLendo = false;
static bool caiu = false;
static uint32_t caiuEm = 0;

// ---------------------------------------------------------------------------
// Guardar
// ---------------------------------------------------------------------------
void logsCarregar() {
  Preferences p;
  p.begin(PASTA);
  const bool leu = p.isKey("lista") && p.getBytes("lista", &logs, sizeof(logs)) == sizeof(logs);
  p.end();
  if (!leu || logs.quantidade > MAX_LOGS || logs.proximo >= MAX_LOGS) logs = {};
  ligacaoAtual = logs.ligacao + 1;   // so vai para a flash junto com o primeiro registro
}

static void gravar() {
  mudou = false;
  Preferences p;
  p.begin(PASTA);
  if (p.putBytes("lista", &logs, sizeof(logs)) != sizeof(logs)) diario(D_ERRO, "Nao consegui gravar os LOGS do carro");
  p.end();
}

// i = 0 e o mais novo
static const Registro& registro(uint8_t i) {
  return logs.lista[(logs.proximo + MAX_LOGS - 1 - i) % MAX_LOGS];
}

static void anotar(Tipo tipo, uint16_t valor = 0) {
  Registro& r = logs.lista[logs.proximo];
  r.segundos = millis() / 1000;
  r.tipo = tipo;
  r.ligacao = logs.ligacao = ligacaoAtual;
  r.valor = valor;
  logs.proximo = (logs.proximo + 1) % MAX_LOGS;
  if (logs.quantidade < MAX_LOGS) logs.quantidade++;
  mudou = true;
}

// ---------------------------------------------------------------------------
// O que vira registro
// ---------------------------------------------------------------------------

// O carro repete o codigo a cada leitura: basta um registro por ligacao da placa
void logsErro(uint16_t codigo, bool pendente) {
  for (uint8_t i = 0; i < logs.quantidade; i++) {
    const Registro& r = registro(i);
    if (r.ligacao == ligacaoAtual && r.tipo <= ERRO_PENDENTE && r.valor == codigo) return;
  }
  anotar(pendente ? ERRO_PENDENTE : ERRO, codigo);
}

// 0 = normal, 1 = ATENCAO, 2 = ALERTA
static uint8_t nivelTemp(const LimitesTemp& lim, float tempC) {
  const char* nome = estadoTemp(&lim, tempC).nome;
  return !strcmp(nome, "ALERTA") ? 2 : !strcmp(nome, "ATENCAO") ? 1 : 0;
}

// Anota so quando piora. Para baixar de nivel e preciso esfriar com folga,
// senao um valor oscilando no limite encheria a lista.
static void vigiarTemp(const LimitesTemp& lim, float tempC, uint8_t& nivel, Tipo atencao, Tipo alerta) {
  if (isnan(tempC)) return;
  const uint8_t agora = nivelTemp(lim, tempC);
  if (agora > nivel) {
    nivel = agora;
    anotar(agora == 2 ? alerta : atencao, lroundf(tempC));
  } else {
    nivel = min(nivel, nivelTemp(lim, tempC + FOLGA_TEMP));
  }
}

// So conta como perda se antes estava lendo o carro
static void vigiarConexao() {
  const EstadoObd estado = obdEstado();
  if (estado == EstadoObd::LENDO) {
    if (!caiu || millis() - caiuEm >= FOLGA_CONEXAO_MS) estavaLendo = true;
  } else if (estado != EstadoObd::PREPARANDO) {
    if (estavaLendo) {
      anotar(estado == EstadoObd::SEM_CARRO ? SEM_CARRO : SEM_BLUETOOTH);
      caiu = true;
    }
    estavaLendo = false;
    caiuEm = millis();
  }
}

void logsNovaConexao() {
  estavaLendo = caiu = false;
}

void logsAtualizar() {
  static uint8_t nivelAgua = 0, nivelOleo = 0;
  vigiarTemp(config.agua, obdValor(OBD_AGUA), nivelAgua, AGUA_ATENCAO, AGUA_ALERTA);
  vigiarTemp(config.oleo, obdValor(OBD_OLEO), nivelOleo, OLEO_ATENCAO, OLEO_ALERTA);
  vigiarConexao();
  if (mudou) gravar();   // uma gravacao so, mesmo com varios codigos na mesma resposta
}

// ---------------------------------------------------------------------------
// Textos
// ---------------------------------------------------------------------------
struct Descricao {
  uint16_t codigo;
  const char* texto;
};
static const Descricao DESCRICOES[] = {   // os mais comuns; 0x0171 = P0171
  { 0x0113, "Sensor de temperatura do ar" },
  { 0x0118, "Sensor de temperatura da agua" },
  { 0x0128, "Motor demora a esquentar (termostato)" },
  { 0x0130, "Sonda lambda antes do catalisador" },
  { 0x0135, "Aquecedor da sonda lambda" },
  { 0x0171, "Mistura pobre" },
  { 0x0172, "Mistura rica" },
  { 0x0234, "Pressao do turbo alta demais" },
  { 0x0299, "Pressao do turbo baixa" },
  { 0x0300, "Falha de ignicao em varios cilindros" },
  { 0x0301, "Falha de ignicao no cilindro 1" },
  { 0x0302, "Falha de ignicao no cilindro 2" },
  { 0x0303, "Falha de ignicao no cilindro 3" },
  { 0x0304, "Falha de ignicao no cilindro 4" },
  { 0x0335, "Sensor de rotacao do motor" },
  { 0x0340, "Sensor de posicao do comando" },
  { 0x0420, "Catalisador com baixa eficiencia" },
  { 0x0500, "Sensor de velocidade" },
  { 0x0562, "Tensao da bateria baixa" },
};

// Linha de cima (o tipo, na cor dele) e de baixo (a explicacao). Devolve a cor.
static uint16_t textos(const Registro& r, char (&titulo)[28], char (&detalhe)[44]) {
  detalhe[0] = '\0';
  switch (r.tipo) {
    case ERRO:
    case ERRO_PENDENTE:
      // Os 2 primeiros bits sao a letra; o resto se le direto em hexadecimal
      snprintf(titulo, sizeof(titulo), "ERRO %c%X%03X%s", "PCBU"[r.valor >> 14], (r.valor >> 12) & 3,
               r.valor & 0xFFF, r.tipo == ERRO_PENDENTE ? " (pendente)" : "");
      for (const Descricao& d : DESCRICOES) {
        if (d.codigo == r.valor) strlcpy(detalhe, d.texto, sizeof(detalhe));
      }
      return COR_ALERTA;
    case SEM_CARRO:
    case SEM_BLUETOOTH:
      strcpy(titulo, "CONEXAO");
      strcpy(detalhe, r.tipo == SEM_CARRO ? "O carro parou de responder" : "O adaptador Bluetooth caiu");
      return COR_ROTULO;
    default:
      strcpy(titulo, "AVISO");
      snprintf(detalhe, sizeof(detalhe), "%s em %s: %d C", r.tipo <= AGUA_ALERTA ? "Agua" : "Oleo",
               r.tipo == AGUA_ALERTA || r.tipo == OLEO_ALERTA ? "ALERTA" : "ATENCAO", r.valor);
      return COR_AMARELO;
  }
}

static void quando(const Registro& r, char (&txt)[28]) {
  const unsigned s = r.segundos;
  if (s < 3600) snprintf(txt, sizeof(txt), "Lig. %u  %02u:%02u", r.ligacao, s / 60, s % 60);
  else snprintf(txt, sizeof(txt), "Lig. %u  %u:%02u:%02u", r.ligacao, s / 3600, s / 60 % 60, s % 60);
}

// ---------------------------------------------------------------------------
// Tela
// ---------------------------------------------------------------------------
static const Botao BT_VOLTAR = {   4, 192, 100, 44, "VOLTAR" };
static const Botao BT_LIMPAR = { 110, 192, 100, 44, "LIMPAR" };
static const Botao BT_CERTEZA = { 110, 192, 100, 44, "CONFIRMA?" };
static const Botao BT_MAIS   = { 216, 192, 100, 44, "MAIS" };
static const uint8_t POR_PAGINA = 4;
static const uint32_t ESPERA_CERTEZA_MS = 4000;   // sem o segundo toque, desiste de limpar

static void desenharRegistro(const Registro& r, int16_t y) {
  char titulo[28], detalhe[44], hora[28];
  const uint16_t cor = textos(r, titulo, detalhe);
  quando(r, hora);
  tft.fillRoundRect(4, y, 312, 38, 6, COR_CARTAO);
  tft.drawRoundRect(4, y, 312, 38, 6, COR_BORDA);
  tft.fillRect(9, y + 5, 4, 28, cor);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(cor, COR_CARTAO);
  tft.drawString(titulo, 20, y + 3, 2);
  tft.setTextColor(TFT_WHITE, COR_CARTAO);
  tft.drawString(detalhe, 20, y + 19, 2);
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(COR_ROTULO, COR_CARTAO);
  tft.drawString(hora, 308, y + 3, 2);
}

static uint8_t paginas() { return max(1, (logs.quantidade + POR_PAGINA - 1) / POR_PAGINA); }

static void desenharPagina(uint8_t pagina) {
  char txt[12];
  snprintf(txt, sizeof(txt), "%d/%d", pagina + 1, paginas());
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(COR_ROTULO, COR_FUNDO);
  tft.setTextPadding(60);
  tft.drawString(txt, 312, 4, 2);
  tft.setTextPadding(0);

  for (uint8_t linha = 0; linha < POR_PAGINA; linha++) {
    const uint8_t i = pagina * POR_PAGINA + linha;
    const int16_t y = 27 + linha * 41;
    if (i < logs.quantidade) desenharRegistro(registro(i), y);
    else                     tft.fillRect(4, y, 312, 38, COR_FUNDO);
  }
  if (logs.quantidade == 0) {
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(COR_ROTULO, COR_FUNDO);
    tft.drawString("Nenhum registro", 160, 90, 2);
    tft.drawString("Erros e avisos do carro aparecem aqui", 160, 114, 2);
  }
}

void mostrarLogs() {
  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.drawString("LOGS", 8, 4, 2);
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);
  BT_VOLTAR.desenhar();
  BT_LIMPAR.desenhar();
  BT_MAIS.desenhar();

  uint8_t pagina = 0;
  desenharPagina(pagina);
  bool certeza = false;        // ja tocou uma vez em LIMPAR
  uint32_t certezaEm = 0;

  while (true) {
    delay(10);
    const uint8_t antes = logs.proximo;
    sensoresAtualizar();       // aberta pelo painel: a conversa com o carro continua
    if (logs.proximo != antes) desenharPagina(pagina);
    int16_t x, y;
    const bool tocou = toqueNovo(x, y);
    const bool limpar = tocou && BT_LIMPAR.contem(x, y);

    if (certeza && (tocou || millis() - certezaEm > ESPERA_CERTEZA_MS)) {
      certeza = false;
      BT_LIMPAR.desenhar();
      if (limpar) {            // so a lista da placa; o carro nao fica sabendo
        logs.quantidade = logs.proximo = 0;
        gravar();
        pagina = 0;
        desenharPagina(pagina);
        continue;
      }
    } else if (limpar && logs.quantidade > 0) {
      certeza = true;
      certezaEm = millis();
      BT_CERTEZA.desenhar(COR_ALERTA);
    }
    if (!tocou) continue;
    if (BT_VOLTAR.contem(x, y)) return;
    if (BT_MAIS.contem(x, y) && paginas() > 1) {   // depois da ultima volta para a primeira
      pagina = (pagina + 1) % paginas();
      desenharPagina(pagina);
    }
  }
}
