// Quadrados: um para cada dado. Servem para dois tipos de layout:
//
//   QUADRADOS: 20 dados, 5 x 4               MEU 1...: a pessoa escolhe os dados, os
//  +------+------+------+------+------+       lugares e os tamanhos (editor.cpp), 4 x 3
//  |LAMBDA| OLEO | AGUA |  AR  | RPM  |     +-------+-------+-------+-------+
//  | 1.00 | ---- |  90  |  35  | 2100 |     | AGUA  |   grafico             |
//  |      | nao  |  C   |  C   |      |     |  90   |  ~~~/\__/~~           |
//  |      | resp.|      |      |      |     +-------+-------+-------+-------+
//  +------+------+------+------+------+     | RPM   |       | AR    |       |
//
// O fundo do quadrado tem a cor do estado; com os limites desligados, fica neutro.
// O que o carro nao informa fica apagado, com um risco e "nao responde".
// No QUADRADOS, em carro turbo, o TURBO entra no lugar do COLET. (a mesma medida).
// Quadrado que ocupa mais de um lugar ganha o grafico dos ultimos 2 minutos; o do TURBO, um manometro.

#include <Arduino.h>
#include "dados.h"
#include "diario.h"
#include "layouts.h"
#include "manometro.h"
#include "ui.h"

// Grade abaixo do cabecalho
struct Grade { uint8_t colunas; int16_t largura, altura; };
static const Grade GRADE_TODOS = { 5, 59, 49 };
static const Grade GRADE_MEU   = { MEU_COLUNAS, 75, 66 };
static const int16_t X0 = 4, Y0 = 28, VAO = 4;
static const uint8_t LUGARES_TODOS = 20;          // o TURBO, que e o 21o, divide o lugar com o COLET.
static_assert(NUM_DADOS == LUGARES_TODOS + 1 && NUM_LUGARES <= LUGARES_TODOS, "nao cabe na grade");

static const uint32_t ESPERA_MS = 30000;          // ate la, o dado ainda pode chegar

// A sprite tem 16 cores (paleta em manometro.h). Gasta 1/4 da memoria
// (o maior quadrado possivel, a tela toda, ocupa 32 KB) e as cores saem exatas.
static TFT_eSprite spr = TFT_eSprite(&tft);       // do tamanho do maior quadrado, usada para todos
static uint32_t inicio = 0;
static Grade grade = GRADE_TODOS;
static Peca pecas[LUGARES_TODOS];                 // o que ha em cada lugar da grade

// O que esta na tela, em cada lugar
static char     textoNaTela[LUGARES_TODOS][8];    // "" = desenhar de novo
static uint16_t corNaTela[LUGARES_TODOS];
static uint32_t versaoNaTela[LUGARES_TODOS];      // do historico, nos que tem grafico

static int16_t larguraDe(const Peca& p) { return p.largura * (grade.largura + VAO) - VAO; }
static int16_t alturaDe(const Peca& p)  { return p.altura * (grade.altura + VAO) - VAO; }
static bool    temManometro(const Peca& p) { return p.dado == DADO_TURBO + 1 && p.largura * p.altura > 1; }
static bool    temGrafico(const Peca& p) { return p.largura * p.altura > 1 && !temManometro(p); }

