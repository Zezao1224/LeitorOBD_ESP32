# Leitor OBD ESP32: ESP32-2432S028R (Cheap Yellow Display)

Painel para sonda lambda, temperatura do óleo e da água, com a biblioteca **TFT_eSPI**
na placa ESP32 com tela de 2,8" (ILI9341, 240x320).

<img width="1331" height="557" alt="image" src="https://github.com/user-attachments/assets/a1f19d12-bdbb-4f89-9403-d2f855850cf2" />



<!-- Print do layout: salve como docs/layout.png e troque esta linha por: ![Layout do painel](docs/layout.png) -->

## O que aparece na tela
- Abertura: uma logo acende suavemente, fica 1 s e apaga suavemente. Vem com a genérica
  **OBDSP2**; a sua é escolhida em **CONFIG → LOGO**. Tempos no começo de `src/abertura.cpp`.
- Conexão (tela inicial): quadrados com ícone para **Bluetooth**, **Simulado**, **Layout** (mostra o atual),
  **Ajustes** (parâmetros), **Config**, **Logs** (do carro) e **Diario** (da placa). A grade preenche a tela conforme a quantidade de quadrados. Escolha entre **Bluetooth OBD2** (procura aparelhos por perto, pede a senha
  do adaptador que você tocar e abre o painel com os dados do carro) e
  **Simulado** (valores de teste). Durante o "Conectando...", **VOLTAR** cancela e mostra a lista de novo. Aparelhos já
  pareados têm o botão **ESQUECER**, que apaga a senha guardada. O botão **CONEXAO** no topo do painel volta para esta tela.
  - A placa lembra o último adaptador: ao ligar, abre direto no painel e conecta nele sozinha. Se a conexão cair, tenta de
    novo até conseguir. **ESQUECER** desfaz isso.
- Painel, em dois layouts (botão **LAYOUTS** no topo; a escolha fica salva):
  - **CLASSICO**: lambda em destaque, óleo e água, descritos abaixo
  - **QUADRADOS**: 20 quadradinhos, um por dado; o que o carro não informa fica cinza, com "nao responde". Cada quadrado muda de cor pelos
    limites da tela de parâmetros; com o limite desligado, fica neutro
  - **MEU 1 a MEU 4**: montados pela pessoa. Em **LAYOUTS**, toque em **CRIAR** e arraste os dados da direita para a
    grade (até 12). Arraste entre os lugares para trocar, ou para fora da grade para tirar. Puxe o canto de baixo,
    à direita, para mudar o tamanho: quadrado maior que um lugar ganha um gráfico de linha dos últimos 2 minutos.
    **VOLTAR** salva; **EDITAR** muda o layout atual depois
- Logs (botão **LOGS** no topo do painel e na tela inicial): os últimos 50 erros e avisos, guardados na placa mesmo desligada.
  - Erros: códigos de falha do carro (modos 03 e 07 do OBD2), lidos ao conectar e a cada minuto. A placa só lê, nunca apaga
  - Avisos: água ou óleo em ATENCAO ou ALERTA, e queda da conexão
  - A placa não tem relógio: "Lig. 12  03:25" é a 12ª ligação que anotou algo, 3 min 25 s depois de ligar
- Diário da placa (quadrado **DIARIO** na tela inicial): o que aconteceu dentro da placa, para descobrir o motivo de um erro.
  Mostra Bluetooth (busca, senha, por que não conectou, quedas), conversa com o adaptador, Wi-Fi, memória livre e por que a placa reiniciou.
  - Verde: informação; amarelo: aviso; vermelho: erro. Textos repetidos viram um só, com a contagem ("x12")
  - A hora é o tempo desde que a placa ligou; "antes", em cinza, é de antes do último reinício
  - Guarda 24 informações e 24 avisos ou erros. Os avisos e erros continuam lá com a placa desligada; as informações, só se ela
    reiniciar sem perder a energia (ao travar, por exemplo). Senhas nunca são anotadas
  - Os códigos entre parênteses são os do ESP-IDF: `0x104`, por exemplo, está em `esp_bt_defs.h`
- O layout também é escolhido na tela inicial, no quadrado **LAYOUT**
- No painel:
  - **Lambda** em destaque (CLASSICO), com AFR (gasolina, 14,7), estado RICA / IDEAL / POBRE e barra de 0,70 a 1,30
  - **Óleo** e **Água** em °C, com estado FRIO / OK / ATENCAO / ALERTA e barra
  - No canto: "SIMULADO" (valores de teste), "AO VIVO" (lendo o carro), "SEM CARRO" (o adaptador responde,
    mas o carro não: ligue a chave) ou "CONECTANDO" (procurando o último adaptador)
