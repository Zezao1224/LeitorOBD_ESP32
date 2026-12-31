// A imagem de abertura que a pessoa mandou pelo celular, guardada na placa.
// Ocupa a tela toda, ja no formato dela (RGB565, 2 bytes por pixel: 150 KB).
#pragma once
#include <Arduino.h>

static const uint16_t IMAGEM_W = 320, IMAGEM_H = 240;
static const uint32_t IMAGEM_BYTES = IMAGEM_W * IMAGEM_H * 2;

const uint16_t* imagemPixels();   // nullptr = ainda nao ha imagem

// Para trocar a imagem, nesta ordem. Os pedacos podem ter qualquer tamanho.
bool imagemComecar();             // apaga a anterior
bool imagemEscrever(const uint8_t* dados, uint32_t tamanho);
bool imagemTerminar();            // so vale se chegou inteira
uint32_t imagemRecebidos();       // bytes ate agora
