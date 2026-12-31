// Tela inicial, logo depois da abertura: Bluetooth OBD2 ou simulado.
// O quadrado AJUSTES dela abre os parametros (parametros.cpp).
#pragma once

enum class FonteDados { SIMULADO, BLUETOOTH };

FonteDados escolherConexao();   // fica na tela ate ter uma fonte de dados
