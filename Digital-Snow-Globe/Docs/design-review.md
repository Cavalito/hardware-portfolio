# Revisão

Erros achados durante o projeto e o que foi feito.

| Onde | Achado | Correção |
|---|---|---|
| Carregador | a corrente máxima, com o resistor na tolerância, chegava a 251 mA em uma célula de 250 mA | R3 passou de 3,92 para 4,02 kΩ: 245 mA no pior caso ([calculations.md](calculations.md#carga-da-bateria)) |
| Carregador | sozinho, ele carregaria a célula de 0 a 50 °C; a célula só aceita de 10 a 45 °C | o firmware lê o mesmo termistor e fecha a janela em 11 a 44 °C |
| Firmware | desligado pelo botão com o USB conectado, a placa dormia e a carga seguia sem o programa vigiar a temperatura: a 5 °C e a 47 °C continuava em 95 mA. Recolocar o USB também não acordava | com USB a placa não dorme: apaga tudo e mede a célula a cada 100 ms. Recolocar o USB liga o globo |
| Firmware | ao ligar o USB, a carga corria por cerca de 0,5 s antes da primeira medida de temperatura, e seguia liberada se o conversor analógico falhasse | sem medida válida, a carga fica bloqueada |
| Firmware | ao desligar com o botão ainda apertado, a placa acordava na mesma hora | só uma nova descida do botão acorda |
| Firmware | a neve parava torta, até 2,5 células fora do lado de baixo | os flocos parados escorregam até nivelar; o desvio caiu para cerca de 8° |
| Firmware | a neve caía depressa demais, em 1,3 s | gravidade reduzida; agora assenta em cerca de 2 s |
| Placa | o empilhamento estava sem o isolante entre L3 e L4, com 1,38 mm no total | isolante incluído, 1,586 mm |
| Placa | um texto ficava a 0,135 mm da máscara, e a regra pede 0,15 | texto deslocado |
| Esquemático | uma nota dizia que o toque curto também mudava o brilho | nota corrigida |
| Caixa | as cabeças de dois parafusos raspavam no corpo durante a montagem, e a haste do botão passava rente ao conector da bateria | medidas alteradas; o caminho de montagem entrou na conferência |

## Em aberto

- Vias sob U1 e U4 abertas e em número menor que o sugerido pelos fabricantes. A conta de calor mostra folga.
- Uma célula de outro vendedor pode ter o conector com polaridade trocada. Q1 protege, mas a conferência continua sendo de quem monta.
