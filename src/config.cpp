#include <Preferences.h>
#include "config.h"

Config config;

// "Pasta" dos nossos dados na memoria da placa (NVS)
static const char* PASTA = "obd";

static bool tempValida(const LimitesTemp& t, float maximo) {
  return t.frio > 0 && t.frio < t.ok && t.ok < t.atencao && t.atencao < maximo;
}

// Valor corrompido (NaN) tambem cai fora: qualquer comparacao com NaN da false
bool configValida(const Config& c) {
  return c.lambdaRica >= 0.70f && c.lambdaRica < 1.00f &&
         c.lambdaPobre > 1.00f && c.lambdaPobre <= 1.30f &&
         tempValida(c.oleo, OLEO_MAXIMO) &&
         tempValida(c.agua, AGUA_MAXIMO) &&
         c.logoInicial < NUM_LOGOS;
}

void configCarregar() {
  const Config padrao;
  Preferences p;
  p.begin(PASTA);

  // O segundo valor e o que vale quando ainda nao ha nada gravado
  config.lambdaRica   = p.getFloat("rica",     padrao.lambdaRica);
  config.lambdaPobre  = p.getFloat("pobre",    padrao.lambdaPobre);
  config.oleo.frio    = p.getFloat("oleoFrio", padrao.oleo.frio);
  config.oleo.ok      = p.getFloat("oleoOk",   padrao.oleo.ok);
  config.oleo.atencao = p.getFloat("oleoAten", padrao.oleo.atencao);
  config.agua.frio    = p.getFloat("aguaFrio", padrao.agua.frio);
  config.agua.ok      = p.getFloat("aguaOk",   padrao.agua.ok);
  config.agua.atencao = p.getFloat("aguaAten", padrao.agua.atencao);
  config.logoInicial  = p.getUChar("logo",     padrao.logoInicial);
  config.layout       = p.getUChar("layout",   padrao.layout);
  p.end();

  // Fora de configValida: um layout que nao existe nao pode apagar os outros parametros
  if (config.layout >= NUM_LAYOUTS) config.layout = padrao.layout;

  if (!configValida(config)) {
    Serial.println("Parametros invalidos na memoria: usando os padroes");
    config = padrao;
  }
}

void configSalvar() {
  Preferences p;
  if (!p.begin(PASTA)) {
    Serial.println("ERRO: nao consegui gravar os parametros");
    return;
  }
  p.putFloat("rica",     config.lambdaRica);
  p.putFloat("pobre",    config.lambdaPobre);
  p.putFloat("oleoFrio", config.oleo.frio);
  p.putFloat("oleoOk",   config.oleo.ok);
  p.putFloat("oleoAten", config.oleo.atencao);
  p.putFloat("aguaFrio", config.agua.frio);
  p.putFloat("aguaOk",   config.agua.ok);
  p.putFloat("aguaAten", config.agua.atencao);
  p.putUChar("logo",     config.logoInicial);
  p.putUChar("layout",   config.layout);
  p.end();
  Serial.println("Parametros gravados");
}
