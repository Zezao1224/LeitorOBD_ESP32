// Bluetooth: procura aparelhos por perto e pareia com o escolhido.
// A senha e pedida na tela (conexao.cpp) na primeira vez; depois a placa lembra.
// O simulador (Wokwi) nao tem Bluetooth; la a lista e de mentira.
#pragma once
#include <Arduino.h>

struct AparelhoBt {
  char    nome[25];       // vazio se o aparelho ainda nao disse o nome
  uint8_t endereco[6];
  int8_t  sinal;          // em dBm: -40 = perto, -90 = longe
};

static const uint8_t MAX_APARELHOS = 12;
static const uint8_t MAX_SENHA = 8;      // digitos

enum class ResultadoBt { CONECTANDO, CONECTADO, SENHA_RECUSADA, FALHOU };

bool btIniciarBusca();               // liga o Bluetooth e comeca a procurar (~13 s)
bool btBuscando();
uint8_t btQuantidade();              // aparelhos achados ate agora
AparelhoBt btAparelho(uint8_t i);    // copia do aparelho i
bool btJaPareado(uint8_t i);         // a placa ja sabe a senha deste aparelho?
bool btEsquecer(uint8_t i);          // apaga o pareamento; true se apagou mesmo

// Pareia e conecta sem travar a tela: chame btConectar() uma vez e depois
// btResultado() ate ele deixar de ser CONECTANDO (tambem depois de btCancelar)
void btConectar(uint8_t i, const char* senha);
ResultadoBt btResultado();
void btCancelar();

// O ultimo adaptador que conectou fica guardado, e a placa volta a ele sozinha
void btCarregar();                   // uma vez, ao ligar a placa
bool btTemGuardado();
void btManterConectado();            // chamar sempre: se nao esta conectado, tenta de novo
bool btReconectando();               // no meio de uma dessas tentativas?

// Depois de conectado: conversa com o adaptador (usado por obd.cpp)
bool btConectado();
void btEscrever(const char* texto);
int  btLer();                        // proximo caractere, ou -1 se nao chegou nada

void btDesligar();                   // desconecta e devolve a memoria
