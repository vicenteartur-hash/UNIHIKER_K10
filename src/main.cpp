/*
  Exemplo 01: Texto Básico na Tela (TelaK10)
  
  Demonstra como exibir textos com ajuste automático de tamanho e fonte,
  mantendo a barra de status no topo e o rodapé fixos na tela.
*/

#include <Arduino.h>
#include "TelaK10.h"

VisorK10 visor;
Tela     tela(PRETO); // Cria uma página com fundo preto

void setup() {
  // 1. Liga o visor e ativa a barra superior (relógio + status)
  visor.iniciar(true);

  // 2. Define o rodapé fixo na base da tela
  visor.rodape("Exemplo 01 - TelaK10", CIANO);

  // 3. Adiciona as linhas no centro (a maior fonte possível é escolhida sozinha)
  tela.linha(1, LABEL,  "Vibe Coding Bruto",     AZUL_CLARO);        // Texto compacto
  tela.linha(2, STATUS, "Estou Funcionando!", VERDE, CINZA_ESC); // Faixa destacada
  tela.linha(3, VALOR,  "Ola, Mundo!",      BRANCO);            // Destaque principal

  // 4. Exibe a tela no visor
  visor.mostrarTela(tela);
}

void loop() {
  // Mantém o visor, o relógio e os botões atualizados
  visor.atualizar();
}