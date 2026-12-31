// Mostra a foto em um quadro do tamanho da tela da placa, deixa ajustar,
// converte para o formato dela (RGB565) e envia. Quem recebe e src/envio.cpp.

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
