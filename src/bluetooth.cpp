// Os adaptadores OBD2 comuns (ELM327) usam o Bluetooth "classico", modo serial.
// Aparelhos so com Bluetooth Low Energy (BLE) nao aparecem nesta busca.
//
// A biblioteca BluetoothSerial cuida da conexao. A busca e o pareamento
// chegam por avisos ("eventos") do ESP32, tratados em aoAvisar().

#include <BluetoothSerial.h>
#include <Preferences.h>
#include <esp_gap_bt_api.h>
#include "bluetooth.h"
#include "diario.h"
#include "toque.h"

static const uint8_t DURACAO_BUSCA = 10;               // x 1,28 s
static const uint32_t LIMITE_CONEXAO_MS = 20000;       // depois disso, desliga o Bluetooth

static BluetoothSerial bt;
static AparelhoBt lista[MAX_APARELHOS];
static volatile uint8_t quantidade = 0;
static volatile bool buscando = false;
static volatile bool senhaRecusada = false;
static volatile bool esquecendo = false;
static char senha[MAX_SENHA + 1] = "";   // a que a pessoa digitou
static portMUX_TYPE trava = portMUX_INITIALIZER_UNLOCKED;   // a lista e usada por duas tarefas

// Conexao em andamento. bt.connect() trava, entao roda em uma tarefa so dela.
static TaskHandle_t tarefa = nullptr;
static uint8_t alvo[6];                  // endereco do aparelho
static uint32_t inicioConexao = 0;
static volatile bool tentando = false;   // o ESP32 ainda esta mexendo com o aparelho
static volatile bool terminou = false;   // bt.connect() ja voltou
static volatile bool cancelado = false;

// O ultimo adaptador que conectou (so zeros = nenhum)
static const char* PASTA = "bluetooth";  // na memoria da placa
static const uint32_t PAUSA_RECONEXAO_MS = 3000;
static uint8_t guardado[6] = {};
static bool reconectando = false;        // tentativa sozinha, sem a pessoa pedir

// ---------------------------------------------------------------------------
// Textos para o diario
// ---------------------------------------------------------------------------
static char nomeAlvo[25] = "";           // o aparelho da conexao em andamento

static unsigned ramLivreKB() { return ESP.getFreeHeap() / 1024; }

// Sem nome, vale o final do endereco
static void nomear(char (&destino)[25], const char* nome, const uint8_t* endereco) {
  if (nome[0]) strlcpy(destino, nome, sizeof(destino));
  else snprintf(destino, sizeof(destino), "aparelho %02X:%02X", endereco[4], endereco[5]);
}

// Os codigos estao em esp_bt_defs.h. 0x1xx = veio do radio (HCI).
static const char* motivo(esp_bt_status_t codigo) {
  switch (codigo) {
    case ESP_BT_STATUS_RMT_DEV_DOWN:
    case ESP_BT_STATUS_HCI_PAGE_TIMEOUT:           return "aparelho longe ou desligado";
    case ESP_BT_STATUS_AUTH_FAILURE:               return "senha errada ou recusada";
    case ESP_BT_STATUS_HCI_AUTH_FAILURE:           return "senha errada";
    case ESP_BT_STATUS_HCI_KEY_MISSING:            return "o aparelho esqueceu a placa";
    case ESP_BT_STATUS_AUTH_REJECTED:
    case ESP_BT_STATUS_HCI_PAIRING_NOT_ALLOWED:    return "pareamento nao permitido";
    case ESP_BT_STATUS_HCI_REPEATED_ATTEMPTS:      return "tentativas demais, espere";
    case ESP_BT_STATUS_HCI_CONNECTION_TOUT:        return "sinal perdido";
    case ESP_BT_STATUS_TIMEOUT:
    case ESP_BT_STATUS_HCI_HOST_TIMEOUT:
    case ESP_BT_STATUS_HCI_LMP_RESPONSE_TIMEOUT:   return "o aparelho demorou demais";
    case ESP_BT_STATUS_HCI_PEER_USER:              return "o aparelho encerrou";
    case ESP_BT_STATUS_HCI_PEER_POWER_OFF:         return "o aparelho foi desligado";
    case ESP_BT_STATUS_HCI_MAX_NUM_OF_CONNECTIONS:
    case ESP_BT_STATUS_HCI_HOST_REJECT_RESOURCES:
    case ESP_BT_STATUS_HCI_PEER_LOW_RESOURCES:     return "ocupado com outro aparelho?";
    case ESP_BT_STATUS_HCI_HOST_REJECT_SECURITY:
    case ESP_BT_STATUS_HCI_HOST_REJECT_DEVICE:     return "o aparelho recusou a placa";
    case ESP_BT_STATUS_HCI_CONNECTION_EXISTS:      return "ja havia uma conexao";
    case ESP_BT_STATUS_BUSY:
    case ESP_BT_STATUS_HCI_CONTROLLER_BUSY:        return "Bluetooth ocupado";
    case ESP_BT_STATUS_NOMEM:
    case ESP_BT_STATUS_HCI_MEMORY_FULL:            return "faltou memoria";
    default:                                       return "motivo nao informado";
  }
}

