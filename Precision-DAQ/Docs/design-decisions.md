# Decisões de projeto

| Assunto | Escolha | Motivo |
|---|---|---|
| Conversor | ADS124S08, 24 bits | um só chip traz multiplexador de 12 entradas, amplificador, fontes de corrente, referência, teste de fio aberto e CRC. Dispensa amplificadores e referência externos |
| Isolação | ISOW7741, 3+1 canais com conversor CC-CC interno | sinal e alimentação em uma peça só, sem transformador na placa |
| Sentido dos canais | relógio, dados e seleção indo; dados voltando | a SPI cabe nos 4 canais. O fim da conversão é lido no próprio pino de dados, sem gastar um quinto canal |
| MCU | STM32G031K8T6 | SPI, serial com DE por hardware e flash bastam; o mesmo do projeto da fonte USB-C |
| Relógio | oscilador interno de 16 MHz | 1 % de erro atende a serial até 115200 bit/s; dispensa cristal |
| Rede | RS-485 com Modbus RTU, THVD2410 | padrão de CLP; a peça suporta ±70 V no barramento |
| Buck | LMR36506R3, entrada até 65 V | sobra sobre os 53,3 V que o supressor de entrada deixa passar |
| RTD | 4 fios, 250 µA, medida ratiométrica com R15 de 4,02 kΩ | cancela o erro da corrente e a resistência do cabo |
| Resistores de precisão | Susumu RG: R15 com 0,05 % e shunts com 0,1 %, todos de 10 ppm/°C | a deriva é o que sobra depois de calibrar |
| Junta fria | PT1000 1206 ao lado do borne do termopar, no canto oposto ao dos limitadores de laço, lido pelo mesmo conversor | usa a mesma referência R15; evita outro chip e outro barramento |
| 4-20 mA | shunt de 49,9 Ω, com LM317M limitando em cerca de 37 mA | o laço em curto com 24 V não queima o shunt nem a fonte. Não há fusível para trocar |
| Proteção das entradas | 3 kΩ em 1206 e supressor de 36 V | um fio de 24 V na entrada errada injeta menos de 10 mA no conversor |
| Limite de AVDD | TL431 em 3,77 V | absorve a corrente que uma entrada mal ligada injeta no AVDD |
| Placa | 4 camadas, L2 de terra dos dois lados da isolação | mesmo padrão dos outros projetos |

## Isolação: para que serve e para que não serve

Serve para romper laços de terra entre os sensores e a rede. **Não é uma isolação de segurança certificada**: a placa não foi ensaiada e não deve separar pessoas da rede elétrica.

- Todos os canais do campo dividem o mesmo terra (AGND). **Eles não são isolados entre si.** Um termopar aterrado junto com um laço que tenha outra referência pode dar erro.
- Não há capacitor entre os dois terras. Ele reduziria a emissão do conversor CC-CC, mas criaria um caminho de alta frequência pela barreira. Se a placa for reprovada em emissão, este é o primeiro ponto a rever.
- ISO_EN é dreno aberto, porque o mesmo pino do ISOW7741 também sinaliza defeito.

## Medidas em sequência, não juntas

Os canais são medidos um de cada vez, com 720 ms por volta. Temperatura e corrente de processo mudam devagar, e a taxa baixa é o que permite rejeitar 50 e 60 Hz.

## Junta fria e RTD dividem a referência

Os dois passam por R15. Economiza um resistor caro, mas o fio F− do RTD fica ligado ao mesmo nó: um defeito elétrico nesse fio (por exemplo, encostado em 24 V) estraga também a junta fria e, com ela, o termopar. Fio apenas solto não causa isso.

## Limitações aceitas

| Limitação | Motivo |
|---|---|
| RTD de 2 ou 3 fios pede jumper no borne e volta a ter o erro do cabo | o circuito foi feito para 4 fios |
| PT1000 até 600 °C | tensão disponível para a fonte de corrente |
| Termopar em curto não é detectado | eletricamente é igual a um termopar na temperatura do borne |
| O laço perde até 4,5 V na placa | preço do limitador e do diodo contra inversão |
| O laço precisa de fonte externa | alimentar transmissores exigiria outro conversor isolado |
| Laço em curto ainda aquece um pouco a região da junta fria | as peças quentes ficaram o mais longe que 82 x 51,5 mm permitem; estimativa em [calculations.md](calculations.md#calor-na-junta-fria) |
| Botão só de SERVICE; o reset é pelo SWD ou desligando | menos furos e menos peças |
