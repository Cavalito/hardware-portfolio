# Roteiro de teste de bancada (primeira placa)

Faça na ordem. Cada etapa só depende das anteriores. Use uma fonte com limite de corrente (100 mA) nas primeiras energizações.

## 1. Energia, sem firmware
1. Ligue a bateria com limite de 100 mA. Meça +3V3 (3,3 V ± 3 %).
2. 3V3_SENS e VBOOST devem estar **desligados**: R19 e o pull-down do Q3 garantem isso sem firmware.
3. Ligue o USB-C. O BQ24074 deve carregar (LED de carga aceso).

## 2. Gravação e console
1. Grave o firmware (README, passo 1).
2. `pio device monitor` ou qualquer terminal a 115200: deve aparecer `CampoNode fw 1.0.0` e o prompt `>`.
3. `status`: confira `vbat_mv` com o multímetro (erro aceitável ±50 mV; o divisor é 470k/470k).
4. Mostrando `rak: "sem resposta"`:
   - Confira a UART: TXD0/IO21 vai para o RX do RAK e RXD0/IO20 para o TX.
   - Confira se o RAK3172 está com o firmware RUI3 de fábrica (`AT+VER=?` por TP5 (RX do módulo) e TP6 (TX do módulo), com um adaptador de 3,3 V).

## 3. Sensores
| Teste | Esperado |
|---|---|
| `i2c` | `0x44` (SHT40), mais o que estiver no Qwiic |
| `measure` e depois `status` | `air_temp_c` e `air_rh` coerentes |
| Sensor capacitivo no ar: `cal dry`; na água: `cal wet`; depois `measure` | `soil_pct` perto de 0 no ar e de 100 na água |
| Sonda 7 em 1 ligada em J5 (12V/A/B/GND): `measure` | `probe_ok: true` e 7 registradores |
| Feche o contato do pluviômetro 5 vezes; `status` | `rain_mm: 1.0` |

**Sonda sem resposta.** Confira, nesta ordem:
- A/B invertidos.
- Baud e endereço da sonda: `set {"modbus_baud":9600}` / `set {"modbus_addr":2}`.
- O tempo de aquecimento: `set {"probe_warmup_ms":3000}`.
- No osciloscópio: DE deve subir só durante o pedido; o 12 V deve aparecer em VBOOST durante a leitura.

## 4. LoRaWAN
1. Cadastre o nó (README, passo 4). Precisa de um gateway AU915 FSB2 por perto.
2. `join`: o LED fica aceso até o join; depois `status` mostra `joined: true`.
3. `send`: no console do TTN chegam a porta 3 (status) e a porta 2 (dados) já decodificados.
4. Mande o downlink `01 00 02` na porta 10 (intervalo de 2 min). No uplink seguinte, `config` mostra `interval_min: 2`.

## 5. Consumo e deep-sleep
1. Espere a janela de 3 min fechar. O LED para de piscar e a placa dorme.
2. Corrente média dormindo: **meta < 100 µA**.
   - Inclui o RAK3172 em LPM, o quiescente do BQ24074/LDO e o divisor da bateria (~4 µA).
   - Se der muito mais: confira se o 3V3_SENS desligou (Q1) e se os pinos do RS-485 ficaram em alta impedância.
3. Feche o contato do pluviômetro com a placa dormindo. Ela acorda por ~50 ms; o total aparece no próximo uplink.
4. Acordando pelo timer: o pico do TX dura ~1–2 s; depois a placa dorme.

## 6. OTA por Bluetooth
1. Aperte RESET, conecte pela página e envie o `firmware.bin` (não o `_full`).
2. Ao terminar, o nó reinicia. `status` mostra a versão nova.
3. Se a versão nova travar antes de chamar `esp_ota_mark_app_valid_cancel_rollback()`, o bootloader volta para a anterior.
