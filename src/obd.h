// Conversa com o carro pelo adaptador ELM327, ja conectado por Bluetooth.
// So faz consultas (modo 01 do OBD2): nao apaga nem altera nada no carro.
#pragma once

enum class EstadoObd { PREPARANDO, LENDO, SEM_CARRO, SEM_BLUETOOTH };

struct TemperaturasObd {   // em graus Celsius; NAN = o carro nao informou
  float agua;
  float ar;                // ar que entra no motor (admissao)
  float oleo;
};

void obdIniciar();         // chamar logo depois de conectar
void obdAtualizar();       // chamar sempre no loop; nunca trava esperando resposta
EstadoObd obdEstado();
TemperaturasObd obdTemperaturas();
