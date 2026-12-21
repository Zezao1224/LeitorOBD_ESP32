// Toque na tela. O resto do programa so precisa de toqueNovo().
#pragma once
#include <Arduino.h>

void toqueIniciar();
bool noSimulador();   // true no Wokwi, false na placa real (vale depois de toqueIniciar)

// Devolve true UMA vez por toque (so quando o dedo encosta; segurar nao repete).
// x: 0 a 319, y: 0 a 239, nas mesmas coordenadas do desenho.
bool toqueNovo(int16_t& x, int16_t& y);
