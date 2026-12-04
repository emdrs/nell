#ifndef C_BLOCK_H
#define C_BLOCK_H

#include "../api.h"

/* Registra o bloco nomeado embutido '#C' na instância de NellAPI.
   Retorna 1 em sucesso, 0 em falha. */
int nell_register_c_block(NellAPI *api);

#endif /* C_BLOCK_H */
