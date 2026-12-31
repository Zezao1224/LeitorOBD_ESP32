// Tela DIARIO DA PLACA (320 x 240), do mais novo para o mais velho:
//
//  | DIARIO DA PLACA                   1/3   |
//  +-----------------------------------------+
//  | Sem ligacao: aparelho        x12  03:25 |  <- 4 por pagina
//  | longe ou desligado (0x104)              |
//  +-----------------------------------------+
//  |   VOLTAR   |   LIMPAR   |     MAIS      |  <- LIMPAR pede um segundo toque
//
// A hora e o tempo desde que a placa ligou. "antes 03:25", em cinza = de antes do ultimo reinicio.
//
// Onde fica guardado:
//   - Na memoria RTC, que nao gasta a RAM comum e nao se apaga quando o programa trava:
//     da para ver tudo o que veio antes do travamento.
//   - Avisos e erros tambem na flash, para sobreviver a chave desligada.

#include <Preferences.h>
#include <esp_system.h>
#include <nvs.h>
#include "diario.h"
#include "toque.h"
#include "ui.h"

struct Registro {
  uint32_t ordem;             // cresce sempre: junta as duas listas na ordem certa
  uint32_t segundos : 22;     // desde que a placa ligou
  uint32_t vezes : 10;        // o mesmo texto repetido
  NivelDiario nivel;
  bool antes;                 // de antes do ultimo reinicio
  char texto[62];
};

static const uint8_t MAX_REGISTROS = 24;
struct Lista {
  uint8_t quantidade;
  uint8_t proximo;            // onde entra o proximo; com a lista cheia, em cima do mais velho
  Registro registros[MAX_REGISTROS];
};

// Separadas para as informacoes, que sao muitas, nao expulsarem os erros
struct Memoria {
  uint32_t selo;
  uint32_t ordem;
  Lista infos, problemas;
};
static RTC_NOINIT_ATTR Memoria memoria;               // ao ligar na tomada vem com lixo
static const uint32_t SELO = 0x44490000 + sizeof(Memoria);

static portMUX_TYPE trava = portMUX_INITIALIZER_UNLOCKED;
static volatile bool mudou = false;                   // falta gravar na flash

static const char* PASTA = "diario";
static const uint32_t INTERVALO_GRAVAR_MS = 30000;
static const uint8_t JUNTAR = 6;                      // procura o repetido entre os ultimos

// i = 0 e o mais novo
static Registro& em(Lista& l, uint8_t i) {
  return l.registros[(l.proximo + MAX_REGISTROS - 1 - i) % MAX_REGISTROS];
}

// ---------------------------------------------------------------------------
// Anotar
// ---------------------------------------------------------------------------
void diario(NivelDiario nivel, const char* formato, ...) {
  static const char* const NOMES[] = { "", "AVISO: ", "ERRO: " };
  Registro novo = {};
  va_list args;
  va_start(args, formato);
  vsnprintf(novo.texto, sizeof(novo.texto), formato, args);
  va_end(args);
  for (char* c = novo.texto; *c; c++) {
    if (*c < 32 || *c > 126) *c = ' ';                // as fontes so tem ASCII
  }
  novo.segundos = millis() / 1000;
  novo.vezes = 1;
  novo.nivel = nivel;
  Serial.printf("[%u s] %s%s\n", (unsigned)novo.segundos, NOMES[nivel], novo.texto);

  Lista& l = nivel == D_INFO ? memoria.infos : memoria.problemas;
  portENTER_CRITICAL(&trava);
  novo.ordem = memoria.ordem++;
  const uint8_t recentes = min(JUNTAR, l.quantidade);
  uint8_t i = 0;
  while (i < recentes && (em(l, i).antes || em(l, i).nivel != nivel || strcmp(em(l, i).texto, novo.texto) != 0)) i++;
  if (i < recentes) {                                 // repetido: volta para o topo, contando mais um
    novo.vezes = min(em(l, i).vezes + 1, 999);
    for (; i > 0; i--) em(l, i) = em(l, i - 1);
  } else {
    l.proximo = (l.proximo + 1) % MAX_REGISTROS;
    if (l.quantidade < MAX_REGISTROS) l.quantidade++;
  }
  em(l, 0) = novo;
  // Repetidos so gastam a flash na 2a, 4a, 8a, 16a... vez
  if (nivel != D_INFO && (novo.vezes & (novo.vezes - 1)) == 0) mudou = true;
  portEXIT_CRITICAL(&trava);
}

