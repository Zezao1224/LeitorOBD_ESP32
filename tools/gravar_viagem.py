#!/usr/bin/env python3
"""Grava os dados do carro durante uma volta (Mac + adaptador ELM327 pareado).

    python3 tools/gravar_viagem.py

So faz consultas: nao apaga nem altera nada no carro. Para sozinho depois de
5 minutos sem resposta do carro (chave desligada), ou com Ctrl+C.

Em gravacoes/ (fora do GitHub) ficam dois arquivos:
  viagem_DATA.jsonl  cada resposta, gravada na hora (nada se perde se cair)
  viagem_DATA.json   montado no fim: "amostras" (1 por segundo, com todos os
                     parametros) e "leituras" (cada resposta, com o texto original)
"""
import argparse, json, os, select, signal, sys, termios, time, tty
from datetime import datetime


def temp(b): return b[0] - 40
def pct(b): return round(b[0] * 100 / 255, 1)
def correcao(b): return round(b[0] * 100 / 128 - 100, 1)
def sonda(b): return round(b[0] * 0.005, 3)


# comando: (nome, bytes de dados, conversao)
PIDS = {
    "010C": ("rotacao_rpm", 2, lambda b: (b[0] * 256 + b[1]) / 4),
    "010D": ("velocidade_kmh", 1, lambda b: b[0]),
    "0114": ("sonda1_v", 2, sonda),
    "0105": ("agua_c", 1, temp),
    "0104": ("carga_pct", 1, pct),
    "0111": ("borboleta_pct", 1, pct),
    "010B": ("coletor_kpa", 1, lambda b: b[0]),
    "010F": ("ar_c", 1, temp),
    "010E": ("avanco_graus", 1, lambda b: b[0] / 2 - 64),
    "0106": ("correcao_curta_pct", 1, correcao),
    "0107": ("correcao_longa_pct", 1, correcao),
    "0115": ("sonda2_v", 2, sonda),
    "0103": ("malha_combustivel", 2, lambda b: b[0]),   # 1/4/8 = aberta, 2/16 = fechada
    "0101": ("num_falhas", 4, lambda b: b[0] & 0x7F),
    "0121": ("km_com_luz_acesa", 2, lambda b: b[0] * 256 + b[1]),
}
# Cada volta le todos os rapidos, um medio e um lento: o carro responde devagar
RAPIDOS = ["010C", "010D", "0114"]
MEDIOS = ["0105", "0104", "0111", "010B"]
LENTOS = ["010F", "010E", "0106", "0107", "0115", "0103", "0101", "0121", "ATRV"]
NOMES = [n for n, _, _ in PIDS.values()] + ["tensao_v"]
VALIDADE_S = 40       # na amostra, valor mais velho que isso vira null

parar = False


def pedir_parada(*_):
    global parar
    parar = True


def interpretar(cmd, texto):
    """Devolve o valor, ou None se a resposta nao serve."""
    if cmd == "ATRV":
        try: return float(texto.strip().rstrip("Vv"))
        except ValueError: return None
    _, n, conta = PIDS[cmd]
    limpo = "".join(texto.split()).upper()
    i = limpo.find("41" + cmd[2:])
    dados = limpo[i + 4:i + 4 + 2 * n] if i >= 0 else ""
    try: b = bytes.fromhex(dados)
    except ValueError: return None
    return conta(b) if len(b) == n else None


