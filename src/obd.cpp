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
#include "diario.h"
#include "logs.h"
#include "obd.h"

// Mandados uma vez, na ordem
static const char* const PREPARO[] = {
  "ATZ",     // reinicia o adaptador
  "ATE0",    // nao repetir o que mandamos
  "ATL0",    // sem quebras de linha a mais
  "ATS0",    // sem espacos nas respostas
  "ATH0",    // sem cabecalhos
  "ATSP0",   // descobre sozinho o protocolo do carro
  "0100",    // o carro esta ai? Pode demorar
  "ATDPN",   // qual protocolo achou? "A6" = automatico, 6
};
static const uint8_t NUM_PREPARO = sizeof(PREPARO) / sizeof(PREPARO[0]);
static const uint8_t PROCURA_CARRO = NUM_PREPARO - 2;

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
  { "010B", "410B" },
  { "0105", "4105" },
  { "010F", "410F" },
  { "015C", "415C" },
  { "0104", "4104" },
  { "0111", "4111" },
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
  { "0133", "4133" },
};

// Uma volta: os quatro dados rapidos e dois dos lentos (cada vez outros dois).
// O coletor vai duas vezes, porque a pressao do turbo sobe em menos de 1 s.
// Volta de 7 perguntas = ~2,1 s. Cada lento que o carro tem soma ~1 s ao
// intervalo dos lentos: com 7 deles sao ~7 s, com todos os 16, ~17 s.
static const DadoObd LENTO = NUM_DADOS_OBD;
static const DadoObd ORDEM[] = { OBD_ROTACAO, OBD_COLETOR, LENTO, OBD_VELOCIDADE, OBD_COLETOR, LENTO, OBD_SONDA };
static const uint8_t NUM_ORDEM = sizeof(ORDEM) / sizeof(ORDEM[0]);

// Valor mais velho que isso nao e mostrado. Da para perder uma volta sem piscar.
static const uint32_t VALIDADE_RAPIDO_MS = 5000;
static const uint32_t VALIDADE_LENTO_MS = 40000;
static const uint32_t CARRO_MUDO_MS = 8000;     // sem nenhuma resposta: nada mais vale
static const uint8_t  MAX_TENTATIVAS = 3;       // sem nunca responder: o carro nao tem
static const uint32_t ESPERA_MS = 3000;
static const uint32_t ESPERA_CARRO_MS = 20000;  // testar todos os protocolos demora
static const uint8_t  MAX_FALHAS = 4;           // seguidas, antes de recomecar do zero

// Codigos de falha: 03 = confirmados, 07 = pendentes. So leitura: o 04, que apaga, nunca e mandado.
static const uint32_t INTERVALO_ERROS_MS = 60000;

static EstadoObd estado = EstadoObd::PREPARANDO;
static uint8_t passo = 0;                       // no PREPARO e, depois dele, nas consultas
static uint8_t vez = 0;                         // posicao na ORDEM
static uint8_t lento = OBD_AGUA;                // proximo dos lentos
static uint8_t falhas = 0;
static bool preparado = false, esperando = false;
static uint32_t ultimaResposta = 0;             // do carro, nao do adaptador
static uint32_t enviadoEm = 0, pausaDesde = 0, pausaMs = 0;
static char protocolo = '?';                    // 1 a 5 = antigos, 6 a 9 = CAN
static uint8_t modoErros = 0;                   // 3 ou 7 enquanto pergunta os codigos de falha
static uint8_t errosMudos = 0;                  // vezes seguidas em que o adaptador nem respondeu
static uint32_t errosEm = 0;
static char resposta[256];                      // da para uns 50 codigos de falha
static uint8_t tamanho = 0;

static void pausar(uint32_t ms) {
  pausaDesde = millis();
  pausaMs = ms;
}

