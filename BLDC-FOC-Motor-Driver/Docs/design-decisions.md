# Decisões de projeto

| Assunto | Escolha | Motivo |
|---|---|---|
| Gate driver | DRV8323RS (RGZ, 7 × 7 mm) | integra 3 amplificadores de corrente, buck de 3,3 V, proteção por VDS e SPI: menos peças e menos área |
| MOSFETs | 6 × CSD18563Q5A, 60 V, 5,7 mΩ | margem sobre 24 V mais o grampo do TVS; carga de gate baixa; sem resistor de gate porque o driver controla a corrente de gate por SPI |
| Medição de corrente | 3 shunts de 5 mΩ no lado baixo, ligação Kelvin por net ties | permite amostrar duas ou três fases em qualquer setor; ADC1 e ADC2 simultâneos |
| MCU | STM32G431CBT6 | TIM1 com tempo morto e break, ADC sincronizado com o PWM, FDCAN, 170 MHz |
| Encoder | AS5047P na face de baixo, no centro, sobre o ímã do eixo | dispensa placa separada; conector J7 para encoder externo com CS próprio |
| Proteção de entrada | fusível 15 A, TVS bidirecional 30 V, MOSFET P contra inversão | o canal P conduz nos dois sentidos, então a energia de frenagem pode voltar à fonte |
| Frenagem | comparador TLV3012B + OU por diodo com o MCU + MOSFET com resistor externo | funciona sem firmware; o firmware pode antecipar o acionamento |
| Alimentação do freio | zener + seguidor a partir de VBUS | não depende do buck para o driver do freio |
| Shunt | Vishay WSLP2512, 5 mΩ, 1%, 3 W | o CSS2H de 5 mΩ a 1% da Bourns é só sob encomenda; o footprint serve às duas peças |
| Capacitores | Yageo, Samsung e Murata GCJ | os Murata GRM escolhidos antes estavam em fim de vida ou não recomendados para projeto novo |
| Comando | CAN (TCAN3413, que aceita FD) e UART | terminação de 120 Ω por jumper; o firmware usa CAN clássico a 500 kbit/s |
| VDDA / VREF | 3,3 V filtrado por 10 Ω | referência comum para o ADC e para os amplificadores do DRV |
| Placa | 4 camadas, camada 2 GND contínua | mesmo padrão dos outros projetos |

## Tensão máxima de entrada: 28 V

Os limiares nominais do freio (liga 31,7 V, desliga 30,7 V) ficam entre a entrada máxima e o TVS, que conduz a partir de 33,3 V. A faixa de entrada é que foi reduzida para 10 a 28 V (conta em `calculations.md`).

## Estado seguro

A ponte fica desligada em reset, sem firmware e em falha:

- INHx e INLx têm resistor interno de 100 kΩ para GND no DRV8323; os pinos do TIM1 ficam em alta impedância no reset.
- ENABLE tem R14 (10 kΩ) para GND: o driver nasce desabilitado.
- BRAKE passa por D5; com o pino do MCU solto, R9 mantém o driver do freio desligado.
- nFAULT vai ao break do TIM1 (PB12), que desliga o PWM por hardware.
- O freio não depende do MCU, mas depende dos 3,3 V, que alimentam o comparador. Sem 3,3 V não há freio, e o driver dele fica desligado.
- ENC_CS e EXT_CS têm pull-up (R30, R31); ENC_SCK e ENC_MOSI têm pull-down (R32, R33). O AS5047P não admite entrada solta, e com os dois CS altos os dois encoders não disputam MISO.
- CAN: TXD e STB têm pull-up interno no TCAN3413, então o nó nasce em espera e recessivo.

## Cuidados de firmware que vêm do esquemático

- PB4 (DRV_MISO) tem pull-down de UCPD no reset: escrever UCPD1_DBDIS antes de usar. PB6 não é usado.
- CAN_RX e CAN_TX em PA11/PA12 para não dividir o pino com BOOT0 (PB8).
- PC14 e PC15 só podem absorver corrente (até 3 mA) e não podem alimentar LED. Por isso D8 e D9 vão ao +3V3 e **acendem com nível baixo**, com cerca de 1,3 mA.
- O DRV8323 volta aos valores de fábrica ao energizar, em subtensão e sempre que ENABLE vai a zero: IDRIVE de 1 A / 2 A, VDS de 0,75 V, ganho 20 V/V e religamento automático após sobrecorrente. O firmware deve gravar e reler os registradores antes de habilitar o PWM. Valores do projeto: IDRIVE 60 / 120 mA, VDS 0,26 V, ganho 10 V/V, falha com travamento.
- nFAULT fica baixo por até 1 ms depois de ENABLE subir: limpar o break do TIM1 só depois disso. Antes de baixar ENABLE, desligar as seis entradas de PWM.
- Limitar a corrente de entrada a 8 A contínuos e reduzir a frenagem conforme VBUS sobe.

## Escolhas do firmware

- **PWM de 30 kHz e controle a 15 kHz:** acima da faixa audível, com folga de tempo no processador.
- **Comando repetido a cada 200 ms:** sem ele a ponte desliga. Um comando de ligar logo após o reset é ignorado.
- **Seguir outro módulo direto pelo CAN:** cada módulo publica a posição a cada 5 ms. Sem encoder válido ele se cala, para o seguidor parar em vez de seguir um valor velho.
- **Freio em dois níveis:** o firmware liga em 29,7 V, com limite de 25 W em média; o comparador, em 31,7 V, continua valendo sem o firmware.
- **VDDA medido pela referência interna:** o buck pode entregar de 3,16 a 3,41 V, e supor 3,3 V errava VBUS e corrente em até 4%. O firmware usa VREFINT e a calibração de fábrica. Os limiares do freio subiram 0,2 V para caber o erro que sobra (conta em `calculations.md`).
- **Limiar dos comparadores proporcional a VDDA:** fica entre 24,9 e 26,9 A. Não é corrigido porque a faixa linear do amplificador encolhe junto.
- **Limite de 8 A na entrada por controlador lento,** sobre a corrente estimada. Com valores instantâneos o limite oscilava na simulação.

## Limitações conhecidas

- O freio por hardware não tem limite de tempo: sem firmware, com uma fonte acima do limiar ou frenagem prolongada, o resistor externo conduz enquanto a tensão estiver alta, e pode passar da potência média nominal. Usar resistor com margem térmica ou proteção própria. O acionamento pelo MCU deve ter limite de tempo e de ciclo de trabalho no firmware.

- F1 (0453015) interrompe 50 A a 65 V: não protege contra uma fonte com corrente de curto muito alta.
- Capacitores de 50 V têm pouca folga sobre o grampo de 48,4 V do TVS em surtos de alta energia.
- Com 3,3 V ausente e VBUS presente, a entrada do comparador recebe tensão pelo divisor; a corrente é limitada a microampères pelos 220 kΩ.
- Ligar os cabos com a fonte energizada pode passar da corrente pulsada de Q1; não há partida suave (conta em `calculations.md`).
- A proteção contra inversão vale para a placa descarregada, não para troca de polaridade com o barramento carregado.
- UART (J6) e encoder externo (J7) têm só 100 Ω em série: servem para 3,3 V e cabos curtos, sem proteção contra ESD ou 5 V. PB10 não tolera 5 V.
- J7 divide MISO com o encoder da placa, que aceita até 50 pF de carga: cabo curto e clock reduzido.
- Sem ensaios em bancada: térmica, EMI e proteções não foram medidas.
