/* Configuração e calibração nas duas últimas páginas da flash. */
#ifndef STORE_H
#define STORE_H

#include <stdbool.h>

#include "config.h"

/* Falso quando não há registro válido; *c recebe os valores de fábrica. */
bool store_load(config_t *c);
bool store_save(const config_t *c);

#endif