// ---------------------------------------------------------------------------
// Guardar
// ---------------------------------------------------------------------------
static void gravar() {
  Lista* copia = (Lista*)malloc(sizeof(Lista));       // outra tarefa pode anotar durante a gravacao
  if (!copia) return;                                 // tenta de novo depois
  portENTER_CRITICAL(&trava);
  *copia = memoria.problemas;
  mudou = false;
  portEXIT_CRITICAL(&trava);
  Preferences p;
  p.begin(PASTA);
  // So na Serial: anotar aqui faria tentar de novo para sempre
  if (p.putBytes("lista", copia, sizeof(Lista)) != sizeof(Lista)) Serial.println("ERRO: nao consegui gravar o diario");
  p.end();
  free(copia);
}

void diarioAtualizar() {
  static uint32_t ultima = 0;
  if (!mudou || (ultima && millis() - ultima < INTERVALO_GRAVAR_MS)) return;
  ultima = millis();
  gravar();
}

static bool inteira(const Lista& l) { return l.quantidade <= MAX_REGISTROS && l.proximo < MAX_REGISTROS; }

static void anotarMotivo(esp_reset_reason_t motivo) {
  switch (motivo) {
    case ESP_RST_POWERON:  diario(D_INFO, "Ligou: energia ou botao RESET"); break;
    case ESP_RST_SW:       diario(D_INFO, "Reiniciou a pedido do proprio programa"); break;
    case ESP_RST_PANIC:    diario(D_ERRO, "Reiniciou porque o programa travou (panic)"); break;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      diario(D_ERRO, "Reiniciou porque o programa parou (watchdog %d)", motivo); break;
    case ESP_RST_BROWNOUT: diario(D_ERRO, "Reiniciou por queda de energia (brownout)"); break;
    default:               diario(D_AVISO, "Reiniciou, motivo desconhecido (%d)", motivo); break;
  }
}

void diarioIniciar() {
  const esp_reset_reason_t motivo = esp_reset_reason();
  const bool semEnergia = motivo == ESP_RST_POWERON || motivo == ESP_RST_BROWNOUT;
  if (semEnergia || memoria.selo != SELO || !inteira(memoria.infos) || !inteira(memoria.problemas)) {
    memset(&memoria, 0, sizeof(memoria));
    Preferences p;
    p.begin(PASTA);
    const bool leu = p.isKey("lista") && p.getBytesLength("lista") == sizeof(Lista) &&
                     p.getBytes("lista", &memoria.problemas, sizeof(Lista)) == sizeof(Lista);
    p.end();
    if (!leu || !inteira(memoria.problemas)) memset(&memoria.problemas, 0, sizeof(Lista));
    if (memoria.problemas.quantidade) memoria.ordem = em(memoria.problemas, 0).ordem + 1;
    memoria.selo = SELO;
  } else {
    mudou = true;             // o que travou pode nao ter dado tempo de ir para a flash
  }
  for (Lista* l : { &memoria.infos, &memoria.problemas }) {
    for (Registro& r : l->registros) {
      r.antes = true;
      r.texto[sizeof(r.texto) - 1] = '\0';
    }
  }

  anotarMotivo(motivo);
  nvs_stats_t flash;
  if (nvs_get_stats(nullptr, &flash) == ESP_OK) {
    diario(D_INFO, "RAM livre %u KB, espaco para ajustes %u de %u", (unsigned)ESP.getFreeHeap() / 1024,
           (unsigned)flash.free_entries, (unsigned)flash.total_entries);
  }
}

// ---------------------------------------------------------------------------
// Tela
// ---------------------------------------------------------------------------
static const Botao BT_VOLTAR  = {   4, 192, 100, 44, "VOLTAR" };
static const Botao BT_LIMPAR  = { 110, 192, 100, 44, "LIMPAR" };
static const Botao BT_CERTEZA = { 110, 192, 100, 44, "CONFIRMA?" };
static const Botao BT_MAIS    = { 216, 192, 100, 44, "MAIS" };
static const uint8_t POR_PAGINA = 4;
static const uint32_t ESPERA_CERTEZA_MS = 4000;   // sem o segundo toque, desiste de limpar