// Os codigos estao em esp_spp_api.h
static const char* motivoSerial(esp_spp_status_t codigo) {
  switch (codigo) {
    case ESP_SPP_BUSY:          return "ocupado";
    case ESP_SPP_NO_RESOURCE:   return "faltou memoria";
    case ESP_SPP_NO_CONNECTION: return "a conexao ja tinha caido";
    case ESP_SPP_NO_SERVER:     return "o aparelho nao oferece";
    default:                    return "falha geral";
  }
}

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

// So o "OBDII" (o primeiro) conecta, com a senha 1234; depois fica pareado
static uint8_t falsoAlvo = 0;
static bool falsoPareado = false;

// Adaptador de mentira: a agua esquenta 1 C por segundo, de 25 ate 90, e o motor
// acelera e alivia a cada ~12 s. Sem oleo, como no Honda Fit.
// Tem falhas guardadas: P0171 e P0420 confirmadas, P0301 pendente.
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
  else if (!strcmp(pergunta, "0133")) valor = 100;
  else if (!strcmp(pergunta, "0146")) valor = 40 + 24;

  if (valor >= 0) {
    snprintf(falsaResposta, sizeof(falsaResposta), "41%s%02X\r>", pergunta + 2, valor);
  } else if (!strcmp(pergunta, "010C")) {
    snprintf(falsaResposta, sizeof(falsaResposta), "410C%04X\r>", (int)(4 * (1000 + 2400 * pe)));
  } else if (!strcmp(pergunta, "0114")) {                    // rica e pobre, uma vez por segundo
    snprintf(falsaResposta, sizeof(falsaResposta), "4114%02X80\r>", segundos % 2 ? 150 : 30);
  } else if (!strcmp(pergunta, "ATDPN")) {                   // protocolo 6 = CAN
    strcpy(falsaResposta, "A6\r>");
  } else if (!strcmp(pergunta, "03")) {
    strcpy(falsaResposta, "430201710420\r>");
  } else if (!strcmp(pergunta, "07")) {
    strcpy(falsaResposta, "47010301\r>");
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
      if (buscando) diario(D_INFO, "Busca Bluetooth comecou");
      else          diario(D_INFO, "Busca terminou: %d aparelho(s)", quantidade);
      break;
    case ESP_BT_GAP_PIN_REQ_EVT: {           // adaptador antigo: pede senha
      esp_bt_pin_code_t codigo = {};
      const uint8_t n = strlen(senha);       // vazia = recusa, e a tela pede a senha
      memcpy(codigo, senha, n);
      esp_bt_gap_pin_reply(p->pin_req.bda, n > 0, n, codigo);
      if (n) diario(D_INFO, "O aparelho pediu a senha: enviada");
      else   diario(D_AVISO, "O aparelho pediu a senha e a placa nao tem");
      break;
    }
    case ESP_BT_GAP_CFM_REQ_EVT:             // aparelho novo: so pede confirmacao
      esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, true);
      diario(D_INFO, "O aparelho pediu confirmacao: aceita");
      break;
    case ESP_BT_GAP_AUTH_CMPL_EVT:
      senhaRecusada = (p->auth_cmpl.stat != ESP_BT_STATUS_SUCCESS);
      if (senhaRecusada) diario(D_AVISO, "Autenticacao falhou: %s (0x%X)", motivo(p->auth_cmpl.stat), p->auth_cmpl.stat);
      else               diario(D_INFO, "Autenticacao aceita");
      break;
    case ESP_BT_GAP_ACL_CONN_CMPL_STAT_EVT: {     // o radio achou o aparelho, ou nao
      const esp_bt_status_t s = p->acl_conn_cmpl_stat.stat;
      if (s == ESP_BT_STATUS_SUCCESS || s == ESP_BT_STATUS_HCI_SUCCESS) diario(D_INFO, "O aparelho atendeu");
      else diario(D_AVISO, "Sem ligacao: %s (0x%X)", motivo(s), s);
      break;
    }
    case ESP_BT_GAP_ACL_DISCONN_CMPL_STAT_EVT: {
      const esp_bt_status_t s = p->acl_disconn_cmpl_stat.reason;
      if (s == ESP_BT_STATUS_HCI_CONN_CAUSE_LOCAL_HOST) diario(D_INFO, "Ligacao encerrada pela placa");
      else diario(D_AVISO, "Ligacao encerrada: %s (0x%X)", motivo(s), s);
      break;
    }
    case ESP_BT_GAP_REMOVE_BOND_DEV_COMPLETE_EVT:
      esquecendo = false;
      break;
    default:
      break;
  }
}

