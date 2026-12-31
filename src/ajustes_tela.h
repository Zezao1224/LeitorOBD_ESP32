// Ajustes da propria tela: brilho, saturacao e inversao das cores.
#pragma once
#include <stdint.h>

void ajustesTelaCarregar();   // le da memoria e aplica; chamar depois de tft.init() e toqueIniciar()
void mostrarAjustesTela();    // so volta quando tocar em VOLTAR

// Aplica a saturacao em uma cor RGB565. As COR_* de ui.h ja vem ajustadas.
uint16_t corAjustada(uint16_t cor);
