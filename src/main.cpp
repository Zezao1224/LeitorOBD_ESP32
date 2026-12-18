// Leitor OBD - ESP32-2432S028R (Cheap Yellow Display) com TFT_eSPI
//
// Ao ligar:
//   1. Animacao de abertura (abertura.cpp)
//   2. Painel com lambda, temperatura do oleo e da agua (painel.cpp)
//
// Organizacao dos arquivos:
//   main.cpp      -> liga a tela e chama as outras partes
//   abertura.cpp  -> fade e piscar das imagens de abertura
//   sensores.cpp  -> de onde vem os valores (hoje: SIMULADOS)
//   painel.cpp    -> como os valores aparecem na tela
//
// Ideia geral da biblioteca TFT_eSPI:
//   O ponto (0,0) e o canto superior esquerdo. X cresce para a direita,
//   Y cresce para baixo.

#include <Arduino.h>
#include "tela.h"
#include "abertura.h"
#include "sensores.h"
#include "painel.h"

TFT_eSPI tft = TFT_eSPI();   // a tela (usada pelos outros arquivos via tela.h)

const uint32_t ATUALIZAR_MS = 50;   // painel redesenhado 20x por segundo

void setup() {
  Serial.begin(115200);
  Serial.println("Iniciando a tela...");

  tft.init();
  tft.setRotation(1);          // 0/2 = retrato (240x320), 1/3 = paisagem (320x240)
  tft.setSwapBytes(true);      // pixels das imagens estao na ordem normal do ESP32

  mostrarAbertura();

  sensoresIniciar();
  painelIniciar();

  Serial.println("Pronto!");
}

void loop() {
  static uint32_t ultimo = 0;
  if (millis() - ultimo < ATUALIZAR_MS) return;
  ultimo = millis();

  Leituras l = sensoresLer();
  painelAtualizar(l);
}