- Configurações (quadrado **CONFIG** na tela inicial): logo da abertura (OBDSP2 ou MINHA), brilho (10 a 100%), saturação das cores (0 a 200%; 100% é o original) e
  inverter cores. O efeito aparece na hora e vale no aplicativo todo, também depois de desligar. **PADRAO** volta o brilho e as cores ao original.
- Parâmetros (quadrado **AJUSTES** na tela inicial): limites dos 20 dados.
  Fica salvo na memória da placa ao tocar em **VOLTAR**.
  - Toque em um dado (os ligados têm uma marca verde) para abrir a tela dele: **LIGADO / DESLIGADO**, **MINIMO**, **OK ate** e
    **ATENCAO ate**. Segurar **-** ou **+** repete. Um valor fora da faixa ou fora de ordem é recusado e fica vermelho
  - Cores do quadrado: azul abaixo do mínimo (vermelho na bateria e no tanque), verde OK, amarelo ATENCAO, vermelho acima disso (lambda: laranja rica, verde ideal,
    vermelho pobre)
  - **DESLIGADO** só deixa o quadrado neutro: o layout CLASSICO e os avisos de LOGS continuam usando os limites de lambda, óleo e água

## Honda Fit (dados ao vivo)
| Dado | No painel |
|---|---|
| Água | Ao vivo, a cada ~7 s |
| Ar da admissão | Ao vivo, a cada ~7 s; no CLASSICO, no cartão **AR** (no lugar do óleo) |
| Rotação, velocidade, sonda (volts) | Ao vivo, a cada ~1,5 s, no layout QUADRADOS |
| Carga, borboleta, coletor, avanço, bateria, correções de combustível | Ao vivo, a cada ~7 s, no layout QUADRADOS |
| Tanque, lambda alvo, temperatura de fora, catalisador, pedal, consumo | A placa pergunta, mas ainda não sabemos se o Fit responde |
| Óleo | O carro não informa pelo OBD2; o cartão OLEO volta sozinho em carros que informam |
| Lambda | "--": o carro só tem sondas comuns, que não dão o valor exato |

A senha do adaptador é pedida na primeira conexão (as mais comuns são 1234 e 0000) e depois a placa lembra.
Só é possível um aparelho por vez: desconecte o celular ou o computador do adaptador antes de usar a placa.

## Arquivos
| Arquivo | O que faz |
|---|---|
| `src/main.cpp` | Liga a tela e chama as outras partes |
| `src/abertura.cpp` | Animação de abertura |
| `src/sensores.cpp` | De onde vêm os valores: simulados ou do carro |
| `src/obd.cpp` | Perguntas ao carro pelo adaptador ELM327 |
| `src/painel.cpp` | Cabeçalho do painel e layout CLASSICO |
| `src/quadrados.cpp` | Quadrados e gráficos: layout QUADRADOS e os montados pela pessoa |
| `src/dados.cpp` | Lista dos dados dos quadrados e histórico dos últimos 2 minutos |
| `src/editor.cpp` | Editor de layouts: arrastar e soltar |
| `src/layouts.cpp` | Lista de layouts e tela para escolher; em `layouts.h`, como acrescentar um |
| `src/conexao.cpp` | Tela de conexão: Bluetooth OBD2 ou simulado |
| `src/bluetooth.cpp` | Busca, senha e conexão Bluetooth |
| `src/parametros.cpp` | Tela de parâmetros |
| `src/ajustes_tela.cpp` | Tela CONFIG: brilho, saturação e inversão das cores |
| `src/escolha_logo.cpp` | Escolha da logo da abertura |
| `src/config.h` / `config.cpp` | Valores padrão dos parâmetros e gravação na memória |
| `src/envio.cpp` | Recebe a imagem da abertura pelo Wi-Fi |
| `site_upload_foto/` | A página que o celular abre: `index.html`, `estilo.css` e `pagina.js` |
| `src/imagem.cpp` | Guarda essa imagem na placa |
| `src/logs.cpp` | Erros e avisos do carro: guarda e mostra |
| `src/diario.cpp` | Diário da placa: guarda e mostra o que aconteceu dentro dela |
| `src/toque.cpp` | Leitura do toque (placa real e simulador) |
| `src/ui.h` | Cores e botão comuns a todas as telas |

