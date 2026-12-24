# Decisões de projeto

| Assunto | Escolha | Motivo |
|---|---|---|
| LEDs | 137 brancos 0603, passo de 3,5 mm, em círculo | formam um disco de 13 células de lado a lado; neve é branca, e uma cor só permite um driver único |
| Driver | IS31FL3733, 12 x 16 | corrente constante sem 137 resistores, PWM de 8 bits por LED e desligamento por pino |
| Bateria | Li-Po LP503035, 500 mAh, com proteção | cabe na base; o datasheet traz os limites de carga, descarga e temperatura |
| Carregador | BQ24074 | alimenta a placa e carrega a célula por caminhos separados, então dá para usar durante a carga; suporta 28 V na entrada |
| Regulador de 3,0 V | MCP1700, 1,6 µA | o consumo dormindo depende dele |
| Sensor | LIS2DH12 | mede com 3 µA e avisa por interrupção |
| Som | PAM8302A com alto-falante de 20 x 13 mm | liga direto na bateria e desliga por pino |
| MCU | STM32G031K8T6 | o firmware usa 10 KB de flash; mesmo chip de outros projetos |
| Relógio | oscilador interno de 16 MHz | 1 % de erro não muda a física nem desafina a música de forma audível |
| Conector USB-C | vertical, na parte de trás | a placa fica em pé e o cabo sai para trás |
| Placa | redonda, 58 mm, 4 camadas | L2 é terra contínuo; L3 leva alimentação e as colunas dos LEDs |

## Bateria com segurança

- Só use célula **com circuito de proteção**. Ele corta em 2,75 V e em 4,275 V.
- **O pino 1 do J2 é o positivo.** Não há padrão entre vendedores: confira com o multímetro antes de ligar. A placa tem `+` e `−` gravados.
- Q1 bloqueia uma célula ligada ao contrário. É uma segunda barreira, não uma licença para ligar errado: com o USB conectado ainda passam alguns miliampères.
- A carga é de no máximo 245 mA, dentro dos 250 mA da célula.
- O termistor RT1 vai preso à célula. Sem ele a placa não carrega.
- Com o USB conectado, o programa nunca dorme, nem com o globo desligado: é ele que mantém a carga entre 11 e 44 °C.
- Na [base](../Mec%C3%A2nica/README.md), a célula tem compartimento próprio, com folga para inchar.

## USB-C

R1 e R2, de 5,1 kΩ, identificam a placa como consumidora de 5 V. Não há dados: os pinos D+ e D− ficam soltos. CC1 e CC2 têm proteção contra descarga eletrostática (D2) e a entrada tem o supressor D1.

## Sensor e eixos

O sensor fica na face de trás, a 12 mm do centro. Olhando a placa de frente:

| Placa | Eixo do LIS2DH12 |
|---|---|
| direita | −Y |
| cima | −X |
| frente | −Z |

Em pé e parado, X lê −1 g. A conversão está em `Firmware/Src/motion.c`, com teste próprio, e a simulação gira a placa em 16 ângulos para conferir que a neve vai para o lado de baixo.

O acelerômetro sente qualquer aceleração, não só a gravidade. É por isso que sacudir funciona, e também por que a neve reage um pouco a batidas na mesa.

## Física da neve

48 flocos em uma grade de 137 células, com posições fracionárias. Cada passo de 20 ms aplica gravidade, atrito e, ao sacudir, impulsos sorteados. Um floco não entra na célula de outro: escorrega para o lado, e o monte acompanha a inclinação. Só há contas com inteiros, porque o Cortex-M0+ não tem ponto flutuante.

## Música

Duas melodias em domínio público, transcritas nota por nota:

- **Noite Feliz** (*Stille Nacht*), melodia de Franz Xaver Gruber, 1818;
- **Jingle Bells**, de James Lord Pierpont, 1857, só o refrão na forma tradicional.

O acompanhamento é uma nota grave por compasso, escrita para este projeto. Nenhum arranjo ou gravação foi usado.

## L3 com sinais

A camada de alimentação também leva as colunas dos LEDs. Em uma placa de 58 mm com LEDs em quase toda a frente, elas não cabem só nas faces. As colunas mudam devagar e têm terra contínuo logo acima, em L2.

## Linha de baixo

A última linha de 5 LEDs divide a linha elétrica SW12 com a penúltima, usando colunas livres. Assim o disco fica simétrico com um driver só.
