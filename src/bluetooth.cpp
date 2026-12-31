// Os adaptadores OBD2 comuns (ELM327) usam o Bluetooth "classico", modo serial.
// Aparelhos so com Bluetooth Low Energy (BLE) nao aparecem nesta busca.
//
// A biblioteca BluetoothSerial cuida da conexao. A busca e o pareamento
// chegam por avisos ("eventos") do ESP32, tratados em aoAvisar().

#include <BluetoothSerial.h>
#include <esp_gap_bt_api.h>
#include "bluetooth.h"
#include "toque.h"

static const uint8_t DURACAO_BUSCA = 10;               // x 1,28 s

static BluetoothSerial bt;
static AparelhoBt lista[MAX_APARELHOS];
static volatile uint8_t quantidade = 0;
static volatile bool buscando = false;
static volatile bool senhaRecusada = false;
static char senha[MAX_SENHA + 1] = "";   // a que a pessoa digitou
static portMUX_TYPE trava = portMUX_INITIALIZER_UNLOCKED;   // a lista e usada por duas tarefas

// ---------------------------------------------------------------------------
// Simulador: aparelhos de mentira, um a cada 0,7 s
// ---------------------------------------------------------------------------
static const AparelhoBt FALSOS[] = {
  { "OBDII",         { 0x00, 0x1D, 0xA5, 0x00, 0x00, 0x01 }, -48 },
  { "Celular",       { 0x00, 0x1D, 0xA5, 0x00, 0x00, 0x02 }, -60 },
  { "Fone",          { 0x00, 0x1D, 0xA5, 0x00, 0x00, 0x03 }, -71 },
  { "",              { 0x00, 0x1D, 0xA5, 0x00, 0x00, 0x04 }, -83 },
  { "Radio do carro",{ 0x00, 0x1D, 0xA5, 0x00, 0x00, 0x05 }, -66 },
};
static const uint8_t NUM_FALSOS = sizeof(FALSOS) / sizeof(FALSOS[0]);
static uint32_t inicioFalso = 0;

static uint8_t falsosAchados() {
  return min<uint32_t>((millis() - inicioFalso) / 700, NUM_FALSOS);
}

// Adaptador de mentira: a agua esquenta 1 C por segundo, de 25 ate 90, e o motor
// acelera e alivia a cada ~12 s. Sem oleo, como no Honda Fit.
static bool falsoConectado = false;
static char falsaResposta[24] = "";
static const char* falsoTexto = falsaResposta;

static void falsoResponder(const char* pergunta) {
  if (pergunta[0] == '\r') return;
  const uint32_t segundos = millis() / 1000;
  const float pe = 0.5f + 0.5f * sinf(millis() / 2000.0f);   // 0 = pe fora, 1 = pe no fundo
  int valor = -1;                                            // ja no formato do carro
  if      (!strcmp(pergunta, "0104")) valor = 60 + 160 * pe;
  else if (!strcmp(pergunta, "0105")) valor = 40 + 25 + min<uint32_t>(segundos, 65);
  else if (!strcmp(pergunta, "0106")) valor = 128 + 8 * sinf(segundos);
  else if (!strcmp(pergunta, "0107")) valor = 131;
  else if (!strcmp(pergunta, "010B")) valor = 28 + 60 * pe;
  else if (!strcmp(pergunta, "010D")) valor = 25 + 60 * pe;
  else if (!strcmp(pergunta, "010E")) valor = 2 * (64 + 30 - 20 * pe);
  else if (!strcmp(pergunta, "010F")) valor = 40 + 38 + segundos / 10 % 5;
  else if (!strcmp(pergunta, "0111")) valor = 25 + 150 * pe;
  else if (!strcmp(pergunta, "012F")) valor = 158;
  else if (!strcmp(pergunta, "0146")) valor = 40 + 24;

  if (valor >= 0) {
    snprintf(falsaResposta, sizeof(falsaResposta), "41%s%02X\r>", pergunta + 2, valor);
  } else if (!strcmp(pergunta, "010C")) {
    snprintf(falsaResposta, sizeof(falsaResposta), "410C%04X\r>", (int)(4 * (1000 + 2400 * pe)));
  } else if (!strcmp(pergunta, "0114")) {                    // rica e pobre, uma vez por segundo
    snprintf(falsaResposta, sizeof(falsaResposta), "4114%02X80\r>", segundos % 2 ? 150 : 30);
  } else if (!strcmp(pergunta, "ATRV")) {
    snprintf(falsaResposta, sizeof(falsaResposta), "13.%dV\r>", (int)(segundos / 3 % 4 + 6));
  } else {
    // A mascara diz quais dos dados de 01 a 20 existem: os de cima
    strcpy(falsaResposta, !strcmp(pergunta, "0100") ? "41001E3E9001\r>" :
                          pergunta[0] == 'A'        ? "OK\r>" : "NO DATA\r>");
  }
  falsoTexto = falsaResposta;
}