static void recomecar() {
  estado = EstadoObd::PREPARANDO;
  preparado = esperando = false;
  passo = falhas = modoErros = 0;
  for (Consulta& c : consultas) c.tentativas = 0;
  pausar(500);
}

static bool procurandoCarro() { return !preparado && passo == PROCURA_CARRO; }

static void enviar() {
  while (btLer() >= 0) {}        // joga fora sobras da resposta anterior
  tamanho = 0;
  resposta[0] = '\0';
  btEscrever(!preparado ? PREPARO[passo] : modoErros == 3 ? "03" : modoErros == 7 ? "07" : consultas[passo].pergunta);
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
    default:              valor = a;                  return true;   // velocidade e pressoes
  }
}

// Le ate "faltam" codigos (2 bytes cada) e desconta os lidos. Um codigo pode
// comecar em uma linha e acabar na outra: "meio" guarda o primeiro byte (-1 = nenhum).
static void lerCodigos(const char* p, int& faltam, int& meio) {
  int b;
  while (faltam > 0 && (b = lerByte(p)) >= 0) {
    p += 2;
    if (meio < 0) {
      meio = b;
      continue;
    }
    const uint16_t codigo = meio * 256 + b;
    meio = -1;
    faltam--;
    if (codigo) logsErro(codigo, modoErros == 7);   // 0000 = lugar vazio
  }
}

