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

bool layoutVazio(uint8_t layout) {
  if (layout < NUM_PRONTOS) return false;
  for (const Peca& p : config.meus[layout - NUM_PRONTOS]) if (p.dado) return false;
  return true;
}

int8_t pecaNoLugar(const Peca* pecas, uint8_t lugar) {
  for (uint8_t i = 0; i <= lugar; i++) {
    const int8_t coluna = lugar % MEU_COLUNAS - i % MEU_COLUNAS;
    const int8_t linha = lugar / MEU_COLUNAS - i / MEU_COLUNAS;
    if (pecas[i].dado && coluna >= 0 && coluna < pecas[i].largura && linha < pecas[i].altura) return i;
  }
  return -1;
}

bool pecaCabe(const Peca* pecas, uint8_t lugar, uint8_t largura, uint8_t altura, int8_t ignorar) {
  if (!largura || !altura || lugar % MEU_COLUNAS + largura > MEU_COLUNAS ||
      lugar / MEU_COLUNAS + altura > MEU_LINHAS) return false;
  for (uint8_t l = 0; l < altura; l++) {
    for (uint8_t c = 0; c < largura; c++) {
      const int8_t outra = pecaNoLugar(pecas, lugar + l * MEU_COLUNAS + c);
      if (outra >= 0 && outra != ignorar) return false;
    }
  }
  return true;
}

// Memoria estragada nao pode virar um desenho fora da tela
static bool pecasValidas(const Peca* pecas) {
  for (uint8_t i = 0; i < NUM_LUGARES; i++) {
    const Peca& p = pecas[i];
    if (p.dado > NUM_DADOS || (p.dado && !pecaCabe(pecas, i, p.largura, p.altura, i))) return false;
  }
  return true;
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
  if (!configValida(config)) {
    Serial.println("Parametros invalidos na memoria: usando os padroes");
    config = padrao;
  }

  // Depois da conferencia: limite estragado nao apaga os layouts, nem o contrario
  config.layout = p.getUChar("layout", padrao.layout);
  if (p.getBytesLength("meus") == sizeof(config.meus)) p.getBytes("meus", config.meus, sizeof(config.meus));
  p.end();
  for (auto& meu : config.meus) {
    if (!pecasValidas(meu)) memset(meu, 0, sizeof(meu));
  }
  if (config.layout >= NUM_LAYOUTS || layoutVazio(config.layout)) config.layout = padrao.layout;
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
  p.putBytes("meus",     config.meus, sizeof(config.meus));
  p.end();
  Serial.println("Parametros gravados");
}