// Avisos da conexao; a BluetoothSerial trata cada um antes de nos.
// Servem para saber quando a tentativa acabou de verdade.
static void aoAvisarConexao(esp_spp_cb_event_t evento, esp_spp_cb_param_t* p) {
  switch (evento) {
    case ESP_SPP_DISCOVERY_COMP_EVT:   // se achou o servico, a biblioteca ja pediu a conexao
      if (p->disc_comp.status != ESP_SPP_SUCCESS) {
        diario(D_AVISO, "Servico serial nao achado: %s (%d)", motivoSerial(p->disc_comp.status), p->disc_comp.status);
      } else if (p->disc_comp.scn_num == 0) {
        diario(D_AVISO, "Sem servico serial: nao parece um adaptador OBD2");
      }
      if (p->disc_comp.status != ESP_SPP_SUCCESS || bt.isClosed()) tentando = false;
      break;
    case ESP_SPP_CL_INIT_EVT:
      if (p->cl_init.status != ESP_SPP_SUCCESS) {
        diario(D_AVISO, "Conexao serial falhou: %s (%d)", motivoSerial(p->cl_init.status), p->cl_init.status);
        tentando = false;
      }
      break;
    case ESP_SPP_OPEN_EVT:
      if (cancelado) esp_spp_disconnect(p->open.handle);   // acaba no CLOSE_EVT
      else tentando = false;
      break;
    case ESP_SPP_CLOSE_EVT:              // async = nao foi a placa que fechou
      if (!p->close.async)  diario(D_INFO, "Conexao fechada pela placa");
      else if (tentando)    diario(D_AVISO, "O aparelho fechou a conexao antes de completar");
      else                  diario(D_AVISO, "A conexao caiu");
      tentando = false;
      break;
    default:
      break;
  }
}

static void tarefaConectar(void*) {
  bt.connect(alvo);
  terminou = true;
  vTaskSuspend(nullptr);   // quem apaga a tarefa e btResultado()
}

static bool ligar() {
  if (btStarted()) return true;
  if (!bt.begin("Leitor OBD", true)) {   // true = nos procuramos o outro
    diario(D_ERRO, "Bluetooth nao ligou, RAM livre %u KB", ramLivreKB());
    return false;
  }

  esp_bt_gap_register_callback(aoAvisar);
  bt.register_callback(aoAvisarConexao);
  // Sem teclado: os aparelhos novos pareiam sem pedir numero
  esp_bt_io_cap_t semTeclado = ESP_BT_IO_CAP_NONE;
  esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &semTeclado, sizeof(uint8_t));
  // So nos procuramos: ninguem precisa enxergar nem chamar a placa
  esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
  diario(D_INFO, "Bluetooth ligado, RAM livre %u KB", ramLivreKB());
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
    buscando = true;
    diario(D_INFO, "Busca Bluetooth comecou (simulada)");
    return true;
  }
  if (!ligar()) return false;
  pararBusca();
  bt.disconnect();
  quantidade = 0;
  buscando = (esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, DURACAO_BUSCA, 0) == ESP_OK);
  if (!buscando) diario(D_ERRO, "A busca Bluetooth nao comecou");
  return buscando;
}

