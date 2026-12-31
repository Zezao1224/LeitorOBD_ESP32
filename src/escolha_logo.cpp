// Tela LOGO (320 x 240), aberta pela CONFIG
//
//        Qual logo aparece ao ligar?
//  [    OBDSP2    ] [     MINHA     ]   <- a escolhida fica verde
//  [    ENVIAR IMAGEM DO CELULAR    ]
//  [             VOLTAR             ]   <- grava e sai

#include <Arduino.h>
#include "escolha_logo.h"
#include "config.h"
#include "envio.h"
#include "imagem.h"
#include "toque.h"
#include "ui.h"

static const Botao BT_GENERICA = {   4, 80, 154, 56, "OBDSP2" };
static const Botao BT_MINHA    = { 162, 80, 154, 56, "MINHA" };
static const Botao BT_ENVIAR = { 4, 146, 312, 42, "ENVIAR IMAGEM DO CELULAR" };
static const Botao BT_VOLTAR = { 4, 198, 312, 38, "VOLTAR" };

static void desenharLogos() {
  const bool minha = (config.logoInicial == LOGO_CELULAR);
  if (minha) BT_GENERICA.desenhar(COR_CARTAO, COR_ROTULO);
  else       BT_GENERICA.desenhar(COR_OK, TFT_BLACK);
  if (minha)               BT_MINHA.desenhar(COR_OK, TFT_BLACK);
  else if (imagemPixels()) BT_MINHA.desenhar(COR_CARTAO, COR_ROTULO);
  else                     BT_MINHA.desenhar(COR_FUNDO, COR_BORDA);   // ainda nao ha
}

static void desenharTelaLogo() {
  tft.fillScreen(COR_FUNDO);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(COR_ROTULO, COR_FUNDO);
  tft.drawString("Qual logo aparece ao ligar?", 160, 62, 2);
  desenharLogos();
  BT_ENVIAR.desenhar();
  BT_VOLTAR.desenhar();
}

void mostrarEscolhaLogo() {
  bool mudou = false;
  desenharTelaLogo();

  while (true) {
    delay(10);
    int16_t x, y;
    if (!toqueNovo(x, y)) continue;
    if (BT_VOLTAR.contem(x, y)) break;

    if (BT_ENVIAR.contem(x, y)) {
      if (receberImagem()) {
        config.logoInicial = LOGO_CELULAR;
        configSalvar();
        ESP.restart();         // ja mostra a imagem nova e volta sozinha para o carro
      }
      desenharTelaLogo();
      continue;
    }

    uint8_t nova = config.logoInicial;
    if (BT_GENERICA.contem(x, y)) nova = LOGO_GENERICA;
    if (BT_MINHA.contem(x, y) && imagemPixels()) nova = LOGO_CELULAR;
    if (nova == config.logoInicial) continue;
    config.logoInicial = nova;
    desenharLogos();
    mudou = true;
  }

  if (mudou) configSalvar();
}
