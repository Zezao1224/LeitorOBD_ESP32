// Leitura dos sensores do carro.
//
// Dois modos: SIMULADO (valores de teste) ou BLUETOOTH (o carro, por obd.cpp).
// NAN em um campo = sem dado; o painel mostra "--".
#pragma once
#include <math.h>
#include "conexao.h"

struct Leituras {
  float lambda     = NAN;   // 1.00 = mistura ideal; < 1 rica; > 1 pobre
  float oleoC      = NAN;   // temperatura do oleo
  float aguaC      = NAN;   // temperatura da agua (arrefecimento)
  float arC        = NAN;   // ar da admissao
  float rotacao    = NAN;   // RPM
  float velocidade = NAN;   // km/h
  float carga      = NAN;   // esforco do motor, em %
  float borboleta  = NAN;   // abertura, em %
  float coletor    = NAN;   // pressao no coletor de admissao, em kPa
  float turbo      = NAN;   // coletor menos o ar de fora, em kg/cm2; negativo = vacuo
  bool  temTurbo   = false; // ja passou da pressao do ar de fora: o carro e turbo
  float avanco     = NAN;   // avanco da ignicao, em graus
  float sondaV     = NAN;   // sonda antes do catalisador, em volts
  float tensao     = NAN;   // bateria, em volts
  float correcaoCurta = NAN;   // combustivel a mais (+) ou a menos (-) neste momento, em %
  float correcaoLonga = NAN;   // o mesmo, na media que o carro aprendeu, em %
  float tanque     = NAN;   // nivel de combustivel, em %
  float lambdaAlvo = NAN;   // o lambda que o carro quer ter agora
  float foraC      = NAN;   // temperatura do lado de fora
  float catalisadorC = NAN; // temperatura do catalisador
  float pedal      = NAN;   // pedal do acelerador, em %
  float consumo    = NAN;   // litros por hora
  const char* aviso = "";   // canto do cabecalho: "SIMULADO", "AO VIVO"...
  bool  simulado    = false;   // true enquanto os valores forem de teste
};

void     sensoresIniciar(FonteDados fonte);
void     sensoresAtualizar();   // chamar sempre no loop: conversa com o adaptador
Leituras sensoresLer();
