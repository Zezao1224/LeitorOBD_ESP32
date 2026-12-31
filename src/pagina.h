// A pagina que o celular abre (envio.cpp). Ela mostra a foto em um quadro do
// tamanho da tela, deixa ajustar, converte para RGB565 e manda para a placa.
#pragma once
#include <Arduino.h>

static const char PAGINA[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Leitor OBD</title>
<style>
body{margin:0 auto;padding:20px;max-width:480px;background:#000;color:#fff;font:17px system-ui,sans-serif}
h1{font-size:22px;margin:0 0 16px}
canvas{width:100%;display:block;background:#000;border:1px solid #3a3c3a;border-radius:8px;box-sizing:border-box;touch-action:none}
label.b,button{display:block;width:100%;box-sizing:border-box;margin-top:16px;padding:16px;border:1px solid #3a3c3a;border-radius:8px;
background:#1a1c1a;color:#fff;font:inherit;text-align:center}
button{background:#2ad14a;color:#000;font-weight:600}
button:disabled{opacity:.4}
input[type=range]{width:100%;margin:8px 0 0}
input[type=file]{position:absolute;opacity:0;width:1px}
p{color:#9c9e9c;min-height:1.4em;margin:12px 0 0}
</style>
</head>
<body>
<h1>Imagem de abertura</h1>
<canvas id="tela" width="320" height="240"></canvas>
<label class="b">Escolher foto<input id="arquivo" type="file" accept="image/*"></label>
<p id="aviso" role="status">Escolha uma foto do celular.</p>
<div id="ajuste" hidden>
<label for="zoom">Tamanho</label>
<input id="zoom" type="range" min="1" max="5" step="0.01" value="1">
<button id="enviar">Enviar para a placa</button>
</div>
<script>
const $ = id => document.getElementById(id), W = 320, H = 240;
const c = $('tela').getContext('2d', { willReadFrequently: true });
const foto = new Image();
let x = 0, y = 0, dedo = null;            // x, y = centro da foto na tela

function desenhar() {
  const escala = Math.min(W / foto.width, H / foto.height) * $('zoom').value;   // 1 = foto inteira
  const w = foto.width * escala, h = foto.height * escala;
  c.fillStyle = '#000';                   // o que sobra em volta fica preto
  c.fillRect(0, 0, W, H);
  c.imageSmoothingQuality = 'high';
  c.drawImage(foto, x - w / 2, y - h / 2, w, h);
}

$('arquivo').onchange = e => {
  if (!e.target.files[0]) return;
  URL.revokeObjectURL(foto.src);
  foto.src = URL.createObjectURL(e.target.files[0]);
};
foto.onload = () => {
  x = W / 2; y = H / 2;
  $('zoom').value = 1;
  $('ajuste').hidden = false;
  $('enviar').disabled = false;
  $('aviso').textContent = 'Arraste a foto para ajustar.';
  desenhar();
};
foto.onerror = () => {
  $('ajuste').hidden = true;
  $('aviso').textContent = 'Não consegui abrir esse arquivo. Escolha outro.';
};

$('zoom').oninput = desenhar;
$('tela').onpointerdown = e => { dedo = [e.clientX, e.clientY]; e.target.setPointerCapture(e.pointerId); };
$('tela').onpointerup = $('tela').onpointercancel = () => dedo = null;
$('tela').onpointermove = e => {
  if (!dedo || $('ajuste').hidden) return;
  const k = W / $('tela').clientWidth;
  x = Math.max(0, Math.min(W, x + (e.clientX - dedo[0]) * k));
  y = Math.max(0, Math.min(H, y + (e.clientY - dedo[1]) * k));
  dedo = [e.clientX, e.clientY];
  desenhar();
};

// Cada pixel vira 2 bytes: 5 bits de vermelho, 6 de verde e 5 de azul
function converter() {
  const p = c.getImageData(0, 0, W, H).data, saida = new DataView(new ArrayBuffer(W * H * 2));
  for (let i = 0; i < W * H; i++) {
    const cor = (p[i * 4] >> 3) << 11 | (p[i * 4 + 1] >> 2) << 5 | p[i * 4 + 2] >> 3;
    saida.setUint16(i * 2, cor, true);
  }
  return saida.buffer;
}

$('enviar').onclick = async () => {
  $('enviar').disabled = true;
  $('aviso').textContent = 'Enviando...';
  const dados = new FormData();
  dados.append('imagem', new Blob([converter()]), 'imagem.bin');
  try {
    const r = await fetch('/imagem', { method: 'POST', body: dados });
    if (!r.ok) throw 0;
    $('ajuste').hidden = true;
    $('aviso').textContent = 'Pronto! A placa vai reiniciar com a sua imagem.';
  } catch (e) {
    $('enviar').disabled = false;
    $('aviso').textContent = 'Não chegou na placa. Confira se está no Wi-Fi LeitorOBD e tente de novo.';
  }
};
</script>
</body>
</html>
)HTML";