// ---------------------------------------------------------------------------
// Grafico de linha. A escala se ajusta ao menor e ao maior valor do periodo.
// ---------------------------------------------------------------------------
static void desenharGrafico(uint8_t dado, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t cor) {
  spr.fillRoundRect(x, y, w, h, 4, P_FUNDO);

  int32_t menor = INT32_MAX, maior = INT32_MIN;
  for (uint8_t i = 0; i < PONTOS; i++) {
    const int16_t p = historicoPonto(dado, i);
    if (p == SEM_PONTO) continue;
    menor = min<int32_t>(menor, p);
    maior = max<int32_t>(maior, p);
  }
  if (menor > maior) return;       // ainda sem historico

  // Valor quase parado: abre a escala, para o ruido nao virar uma montanha
  const int32_t minimo = max<int32_t>(10, abs(maior) / 10);
  if (maior - menor < minimo) {
    menor = (maior + menor - minimo) / 2;
    maior = menor + minimo;
  }

  // Os numeros da escala ficam em cima e embaixo; a linha, entre eles
  const uint8_t casas = DADOS[dado].casas;
  const float divisor = casas == 0 ? 1 : casas == 1 ? 10 : 100;
  char txt[10];
  spr.setTextColor(P_ROTULO);
  spr.setTextDatum(TL_DATUM);
  snprintf(txt, sizeof(txt), "%.*f", casas, maior / divisor);
  spr.drawString(txt, x + 3, y + 2, 1);
  snprintf(txt, sizeof(txt), "%.*f", casas, menor / divisor);
  spr.drawString(txt, x + 3, y + h - 9, 1);
  spr.setTextDatum(TR_DATUM);
  spr.drawString("2 min", x + w - 2, y + h - 9, 1);

  const int16_t topo = y + 12, base = y + h - 13;
  int16_t xAntes = 0, yAntes = 0;
  bool ligar = false;              // segundo sem dado: a linha quebra ali
  for (uint8_t i = 0; i < PONTOS; i++) {
    const int16_t p = historicoPonto(dado, i);
    if (p == SEM_PONTO) { ligar = false; continue; }
    const int16_t px = x + 3 + (int32_t)(w - 7) * i / (PONTOS - 1);
    const int16_t py = base - (p - menor) * (base - topo) / (maior - menor);
    if (!ligar) { xAntes = px; yAntes = py; }
    spr.drawLine(xAntes, yAntes, px, py, cor);
    spr.drawLine(xAntes, yAntes + 1, px, py + 1, cor);   // 2 pixels de espessura
    xAntes = px;
    yAntes = py;
    ligar = true;
  }
}

// ---------------------------------------------------------------------------
// texto "x" = nao responde
static void desenharQuadrado(uint8_t lugar, const char* texto, uint16_t cor) {
  const Peca& p = pecas[lugar];
  const Dado& d = DADOS[p.dado - 1];
  const bool naoResponde = (texto[0] == 'x');
  const bool relogio = temManometro(p) && !naoResponde;
  const bool neutro = (cor == COR_ROTULO);
  const int16_t w = larguraDe(p), h = alturaDe(p);
  const bool folgado = (grade.altura > 60);              // unidade em letra maior
  const bool grande = (p.largura > 1 && p.altura > 1);   // numero gigante em cima do grafico

  spr.setPaletteColor(P_ESTADO, cor);
  spr.fillSprite(P_FUNDO);
  if (!naoResponde) spr.fillRoundRect(0, 0, w, h, 6, neutro || relogio ? P_CARTAO : P_ESTADO);
  spr.drawRoundRect(0, 0, w, h, 6, P_BORDA);

  // Nome e valor: no quadrado todo, na esquerda do deitado ou no alto do em pe
  const int16_t meio = (naoResponde || p.altura > 1 ? w : grade.largura) / 2;
  const uint8_t corNome = naoResponde ? P_APAGADO : neutro ? P_ROTULO : P_FUNDO;
  const uint8_t corValor = neutro ? P_BRANCO : P_FUNDO;
  spr.setTextColor(corNome);
  if (relogio) {
    manometroDesenhar(spr, w, h, texto, neutro ? P_BRANCO : P_ESTADO);
  } else if (naoResponde) {
    spr.setTextDatum(TC_DATUM);
    spr.drawString(d.nome, meio, folgado ? 4 : 1, 2);
    spr.drawFastHLine(meio - 14, h - 28, 28, P_APAGADO);
    spr.drawString("nao", meio, h - 23, 1);
    spr.drawString("responde", meio, h - 13, 1);
  } else if (grande) {
    spr.setTextDatum(TL_DATUM);
    spr.drawString(d.nome, 10, 4, 2);
    spr.setTextDatum(TR_DATUM);
    spr.drawString(d.unidade, w - 10, 4, 2);
    spr.setTextColor(corValor);
    spr.setTextDatum(TC_DATUM);
    spr.drawString(texto, meio, 22, 7);
  } else {
    spr.setTextDatum(TC_DATUM);
    spr.drawString(d.nome, meio, folgado ? 4 : 1, 2);
    spr.drawString(d.unidade, meio, folgado ? 48 : 39, folgado ? 2 : 1);
    spr.setTextColor(corValor);
    spr.setTextDatum(MC_DATUM);
    spr.drawString(texto, meio, folgado ? 34 : 28, 4);
  }

  if (temGrafico(p) && !naoResponde) {
    const uint8_t linha = neutro ? P_BRANCO : P_ESTADO;
    if (p.altura == 1) desenharGrafico(p.dado - 1, grade.largura, 5, w - grade.largura - 5, h - 10, linha);
    else {
      const int16_t y = grande ? 76 : 66;
      desenharGrafico(p.dado - 1, 5, y, w - 10, h - y - 5, linha);
    }
  }

  // Envia so o pedaco usado da sprite
  tft.setViewport(X0 + (lugar % grade.colunas) * (grade.largura + VAO),
                  Y0 + (lugar / grade.colunas) * (grade.altura + VAO), w, h);
  spr.pushSprite(0, 0);
  tft.resetViewport();
}

