// No modo BLUETOOTH os valores vem do carro (obd.cpp).
//
// Leituras SIMULADAS, com comportamento parecido com o de um carro real:
//
//  - Agua: motor frio (25 C) esquentando ate ~90 C, depois oscila pouco.
//  - Oleo: esquenta mais devagar que a agua e, ja quente, sobe e desce
//          (chega a entrar na faixa de atencao, para testar as cores).
//  - Lambda: em marcha lenta/cruzeiro oscila em volta de 1.00 (malha fechada).
//            A cada 12 s simula uma acelerada (mistura rica) seguida de um
//            corte de combustivel na desaceleracao (mistura pobre).
//  - Os demais seguem o pe no acelerador nesse mesmo ciclo de 12 s.

#include <Arduino.h>
#include "bluetooth.h"
#include "logs.h"
#include "obd.h"
#include "sensores.h"
#include "toque.h"

static FonteDados fonteAtual = FonteDados::SIMULADO;
static uint32_t inicioMs = 0;
static float lambdaFiltrado = 1.0f;
static float acelerador = 0.15f;        // 0 = pe fora, 1 = pe no fundo
static float rotacaoFiltrada = 2000.0f;
static bool temTurbo = false;

static const float AR_KPA = 101.3f;     // ao nivel do mar, para carro que nao informa o ar de fora
static const float TURBO_MINIMO = 0.15f;   // em kg/cm2; motor sem turbo nao chega nisso

// Ruido pequeno, para os numeros nao ficarem "perfeitos demais"
static float ruido(float amplitude) {
  return amplitude * ((random(-1000, 1001)) / 1000.0f);
}

void sensoresIniciar(FonteDados fonte) {
  fonteAtual = fonte;
  if (fonte == FonteDados::BLUETOOTH) {
    btManterConectado();   // ja liga o Bluetooth, antes de o painel ocupar a memoria
    obdIniciar();
    logsNovaConexao();
  }
  temTurbo = false;      // pode ser outro carro
  inicioMs = millis();
}

void sensoresAtualizar() {
  if (fonteAtual != FonteDados::BLUETOOTH) return;   // valor de teste nao vai para os logs
  btManterConectado();
  obdAtualizar();
  logsAtualizar();
}

static const char* avisoObd() {
  switch (obdEstado()) {
    case EstadoObd::LENDO:         return noSimulador() ? "DADOS FALSOS" : "AO VIVO";   // la o adaptador e de mentira
    case EstadoObd::SEM_CARRO:     return "SEM CARRO";
    case EstadoObd::SEM_BLUETOOTH: return "CONECTANDO";   // a placa fica tentando sozinha
    default:                       return "PREPARANDO";
  }
}

// O mesmo valor de um manometro de turbo: 0 = ar de fora, 1 kg/cm2 = 98,07 kPa acima dele
static void calcularTurbo(Leituras& l, float arKpa) {
  l.turbo = (l.coletor - (isnan(arKpa) ? AR_KPA : arKpa)) / 98.07f;   // sem o coletor, continua NAN
  if (l.turbo > TURBO_MINIMO) temTurbo = true;
  l.temTurbo = temTurbo;
}

static Leituras lerCarro() {
  Leituras l;
  l.lambda = NAN;      // o Fit nao informa o lambda, so rica/pobre
  l.oleoC = obdValor(OBD_OLEO);
  l.aguaC = obdValor(OBD_AGUA);
  l.arC = obdValor(OBD_AR);
  l.rotacao = obdValor(OBD_ROTACAO);
  l.velocidade = obdValor(OBD_VELOCIDADE);
  l.carga = obdValor(OBD_CARGA);
  l.borboleta = obdValor(OBD_BORBOLETA);
  l.coletor = obdValor(OBD_COLETOR);
  calcularTurbo(l, obdValor(OBD_AR_FORA_KPA));
  l.avanco = obdValor(OBD_AVANCO);
  l.sondaV = obdValor(OBD_SONDA);
  l.tensao = obdValor(OBD_TENSAO);
  l.correcaoCurta = obdValor(OBD_CORRECAO_CURTA);
  l.correcaoLonga = obdValor(OBD_CORRECAO_LONGA);
  l.tanque = obdValor(OBD_TANQUE);
  l.lambdaAlvo = obdValor(OBD_LAMBDA_ALVO);
  l.foraC = obdValor(OBD_FORA);
  l.catalisadorC = obdValor(OBD_CATALISADOR);
  l.pedal = obdValor(OBD_PEDAL);
  l.consumo = obdValor(OBD_CONSUMO);
  l.aviso = avisoObd();
  l.simulado = false;
  return l;
}