class Adaptador:
    def __init__(self, porta):
        self.porta, self.fd = porta, None

    def abrir(self):
        self.fd = os.open(self.porta, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        tty.setraw(self.fd)
        a = termios.tcgetattr(self.fd)
        a[2] |= termios.CLOCAL | termios.CREAD
        termios.tcsetattr(self.fd, termios.TCSANOW, a)

    def fechar(self):
        if self.fd is not None:
            try: os.close(self.fd)
            except OSError: pass
        self.fd = None

    def _ler(self, espera):
        if not select.select([self.fd], [], [], espera)[0]: return b""
        try: return os.read(self.fd, 1024)
        except BlockingIOError: return b""

    def perguntar(self, cmd, limite=3):
        """Texto da resposta, ou None se o adaptador ficou mudo."""
        while self._ler(0): pass
        os.write(self.fd, (cmd + "\r").encode())
        r, fim = b"", time.monotonic() + limite
        while time.monotonic() < fim:
            r += self._ler(0.1)
            if b">" in r:
                return r.replace(b"\0", b"").decode("latin1").split(">")[0].strip()
        return None

    def preparar(self):
        time.sleep(3)
        if not any(self.perguntar("ATZ", 4) is not None for _ in range(3)): return "adaptador mudo"
        for c in ("ATE0", "ATL0", "ATSP0"): self.perguntar(c)
        r = self.perguntar("0100", 20)
        if r is None or "4100" not in "".join(r.split()): return "carro nao respondeu"
        return None


def montar_json(jsonl, destino):
    leituras, eventos, info = [], [], {}
    for linha in open(jsonl):
        try: d = json.loads(linha)
        except ValueError: continue          # ultima linha cortada
        if "info" in d: info = d["info"]
        elif "evento" in d: eventos.append(d)
        else: leituras.append(d)
    amostras, atual, quando, i = [], {}, {}, 0
    for s in range(1, int(leituras[-1]["t"]) + 2 if leituras else 1):
        while i < len(leituras) and leituras[i]["t"] <= s:
            d = leituras[i]; i += 1
            if d["valor"] is not None: atual[d["nome"]], quando[d["nome"]] = d["valor"], d["t"]
        amostras.append({"t": s, **{n: atual[n] if n in atual and s - quando[n] <= VALIDADE_S else None for n in NOMES}})
    with open(destino, "w") as f:
        json.dump({"info": info, "eventos": eventos, "amostras": amostras, "leituras": leituras}, f, ensure_ascii=False, indent=1)
    return len(amostras), len(leituras)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--porta", default="/dev/cu.OBDII")
    ap.add_argument("--pasta", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "gravacoes"))
    ap.add_argument("--sem-dados", type=float, default=300, help="segundos sem o carro responder ate parar")
    op = ap.parse_args()
    for s in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP): signal.signal(s, pedir_parada)

    pasta = os.path.realpath(op.pasta)
    os.makedirs(pasta, exist_ok=True)
    base = os.path.join(pasta, datetime.now().strftime("viagem_%Y-%m-%d_%H%M%S"))
    inicio = time.monotonic()
    t = lambda: round(time.monotonic() - inicio, 2)
    arq = open(base + ".jsonl", "w")

    def gravar(d):
        arq.write(json.dumps(d, ensure_ascii=False) + "\n")
        arq.flush()

    def evento(texto):
        gravar({"t": t(), "evento": texto})
        print(f"[{t():7.1f}s] {texto}", flush=True)

    gravar({"info": {"inicio": datetime.now().isoformat(timespec="seconds"),
                     "unidades": "sufixo do nome: c = Celsius, v = volts, pct = %"}})
    ad = Adaptador(op.porta)
    ultimo_dado, volta, sufixo, boas, resumo = time.monotonic(), 0, "", 0, 0
    atual = {}

    while not parar and time.monotonic() - ultimo_dado < op.sem_dados:
        try:
            if ad.fd is None:
                ad.abrir()
                erro = ad.preparar()
                if erro:
                    evento(erro)
                    ad.fechar()
                    for _ in range(50):
                        if not parar: time.sleep(0.1)
                    continue
                # "1" no fim = nao esperar outras respostas; nem todo adaptador aceita
                sufixo = "1" if all(interpretar("010C", ad.perguntar("010C1") or "") is not None for _ in range(3)) else ""
                evento("GRAVANDO" + (" (modo rapido)" if sufixo else ""))
            mudas = 0
            for cmd in RAPIDOS + [MEDIOS[volta % len(MEDIOS)], LENTOS[volta % len(LENTOS)]]:
                if parar: break
                r = ad.perguntar(cmd if cmd == "ATRV" else cmd + sufixo)
                if r is None:
                    mudas += 1
                    if mudas >= 2: raise OSError("adaptador parou de responder")
                    continue
                nome = "tensao_v" if cmd == "ATRV" else PIDS[cmd][0]
                valor = interpretar(cmd, r)
                gravar({"t": t(), "pid": cmd, "nome": nome, "valor": valor, "bruto": r})
                if valor is not None:
                    atual[nome] = valor
                    boas += 1
                    if cmd != "ATRV": ultimo_dado = time.monotonic()   # a tensao vem ate com o carro desligado
            volta += 1
            if time.monotonic() - resumo > 15:
                resumo = time.monotonic()
                print(f"[{t():7.1f}s] {boas} leituras | " + " ".join(f"{k}={atual.get(k)}" for k in ("rotacao_rpm", "velocidade_kmh", "agua_c", "ar_c")), flush=True)
        except OSError as e:
            evento(f"conexao caiu: {e}")
            ad.fechar()
            time.sleep(2)

    evento("parada pedida" if parar else "sem dados do carro: encerrando")
    arq.close()
    n, m = montar_json(base + ".jsonl", base + ".json")   # antes de fechar a porta, que pode demorar
    print(f"{n} amostras e {m} leituras em {base}.json", flush=True)
    ad.fechar()
    return 0 if boas else 1


if __name__ == "__main__":
    sys.exit(main())