// ---------------------------------------------------------------------------
static void iniciar(const Grade& g) {
  grade = g;
  inicio = millis();
  manometroIniciar();
  memset(textoNaTela, 0, sizeof(textoNaTela));

  int16_t w = 0, h = 0;
  for (const Peca& p : pecas) {
    if (!p.dado) continue;
    w = max(w, larguraDe(p));
    h = max(h, alturaDe(p));
  }
  const uint16_t paleta[] = { COR_FUNDO, COR_CARTAO, COR_BORDA, COR_ROTULO, TFT_WHITE, 0x630C, COR_OK,
                              COR_AZUL, COR_OK, COR_AMARELO, COR_ALERTA };   // ordem dos P_...
  spr.setColorDepth(4);
  if (spr.createSprite((w + 1) & ~1, h)) spr.createPalette(paleta, sizeof(paleta) / sizeof(paleta[0]));
  else diario(D_ERRO, "Sem RAM para desenhar os quadrados");
  diario(D_INFO, "Painel de quadrados, RAM livre %u KB", (unsigned)ESP.getFreeHeap() / 1024);
}

void quadradosIniciar() {
  for (uint8_t i = 0; i < LUGARES_TODOS; i++) pecas[i] = { (uint8_t)(i + 1), 1, 1 };   // na ordem da tabela
  iniciar(GRADE_TODOS);
}

void meuIniciar() {
  memset(pecas, 0, sizeof(pecas));
  memcpy(pecas, config.meus[config.layout - NUM_PRONTOS], sizeof(config.meus[0]));
  iniciar(GRADE_MEU);
}

void quadradosEncerrar() {
  spr.deleteSprite();
}

void quadradosAtualizar(const Leituras& l) {
  if (!spr.created()) return;
  Peca& coletor = pecas[DADO_COLETOR];
  if (l.temTurbo && grade.colunas == GRADE_TODOS.colunas && coletor.dado != DADO_TURBO + 1) {
    coletor.dado = DADO_TURBO + 1;
    textoNaTela[DADO_COLETOR][0] = '\0';   // desenhar de novo
  }
  for (uint8_t i = 0; i < LUGARES_TODOS; i++) {
    if (!pecas[i].dado) continue;
    const uint8_t n = pecas[i].dado - 1;
    const Dado& d = DADOS[n];
    const float v = l.*d.campo;

    char texto[8];
    if (isnan(v))          strcpy(texto, millis() - inicio < ESPERA_MS ? "--" : "x");
    else if (d.casas == 0) snprintf(texto, sizeof(texto), "%d", (int)lroundf(v));   // "%.0f" mostraria "-0"
    else                   snprintf(texto, sizeof(texto), "%.*f", d.casas, v);
    const LimitesTemp* lim = limitesDe(config, n);      // nullptr = lambda
    uint16_t cor = COR_ROTULO;                          // desligado: neutro
    if (config.ligados & (1UL << n)) {
      cor = lim ? estadoTemp(lim, v).cor : estadoLambda(v).cor;
      if (d.baixoRuim && v < lim->frio) cor = COR_ALERTA;
    }
    const uint32_t versao = temGrafico(pecas[i]) ? historicoVersao() : 0;

    const bool andou = temManometro(pecas[i]) && manometroAndar(v);

    // So redesenha o que mudou
    if (andou || strcmp(texto, textoNaTela[i]) != 0 || cor != corNaTela[i] || versao != versaoNaTela[i]) {
      desenharQuadrado(i, texto, cor);
      strcpy(textoNaTela[i], texto);
      corNaTela[i] = cor;
      versaoNaTela[i] = versao;
    }
  }
}
