# Decisões de projeto

| Assunto | Escolha | Motivo |
|---|---|---|
| Proteção contra inversão | MOSFET canal P de 100 V (Q1) | um surto negativo com a placa energizada põe até 94 V entre dreno e fonte; um FET de 60 V não serviria |
| TVS de entrada | SMCJ36CA, bidirecional | não conduz com a alimentação invertida, então o fusível não queima em erro de ligação |
| Buck | LMR36506R3 | 65 V em operação, acima do grampo de 58,1 V do TVS |
| Frequência | 1 MHz, com RT em VCC | a 36 V o tempo ligado (92 ns) ainda fica acima do mínimo |
| MCU | STM32G0B1CBT6 | FDCAN, USART com DE por hardware e núcleo simples |
| CAN | TCAN3413, 3,3 V | dispensa um segundo regulador de 5 V e suporta ±58 V |
| RS-485 | THVD2410, 500 kbps | falha segura interna, ±70 V e bordas lentas |
| Isolação dos barramentos | não há | reduz custo e área; a rede precisa de GND comum |
| Entradas | opto quádruplo com zener em série | limiar definido e corrente limitada só por resistores de 9 a 36 V |
| Comum das entradas | único, DI_COM | isolado do GND; aceita sensores PNP |
| Saídas | DRV8803, low-side | quatro canais com proteção e diodos de grampo em um CI |
| Endereço | chave DIP de 8 posições | 6 para endereço, 1 para taxa e 1 para protocolo |
| Pull-ups da DIP | internos do MCU | economiza 8 resistores; leitura só na partida |
| LEDs de entrada | não há | o estado pode ser lido pelo barramento; o LED em série alteraria o limiar |
| Nome das redes ativas em nível baixo | sufixo `_N` | DI1_N a DI4_N, DO_EN_N, DO_FAULT_N |
| Redes de alimentação | globais: +24V, +3V3, GND e PE | demais sinais passam por ports e entradas de folha |

## Limitações conhecidas

1. **Cargas com fonte própria.** Os diodos de VCLAMP ligam cada saída ao +24V da placa. Se a carga usar outra fonte mais alta, ou se a placa estiver desligada, a corrente entra na placa pelo diodo. As cargas devem usar o +24V do borne J7.
2. **Proteção por canal.** O DRV8803 só corta entre 2,3 e 3,8 A. O limite de 0,5 A por canal é responsabilidade de quem liga a carga.
3. **Botão de boot.** PA14 divide a função com SWCLK. De fábrica, o pino BOOT0 é ignorado (`nBOOT_SEL` = 1). O firmware ou o gravador precisa zerar esse bit para o botão funcionar.
4. **Surto nos barramentos.** O TVS de linha é dimensionado para ESD e transitórios rápidos, não para surtos de alta energia.
5. **Saída a 9 V.** O DRV8803 exige 8,2 V. Com 9 V na entrada e carga alta, a folga é de poucos décimos de volt.
