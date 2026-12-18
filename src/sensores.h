// Leitura dos sensores do carro.
//
// Por enquanto tudo e SIMULADO (a placa ainda nao chegou e nao ha carro
// ligado). Quando a leitura real existir (OBD-II, CAN ou entrada analogica),
// so a implementacao em sensores.cpp muda: o painel continua igual.
#pragma once

struct Leituras {
  float lambda;     // 1.00 = mistura ideal; < 1 rica; > 1 pobre
  float oleoC;      // temperatura do oleo em graus Celsius
  float aguaC;      // temperatura da agua (arrefecimento) em graus Celsius
  bool  simulado;   // true enquanto os valores forem de teste
};

void     sensoresIniciar();
Leituras sensoresLer();
