# Firmware do CampoNode

Firmware do ESP32-C3-MINI-1 da placa CampoNode v3. Ele lê sensores agrícolas e envia os dados por LoRaWAN AU915, usando o RAK3172 com o firmware RUI3 de fábrica (comandos AT). Entre as medições a placa fica em deep-sleep.

> **Situação:** o código compila sem avisos e passa nos testes de lógica (payload, Modbus, CRC, parser AT e decoder). **Ainda não foi validado na placa real.** Antes de ir a campo, siga [docs/teste_bancada.md](docs/teste_bancada.md).

## O que ele faz

| Item | Comportamento |
|---|---|
| Ciclo | Mede e transmite a cada **15 min** (o intervalo muda pelo app ou por downlink). Fica acordado só alguns segundos. |
| LoRaWAN | OTAA, AU915 **sub-banda 2** (TTN e a maioria dos gateways), ADR ligado, classe A. Usa o **DevEUI do próprio RAK3172**. No primeiro boot gera uma **AppKey única**. |
| SHT40 | Temperatura e umidade do ar, no I²C. |
| Sonda RS-485 | Modbus RTU. Preset **solo 7 em 1** (end. 1, 4800 baud, reg. 0–6) ou genérico. A sonda é alimentada pelo boost de 12 V, que só liga durante a leitura. |
| Sensor capacitivo | Entrada J6, umidade de 0 a 100 % com calibração seco/molhado. |
| Pluviômetro | Báscula de **0,2 mm**. Conta também com a placa dormindo (acorda ~50 ms por basculada). Com chuva a enviar, o nó pede confirmação ao servidor; sem ela, a chuva acumula para o próximo envio. |
| Bateria | Abaixo de 3,4 V não liga o 12 V. Abaixo de 3,2 V o intervalo fica ×4. |
| Configuração | Página **Web Bluetooth** pelo celular ([web/index.html](web/index.html)) ou comandos no **USB-C**. |
| Atualização | Pelo USB-C (PlatformIO/esptool) ou **OTA por Bluetooth**, pela mesma página. A partição de reserva permite rollback. |
| Qwiic | O comando `i2c` lista o que estiver conectado (por enquanto só lista). |

## Plug and play: do zero ao primeiro dado

