// Leitor OBD - ESP32-2432S028R (Cheap Yellow Display) com TFT_eSPI
//
// Ao ligar:
//   1. Animacao de abertura (abertura.cpp)
//   2. Tela inicial: Bluetooth OBD2 ou simulado (conexao.cpp)
//      O quadrado AJUSTES dela abre os parametros (parametros.cpp)
//   3. Painel com os dados do carro (painel.cpp)
//      O botao CONEXAO volta para a tela do passo 2
//      O botao LAYOUTS troca o jeito de mostrar os dados (layouts.cpp)
//
// Organizacao dos arquivos:
//   main.cpp      -> liga a tela e chama as outras partes
//   abertura.cpp  -> fade da logo de abertura
//   sensores.cpp  -> de onde vem os valores (simulados ou do carro)
//   obd.cpp       -> perguntas ao carro pelo adaptador ELM327
//   bluetooth.cpp -> busca, senha e conexao com o adaptador
//   painel.cpp    -> cabecalho do painel e layout CLASSICO
//   quadrados.cpp -> layout QUADRADOS e os da pessoa: um quadrado por dado, com grafico nos maiores
//   dados.cpp     -> lista dos dados que aparecem nos quadrados e o historico deles
//   editor.cpp    -> a pessoa monta o proprio layout, arrastando os dados
//   layouts.cpp   -> lista de layouts e a tela para escolher
//   conexao.cpp   -> tela inicial: de onde vem os dados e o menu
//   parametros.cpp-> tela AJUSTES: limites de cada dado
//   ajustes_tela.cpp -> tela CONFIG: brilho, saturacao e inversao das cores
//   escolha_logo.cpp -> escolha da logo da abertura, aberta pela CONFIG
//   config.cpp    -> guarda os ajustes na memoria da placa
//   envio.cpp     -> recebe do celular, por Wi-Fi, a imagem da abertura (a pagina fica em site_upload_foto/)
//   imagem.cpp    -> guarda essa imagem na placa
//   logs.cpp      -> guarda e mostra os erros e avisos do carro
//   diario.cpp    -> guarda e mostra o que aconteceu dentro da placa (Bluetooth, Wi-Fi, reinicios)
//   toque.cpp     -> le o toque na tela
//   ui.h          -> cores e botao comuns a todas as telas
//
// Ideia geral da biblioteca TFT_eSPI:
//   O ponto (0,0) e o canto superior esquerdo. X cresce para a direita,
//   Y cresce para baixo.

#include <Arduino.h>
#include "tela.h"
#include "abertura.h"
#include "ajustes_tela.h"
#include "sensores.h"
#include "painel.h"
#include "layouts.h"
#include "dados.h"
#include "toque.h"
#include "config.h"
#include "diario.h"
#include "bluetooth.h"
#include "conexao.h"
#include "logs.h"

TFT_eSPI tft = TFT_eSPI();   // a tela (usada pelos outros arquivos via tela.h)

const uint32_t ATUALIZAR_MS = 50;   // painel redesenhado 20x por segundo

void setup() {
  Serial.begin(115200);
  diarioIniciar();             // antes de tudo: os outros ja anotam nele

  tft.init();
  tft.setRotation(1);          // 0/2 = retrato (240x320), 1/3 = paisagem (320x240)
  tft.setSwapBytes(true);      // pixels das imagens estao na ordem normal do ESP32

  toqueIniciar();
  ajustesTelaCarregar();       // depois do toque: ele descobre se e a placa ou o simulador
  configCarregar();            // antes da abertura: ela precisa saber a logo escolhida
  logsCarregar();
  btCarregar();

  mostrarAbertura();
  // Ja conectou em um adaptador antes: vai direto para o painel, e a conexao e feita la
  sensoresIniciar(btTemGuardado() ? FonteDados::BLUETOOTH : escolherConexao());
  historicoLimpar();
  painelIniciar();

  diario(D_INFO, "Pronto, RAM livre %u KB", (unsigned)ESP.getFreeHeap() / 1024);
}

void loop() {
  int16_t x, y;
  if (toqueNovo(x, y)) {
    if (painelTocouConexao(x, y)) {
      painelEncerrar();        // devolve a memoria: o Bluetooth precisa dela
      sensoresIniciar(FonteDados::SIMULADO);   // larga o carro, senao a saida iria para os logs como queda
      sensoresIniciar(escolherConexao());   // de la tambem se abre a tela de parametros
      historicoLimpar();
      painelIniciar();         // redesenha o painel, ja com os limites atuais
    } else if (painelTocouLayouts(x, y)) {
      painelEncerrar();        // antes da escolha: ainda e o layout antigo
      escolherLayout();        // a conexao com o carro continua
      painelIniciar();
    } else if (painelTocouLogs(x, y)) {
      painelEncerrar();
      mostrarLogs();
      painelIniciar();
    }
  }

  sensoresAtualizar();

  static uint32_t ultimo = 0;
  if (millis() - ultimo < ATUALIZAR_MS) return;
  ultimo = millis();

  Leituras l = sensoresLer();
  painelAtualizar(l);
}
