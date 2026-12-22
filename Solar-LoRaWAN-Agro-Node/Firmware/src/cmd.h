/* Comandos de texto e configuracao em JSON - usados pelo BLE e pelo console USB.
 *
 * Comandos:
 *   status            JSON com bateria, rede, ultima medicao
 *   config            JSON com a configuracao (AppKey mascarada)
 *   set {json}        altera campos da configuracao, ex.: set {"interval_min":30}
 *   measure           mede agora e mostra o resultado (nao transmite)
 *   send              mede e transmite agora
 *   join              refaz o join
 *   keys              DevEUI / JoinEUI / AppKey completas (para cadastrar na rede)
 *   i2c               lista dispositivos no I2C (Qwiic)
 *   reboot | factory  reinicia | volta a configuracao de fabrica
 *   auth <pin>        libera alteracoes quando ha PIN configurado
 *   help */
#pragma once
#include <stddef.h>
#include <stdbool.h>

/* executa; resposta (texto ou JSON) em out. Devolve false em erro */
bool cmd_exec(const char *line, char *out, size_t out_len, bool *authed);
/* configuracao atual em JSON (show_key: AppKey completa) */
void cmd_config_json(char *out, size_t len, bool show_key);
void cmd_status_json(char *out, size_t len);
/* aplica um JSON parcial a configuracao; msg recebe o erro, se houver */
bool cmd_config_apply_json(const char *json, char *msg, size_t msg_len);
