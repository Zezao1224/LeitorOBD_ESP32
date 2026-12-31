// A divisao de memoria huge_app.csv deixa 896 KB fora do programa, na parte
// chamada "spiffs". Usamos ela direto, sem sistema de arquivos:
//
//   0      selo (diz que ha uma imagem inteira; e gravado por ultimo)
//   4096   pixels
//
// Assim o ESP32 le os pixels como se fossem uma imagem do proprio programa.

#include <esp_partition.h>
#include "diario.h"
#include "imagem.h"

static const uint32_t SELO = 0x4F474F4C;   // "LOGO"
static const uint32_t SETOR = 4096;        // a flash so apaga de 4 em 4 KB

static uint32_t recebidos = 0, apagadoAte = 0;

static const esp_partition_t* area() {
  static const esp_partition_t* p =
      esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  return p;
}

const uint16_t* imagemPixels() {
  uint32_t selo = 0;
  if (!area() || esp_partition_read(area(), 0, &selo, sizeof(selo)) != ESP_OK || selo != SELO) return nullptr;

  static const void* inicio = nullptr;
  static spi_flash_mmap_handle_t mapa;
  if (!inicio && esp_partition_mmap(area(), 0, SETOR + IMAGEM_BYTES, SPI_FLASH_MMAP_DATA, &inicio, &mapa) != ESP_OK) {
    inicio = nullptr;
    return nullptr;
  }
  return (const uint16_t*)((const uint8_t*)inicio + SETOR);
}

bool imagemComecar() {
  recebidos = 0;
  apagadoAte = SETOR;
  if (area() && esp_partition_erase_range(area(), 0, SETOR) == ESP_OK) return true;   // sem selo, nao ha imagem
  diario(D_ERRO, "Imagem: nao consegui apagar a antiga");
  return false;
}

static bool falhouGravar() {
  diario(D_ERRO, "Imagem: falha ao gravar na placa");
  return false;
}

bool imagemEscrever(const uint8_t* dados, uint32_t tamanho) {
  if (recebidos + tamanho > IMAGEM_BYTES) {
    diario(D_AVISO, "Imagem maior que o esperado");
    return false;
  }
  const uint32_t onde = SETOR + recebidos;
  while (apagadoAte < onde + tamanho) {    // apaga aos poucos, para nao parar tudo de uma vez
    if (esp_partition_erase_range(area(), apagadoAte, SETOR) != ESP_OK) return falhouGravar();
    apagadoAte += SETOR;
  }
  if (esp_partition_write(area(), onde, dados, tamanho) != ESP_OK) return falhouGravar();
  recebidos += tamanho;
  return true;
}

bool imagemTerminar() {
  if (recebidos != IMAGEM_BYTES) return false;
  return esp_partition_write(area(), 0, &SELO, sizeof(SELO)) == ESP_OK || falhouGravar();
}

uint32_t imagemRecebidos() { return recebidos; }
