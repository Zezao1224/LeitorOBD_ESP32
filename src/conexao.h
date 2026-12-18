// Tela de conexao, logo depois da abertura: Bluetooth OBD2 ou simulado.
#pragma once

enum class FonteDados { SIMULADO, BLUETOOTH };

FonteDados escolherConexao();   // fica na tela ate ter uma fonte de dados