Leituras sensoresLer() {
  if (fonteAtual == FonteDados::BLUETOOTH) return lerCarro();

  const float t = (millis() - inicioMs) / 1000.0f;   // segundos desde que ligou

  Leituras l;
  l.simulado = true;
  l.aviso = "SIMULADO";
  l.arC = 40.0f + 5.0f * sinf(t / 20.0f) + ruido(0.2f);

  // --- Agua: aquecimento exponencial ate 90 C ---
  l.aguaC = 90.0f - 65.0f * expf(-t / 25.0f) + 2.0f * sinf(t / 7.0f) + ruido(0.3f);

  // --- Oleo: aquece mais devagar e varia mais quando quente ---
  const float aquecido = 1.0f - expf(-t / 45.0f);   // 0 (frio) -> 1 (quente)
  l.oleoC = 25.0f + 80.0f * aquecido + 22.0f * aquecido * sinf(t / 15.0f) + ruido(0.3f);

  // --- Lambda ---
  const float fase = fmodf(t, 12.0f);
  float alvo, pe = 0.15f;
  if (fase > 8.0f && fase < 9.5f) {
    alvo = 0.84f;                                     // acelerando: mistura rica
    pe = 0.8f;
  } else if (fase >= 9.5f && fase < 10.5f) {
    alvo = 1.25f;                                     // desacelerando: corte, mistura pobre
    pe = 0.0f;
  } else {
    alvo = 1.0f + 0.025f * sinf(t * 2.0f * PI * 1.2f); // malha fechada: oscila em volta de 1
  }
  // filtro simples: o valor "persegue" o alvo, sem saltos bruscos
  lambdaFiltrado += (alvo - lambdaFiltrado) * 0.25f;
  l.lambda = lambdaFiltrado + ruido(0.004f);
  l.sondaV = constrain(0.45f - 10.0f * (l.lambda - 1.0f), 0.05f, 0.90f);   // rica = volts altos

  // --- Motor: a rotacao demora mais que o pe; a marcha e sempre a mesma ---
  acelerador += (pe - acelerador) * 0.25f;
  rotacaoFiltrada += (1600.0f + 2600.0f * pe - rotacaoFiltrada) * 0.04f;
  l.rotacao = rotacaoFiltrada + ruido(10.0f);
  l.velocidade = rotacaoFiltrada / 40.0f;
  l.borboleta = 10.0f + 70.0f * acelerador + ruido(0.3f);
  l.carga = 20.0f + 75.0f * acelerador + ruido(0.5f);
  l.coletor = 25.0f + 210.0f * acelerador + ruido(0.5f);   // motor turbo: chega a ~0,9 kg/cm2
  calcularTurbo(l, AR_KPA);
  l.avanco = 28.0f - 20.0f * acelerador + ruido(0.5f);
  l.tensao = 13.9f + ruido(0.05f);
  l.pedal = 90.0f * acelerador;
  l.consumo = 0.8f + 14.0f * acelerador + ruido(0.05f);
  l.lambdaAlvo = (pe > 0.5f) ? 0.85f : 1.0f;           // pe no fundo: o carro pede mistura rica
  l.correcaoCurta = 100.0f * (l.lambda - l.lambdaAlvo);
  l.correcaoLonga = 2.0f;
  l.tanque = 62.0f;
  l.foraC = 24.0f;
  l.catalisadorC = 600.0f - 570.0f * expf(-t / 30.0f) + 40.0f * acelerador;

  return l;
}
