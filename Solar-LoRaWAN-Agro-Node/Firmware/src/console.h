/* Console de texto no USB-C (USB-Serial/JTAG nativo do ESP32-C3) e fila de comandos compartilhada com o BLE */
#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef void (*cmd_reply_fn)(const char *text);

void console_start(void);
/* enfileira um comando; a resposta vai para reply (chamado na task de comandos) */
bool cmd_queue(const char *line, cmd_reply_fn reply, bool *authed);
