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

#include <Arduino.h>
#include "obd.h"
#include "sensores.h"
#include "toque.h"

static FonteDados fonteAtual = FonteDados::SIMULADO;
static uint32_t inicioMs = 0;
static float lambdaFiltrado = 1.0f;

// Ruido pequeno, para os numeros nao ficarem "perfeitos demais"
static float ruido(float amplitude) {
  return amplitude * ((random(-1000, 1001)) / 1000.0f);
}

void sensoresIniciar(FonteDados fonte) {
  fonteAtual = fonte;
  if (fonte == FonteDados::BLUETOOTH) obdIniciar();
  inicioMs = millis();
}

void sensoresAtualizar() {
  if (fonteAtual == FonteDados::BLUETOOTH) obdAtualizar();
}

static const char* avisoObd() {
  switch (obdEstado()) {
    case EstadoObd::LENDO:         return noSimulador() ? "DADOS FALSOS" : "AO VIVO";   // la o adaptador e de mentira
    case EstadoObd::SEM_CARRO:     return "SEM CARRO";
    case EstadoObd::SEM_BLUETOOTH: return "SEM BLUETOOTH";
    default:                       return "PREPARANDO";
  }
}

static Leituras lerCarro() {
  const TemperaturasObd t = obdTemperaturas();
  Leituras l;
  l.lambda = NAN;      // o Fit nao informa o lambda, so rica/pobre
  l.oleoC = t.oleo;
  l.aguaC = t.agua;
  l.arC = t.ar;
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
  l.arC = NAN;

  // --- Agua: aquecimento exponencial ate 90 C ---
  l.aguaC = 90.0f - 65.0f * expf(-t / 25.0f) + 2.0f * sinf(t / 7.0f) + ruido(0.3f);

  // --- Oleo: aquece mais devagar e varia mais quando quente ---
  const float aquecido = 1.0f - expf(-t / 45.0f);   // 0 (frio) -> 1 (quente)
  l.oleoC = 25.0f + 80.0f * aquecido + 22.0f * aquecido * sinf(t / 15.0f) + ruido(0.3f);

  // --- Lambda ---
  const float fase = fmodf(t, 12.0f);
  float alvo;
  if (fase > 8.0f && fase < 9.5f) {
    alvo = 0.84f;                                     // acelerando: mistura rica
  } else if (fase >= 9.5f && fase < 10.5f) {
    alvo = 1.25f;                                     // desacelerando: corte, mistura pobre
  } else {
    alvo = 1.0f + 0.025f * sinf(t * 2.0f * PI * 1.2f); // malha fechada: oscila em volta de 1
  }
  // filtro simples: o valor "persegue" o alvo, sem saltos bruscos
  lambdaFiltrado += (alvo - lambdaFiltrado) * 0.25f;
  l.lambda = lambdaFiltrado + ruido(0.004f);

  return l;
}
