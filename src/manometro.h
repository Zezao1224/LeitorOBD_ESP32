// O relogio do TURBO: usado quando o quadrado dele ocupa mais de um lugar.
#pragma once
#include "tela.h"

// As sprites dos quadrados tem 16 cores: usam o numero da cor nesta paleta
enum { P_FUNDO, P_CARTAO, P_BORDA, P_ROTULO, P_BRANCO, P_APAGADO, P_ESTADO, P_AZUL, P_VERDE, P_AMARELO, P_VERMELHO };

void manometroIniciar();                 // o ponteiro vai ate o fim e volta, como ao ligar um carro
bool manometroAndar(float pressao);      // chamar sempre; true = o ponteiro se mexeu: desenhar de novo
void manometroDesenhar(TFT_eSprite& s, int16_t w, int16_t h, const char* texto, uint8_t corTexto);