static uint8_t total() { return memoria.infos.quantidade + memoria.problemas.quantidade; }
static uint8_t paginas() { return max(1, (total() + POR_PAGINA - 1) / POR_PAGINA); }

// Copia do registro i (0 = o mais novo) das duas listas juntas
static Registro registro(uint8_t i) {
  Lista &a = memoria.infos, &b = memoria.problemas;
  uint8_t ia = 0, ib = 0;
  portENTER_CRITICAL(&trava);
  while (true) {
    const bool daA = ib >= b.quantidade || (ia < a.quantidade && em(a, ia).ordem > em(b, ib).ordem);
    if (ia + ib == i) {
      const Registro r = daA ? em(a, ia) : em(b, ib);
      portEXIT_CRITICAL(&trava);
      return r;
    }
    if (daA) ia++; else ib++;
  }
}

// Escreve o que couber na largura, sem partir palavras, e devolve o que sobrou
static const char* escrever(const char* texto, int16_t x, int16_t y, int16_t largura) {
  char linha[sizeof(Registro::texto)];
  strlcpy(linha, texto, sizeof(linha));
  uint8_t n = strlen(linha);
  while (tft.textWidth(linha, 2) > largura) linha[--n] = '\0';
  if (texto[n] && texto[n] != ' ') {
    const char* espaco = strrchr(linha, ' ');
    if (espaco) {
      n = espaco - linha;
      linha[n] = '\0';
    }
  }
  tft.drawString(linha, x, y, 2);
  return texto + n + (texto[n] == ' ');
}

static void desenharRegistro(const Registro& r, int16_t y) {
  char hora[28];
  const unsigned s = r.segundos;
  int n = 0;
  if (r.vezes > 1) n += snprintf(hora, sizeof(hora), "x%u  ", (unsigned)r.vezes);
  if (r.antes) n += snprintf(hora + n, sizeof(hora) - n, "antes ");
  if (s < 3600) snprintf(hora + n, sizeof(hora) - n, "%02u:%02u", s / 60, s % 60);
  else snprintf(hora + n, sizeof(hora) - n, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);

  const uint16_t cor = r.nivel == D_ERRO ? COR_ALERTA : r.nivel == D_AVISO ? COR_AMARELO : COR_OK;
  tft.fillRoundRect(4, y, 312, 38, 6, COR_CARTAO);
  tft.drawRoundRect(4, y, 312, 38, 6, COR_BORDA);
  tft.fillRect(9, y + 5, 4, 28, cor);
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(COR_ROTULO, COR_CARTAO);
  tft.drawString(hora, 308, y + 3, 2);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(r.antes ? COR_ROTULO : r.nivel == D_INFO ? TFT_WHITE : cor, COR_CARTAO);
  const char* resto = escrever(r.texto, 20, y + 3, 280 - tft.textWidth(hora, 2));
  escrever(resto, 20, y + 19, 288);
}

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
    if (i < total()) desenharRegistro(registro(i), y);
    else             tft.fillRect(4, y, 312, 38, COR_FUNDO);
  }
  if (total() == 0) {
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(COR_ROTULO, COR_FUNDO);
    tft.drawString("Nenhum registro", 160, 90, 2);
    tft.drawString("O que acontece dentro da placa aparece aqui", 160, 114, 2);
  }
}

static void limpar() {
  portENTER_CRITICAL(&trava);
  memoria.infos.quantidade = memoria.problemas.quantidade = 0;
  portEXIT_CRITICAL(&trava);
  gravar();
}

// Aberta pela tela inicial, com o Bluetooth desligado: nada novo chega enquanto ela esta na frente
void mostrarDiario() {
  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.drawString("DIARIO DA PLACA", 8, 4, 2);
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
    int16_t x, y;
    const bool tocou = toqueNovo(x, y);
    const bool tocouLimpar = tocou && BT_LIMPAR.contem(x, y);

    if (certeza && (tocou || millis() - certezaEm > ESPERA_CERTEZA_MS)) {
      certeza = false;
      BT_LIMPAR.desenhar();
      if (tocouLimpar) {
        limpar();
        pagina = 0;
        desenharPagina(pagina);
        continue;
      }
    } else if (tocouLimpar && total() > 0) {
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
