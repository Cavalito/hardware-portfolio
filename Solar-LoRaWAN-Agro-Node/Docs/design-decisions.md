# Decisões de projeto

| Assunto | Escolha | Motivo |
|---|---|---|
| Rádio | RAK3172 | módulo LoRaWAN pronto, com comandos AT; evita projetar o circuito de RF |
| MCU | ESP32-C3-MINI-1 | Bluetooth para configurar em campo e USB nativo, sem conversor |
| Carregador | BQ24074 | alimenta a placa e carrega ao mesmo tempo; funciona com bateria vazia |
| 3,3 V | RT9080-33 | consumo próprio de 2 µA, o que importa em sono |
| Sensores em 3,3 V | chave Q1 | corta o consumo do RS-485 e da sonda analógica no sono |
| Boost de 12 V | MT3608 com chave Q2 na entrada | sem a chave, a bateria chegaria à sonda pelo indutor e pelo diodo |
| RS-485 | SP3485, SM712 e PTC de 200 mA | atende as sondas Modbus de 12 V mais comuns |
| Terminação | jumper de solda JP1, aberto | cabo curto a 4800 baud não precisa de 120 Ω |
| Antena | U.FL com antena externa | a placa fica dentro de caixa fechada |
| Rede pi (C14, R18, C15) | montada só com 0 Ω | os valores dependem da medida no protótipo |
| Botão BOOT e LED | dividem o IO9 | economiza um pino; o LED acende em nível baixo |
| Placa | 4 camadas, duas faces | GND contínuo sob RF e boost em 50 x 48 mm |
| Vias | nunca em pads | evita que a solda escorra; exceção: vias térmicas |

## Limitações conhecidas

1. **Carga com pouco sol.** Com EN2 em nível alto, o BQ24074 não usa o controle por tensão de entrada (VIN-DPM), que só existe nos modos USB. Com painel fraco, a carga é reduzida apenas pela queda da saída (DPPM). O painel não trabalha no ponto de maior potência, e a carga ao amanhecer precisa ser testada. Uma alternativa para a próxima revisão é EN2 = 0 e EN1 = 1: ativa o VIN-DPM e limita a entrada a 500 mA.
2. **Corrente do USB.** O limite de entrada é de cerca de 1 A e a placa não lê a corrente anunciada pela fonte USB-C. Use fonte de 5 V e 1,5 A ou mais.
3. **Temperatura da bateria.** TS usa resistor fixo de 10 kΩ, portanto não há proteção térmica da célula. Para uso no sol, troque R6 pelo NTC de 10 kΩ do pack.
4. **Tempo máximo de carga.** O temporizador é de 6,2 h. Uma célula acima de cerca de 2600 mAh, totalmente vazia, pode não completar a carga nesse tempo.
5. **Pluviômetro no IO2.** Esse pino é lido na partida e precisa estar em nível alto. Se o contato estiver fechado no reset, o ESP32-C3 pode não iniciar.
6. **Terminação do RS-485.** Com JP1 fechado, a polarização de 4,7 kΩ dá só 42 mV em repouso, abaixo dos 200 mV do receptor. Mantenha JP1 aberto em cabos curtos.
7. **RS-485 desligado.** O firmware coloca IO4, IO5 e IO6 em alta impedância antes de cortar 3V3_SENS, para não alimentar o SP3485 pelos pinos.
8. **Sonda de solo.** O mapa de registradores 7 em 1 varia entre fabricantes. Confira o manual da sonda.
