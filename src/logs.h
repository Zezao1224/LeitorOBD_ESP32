// Registros do que aconteceu com o carro: codigos de falha, temperatura fora do
// normal e perda da conexao. Ficam na memoria da placa, mesmo depois de desligar.
#pragma once
#include <Arduino.h>

void logsCarregar();       // uma vez, ao ligar a placa
void logsNovaConexao();    // vai comecar a conversa com um adaptador
void logsAtualizar();      // chamar sempre, depois de obdAtualizar(): anota o que mudou e grava
void logsErro(uint16_t codigo, bool pendente);   // codigo de falha lido do carro (obd.cpp)

void mostrarLogs();        // a tela LOGS; so volta no VOLTAR