1. **Gravar o firmware**, uma vez só, pelo USB-C.
   - Com o PlatformIO instalado, ligue a placa ao PC e rode `pio run -t upload` nesta pasta.
   - Para gerar um arquivo único, que pode ser gravado pelo navegador, veja [Compilar](#compilar).
2. **Ligar a bateria.** O LED azul pisca 3 vezes e depois a cada 2 s. É a **janela de configuração de 3 min**: Bluetooth e USB ficam ativos.
3. **Abrir a página** `web/index.html` no Chrome do celular ou do PC e tocar em **Conectar → CampoNode-XXXX → Mostrar chaves**.
4. **Cadastrar o nó** no TTN (ou ChirpStack):
   - *End device → manually*
   - LoRaWAN 1.0.3, plano **AU915 FSB 2**
   - DevEUI, JoinEUI e AppKey como a página mostrou.
   - Em *Payload formatters*, cole [decoder/camponode_decoder.js](decoder/camponode_decoder.js).
5. Aperte **RESET**. O nó faz o join, manda um status (porta 3) e a primeira medição (porta 2). Depois dorme.

**Rede Netmore (ou outra operadora).** Pela página, mude a sub-banda e o JoinEUI/AppKey. O nó reaplica a configuração no RAK3172 e refaz o join.

## LED e botões

| Situação | LED |
|---|---|
| Ligou ou resetou | 3 piscadas |
| Janela de configuração aberta | piscada curta a cada 2 s |
| Tentando join | aceso |
| Uplink enviado | piscada rápida |
| Configuração de fábrica | 10 piscadas rápidas |

- **RESET:** abre a janela de configuração (3 min, prorrogada enquanto houver uso).
- **BOOT, durante a janela:** um toque mede e transmite na hora. Segurar 10 s volta à configuração de fábrica (gera uma AppKey nova).
- **BOOT segurado ao ligar:** entra no modo de gravação do ESP32-C3 (ROM). Use só se a gravação pelo USB falhar.

## Comandos (USB a 115200, ou o campo "Avançado" da página)

```
status                      leituras, rede, RSSI
config                      configuração (AppKey mascarada)
keys                        DevEUI / JoinEUI / AppKey completas
set {"interval_min":30}     altera qualquer campo da configuração (JSON parcial)
measure | send | join       mede | mede e transmite | refaz o join
cal dry | cal wet           calibra o sensor capacitivo (no ar | na água)
i2c                         procura dispositivos no I2C/Qwiic
reboot | factory            reinicia | configuração de fábrica
auth <pin>                  libera alterações pelo BLE quando há PIN
```

Campos do `set`:
- Gerais: `name`, `interval_min`, `ble_pin`.
- LoRaWAN: `dev_eui`, `join_eui`, `app_key`, `subband`, `adr`, `dr`, `confirmed`, `port`.
- Sonda: `modbus_en`, `modbus_addr`, `modbus_preset` (1 = solo 7 em 1, 0 = genérico), `modbus_start`, `modbus_count`, `modbus_baud`, `probe_warmup_ms`.
- Chuva e solo: `rain_en`, `rain_mm_per_tip`, `soil_en`, `soil_dry_mv`, `soil_wet_mv`.
- Bateria: `low_batt_mv`, `crit_batt_mv`.

Formato dos dados e dos downlinks: [docs/payload.md](docs/payload.md).

## Compilar

```
pip install platformio
pio run                  # compila (ESP-IDF, ESP32-C3)
pio run -t upload        # grava pelo USB-C
pio device monitor       # console
pio test -e native       # testes de lógica no PC
node decoder/test_decoder.js
```

Para juntar tudo em um só `camponode_full.bin`, depois de compilar:

```
pip install esptool
cd .pio/build/camponode
python -m esptool --chip esp32c3 merge-bin -o camponode_full.bin 0x0 bootloader.bin 0x8000 partitions.bin 0xf000 ota_data_initial.bin 0x20000 firmware.bin
```

Grave esse arquivo no endereço **0x0** pela página <https://espressif.github.io/esptool-js/>, no Chrome.

| Uso de memória | Valor |
|---|---|
| Flash | 559.950 bytes, 28,5 % da partição |
| RAM | 18.348 bytes, 5,6 % |

O PlatformIO **não aceita espaço no caminho do projeto**. Se for o caso, copie a pasta `Firmware` para outro lugar.

## Organização

```
src/core/      lógica pura, testada no PC: config, payload, downlink, Modbus, CRC SHT40, parser AT
src/board.h    mapa de pinos
src/hw.c       energia (3V3_SENS, boost 12 V), LED/BOOT, ADC
src/rain.c     pluviômetro (interrupção + wake por GPIO, contador na RTC)
src/sensors.c  SHT40, varredura I2C, Modbus RTU no SP3485
src/rak3172.c  driver AT do RUI3 (configuração, join, envio, downlink)
src/app.c      ciclo de medição e transmissão
src/ble.c      GATT de configuração e OTA (NimBLE)
src/console.c  console USB e fila de comandos
src/cmd.c      comandos e configuração em JSON
src/main.c     boot, janela de configuração, deep-sleep
web/           página Web Bluetooth
decoder/       payload formatter TTN/ChirpStack + teste
test/          testes Unity (pio test -e native)
```

## Pinos (ESP32-C3)

| GPIO | Função | GPIO | Função |
|---|---|---|---|
| 0 | VBAT/2 (ADC) | 7 | I²C SCL |
| 1 | sensor de solo (ADC) | 8 | I²C SDA |
| 2 | pluviômetro (ativo em 0) | 9 | BOOT + LED (LED acende em 0) |
| 3 | BOOST_EN (1 = 12 V) | 10 | SENS_EN_N (0 = 3V3_SENS) |
| 4 / 5 / 6 | RS-485 RO / DI / DE | 20 / 21 | UART do RAK3172 |