bool btBuscando() {
  if (noSimulador() && buscando && falsosAchados() == NUM_FALSOS) {
    buscando = false;
    diario(D_INFO, "Busca terminou: %d aparelho(s)", NUM_FALSOS);
  }
  return buscando;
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
  if (noSimulador()) return i == 0 && falsoPareado;
  const AparelhoBt a = btAparelho(i);
  esp_bd_addr_t pareados[MAX_APARELHOS];
  int n = MAX_APARELHOS;
  if (esp_bt_gap_get_bond_device_list(&n, pareados) != ESP_OK) return false;
  for (int k = 0; k < n; k++) {
    if (memcmp(pareados[k], a.endereco, 6) == 0) return true;
  }
  return false;
}

static const uint8_t NENHUM[6] = {};

static void guardar(const uint8_t* endereco) {
  if (memcmp(guardado, endereco, sizeof(guardado)) == 0) return;   // ja e ele: poupa a memoria
  memcpy(guardado, endereco, sizeof(guardado));
  Preferences p;
  p.begin(PASTA);
  if (p.putBytes("adaptador", guardado, sizeof(guardado)) != sizeof(guardado)) {
    diario(D_ERRO, "Nao consegui guardar o adaptador na memoria");
  }
  p.end();
}

static bool esquecer(uint8_t i) {
  if (noSimulador()) {
    falsoPareado = false;
    guardar(NENHUM);
    return true;
  }
  AparelhoBt a = btAparelho(i);
  esquecendo = true;
  if (esp_bt_gap_remove_bond_device(a.endereco) != ESP_OK) return false;
  const uint32_t inicio = millis();
  while (esquecendo && millis() - inicio < 3000) delay(10);
  if (btJaPareado(i)) return false;   // vale o que ficou guardado, nao o que foi pedido
  if (memcmp(guardado, a.endereco, sizeof(guardado)) == 0) guardar(NENHUM);
  return true;
}

bool btEsquecer(uint8_t i) {
  const AparelhoBt a = btAparelho(i);
  char nome[25];
  nomear(nome, a.nome, a.endereco);
  const bool ok = esquecer(i);
  diario(ok ? D_INFO : D_AVISO, ok ? "Esqueceu a senha de %s" : "Nao conseguiu esquecer %s", nome);
  return ok;
}

// Comeca a conexao com o endereco que esta em "alvo"
static void comecarConexao(const char* nome) {
  nomear(nomeAlvo, nome, alvo);
  diario(D_INFO, reconectando ? "Voltando sozinha a %s" : "Conectando em %s", nomeAlvo);
  cancelado = false;
  inicioConexao = millis();
  if (noSimulador()) return;

  pararBusca();   // o ESP32 nao conecta enquanto procura
  senhaRecusada = false;
  terminou = false;
  tentando = true;
  if (xTaskCreate(tarefaConectar, "conectar", 4096, nullptr, 1, &tarefa) != pdPASS) {
    diario(D_ERRO, "Sem RAM para tentar conectar");
    tarefa = nullptr;        // faltou memoria
    tentando = false;
    terminou = true;
  }
}

void btConectar(uint8_t i, const char* senhaDigitada) {
  strlcpy(senha, senhaDigitada, sizeof(senha));
  falsoAlvo = i;
  const AparelhoBt a = btAparelho(i);
  memcpy(alvo, a.endereco, sizeof(alvo));
  comecarConexao(a.nome);
}

void btCancelar() {
  diario(D_INFO, "Tentativa cancelada");
  cancelado = true;
}

static void desligar() {
  falsoConectado = false;
  if (noSimulador() || !btStarted()) return;
  pararBusca();
  bt.end();
  tentando = false;
  buscando = false;
  quantidade = 0;
  diario(D_INFO, "Bluetooth desligado, RAM livre %u KB", ramLivreKB());
}

// Fim de uma tentativa: anota e devolve o resultado
static ResultadoBt acabou(ResultadoBt r) {
  if (r == ResultadoBt::CONECTADO)           diario(D_INFO, "Conectou em %s, RAM livre %u KB", nomeAlvo, ramLivreKB());
  else if (r == ResultadoBt::SENHA_RECUSADA) diario(D_AVISO, "Senha recusada por %s", nomeAlvo);
  else if (!cancelado)                       diario(D_AVISO, "Nao conectou em %s", nomeAlvo);
  return r;
}

