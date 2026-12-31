// Tela ENVIAR IMAGEM (320 x 240)
//
//  | ENVIAR IMAGEM                   |
//  | 1 de 2       +------------------+
//  | Aponte a     |                  |     1 de 2: QR code que entra no Wi-Fi da placa
//  | camera...    |     QR code      |     2 de 2: QR code que abre a pagina
//  |              |                  |
//  | [ VOLTAR ]   +------------------+
//
// A pagina fica na pasta site_upload_foto/ e vai junto no programa (platformio.ini).
// Quem reduz e converte a foto e a pagina, no celular: a placa so recebe o
// resultado (150 KB). O iPhone nao manda arquivos por Bluetooth para a placa.
//
// O simulador nao tem esse Wi-Fi: la as telas passam sozinhas e a imagem e de mentira.

#include <WebServer.h>
#include <WiFi.h>
#include <qrcode.h>
#include "diario.h"
#include "envio.h"
#include "imagem.h"
#include "toque.h"
#include "ui.h"

static const char* REDE = "LeitorOBD";
static const char* ENDERECO = "http://192.168.4.1";   // o ESP32 usa sempre este

// Os arquivos de site_upload_foto/, postos no programa pelo PlatformIO
extern const char INDEX_HTML[] asm("_binary_site_upload_foto_index_html_start");
extern const char ESTILO_CSS[] asm("_binary_site_upload_foto_estilo_css_start");
extern const char PAGINA_JS[]  asm("_binary_site_upload_foto_pagina_js_start");

static const Botao BT_VOLTAR = { 4, 192, 104, 44, "VOLTAR" };
static const int16_t QR_X = 112, QR_Y = 30, QR_LADO = 204;

static WebServer servidor(80);
static char senha[9];                 // nova a cada vez, para so quem ve a tela entrar
static bool gravando = false, chegou = false;

// ---------------------------------------------------------------------------
// Tela
// ---------------------------------------------------------------------------
static void desenharQr(esp_qrcode_handle_t qr) {
  const int n = esp_qrcode_get_size(qr);
  const int lado = QR_LADO / (n + 8);           // cada quadradinho; 4 de margem branca em volta
  const int margem = (QR_LADO - n * lado) / 2;
  tft.fillRect(QR_X, QR_Y, QR_LADO, QR_LADO, TFT_WHITE);
  for (int y = 0; y < n; y++) {
    for (int x = 0; x < n; x++) {
      if (esp_qrcode_get_module(qr, x, y)) {
        tft.fillRect(QR_X + margem + x * lado, QR_Y + margem + y * lado, lado, lado, TFT_BLACK);
      }
    }
  }
}

static void desenharPasso(uint8_t passo) {
  char texto[48];
  if (passo == 1) snprintf(texto, sizeof(texto), "WIFI:T:WPA;S:%s;P:%s;;", REDE, senha);
  else            strlcpy(texto, ENDERECO, sizeof(texto));
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = desenharQr;
  esp_qrcode_generate(&cfg, texto);

  // nullptr = linha vazia
  const char* const LINHAS[2][6] = {
    { "Aponte a", "camera e entre", "no Wi-Fi", nullptr, "Senha:", senha },
    { "Aponte de", "novo e abra", "a pagina", nullptr, "Ou digite:", "192.168.4.1" },
  };
  tft.fillRect(0, 26, 110, 162, COR_FUNDO);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(COR_OK, COR_FUNDO);
  tft.drawString(passo == 1 ? "1 de 2" : "2 de 2", 6, 32, 4);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  for (uint8_t i = 0; i < 6; i++) {
    if (LINHAS[passo - 1][i]) tft.drawString(LINHAS[passo - 1][i], 6, 66 + i * 19, 2);
  }
}

static void mensagem(const char* texto, uint16_t cor) {
  tft.fillRect(0, 24, tft.width(), 216, COR_FUNDO);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(cor, COR_FUNDO);
  tft.drawString(texto, 160, 100, 4);
}

static void desenharProgresso() {
  tft.drawRoundRect(40, 130, 240, 16, 4, COR_BORDA);
  tft.fillRect(42, 132, 236 * imagemRecebidos() / IMAGEM_BYTES, 12, COR_OK);
}

// ---------------------------------------------------------------------------
// Recebimento
// ---------------------------------------------------------------------------
static void comecar() {
  mensagem("Recebendo...", TFT_WHITE);
  desenharProgresso();
  gravando = imagemComecar();
}