// Uma linha por modulo do carro (a resposta do modo 03 comeca com 43; a do 07, com 47):
//   CAN:     "43 02 0171 0420"     02 = quantos codigos vem
//            "00A" "0:430401710300" "1:04200301000000"   nao coube: vem em partes
//   Antigos: "43 0171 0420 0000"   sempre 3, completados com 0000
static void lerErros() {
  const bool can = protocolo >= '6';
  const char* inicio = modoErros == 3 ? "43" : "47";
  int faltam = 0, meio = -1, proxima = 1;   // da resposta em partes
  bool misturado = false;   // partes de dois modulos: nao da para saber de quem e cada uma

  for (const char* p = strtok(resposta, "\r"); p; p = strtok(nullptr, "\r")) {
    const bool parte = p[1] == ':';
    if (parte && p[0] != '0') {
      if (hex(p[0]) != proxima++) misturado = true;
      if (!misturado) lerCodigos(p + 2, faltam, meio);
      continue;
    }
    if (parte) p += 2;
    if (strncmp(p, inicio, 2) != 0) continue;   // "NODATA", o tamanho "00A"...
    p += 2;
    int quantos = 3, metade = -1;
    if (can) {
      quantos = lerByte(p);
      if (quantos < 0) continue;
      p += 2;
    }
    lerCodigos(p, quantos, metade);
    if (parte) {
      if (faltam > 0) misturado = true;
      faltam = quantos;
      meio = metade;
      proxima = 1;
    }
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

// O que o adaptador disse quando nao veio um valor (os espacos ja foram tirados)
static const char* explicacao(bool chegou) {
  static const struct { const char *resposta, *texto; } CONHECIDAS[] = {
    { "NODATA",          "sem dados (NO DATA)" },
    { "UNABLETOCONNECT", "chave desligada? (UNABLE TO CONNECT)" },
    { "STOPPED",         "interrompido (STOPPED)" },
    { "BUSINIT",         "falha ao iniciar (BUS INIT)" },
    { "CANERROR",        "falha na rede do carro (CAN ERROR)" },
  };
  if (!chegou) return "tempo esgotado";
  for (const auto& c : CONHECIDAS) {
    if (strstr(resposta, c.resposta)) return c.texto;
  }
  return resposta[0] ? resposta : "resposta vazia";
}

static void tratarPreparo(bool chegou) {
  if (!procurandoCarro()) {
    if (!chegou) {
      diario(D_AVISO, "Adaptador nao respondeu ao preparo (%s)", PREPARO[passo]);
      recomecar();
      return;
    }
    if (++passo < NUM_PREPARO) return;
    const char* linha = strtok(resposta, "\r");       // a do ATDPN
    protocolo = linha ? linha[strlen(linha) - 1] : '?';
    preparado = true;
    vez = falhas = 0;
    passo = ORDEM[0];
    estado = EstadoObd::LENDO;
    diario(D_INFO, "Lendo o carro, protocolo %c", protocolo);
    return;
  }
  if (strstr(resposta, "4100")) {
    passo++;
    return;
  }
  if (estado != EstadoObd::SEM_CARRO) diario(D_AVISO, "Carro nao responde: %s", explicacao(chegou));   // so na primeira vez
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
    diario(D_AVISO, "Adaptador parou de responder durante a leitura");
    recomecar();                   // sem o ">" nao da para saber de quem e a proxima resposta
    return;
  } else if (!c.lido && passo != OBD_ROTACAO) {
    c.tentativas++;                // talvez o carro nao tenha
  } else if (++falhas >= MAX_FALHAS) {
    diario(D_AVISO, "Carro sem resposta: %s", explicacao(chegou));
    recomecar();
    return;
  } else if (falhas == 1) {
    return;                        // "NO DATA" passageiro: pergunta de novo ja
  }
  proximaConsulta();
}

// Sem falhas, alguns carros respondem "NO DATA": e normal, nao conta como problema
static void tratarErros(bool chegou) {
  if (!chegou) {
    errosMudos++;
    diario(D_AVISO, "Adaptador nao respondeu aos codigos de falha (0%d)", modoErros);
    recomecar();
    return;
  }
  errosMudos = 0;
  lerErros();
  modoErros = modoErros == 3 ? 7 : 0;
}

// Insistir com um adaptador que trava nesta pergunta derrubaria a leitura toda hora
static bool horaDosErros() {
  return protocolo >= '1' && protocolo <= '9' && errosMudos < MAX_TENTATIVAS &&
         millis() - errosEm >= INTERVALO_ERROS_MS;
}

void obdIniciar() {
  errosEm = millis() - INTERVALO_ERROS_MS;   // a primeira vez e logo depois de conectar
  errosMudos = 0;
  for (Consulta& c : consultas) c.lido = false;
  recomecar();
}

void obdAtualizar() {
  if (!btConectado()) {
    estado = EstadoObd::SEM_BLUETOOTH;
    return;
  }
  if (estado == EstadoObd::SEM_BLUETOOTH) obdIniciar();   // a conexao voltou: comeca do zero
  if (!esperando) {
    if (millis() - pausaDesde >= pausaMs) {
      pausaMs = 0;
      if (preparado && !modoErros && horaDosErros()) {
        modoErros = 3;
        errosEm = millis();
      }
      enviar();
    }
    return;
  }

  bool chegou = false;
  int c;
  while (!chegou && (c = btLer()) >= 0) {
    if (c == '>') chegou = true;
    else if ((c > ' ' || c == '\r') && tamanho < sizeof(resposta) - 1) {
      resposta[tamanho++] = c;
      resposta[tamanho] = '\0';
    }
  }
  if (!chegou && millis() - enviadoEm < (procurandoCarro() ? ESPERA_CARRO_MS : ESPERA_MS)) return;

  esperando = false;
  if (!preparado)     tratarPreparo(chegou);
  else if (modoErros) tratarErros(chegou);
  else                tratarConsulta(chegou);
}

EstadoObd obdEstado() { return estado; }

// Valor velho nao vale: melhor "sem dado" do que uma temperatura congelada
float obdValor(DadoObd dado) {
  const Consulta& c = consultas[dado];
  const uint32_t validade = dado < OBD_AGUA ? VALIDADE_RAPIDO_MS : VALIDADE_LENTO_MS;
  if (millis() - ultimaResposta > CARRO_MUDO_MS) return NAN;
  return (c.lido && millis() - c.quando <= validade) ? c.valor : NAN;
}
