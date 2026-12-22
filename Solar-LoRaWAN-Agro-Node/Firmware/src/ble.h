/* BLE (NimBLE): configuracao e atualizacao OTA pela pagina Web Bluetooth (web/index.html).
 *
 * Servico   6e430001-7a6d-4c4e-8f2b-43616d706f4e
 *   CMD     ...0002  write          comando de texto (mesmos do console USB)
 *   RESP    ...0003  notify/read    resposta; cada resposta termina com '\n'
 *   OTA_CTL ...0004  write          "begin <tamanho>" | "end" | "abort"
 *   OTA_DAT ...0005  write          pedacos do .bin, em ordem */
#pragma once
#include <stdbool.h>

void ble_start(const char *name);
void ble_stop(void);
bool ble_connected(void);
