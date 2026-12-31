// Icones dos quadrados da tela inicial: desenhos de uns 40 x 40 com centro em (x, y),
// feitos sobre um cartao (fundo COR_CARTAO).
#pragma once
#include <Arduino.h>

void iconeBluetooth(int16_t x, int16_t y);
void iconeSimulado(int16_t x, int16_t y);     // "play"
void iconeLayout(int16_t x, int16_t y);       // grade de blocos
void iconeParametros(int16_t x, int16_t y);   // controles deslizantes
void iconeTela(int16_t x, int16_t y);         // sol (brilho)
void iconeLogs(int16_t x, int16_t y);         // triangulo de alerta