// Simulador: a falha passa pelo mesmo caminho dos avisos de verdade
static ResultadoBt falsoResultado() {
  esp_bt_gap_cb_param_t p = {};
  if (cancelado) return acabou(ResultadoBt::FALHOU);
  if (falsoAlvo != 0) {
    p.acl_conn_cmpl_stat.stat = ESP_BT_STATUS_HCI_PAGE_TIMEOUT;
    aoAvisar(ESP_BT_GAP_ACL_CONN_CMPL_STAT_EVT, &p);
    return acabou(ResultadoBt::FALHOU);
  }
  if (!falsoPareado && strcmp(senha, "1234") != 0) {
    p.auth_cmpl.stat = ESP_BT_STATUS_AUTH_FAILURE;
    aoAvisar(ESP_BT_GAP_AUTH_CMPL_EVT, &p);
    return acabou(ResultadoBt::SENHA_RECUSADA);
  }
  falsoPareado = falsoConectado = true;
  guardar(alvo);
  return acabou(ResultadoBt::CONECTADO);
}

ResultadoBt btResultado() {
  const uint32_t passou = millis() - inicioConexao;
  if (noSimulador()) return passou < 2000 ? ResultadoBt::CONECTANDO : falsoResultado();

  if (!terminou) {
    // A tentativa ja acabou mas bt.connect() segue esperando (ate 10 s): acorda ele
    if (!tentando) xTaskAbortDelay(tarefa);
    return ResultadoBt::CONECTANDO;
  }
  if (tentando) {            // bt.connect() desistiu antes do ESP32
    if (!cancelado) diario(D_AVISO, "Tempo esgotado: %s nao respondeu", nomeAlvo);
    cancelado = true;        // se ainda conectar, aoAvisarConexao() derruba
    if (passou < LIMITE_CONEXAO_MS) return ResultadoBt::CONECTANDO;
  }

  if (tarefa) vTaskDelete(tarefa);   // ja parada, sem segurar nada
  tarefa = nullptr;
  if (tentando) {            // nao acabou nunca: a proxima busca liga tudo de novo
    diario(D_ERRO, "O Bluetooth nao largou a tentativa: desligando");
    desligar();
    return acabou(ResultadoBt::FALHOU);
  }
  if (bt.connected()) {
    guardar(alvo);
    return acabou(ResultadoBt::CONECTADO);
  }
  if (!senhaRecusada) return acabou(ResultadoBt::FALHOU);
  // Esquece a senha antiga, se havia. Sozinha a placa nunca esquece: so com a pessoa na tela.
  if (!reconectando) esp_bt_gap_remove_bond_device(alvo);
  return acabou(ResultadoBt::SENHA_RECUSADA);
}

// ---------------------------------------------------------------------------
// Voltar sozinha ao ultimo adaptador
// ---------------------------------------------------------------------------
void btCarregar() {
  Preferences p;
  p.begin(PASTA);
  if (p.isKey("adaptador")) p.getBytes("adaptador", guardado, sizeof(guardado));
  p.end();
  falsoPareado = btTemGuardado();   // so o simulador usa
}

bool btTemGuardado() { return memcmp(guardado, NENHUM, sizeof(guardado)) != 0; }

bool btReconectando() { return reconectando; }

void btManterConectado() {
  static uint32_t acabouEm = 0;
  if (reconectando) {
    if (btResultado() == ResultadoBt::CONECTANDO) return;
    reconectando = false;
    acabouEm = millis();
    return;
  }
  if (btConectado() || !btTemGuardado()) return;
  if (acabouEm && millis() - acabouEm < PAUSA_RECONEXAO_MS) return;
  if (!noSimulador() && !ligar()) {
    acabouEm = millis();
    return;
  }
  memcpy(alvo, guardado, sizeof(alvo));
  falsoAlvo = 0;
  reconectando = true;
  comecarConexao("");
}

bool btConectado() {
  if (noSimulador()) return falsoConectado;
  // Com o Bluetooth desligado, bt.connected() trava e reinicia a placa
  return btStarted() && bt.connected();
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
  if (reconectando) {        // nao da para desligar no meio de uma tentativa
    btCancelar();
    while (btResultado() == ResultadoBt::CONECTANDO) delay(10);
    reconectando = false;
  }
  desligar();
}
