# Revisão

Erros achados durante o projeto e o que foi feito.

| Onde | Achado | Correção |
|---|---|---|
| Esquemático | sem limite, uma entrada ligada por engano a 24 V levantaria o AVDD pelos diodos internos do conversor | TL431 em 3,77 V no AVDD |
| Firmware | o firmware lia o pino de dados em 0 logo depois do START e tomava a conversão por terminada | a leitura de volta dos registradores passou para depois do START e termina em 1, como o datasheet do ADS124S08 pede (p. 71) |
| Firmware | um fio solto por um instante podia passar entre a medida e o teste e sair como temperatura de centenas de graus | saltos grandes esperam a leitura seguinte; a primeira leitura depois de um defeito é descartada |
| Firmware | o aviso de entrada baixa usava 9 V, mas a tensão é medida depois do diodo: 9 V no borne disparariam o aviso | limite de 7,7 V na medida, com a conta em [calculations.md](calculations.md) |
| Simulador | mexer em um sensor no meio de uma conversão estragava a leitura de outro canal no modelo | corrigido no modelo; há um cenário para isso |
| Placa | o limitador do laço 1 estava a 6,5 mm do sensor da junta fria e, em curto, desviaria a leitura do termopar em 3 a 4 °C (estimativa) | os bornes do termopar e do RTD trocaram de lugar: agora são 22,8 mm e menos de 1 °C estimado ([calculations.md](calculations.md#calor-na-junta-fria)) |
| Placa | o terra chegava a 1,9 mm dos pinos 11 e 12 do ISOW7741, onde a TI pede 4 mm livres | zona aberta para 4 mm nas quatro camadas; só os pinos 14 e 15 do próprio U3 ficam dentro ([pcb.md](pcb.md)) |
| Caixa | a cabeça de um parafuso encostava no suporte das guias de luz | suporte encurtado |

## Em aberto

- Diferença entre RT1 e o borne: 0,5 °C estimado, a medir. Com os dois laços em curto ao mesmo tempo pode chegar a 1,8 °C.
- Pinos 14 e 15 do ISOW7741 a 1,94 e 3,21 mm dos pinos 11 e 12: é a distância do próprio encapsulamento.
