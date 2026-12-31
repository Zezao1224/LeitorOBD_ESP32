// Diario da placa: o que aconteceu dentro dela (Bluetooth, Wi-Fi, memoria, reinicios),
// para descobrir o motivo de um erro sem precisar do computador.
// Os codigos de falha do carro ficam em logs.cpp.
#pragma once
#include <Arduino.h>

enum NivelDiario : uint8_t { D_INFO, D_AVISO, D_ERRO };

void diarioIniciar();      // logo depois da Serial: recupera o que ficou guardado e anota por que a placa ligou
void diarioAtualizar();    // so na tarefa principal: grava os avisos e erros novos, de tempos em tempos

// Como o printf, com ate 61 letras. Vai para a Serial e para a tela DIARIO.
// Qualquer tarefa pode chamar, mas nao uma interrupcao. NUNCA anote senhas.
// Nos avisos, evite numeros que mudam sempre: textos iguais viram um so, com "x12".
void diario(NivelDiario nivel, const char* formato, ...) __attribute__((format(printf, 2, 3)));

void mostrarDiario();      // a tela DIARIO; so volta no VOLTAR
