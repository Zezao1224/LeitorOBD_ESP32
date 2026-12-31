# Leitor OBD ESP32

Painel de carro com tela de toque: lê os dados do motor por **Bluetooth**, com um adaptador OBD2 (ELM327), e mostra na placa
**ESP32-2432S028R** (Cheap Yellow Display, tela de 2,8" e 320x240). Os dados foram conferidos em um Honda Fit. A placa **só lê**: não apaga
nem muda nada no carro.

<p align="center">
  <img src="docs/telas/inicio.png" width="400" alt="Menu inicial com sete quadrados: Bluetooth, Simulado, Layout, Ajustes, Config, Logs e Diario">
  <img src="docs/telas/meu-layout.png" width="400" alt="Painel montado pela pessoa, com graficos de lambda, RPM e velocidade">
</p>

- 21 dados do carro, com **limites e cores** para cada um
- Painel pronto ou **montado por você**, arrastando os quadrados, com gráfico dos últimos 2 minutos
- **Códigos de falha** do carro e avisos guardados na placa
- Reconecta sozinha ao último adaptador
- **Sua foto** na abertura, enviada pelo celular
- Roda também **sem a placa e sem o carro**, no simulador Wokwi

> As imagens das telas foram geradas no computador, com as mesmas fontes, cores e posições do programa. Os valores são exemplos.

**Neste arquivo:** [Começar](#começar) · [Telas](#telas) · [Honda Fit](#honda-fit-dados-ao-vivo) · [Simulador](#como-rodar-sem-a-placa-simulador-wokwi) · [Código](#arquivos) · [Problemas comuns](#problemas-comuns)

## Começar
1. Instale o [VS Code](https://code.visualstudio.com/), a extensão **PlatformIO IDE** e o [Git](https://git-scm.com/).
2. Baixe o projeto e abra a pasta `LeitorOBD_ESP32` no VS Code:
   ```
   git clone https://github.com/Zezao1224/LeitorOBD_ESP32.git
   ```
3. Escolha: [gravar na placa](#como-gravar-platformio-no-vs-code) ou [rodar no simulador](#como-rodar-sem-a-placa-simulador-wokwi).

### Como gravar (PlatformIO no VS Code)
1. Ligue a placa no USB.
2. Clique na seta **→ Upload**, na barra azul de baixo.
   - Se não conectar, segure o botão **BOOT** da placa quando aparecer "Connecting...".
3. Opcional: abra o **Serial Monitor** (ícone de tomada) para ver as mensagens.

### Primeira conexão com o carro
1. Encaixe o adaptador no carro e ligue a chave.
2. Desconecte dele o celular ou o computador: só é possível um aparelho por vez.
3. Na placa, toque em **BLUETOOTH**, escolha o adaptador e digite a senha (as mais comuns são 1234 e 0000).

A placa lembra o adaptador e a senha. Nas próximas vezes, abre direto no painel e conecta sozinha.

## Telas
O botão **VOLTAR** fica sempre embaixo, à esquerda. Os ajustes continuam salvos com a placa desligada.

### Menu inicial
| Quadrado | O que faz |
|---|---|
| **BLUETOOTH** | Procura o adaptador e abre o painel com os dados do carro |
| **SIMULADO** | Abre o painel com valores de teste |
| **LAYOUT** | Escolhe ou monta o painel; mostra o nome do atual |
| **AJUSTES** | Limites e cores de cada dado |
| **CONFIG** | Brilho, cores e logo da abertura |
| **LOGS** | Erros e avisos **do carro** |
| **DIARIO** | O que aconteceu **dentro da placa** |

A grade preenche a tela conforme a quantidade de quadrados (até 12).

### Bluetooth
<img src="docs/telas/bluetooth.png" width="320" align="right" alt="Lista de aparelhos Bluetooth, com o botao ESQUECER no ja pareado">

- **ESQUECER** aparece nos aparelhos já pareados e apaga a senha guardada
- **VOLTAR**, durante o "Conectando...", cancela e mostra a lista de novo
- Se a conexão cair, a placa tenta de novo até conseguir
- Não conectou? O motivo fica anotado no **DIARIO**

<br clear="right">

### Painel
Em cima ficam os botões **CONEXAO** (volta ao menu), **LAYOUTS** e **LOGS**. No canto, de onde vêm os dados:

| Aviso | Significado |
|---|---|
| SIMULADO | Valores de teste |
| AO VIVO | Lendo o carro |
| SEM CARRO | O adaptador responde, mas o carro não: ligue a chave |
| CONECTANDO | Procurando o último adaptador |

| CLASSICO | QUADRADOS |
|---|---|
| <img src="docs/telas/classico.png" width="400" alt="Layout CLASSICO: lambda em destaque, oleo e agua"> | <img src="docs/telas/quadrados.png" width="400" alt="Layout QUADRADOS: vinte dados, coloridos conforme os limites"> |
| Lambda em destaque, com AFR (gasolina, 14,7) e estado RICA / IDEAL / POBRE; óleo e água com FRIO / OK / ATENCAO / ALERTA | 20 dados de uma vez; em carro turbo, **TURBO** entra no lugar de **COLET.** O que o carro não informa fica apagado, com "nao responde" |

### Layouts: monte o seu
| Escolher | Montar |
|---|---|
| <img src="docs/telas/layouts.png" width="400" alt="Tela LAYOUTS, com miniaturas e vagas para criar"> | <img src="docs/telas/editor.png" width="400" alt="Editor de layout: grade na esquerda e lista de dados na direita"> |

Além dos dois prontos, dá para montar quatro (**MEU 1** a **MEU 4**). Toque em **CRIAR** e:
- **Coloque:** arraste um dado da direita para a grade (até 12)
- **Troque ou tire:** arraste entre os lugares, ou para fora da grade
- **Mude o tamanho:** puxe o canto de baixo, à direita. Quadrado maior que um lugar ganha o gráfico dos últimos 2 minutos

**VOLTAR** salva. Depois, **EDITAR** muda o layout atual.

### Turbo: o manômetro
| Com outros dados | Tela cheia |
|---|---|
| <img src="docs/telas/turbo.png" width="400" alt="Manometro do turbo grande, manometro pequeno e o quadrado so com o numero"> | <img src="docs/telas/turbo-tela-cheia.png" width="400" alt="Manometro do turbo na tela toda"> |

- Em **LAYOUTS → CRIAR**, coloque o **TURBO** na grade. Com um lugar só, ele mostra o número; maior que isso, vira um manômetro
- O valor é a pressão do coletor menos a do ar de fora, em **kg/cm² (quilo)**. Negativo é vácuo, normal com o pé fora
- O arco usa os limites do TURBO em **AJUSTES**: verde até 1,0, amarelo até 1,2 e vermelho acima. São só um ponto de partida: confira os do seu motor
- O carro responde cerca de uma vez por segundo, então um pico muito rápido pode não aparecer
- Muitos carros só informam até 255 kPa no coletor: cerca de 1,5 kg/cm² de turbo ao nível do mar
- Ainda não foi testado em um carro turbo. Se o carro não informar a pressão do ar de fora, a placa usa a do nível do mar, e em cidade alta o valor sai um pouco menor que o real

### Ajustes: limites e cores
| Lista | Um dado |
|---|---|
| <img src="docs/telas/ajustes.png" width="400" alt="Tela AJUSTES, com os 21 dados; os ligados tem uma marca verde"> | <img src="docs/telas/limites.png" width="400" alt="Limites do RPM: minimo 600, OK ate 4500, ATENCAO ate 6000"> |

| Valor | Cor do quadrado |
|---|---|
| Abaixo do **MINIMO** | Azul (vermelho na bateria e no tanque) |
| Até **OK ate** | Verde |
| Até **ATENCAO ate** | Amarelo |
| Acima disso | Vermelho |

- No lambda: laranja = rica, verde = ideal, vermelho = pobre
- Segurar **-** ou **+** repete. Um valor fora da faixa ou fora de ordem é recusado e fica vermelho
- **DESLIGADO** só deixa o quadrado neutro: o CLASSICO e os LOGS continuam usando os limites de lambda, óleo e água

Já vêm ligados (padrões em `src/dados.cpp`; o lambda, em `src/config.h`):

| Dado | OK | Alerta acima de |
|---|---|---|
| Lambda | 0,95 a 1,05 | 1,05 (pobre) |
| Óleo | 80 a 120 °C | 135 °C |
| Água | 70 a 100 °C | 108 °C |
| RPM | 600 a 4500 | 6000 |
| Bateria | 12,0 a 14,8 V | 15,3 V |

São valores pensados para o Honda Fit; confira os do seu carro.

### Config: tela e logo
| Tela | Logo da abertura |
|---|---|
| <img src="docs/telas/config.png" width="400" alt="Tela CONFIG: brilho, saturacao, inverter cores e amostra de cores"> | <img src="docs/telas/logo.png" width="400" alt="Escolha da logo: OBDSP2 ou MINHA, e o botao ENVIAR IMAGEM DO CELULAR"> |

- **BRILHO:** 10 a 100%. **SATURACAO:** 0 a 200% (100% é a cor original). O efeito aparece na hora, no aplicativo todo
- **PADRAO** volta o brilho e as cores ao original

**Para usar a sua foto na abertura:**
1. Abra **CONFIG → LOGO → ENVIAR IMAGEM DO CELULAR**.
2. Aponte a câmera para o QR code e entre no Wi-Fi **LeitorOBD** (é da própria placa, sem internet).
3. Aponte para o segundo QR code, escolha a foto, ajuste e toque em **Enviar para a placa**.

A página reduz a foto para 320x240 no próprio celular. A placa guarda a imagem (150 KB), reinicia e já mostra ela.
Depois, dá para alternar entre **OBDSP2** (a padrão) e **MINHA**.

### Logs do carro e Diario da placa
| LOGS | DIARIO |
|---|---|
| <img src="docs/telas/logs.png" width="400" alt="Tela LOGS, com codigos de falha e avisos do carro"> | <img src="docs/telas/diario.png" width="400" alt="Tela DIARIO DA PLACA, com o motivo das falhas de Bluetooth"> |
| Códigos de falha do carro, água ou óleo em ATENCAO ou ALERTA e queda da conexão | Bluetooth, conversa com o adaptador, Wi-Fi, memória livre e por que a placa reiniciou |
| Guarda os últimos 50, mesmo desligada | Guarda 24 informações e 24 avisos ou erros. Desligada, ficam só os avisos e erros |

A placa não tem relógio, então a hora é o tempo desde que ela ligou:
- **LOGS:** "Lig. 12  03:25" é a 12ª ligação que anotou algo, 3 min 25 s depois de ligar. Os códigos (modos 03 e 07 do OBD2) são lidos ao conectar e a cada minuto
- **DIARIO:** "antes", em cinza, é de antes do último reinício; "x12" é o mesmo texto 12 vezes. Verde é informação, amarelo é aviso e vermelho é erro. Os códigos entre parênteses são os do ESP-IDF (`esp_bt_defs.h`). Senhas nunca são anotadas

## Honda Fit (dados ao vivo)
<img src="docs/telas/quadrados-honda-fit.png" width="400" alt="Layout QUADRADOS com os dados que o Honda Fit informa">

| Dado | No painel |
|---|---|
| Água | Ao vivo, a cada ~7 s |
| Ar da admissão | Ao vivo, a cada ~7 s; no CLASSICO, no cartão **AR** (no lugar do óleo) |
| Rotação, velocidade, sonda (volts) | Ao vivo, a cada ~2 s, no layout QUADRADOS |
| Coletor | Ao vivo, a cada ~1 s, no layout QUADRADOS |
| Carga, borboleta, avanço, bateria, correções de combustível | Ao vivo, a cada ~7 s, no layout QUADRADOS |
| Tanque, lambda alvo, temperatura de fora, catalisador, pedal, consumo | A placa pergunta, mas ainda não sabemos se o Fit responde |
| Óleo | O carro não informa pelo OBD2; o cartão OLEO volta sozinho em carros que informam |
| Lambda | "--": o carro só tem sondas comuns, que não dão o valor exato |

O tempo entre as leituras cresce com a quantidade de dados que o carro informa, porque cada resposta leva cerca de 0,3 s.
Há uma volta gravada em `logs/honda_fit/`, feita com `tools/gravar_viagem.py` (só no Mac ou no Linux).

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

<img src="https://github.com/user-attachments/assets/a1f19d12-bdbb-4f89-9403-d2f855850cf2" width="700" alt="ESP32 e tela no simulador Wokwi">

*Simulador com uma versão antiga do painel.*

O que é diferente no simulador:
- **Bluetooth:** a lista de aparelhos é de mentira. Só o `OBDII` conecta, com a senha 1234, e a água "esquenta" sozinha. Escolher outro
  aparelho ou errar a senha gera os avisos no **DIARIO**. O canto do painel mostra "DADOS FALSOS" em vez de "AO VIVO"
- **Foto do celular:** as telas passam sozinhas e chega uma imagem de teste
- **Placa:** é um ESP32 comum + tela, sem o LED RGB e o LDR da CYD. O chip de toque também é outro; o firmware detecta qual está presente

## Arquivos
| Arquivo | O que faz |
|---|---|
| `src/main.cpp` | Liga a tela e chama as outras partes |
| `src/abertura.cpp` | Animação de abertura |
| `src/sensores.cpp` | De onde vêm os valores: simulados ou do carro |
| `src/obd.cpp` | Perguntas ao carro pelo adaptador ELM327 |
| `src/painel.cpp` | Cabeçalho do painel e layout CLASSICO |
| `src/quadrados.cpp` | Quadrados e gráficos: layout QUADRADOS e os montados pela pessoa |
| `src/manometro.cpp` | Manômetro do TURBO, com o ponteiro animado |
| `src/dados.cpp` | Lista dos dados dos quadrados e histórico dos últimos 2 minutos |
| `src/editor.cpp` | Editor de layouts: arrastar e soltar |
| `src/layouts.cpp` | Lista de layouts e tela para escolher; em `layouts.h`, como acrescentar um |
| `src/conexao.cpp` | Menu inicial e telas do Bluetooth |
| `src/bluetooth.cpp` | Busca, senha e conexão Bluetooth |
| `src/parametros.cpp` | Tela AJUSTES: limites de cada dado |
| `src/ajustes_tela.cpp` | Tela CONFIG: brilho, saturação e inversão das cores |
| `src/escolha_logo.cpp` | Escolha da logo da abertura |
| `src/config.h` / `config.cpp` | Valores padrão dos parâmetros e gravação na memória |
| `src/envio.cpp` | Recebe a imagem da abertura pelo Wi-Fi |
| `site_upload_foto/` | A página que o celular abre: `index.html`, `estilo.css` e `pagina.js` |
| `src/imagem.cpp` | Guarda essa imagem na placa |
| `src/logs.cpp` | Erros e avisos do carro: guarda e mostra |
| `src/diario.cpp` | Diário da placa: guarda e mostra o que aconteceu dentro dela |
| `src/toque.cpp` | Leitura do toque (placa real e simulador) |
| `src/icones.cpp` | Ícones do menu |
| `src/ui.h` | Cores e botão comuns a todas as telas |
| `tools/` | Converter a logo, juntar o firmware para o simulador e gravar uma viagem |

Para acrescentar um quadrado no menu, basta uma linha na tabela `QUADRADOS`, em `src/conexao.cpp`.

A logo padrão (OBDSP2) vem de `imagens/obdsp2.png`. Para trocar o desenho dela, rode na pasta do projeto e compile de novo
(na primeira vez, instale o Pillow: `py -m pip install --user pillow`):
```
py tools/converter_logo.py imagens/obdsp2.png
```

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
| Bluetooth não conecta | Veja o motivo no **DIARIO**. Desconecte o celular do adaptador e ligue a chave do carro |
| Tela escura demais | Aumente o **BRILHO** em **CONFIG** |
