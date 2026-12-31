// Conversa com o carro pelo adaptador ELM327, ja conectado por Bluetooth.
// So faz consultas (modos 01, 03 e 07 do OBD2): nao apaga nem altera nada no carro.
#pragma once

enum class EstadoObd { PREPARANDO, LENDO, SEM_CARRO, SEM_BLUETOOTH };

enum DadoObd {
  OBD_ROTACAO, OBD_VELOCIDADE, OBD_SONDA, OBD_COLETOR,   // os rapidos
  OBD_AGUA, OBD_AR, OBD_OLEO, OBD_CARGA, OBD_BORBOLETA, OBD_AVANCO, OBD_TENSAO,
  OBD_CORRECAO_CURTA, OBD_CORRECAO_LONGA, OBD_TANQUE, OBD_LAMBDA_ALVO,
  OBD_FORA, OBD_CATALISADOR, OBD_PEDAL, OBD_CONSUMO, OBD_AR_FORA_KPA,
  NUM_DADOS_OBD
};

void obdIniciar();         // chamar logo depois de conectar
void obdAtualizar();       // chamar sempre no loop; nunca trava esperando resposta
EstadoObd obdEstado();
float obdValor(DadoObd dado);   // NAN = o carro nao informou (unidades em sensores.h)
