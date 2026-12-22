# CampoNode: formato dos dados LoRaWAN

O decoder pronto está em `decoder/camponode_decoder.js` e serve para TTN v3 e ChirpStack v4. Inteiros são big-endian.

## Uplink de dados (porta 2)

| Bytes | Campo | Unidade |
|---|---|---|
| 0 | versão do formato (1) | |
| 1 | flags (tabela abaixo) | |
| 2–3 | bateria | mV (u16) |
| se flag b0 | temperatura do ar (i16), umidade do ar (u16) | 0,01 °C / 0,01 % |
| se flag b1 | umidade do solo, sensor capacitivo (u16), leitura crua (u16) | 0,1 % / mV |
| se flag b2 | chuva desde o último uplink confirmado (u16) | 0,01 mm |
| se flag b3 | preset (u8), n (u8), n registradores Modbus (u16 cada) | crus |

**Flags**
- b0: SHT40 ok
- b1: sensor capacitivo ok
- b2: pluviômetro ativo
- b3: sonda Modbus ok
- b4: sonda Modbus não respondeu
- b5: bateria baixa (a sonda de 12 V não foi ligada)
- b6: bateria crítica (o intervalo fica ×4)

**Chuva.** Quando há chuva a enviar, o uplink é confirmado, mesmo com `confirmed` desligado. Sem a confirmação do servidor, a chuva continua acumulando e vai no próximo envio. Se só a confirmação se perder, essa chuva pode ser somada duas vezes.

**Preset 1 (sonda de solo 7 em 1).** Registradores 0x0000 a 0x0006. A ordem varia entre fabricantes: confira o manual da sonda.

| Ordem | Grandeza | Escala |
|---|---|---|
| 1 | umidade | ×0,1 % |
| 2 | temperatura (com sinal) | ×0,1 °C |
| 3 | condutividade (EC) | µS/cm |
| 4 | pH | ×0,1 |
| 5–7 | N, P, K | mg/kg |

O decoder já converte o preset 1 para nomes e unidades. O preset 0 (genérico) entrega os registradores crus.

## Uplink de status (porta 3)

É enviado ao ligar ou resetar, ou quando um downlink pede.

| Bytes | Campo |
|---|---|
| 0–2 | versão do firmware (maior.menor.patch) |
| 3 | motivo do reset (`esp_reset_reason_t`) |
| 4–5 | intervalo de envio, em minutos |
| 6 | sub-banda AU915 |
| 7 | b0 Modbus, b1 chuva, b2 solo, b3 ADR, b4 confirmado |
| 8 | versão do formato de payload |

## Downlink de comandos (porta 10)

Um downlink pode levar vários comandos em sequência.

| Opcode | Argumentos | Efeito |
|---|---|---|
| `01` | u16 | intervalo em minutos (1–1440) |
| `02` | | reiniciar |
| `03` | u8 | liga (1) ou desliga (0) a sonda Modbus |
| `04` | u16 | chuva por basculada, em µm (200 = 0,2 mm) |
| `05` | | pede um uplink de status |
| `06` | | refaz o join |
| `07` | u8 | uplink confirmado: liga/desliga |
| `08` | u8 | ADR: liga/desliga |
| `09` | u8 end, u8 preset, u16 reg, u8 qtd | configura a sonda Modbus |
| `0A` | u16 | aquecimento da sonda, em ms |

**Exemplos (hex)**
- `01001E`: intervalo de 30 min.
- `01003C05`: intervalo de 60 min e pede status.
- `0300`: desliga a sonda.

**JSON aceito pelo `encodeDownlink`:**
```json
{ "interval_min": 30, "status": true }
```
