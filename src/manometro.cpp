// O relogio se ajusta ao formato do quadrado, para caber o maior possivel:
//
//    grande             deitado                em pe
//   +-----------+      +----------------+     +------+
//   |  / 0  1 \ |      |  /  \   TURBO  |     | /  \ |
//   | -1  o   2 |      | |  o |   0.85  |     | \  / |
//   |    0.85   |      |  \  /   kg/cm2 |     | 0.85 |
//   +-----------+      +----------------+     +------+
//
// O arco usa os limites do TURBO na tela AJUSTES: azul = vacuo, verde, amarelo e vermelho.

#include <Arduino.h>
#include "config.h"
#include "dados.h"
#include "manometro.h"

static const float ESCALA_MIN = -1.0f, ESCALA_MAX = 2.0f;   // em kg/cm2
static const uint32_t VARREDURA_MS = 700;
static const float SUAVIDADE_MS = 150.0f;    // maior = ponteiro mais lento

static float ponteiro;
static uint32_t inicio, ultimo;

void manometroIniciar() {
  ponteiro = ESCALA_MIN;
  inicio = ultimo = millis();
}

// O carro responde ~1 vez por segundo: o ponteiro anda ate o valor novo em vez de pular
bool manometroAndar(float pressao) {
  const uint32_t agora = millis();
  float alvo = isnan(pressao) ? 0 : constrain(pressao, ESCALA_MIN, ESCALA_MAX);
  if (agora - inicio < VARREDURA_MS) alvo = ESCALA_MAX;
  const float falta = alvo - ponteiro;
  const float parte = min(1.0f, (agora - ultimo) / SUAVIDADE_MS);
  ultimo = agora;
  if (fabsf(falta) < 0.005f) return false;
  ponteiro += falta * parte;
  return true;
}

// O arco tem 270 graus, com a abertura embaixo. 0 = para baixo, no sentido do relogio (como no drawArc).
static float angulo(float pressao) {
  return 45 + 270 * (constrain(pressao, ESCALA_MIN, ESCALA_MAX) - ESCALA_MIN) / (ESCALA_MAX - ESCALA_MIN);
}

static void faixa(TFT_eSprite& s, int16_t cx, int16_t cy, int16_t r, float de, float ate, uint8_t cor) {
  const int a = lroundf(angulo(de)), b = lroundf(angulo(ate));
  if (b > a) s.drawArc(cx, cy, r, r - max(4, r / 10), a, b, cor, P_CARTAO, false);
}

static void desenharRelogio(TFT_eSprite& s, int16_t cx, int16_t cy, int16_t r, bool comNumeros) {
  const LimitesTemp& lim = *limitesDe(config, DADO_TURBO);
  faixa(s, cx, cy, r, ESCALA_MIN, 0, P_AZUL);
  faixa(s, cx, cy, r, 0, lim.ok, P_VERDE);
  faixa(s, cx, cy, r, max(0.0f, lim.ok), lim.atencao, P_AMARELO);
  faixa(s, cx, cy, r, max(0.0f, lim.atencao), ESCALA_MAX, P_VERMELHO);

  s.setTextDatum(MC_DATUM);
  s.setTextColor(P_BRANCO);
  for (int8_t i = 0; i <= 6; i++) {          // um risco a cada 0,5
    const float a = (45 + 45 * i) * DEG_TO_RAD, dx = -sinf(a), dy = cosf(a);
    const float fora = r - max(4, r / 10) - 1, dentro = fora - (i % 2 ? r / 20 : r / 12) - 1;
    s.drawLine(cx + dx * fora, cy + dy * fora, cx + dx * dentro, cy + dy * dentro, P_BRANCO);
    if (comNumeros && i % 2 == 0) {
      s.drawNumber(i / 2 - 1, cx + dx * r * 0.70f, cy + dy * r * 0.70f, 2);
    }
  }
  if (comNumeros) {
    s.setTextColor(P_ROTULO);
    s.drawString(DADOS[DADO_TURBO].nome, cx, cy - r * 0.36f, 2);
  }

  const float a = angulo(ponteiro) * DEG_TO_RAD, dx = -sinf(a), dy = cosf(a);
  const float ponta = r * 0.84f, meia = max(1.5f, r / 28.0f);   // meia = metade da largura na base
  s.fillTriangle(cx + dx * ponta, cy + dy * ponta, cx - dy * meia, cy + dx * meia, cx + dy * meia, cy - dx * meia, P_VERMELHO);
  s.fillCircle(cx, cy, max(3, r / 13), P_BRANCO);
}

void manometroDesenhar(TFT_eSprite& s, int16_t w, int16_t h, const char* texto, uint8_t corTexto) {
  const Dado& d = DADOS[DADO_TURBO];
  // Abaixo do centro o arco so desce 0,71 do raio
  const int16_t r = min((w - 6) / 2, (int)((h - 6) / 1.71f));
  const bool deitado = h < 80, emPe = w < 80;

  if (!deitado && !emPe) {
    const int16_t cx = w / 2, cy = (h - r * 1.71f) / 2 + r;
    desenharRelogio(s, cx, cy, r, true);
    s.setTextDatum(MC_DATUM);
    s.setTextColor(corTexto);
    const bool telaCheia = r >= 100;
    const int16_t recuo = telaCheia && texto[0] == '-' ? 8 : 0;   // com o sinal, encostaria no "2" da escala
    s.drawString(texto, cx - recuo, cy + r * 0.43f, telaCheia ? 6 : 4);
    s.setTextColor(P_ROTULO);
    s.drawString(d.unidade, cx, min<int16_t>(cy + r * 0.71f, h - 6), 1);
    return;
  }

  // Pequeno demais para os textos dentro: ficam ao lado ou embaixo
  const int16_t x = deitado ? (w - 2 * r - 74) / 2 + 2 * r + 40 : w / 2;
  const int16_t y = deitado ? 4 : (h - r * 1.71f - 62) / 2 + r * 1.71f + 4;
  if (deitado) desenharRelogio(s, x - 40 - r, r + 3, r, false);
  else         desenharRelogio(s, x, y - 4 - r * 0.71f, r, false);
  s.setTextDatum(TC_DATUM);
  s.setTextColor(P_ROTULO);
  s.drawString(d.nome, x, y, 2);
  s.drawString(d.unidade, x, y + 48, 1);
  s.setTextColor(corTexto);
  s.drawString(texto, x, y + 20, 4);
}
