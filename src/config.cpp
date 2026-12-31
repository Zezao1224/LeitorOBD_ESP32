#include <Preferences.h>
#include "config.h"
#include "dados.h"
#include "diario.h"

Config config;

// "Pasta" dos nossos dados na memoria da placa (NVS)
static const char* PASTA = "obd";

LimitesTemp* limitesDe(Config& c, uint8_t dado) {
  if (dado == 0) return nullptr;
  if (dado == 1) return &c.oleo;
  if (dado == 2) return &c.agua;
  return &c.outros[dado];
}

Config::Config() : outros{}, ligados(0) {
  for (uint8_t i = 0; i < NUM_DADOS; i++) {
    LimitesTemp* t = limitesDe(*this, i);
    if (t) *t = DADOS[i].padrao;
    if (DADOS[i].ligado) ligados |= 1UL << i;
  }
}

// Valor corrompido (NaN) tambem cai fora: qualquer comparacao com NaN da false
bool lambdaValida(const Config& c) {
  return c.lambdaRica >= 0.70f && c.lambdaRica < 1.00f &&
         c.lambdaPobre > 1.00f && c.lambdaPobre <= 1.30f;
}

bool limitesValidos(const LimitesTemp& t, uint8_t dado) {
  return t.frio >= DADOS[dado].minimo && t.frio < t.ok && t.ok < t.atencao && t.atencao <= DADOS[dado].maximo;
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
  Config padrao;
  config = padrao;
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
  config.ligados      = p.getUInt("ligados",   padrao.ligados);
  // Gravacao mais curta = de antes de entrar um dado novo: ele fica com o padrao
  const size_t tamanho = p.getBytesLength("faixas");
  if (tamanho && tamanho <= sizeof(config.outros) && tamanho % sizeof(LimitesTemp) == 0) {
    p.getBytes("faixas", config.outros, tamanho);
  }

  // Cada um por si: um valor estragado nao leva os outros junto
  if (!lambdaValida(config)) {
    config.lambdaRica = padrao.lambdaRica;
    config.lambdaPobre = padrao.lambdaPobre;
  }
  for (uint8_t i = 1; i < NUM_DADOS; i++) {
    LimitesTemp* t = limitesDe(config, i);
    if (limitesValidos(*t, i)) continue;
    diario(D_AVISO, "Limites de %s invalidos na memoria: usando os padroes", DADOS[i].nome);
    *t = *limitesDe(padrao, i);
  }
  if (config.logoInicial != LOGO_CELULAR) config.logoInicial = LOGO_GENERICA;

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
    diario(D_ERRO, "Nao consegui gravar os parametros");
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
  p.putBytes("faixas",   config.outros, sizeof(config.outros));
  p.putUInt("ligados",   config.ligados);
  p.putUChar("logo",     config.logoInicial);
  p.putUChar("layout",   config.layout);
  p.putBytes("meus",     config.meus, sizeof(config.meus));
  p.end();
  diario(D_INFO, "Parametros gravados");
}