// ---------------------------------------------------------------------------
// Placa real
// ---------------------------------------------------------------------------

// Guarda o nome trocando acentos e simbolos por "?" (as fontes da tela so tem ASCII)
static void copiarNome(char* destino, const uint8_t* origem, uint8_t tamanho) {
  uint8_t n = min<uint8_t>(tamanho, sizeof(AparelhoBt::nome) - 1);
  uint8_t i = 0;
  for (; i < n && origem[i]; i++) {
    destino[i] = (origem[i] >= 32 && origem[i] < 127) ? origem[i] : '?';
  }
  destino[i] = '\0';
}

// O mesmo aparelho avisa varias vezes; o nome pode vir so em um dos avisos
static void anotarAparelho(esp_bt_gap_cb_param_t* p) {
  AparelhoBt a = {};
  a.sinal = -100;
  memcpy(a.endereco, p->disc_res.bda, 6);

  for (int i = 0; i < p->disc_res.num_prop; i++) {
    const esp_bt_gap_dev_prop_t& prop = p->disc_res.prop[i];
    if (prop.type == ESP_BT_GAP_DEV_PROP_RSSI) {
      a.sinal = *(int8_t*)prop.val;
    } else if (prop.type == ESP_BT_GAP_DEV_PROP_BDNAME) {
      copiarNome(a.nome, (uint8_t*)prop.val, prop.len);
    } else if (prop.type == ESP_BT_GAP_DEV_PROP_EIR && !a.nome[0]) {
      uint8_t n = 0;
      uint8_t* nome = esp_bt_gap_resolve_eir_data((uint8_t*)prop.val, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &n);
      if (!nome) nome = esp_bt_gap_resolve_eir_data((uint8_t*)prop.val, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &n);
      if (nome) copiarNome(a.nome, nome, n);
    }
  }

  portENTER_CRITICAL(&trava);
  uint8_t i = 0;
  while (i < quantidade && memcmp(lista[i].endereco, a.endereco, 6) != 0) i++;
  if (i < quantidade) {
    if (a.nome[0]) memcpy(lista[i].nome, a.nome, sizeof(a.nome));
  } else if (i < MAX_APARELHOS) {
    lista[i] = a;
    quantidade = i + 1;
  }
  portEXIT_CRITICAL(&trava);
}

static void aoAvisar(esp_bt_gap_cb_event_t evento, esp_bt_gap_cb_param_t* p) {
  switch (evento) {
    case ESP_BT_GAP_DISC_RES_EVT:            // achou um aparelho
      anotarAparelho(p);
      break;
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:  // a busca comecou ou terminou
      buscando = (p->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STARTED);
      break;
    case ESP_BT_GAP_PIN_REQ_EVT: {           // adaptador antigo: pede senha
      esp_bt_pin_code_t codigo = {};
      const uint8_t n = strlen(senha);       // vazia = recusa, e a tela pede a senha
      memcpy(codigo, senha, n);
      esp_bt_gap_pin_reply(p->pin_req.bda, n > 0, n, codigo);
      break;
    }
    case ESP_BT_GAP_CFM_REQ_EVT:             // aparelho novo: so pede confirmacao
      esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, true);
      break;
    case ESP_BT_GAP_AUTH_CMPL_EVT:
      senhaRecusada = (p->auth_cmpl.stat != ESP_BT_STATUS_SUCCESS);
      break;
    default:
      break;
  }
}

