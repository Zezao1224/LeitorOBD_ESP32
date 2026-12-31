// O ELM327 funciona por texto: mandamos "0105" + Enter e ele responde
// "41 05 63", terminando com ">" quando esta pronto para a proxima pergunta.
//   01 = dados ao vivo, 05 = agua; na resposta o 01 vira 41.
//   O valor vem em hexadecimal: 0x63 = 99, menos 40 = 59 C.
//
// Testado em um Honda Fit: informa agua (05) e ar (0F), mas nao oleo (5C).
// Cada resposta leva ~0,3 s, entao nao da para perguntar tudo toda hora: veja ORDEM.

#include <Arduino.h>
#include <math.h>
#include <stdlib.h>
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
  bool lido;           // ja respondeu alguma vez
  uint8_t tentativas;  // sem resposta, enquanto nunca respondeu
};
static Consulta consultas[NUM_DADOS_OBD] = {   // na ordem de DadoObd
  { "010C", "410C" },
  { "010D", "410D" },
  { "0114", "4114" },
  { "0105", "4105" },
  { "010F", "410F" },
  { "015C", "415C" },
  { "0104", "4104" },
  { "0111", "4111" },
  { "010B", "410B" },
  { "010E", "410E" },
  { "ATRV", "" },      // quem mede a bateria e o adaptador; responde "13.9V"
  { "0106", "4106" },
  { "0107", "4107" },
  { "012F", "412F" },
  { "0144", "4144" },
  { "0146", "4146" },
  { "013C", "413C" },
  { "0149", "4149" },
  { "015E", "415E" },
};

// Uma volta: os tres dados rapidos e dois dos lentos (cada vez outros dois).
// Volta de 5 perguntas = ~1,5 s. Cada lento que o carro tem soma ~0,75 s ao
// intervalo dos lentos: com 8 deles sao ~6 s, com todos os 16, ~12 s.
static const DadoObd LENTO = NUM_DADOS_OBD;
static const DadoObd ORDEM[] = { OBD_ROTACAO, LENTO, OBD_VELOCIDADE, LENTO, OBD_SONDA };
static const uint8_t NUM_ORDEM = sizeof(ORDEM) / sizeof(ORDEM[0]);

// Valor mais velho que isso nao e mostrado. Da para perder uma volta sem piscar.
static const uint32_t VALIDADE_RAPIDO_MS = 5000;
static const uint32_t VALIDADE_LENTO_MS = 40000;
static const uint32_t CARRO_MUDO_MS = 8000;     // sem nenhuma resposta: nada mais vale
static const uint8_t  MAX_TENTATIVAS = 3;       // sem nunca responder: o carro nao tem
static const uint32_t ESPERA_MS = 3000;
static const uint32_t ESPERA_CARRO_MS = 20000;  // testar todos os protocolos demora
static const uint8_t  MAX_FALHAS = 4;           // seguidas, antes de recomecar do zero

static EstadoObd estado = EstadoObd::PREPARANDO;
static uint8_t passo = 0;                       // no PREPARO e, depois dele, nas consultas
static uint8_t vez = 0;                         // posicao na ORDEM
static uint8_t lento = OBD_AGUA;                // proximo dos lentos
static uint8_t falhas = 0;
static bool preparado = false, esperando = false;
static uint32_t ultimaResposta = 0;             // do carro, nao do adaptador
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
  for (Consulta& c : consultas) c.tentativas = 0;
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

// "63" -> 99, ou -1 se nao for um numero
static int lerByte(const char* p) {
  const int alto = hex(p[0]);
  const int baixo = alto < 0 ? -1 : hex(p[1]);
  return baixo < 0 ? -1 : alto * 16 + baixo;
}

// "410563" -> 59. Devolve false em "NODATA", resposta cortada etc.
static bool lerValor(uint8_t dado, float& valor) {
  if (dado == OBD_TENSAO) {
    char* fim;
    valor = strtof(resposta, &fim);
    return fim != resposta && *fim == 'V';
  }

  const char* p = strstr(resposta, consultas[dado].inicioResposta);
  if (!p) return false;
  p += strlen(consultas[dado].inicioResposta);
  const int a = lerByte(p);
  if (a < 0) return false;

  // Alguns valores ocupam dois bytes (b = -1 se o segundo nao veio)
  const int b = lerByte(p + 2);
  const int ab = a * 256 + b;
  switch (dado) {
    case OBD_ROTACAO:     valor = ab / 4.0f;          return b >= 0;
    case OBD_LAMBDA_ALVO: valor = ab / 32768.0f;      return b >= 0;
    case OBD_CATALISADOR: valor = ab / 10.0f - 40;    return b >= 0;
    case OBD_CONSUMO:     valor = ab / 20.0f;         return b >= 0;
    case OBD_AGUA:
    case OBD_AR:
    case OBD_FORA:
    case OBD_OLEO:        valor = a - 40;             return true;
    case OBD_CARGA:
    case OBD_TANQUE:
    case OBD_PEDAL:
    case OBD_BORBOLETA:   valor = a * 100 / 255.0f;   return true;
    case OBD_CORRECAO_CURTA:
    case OBD_CORRECAO_LONGA: valor = a * 100 / 128.0f - 100; return true;
    case OBD_AVANCO:      valor = a / 2.0f - 64;      return true;
    case OBD_SONDA:       valor = a / 200.0f;         return true;
    default:              valor = a;                  return true;   // velocidade e coletor
  }
}

// A rotacao nunca e descartada (todo carro com OBD2 tem): e ela que
// percebe a chave desligada, mesmo se nada mais tiver respondido.
static bool existe(uint8_t dado) {
  return dado == OBD_ROTACAO || consultas[dado].tentativas < MAX_TENTATIVAS;
}

static void proximaConsulta() {
  do {
    vez = (vez + 1) % NUM_ORDEM;
    passo = ORDEM[vez];
    if (passo == LENTO) {
      passo = lento;
      if (++lento == NUM_DADOS_OBD) lento = OBD_AGUA;
    }
  } while (!existe(passo));
}

static void tratarPreparo(bool chegou) {
  if (!procurandoCarro()) {
    if (chegou) passo++;
    else recomecar();
    return;
  }
  if (strstr(resposta, "4100")) {
    preparado = true;
    vez = falhas = 0;
    passo = ORDEM[0];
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
  if (lerValor(passo, valor)) {
    c.valor = valor;
    c.quando = millis();
    c.lido = true;
    if (passo != OBD_TENSAO) {     // o adaptador responde a tensao mesmo sem o carro
      falhas = 0;
      ultimaResposta = millis();
    }
    Serial.printf("OBD %s = %.2f\n", c.pergunta, valor);
  } else if (!chegou) {
    recomecar();                   // sem o ">" nao da para saber de quem e a proxima resposta
    return;
  } else if (!c.lido && passo != OBD_ROTACAO) {
    c.tentativas++;                // talvez o carro nao tenha
  } else if (++falhas >= MAX_FALHAS) {
    recomecar();
    return;
  } else if (falhas == 1) {
    return;                        // "NO DATA" passageiro: pergunta de novo ja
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
float obdValor(DadoObd dado) {
  const Consulta& c = consultas[dado];
  const uint32_t validade = dado < OBD_AGUA ? VALIDADE_RAPIDO_MS : VALIDADE_LENTO_MS;
  if (millis() - ultimaResposta > CARRO_MUDO_MS) return NAN;
  return (c.lido && millis() - c.quando <= validade) ? c.valor : NAN;
}
