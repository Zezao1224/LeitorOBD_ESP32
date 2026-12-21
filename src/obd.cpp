// O ELM327 funciona por texto: mandamos "0105" + Enter e ele responde
// "41 05 63", terminando com ">" quando esta pronto para a proxima pergunta.
//   01 = dados ao vivo, 05 = agua; na resposta o 01 vira 41.
//   O valor vem em hexadecimal: 0x63 = 99, menos 40 = 59 C.
//
// Testado em um Honda Fit: informa agua (05) e ar (0F), mas nao oleo (5C).
// Cada resposta leva ~0,3 s.

#include <Arduino.h>
#include <math.h>
#include <string.h>
#include "bluetooth.h"
#include "obd.h"

// Mandados uma vez, na ordem. O ultimo procura o carro e pode demorar.
static const char* const PREPARO[] = {
  "ATZ",     // reinicia o adaptador
  "ATE0",    // nao repetir o que mandamos
  "ATL0",    // sem quebras de linha a mais
  "ATS0",    // sem espacos nas respostas
  "ATH0",    // sem cabecalhos
  "ATSP0",   // descobre sozinho o protocolo do carro
  "0100",    // o carro esta ai?
};
static const uint8_t NUM_PREPARO = sizeof(PREPARO) / sizeof(PREPARO[0]);

struct Consulta {
  const char* pergunta;
  const char* inicioResposta;
  float valor;
  uint32_t quando;
  bool lido;        // ja respondeu alguma vez
  bool existe;      // false = este carro nao tem o sensor
};
enum { AGUA, AR, OLEO, NUM_CONSULTAS };
static Consulta consultas[NUM_CONSULTAS] = {
  { "0105", "4105", 0, 0, false, true },
  { "010F", "410F", 0, 0, false, true },
  { "015C", "415C", 0, 0, false, true },
};

static const uint32_t VALIDADE_MS = 3000;       // valor mais velho que isso nao e mostrado
static const uint32_t ESPERA_MS = 3000;
static const uint32_t ESPERA_CARRO_MS = 20000;  // testar todos os protocolos demora
static const uint8_t  MAX_FALHAS = 4;           // seguidas, antes de recomecar do zero

static EstadoObd estado = EstadoObd::PREPARANDO;
static uint8_t passo = 0;                       // no PREPARO e, depois dele, nas consultas
static uint8_t falhas = 0;
static bool preparado = false, esperando = false;
static uint32_t enviadoEm = 0, pausaDesde = 0, pausaMs = 0;
static char resposta[96];
static uint8_t tamanho = 0;

static void pausar(uint32_t ms) {
  pausaDesde = millis();
  pausaMs = ms;
}

static void recomecar() {
  estado = EstadoObd::PREPARANDO;
  preparado = esperando = false;
  passo = falhas = 0;
  consultas[OLEO].existe = true;
  pausar(500);
}

static bool procurandoCarro() { return !preparado && passo == NUM_PREPARO - 1; }

static void enviar() {
  while (btLer() >= 0) {}        // joga fora sobras da resposta anterior
  tamanho = 0;
  resposta[0] = '\0';
  btEscrever(preparado ? consultas[passo].pergunta : PREPARO[passo]);
  btEscrever("\r");
  enviadoEm = millis();
  esperando = true;
}

static int hex(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// "410563" -> 59. Devolve false em "NODATA", resposta cortada etc.
static bool lerTemperatura(const char* inicio, float& valor) {
  const char* p = strstr(resposta, inicio);
  if (!p) return false;
  p += strlen(inicio);
  const int alto = hex(p[0]);
  const int baixo = alto < 0 ? -1 : hex(p[1]);
  if (baixo < 0) return false;
  valor = alto * 16 + baixo - 40;
  return true;
}

static void proximaConsulta() {
  do passo = (passo + 1) % NUM_CONSULTAS; while (!consultas[passo].existe);
}

static void tratarPreparo(bool chegou) {
  if (!procurandoCarro()) {
    if (chegou) passo++;
    else recomecar();
    return;
  }
  if (strstr(resposta, "4100")) {
    preparado = true;
    passo = falhas = 0;
    estado = EstadoObd::LENDO;
    return;
  }
  if (!chegou) recomecar();
  estado = EstadoObd::SEM_CARRO;   // chave desligada, por exemplo: tenta de novo
  pausar(1000);
}

static void tratarConsulta(bool chegou) {
  Consulta& c = consultas[passo];
  float valor;
  if (lerTemperatura(c.inicioResposta, valor)) {
    c.valor = valor;
    c.quando = millis();
    c.lido = true;
    falhas = 0;
    Serial.printf("OBD %s = %.0f C\n", c.pergunta, valor);
  } else if (!chegou) {
    recomecar();                   // sem o ">" nao da para saber de quem e a proxima resposta
    return;
  } else if (passo == OLEO && !c.lido) {
    c.existe = false;              // a maioria dos carros nao informa
  } else if (++falhas >= MAX_FALHAS) {
    recomecar();
    return;
  }
  proximaConsulta();
}

void obdIniciar() {
  for (Consulta& c : consultas) c.lido = false;
  recomecar();
}

void obdAtualizar() {
  if (!btConectado()) {
    estado = EstadoObd::SEM_BLUETOOTH;
    return;
  }
  if (!esperando) {
    if (millis() - pausaDesde >= pausaMs) {
      pausaMs = 0;
      enviar();
    }
    return;
  }

  bool chegou = false;
  int c;
  while (!chegou && (c = btLer()) >= 0) {
    if (c == '>') chegou = true;
    else if (c > ' ' && tamanho < sizeof(resposta) - 1) {
      resposta[tamanho++] = c;
      resposta[tamanho] = '\0';
    }
  }
  if (!chegou && millis() - enviadoEm < (procurandoCarro() ? ESPERA_CARRO_MS : ESPERA_MS)) return;

  esperando = false;
  if (preparado) tratarConsulta(chegou);
  else           tratarPreparo(chegou);
}

EstadoObd obdEstado() { return estado; }

// Valor velho nao vale: melhor "sem dado" do que uma temperatura congelada
static float valorAtual(const Consulta& c) {
  return (c.lido && millis() - c.quando <= VALIDADE_MS) ? c.valor : NAN;
}

TemperaturasObd obdTemperaturas() {
  return { valorAtual(consultas[AGUA]), valorAtual(consultas[AR]), valorAtual(consultas[OLEO]) };
}
