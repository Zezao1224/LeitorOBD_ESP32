// Leitura dos sensores do carro.
//
// Dois modos: SIMULADO (valores de teste) ou BLUETOOTH (o carro, por obd.cpp).
// NAN em um campo = sem dado; o painel mostra "--".
#pragma once
#include "conexao.h"

struct Leituras {
  float lambda;     // 1.00 = mistura ideal; < 1 rica; > 1 pobre
  float oleoC;      // temperatura do oleo em graus Celsius
  float aguaC;      // temperatura da agua (arrefecimento) em graus Celsius
  float arC;        // ar da admissao; so o carro informa
  const char* aviso;   // canto do cabecalho: "SIMULADO", "AO VIVO"...
  bool  simulado;   // true enquanto os valores forem de teste
};

void     sensoresIniciar(FonteDados fonte);
void     sensoresAtualizar();   // chamar sempre no loop: conversa com o adaptador
Leituras sensoresLer();
