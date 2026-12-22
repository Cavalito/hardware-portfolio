/* Driver AT do RAK3172 (firmware de fabrica RUI3) na UART0. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "cn_config.h"
#include "cn_proto.h"

bool rak_init(void);
/* envia um comando e espera OK/ERROR; resp recebe a ultima linha de dado (sem o "AT+X=") */
bool rak_cmd(const char *cmd, char *resp, size_t resp_len, int timeout_ms);
bool rak_version(char *out, size_t len);
bool rak_get_deveui(uint8_t eui[8]);

/* aplica banda AU915, sub-banda, chaves etc. So reescreve se a config mudou (hash na NVS) */
enum { RAK_CFG_FAIL = -1, RAK_CFG_SAME = 0, RAK_CFG_APPLIED = 1, RAK_CFG_REJOIN = 2 };
int rak_apply_config(const cn_config_t *c, bool force);

bool rak_is_joined(void);
bool rak_join(int timeout_ms);

/* liga ou desliga a confirmacao do servidor; so escreve no modulo quando muda */
bool rak_set_confirmed(bool on);

/* envia e espera o fim das janelas RX. rx->len > 0 se veio downlink.
 * Com confirmed, RAK_TX_OK significa que o servidor confirmou */
typedef enum { RAK_TX_OK, RAK_TX_FAIL, RAK_TX_NOT_JOINED, RAK_TX_ERROR } rak_tx_t;
rak_tx_t rak_send(uint8_t port, const uint8_t *data, size_t len, bool confirmed, cn_rx_t *rx, int timeout_ms);

/* ultimo RSSI/SNR de downlink visto */
void rak_last_link(int *rssi, int *snr);