Limites padrão (na tabela `DADOS` de `src/dados.cpp`; o lambda em `src/config.h`), ajustáveis na tela de parâmetros. Já vêm
ligados: lambda (ideal entre 0,95 e 1,05), óleo (OK de 80 a 120 °C), água (OK de 70 a 100 °C), RPM (OK de 600 a 4500, alerta acima
de 6000) e bateria (OK de 12,0 a 14,8 V, alerta acima de 15,3 V). Os demais vêm desligados.

## Como trocar a logo
1. Na placa, abra **CONFIG → LOGO → ENVIAR IMAGEM DO CELULAR**.
2. Aponte a câmera para o QR code e entre no Wi-Fi **LeitorOBD** (é da própria placa, sem internet).
3. Aponte para o segundo QR code, escolha a foto, ajuste e toque em **Enviar para a placa**.

A página reduz a foto para 320x240 e converte no próprio celular. A placa guarda a imagem (150 KB), reinicia e já
mostra ela na abertura. Em **CONFIG → LOGO** ela aparece como **MINHA**.

A logo genérica (OBDSP2) vem de `imagens/obdsp2.png`. Para trocar o desenho dela, rode na pasta do projeto e compile de novo
(na primeira vez, instale o Pillow: `py -m pip install --user pillow`):
```
py tools/converter_logo.py imagens/obdsp2.png
```

## Como gravar (PlatformIO no VS Code)
1. Abra a pasta `LeitorOBD_ESP32` no VS Code (com a extensão PlatformIO instalada).
2. Ligue a placa no USB.
3. Clique na seta **→ Upload**, na barra azul de baixo.
   - Se não conectar, segure o botão **BOOT** da placa quando aparecer "Connecting...".
4. Opcional: abra o **Serial Monitor** (ícone de tomada) para ver as mensagens.

## Como rodar sem a placa (simulador Wokwi)
O projeto já vem com `diagram.json` (um ESP32 ligado a uma tela ILI9341 com toque, nos mesmos pinos de tela da CYD)
e `wokwi.toml` (aponta para o firmware compilado).

1. No VS Code, instale a extensão **Wokwi Simulator** (Wokwi.wokwi-vscode).
2. `F1` → **Wokwi: Request a New License** (gratuita, pede login no site da Wokwi).
3. Compile com o PlatformIO (ícone ✓ **Build** na barra azul).
4. Abra o `diagram.json` ou faça `F1` → **Wokwi: Start Simulator**.

Depois de cada mudança no código: compile de novo e o simulador recarrega.
Para testar se os parâmetros ficaram salvos, use o botão vermelho **REINICIAR** do diagrama:
parar e iniciar o simulador apaga a memória.

Limitações: o Wokwi não simula Bluetooth, então a lista de aparelhos lá é de mentira
(só o `OBDII` conecta, com a senha 1234, e a água "esquenta" sozinha). Escolher outro aparelho ou errar a senha gera os avisos no **DIARIO**. Por isso o canto do painel mostra "DADOS FALSOS" em vez de "AO VIVO". A placa simulada é um ESP32 comum + tela, sem o LED RGB e o LDR da CYD.
O chip de toque do simulador é diferente do da placa; o firmware detecta qual dos dois está presente.

## Como a TFT_eSPI funciona
- **Configuração** (quais pinos, qual driver): fica em `platformio.ini`, nos `build_flags`.
  No Arduino IDE isso seria o arquivo `User_Setup.h` dentro da biblioteca.
- **Código** (`src/main.cpp`):
  - `TFT_eSPI tft;` cria o objeto da tela
  - `tft.init()` liga a tela
  - `tft.setRotation(1)` deixa a tela em paisagem (320x240)
  - `tft.fillScreen(cor)`, `tft.drawString(texto, x, y, fonte)`, `tft.drawRoundRect(...)` desenham
  - Coordenadas: (0,0) é o canto superior esquerdo

## Problemas comuns
| Sintoma | Solução |
|---|---|
| Tela branca/preta | Confira `TFT_BL=21`; teste trocar `ILI9341_2_DRIVER` por `ILI9341_DRIVER` |
| Cores invertidas | Ligue **INVERTER CORES** em **CONFIG** |
| Toque fora do lugar | Ajuste os valores `CRU_*` em `src/toque.cpp` |
| Não grava | Segure BOOT durante o upload; instale o driver CH340 |
