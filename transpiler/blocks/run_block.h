#ifndef RUN_BLOCK_H
#define RUN_BLOCK_H

#include "../api.h"

/* Registra o bloco nomeado '#run' no NellAPI, mantendo referências aos
   caminhos de trabalho para localizar os headers do tradutor. */
int nell_register_run_block(NellAPI *api, const char *working_directory,
                            const char *argv0);

#endif /* RUN_BLOCK_H */