static bool ligar() {
  if (btStarted()) return true;
  if (!bt.begin("Leitor OBD", true)) return false;   // true = nos procuramos o outro

  esp_bt_gap_register_callback(aoAvisar);
  // Sem teclado: os aparelhos novos pareiam sem pedir numero
  esp_bt_io_cap_t semTeclado = ESP_BT_IO_CAP_NONE;
  esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &semTeclado, sizeof(uint8_t));
  // So nos procuramos: ninguem precisa enxergar nem chamar a placa
  esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
  return true;
}

static void pararBusca() {
  if (!buscando) return;
  esp_bt_gap_cancel_discovery();
  const uint32_t inicio = millis();
  while (buscando && millis() - inicio < 2000) delay(10);
}

// ---------------------------------------------------------------------------
// O que a tela usa
// ---------------------------------------------------------------------------
bool btIniciarBusca() {
  if (noSimulador()) {
    inicioFalso = millis();
    return true;
  }
  if (!ligar()) {
    Serial.println("ERRO: nao consegui ligar o Bluetooth");
    return false;
  }
  pararBusca();
  bt.disconnect();
  quantidade = 0;
  buscando = (esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, DURACAO_BUSCA, 0) == ESP_OK);
  return buscando;
}

bool btBuscando() {
  return noSimulador() ? falsosAchados() < NUM_FALSOS : buscando;
}

uint8_t btQuantidade() {
  return noSimulador() ? falsosAchados() : quantidade;
}

AparelhoBt btAparelho(uint8_t i) {
  if (noSimulador()) return FALSOS[i];
  portENTER_CRITICAL(&trava);
  const AparelhoBt a = lista[i];
  portEXIT_CRITICAL(&trava);
  return a;
}

// Aparelhos ja pareados ficam guardados na memoria da placa
bool btJaPareado(uint8_t i) {
  if (noSimulador()) return false;
  const AparelhoBt a = btAparelho(i);
  esp_bd_addr_t pareados[MAX_APARELHOS];
  int n = MAX_APARELHOS;
  if (esp_bt_gap_get_bond_device_list(&n, pareados) != ESP_OK) return false;
  for (int k = 0; k < n; k++) {
    if (memcmp(pareados[k], a.endereco, 6) == 0) return true;
  }
  return false;
}

ResultadoBt btParear(uint8_t i, const char* senhaDigitada) {
  AparelhoBt a = btAparelho(i);
  if (noSimulador()) {
    delay(2000);
    if (i != 0) return ResultadoBt::FALHOU;   // so o "OBDII" aceita, com a senha 1234
    falsoConectado = (strcmp(senhaDigitada, "1234") == 0);
    return falsoConectado ? ResultadoBt::CONECTADO : ResultadoBt::SENHA_RECUSADA;
  }

  pararBusca();   // o ESP32 nao conecta enquanto procura
  strlcpy(senha, senhaDigitada, sizeof(senha));
  senhaRecusada = false;
  if (bt.connect(a.endereco)) return ResultadoBt::CONECTADO;
  if (!senhaRecusada) return ResultadoBt::FALHOU;
  esp_bt_gap_remove_bond_device(a.endereco);   // esquece a senha antiga, se havia
  return ResultadoBt::SENHA_RECUSADA;
}

bool btConectado() {
  return noSimulador() ? falsoConectado : bt.connected();
}

void btEscrever(const char* texto) {
  if (noSimulador()) falsoResponder(texto);
  else bt.print(texto);
}

int btLer() {
  if (noSimulador()) return *falsoTexto ? *falsoTexto++ : -1;
  return bt.available() ? bt.read() : -1;
}

void btDesligar() {
  falsoConectado = false;
  if (noSimulador() || !btStarted()) return;
  pararBusca();
  bt.end();
  buscando = false;
  quantidade = 0;
}