static void receberPedaco() {   // chamada varias vezes durante o envio
  HTTPUpload& envio = servidor.upload();
  if (envio.status == UPLOAD_FILE_START) comecar();
  else if (envio.status == UPLOAD_FILE_WRITE && gravando) {
    gravando = imagemEscrever(envio.buf, envio.currentSize);
    desenharProgresso();
  } else if (envio.status == UPLOAD_FILE_END && gravando) {
    chegou = imagemTerminar();
  }
}

static void responder() {
  servidor.send(chegou ? 200 : 500, "text/plain", chegou ? "ok" : "erro");
}

// Simulador: listras coloridas, pelo mesmo caminho da imagem de verdade
static void imagemFalsa() {
  comecar();
  uint16_t linha[IMAGEM_W];
  for (uint16_t y = 0; y < IMAGEM_H && gravando; y++) {
    for (uint16_t x = 0; x < IMAGEM_W; x++) linha[x] = tft.color565(x * 255 / IMAGEM_W, y, ((x + y) / 20 % 2) * 200);
    gravando = imagemEscrever((const uint8_t*)linha, sizeof(linha));
    if (y % 8 == 0) desenharProgresso();
  }
  chegou = gravando && imagemTerminar();
}

// ---------------------------------------------------------------------------
static bool ligarWifi() {
  WiFi.persistent(false);             // nao guarda a rede na placa
  if (!WiFi.mode(WIFI_AP)) return false;
  snprintf(senha, sizeof(senha), "%08u", (unsigned)(esp_random() % 100000000));
  if (!WiFi.softAP(REDE, senha, 1, 0, 1)) return false;   // canal 1, visivel, um celular por vez

  servidor.on("/", HTTP_GET, [] { servidor.send_P(200, "text/html", INDEX_HTML); });
  servidor.on("/estilo.css", HTTP_GET, [] { servidor.send_P(200, "text/css", ESTILO_CSS); });
  servidor.on("/pagina.js", HTTP_GET, [] { servidor.send_P(200, "text/javascript", PAGINA_JS); });
  servidor.on("/imagem", HTTP_POST, responder, receberPedaco);
  servidor.begin();
  return true;
}

static void desligarWifi() {
  servidor.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
}

bool receberImagem() {
  gravando = chegou = false;
  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_WHITE, COR_FUNDO);
  tft.drawString("ENVIAR IMAGEM", 8, 4, 2);
  tft.drawFastHLine(0, 23, tft.width(), COR_BORDA);

  const bool simulador = noSimulador();
  if (simulador) strcpy(senha, "12345678");
  const bool ligou = simulador || ligarWifi();
  if (ligou) diario(D_INFO, "Wi-Fi ligado, RAM livre %u KB", (unsigned)ESP.getFreeHeap() / 1024);
  else       diario(D_ERRO, "Wi-Fi nao ligou, RAM livre %u KB", (unsigned)ESP.getFreeHeap() / 1024);
  if (!ligou) mensagem("Wi-Fi falhou", COR_ALERTA);
  BT_VOLTAR.desenhar();

  const uint32_t inicio = millis();
  uint8_t naTela = 0;                 // passo desenhado; 0 = nenhum
  while (!chegou) {
    delay(5);
    int16_t x, y;
    if (toqueNovo(x, y) && BT_VOLTAR.contem(x, y)) break;
    if (!ligou) continue;

    const bool celularEntrou = simulador ? millis() - inicio > 4000 : WiFi.softAPgetStationNum() > 0;
    const uint8_t passo = celularEntrou ? 2 : 1;
    if (passo != naTela) {
      if (passo == 2) diario(D_INFO, "Celular entrou no Wi-Fi");
      else if (naTela) diario(D_INFO, "Celular saiu do Wi-Fi");
      desenharPasso(passo);
      naTela = passo;
    }

    const uint32_t antes = imagemRecebidos();
    if (!simulador) servidor.handleClient();
    else if (millis() - inicio > 8000) imagemFalsa();

    if (!chegou && imagemRecebidos() != antes) {   // parou no meio: a pessoa pode tentar de novo
      diario(D_AVISO, "Imagem incompleta: chegaram %u de %u KB", (unsigned)imagemRecebidos() / 1024,
             (unsigned)IMAGEM_BYTES / 1024);
      mensagem("Nao chegou inteira", COR_ALERTA);
      delay(2000);
      tft.fillRect(0, 24, tft.width(), 216, COR_FUNDO);
      BT_VOLTAR.desenhar();
      naTela = 0;
    }
  }

  if (chegou) {
    diario(D_INFO, "Imagem recebida e gravada");
    mensagem("Imagem salva!", COR_OK);
    delay(2000);                      // da tempo de a pagina receber a resposta
  }
  if (!simulador && ligou) desligarWifi();
  return chegou;
}
