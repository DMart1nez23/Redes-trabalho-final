#ifndef ROUTING_H
#define ROUTING_H

/* ============================================================
 * Etapa 2 - Tabela de roteamento
 * Cada rota contem: rede de destino, mascara (prefixo) e
 * proximo salto. Permite adicionar e armazenar varias rotas.
 * ============================================================ */

#define MAX_ROUTES 16
#define ROUTE_IP_LEN 16   /* "255.255.255.255" + '\0' */

typedef struct {
    char network[ROUTE_IP_LEN];   /* rede de destino   */
    int  prefix;                  /* mascara (ex.: 24) */
    char next_hop[ROUTE_IP_LEN];  /* proximo salto     */
} Route;

typedef struct {
    Route entries[MAX_ROUTES];
    int   count;
} RoutingTable;

/* Inicializa a tabela (vazia) */
void routing_init(RoutingTable* t);

/* Adiciona uma nova rota. Retorna 1 em sucesso, 0 em erro */
int routing_add(RoutingTable* t, const char* network, int prefix,
                const char* next_hop);

/* Etapa 3 - busca de rota com Longest Prefix Match.
 * Retorna o IP do proximo salto, ou NULL se nao houver rota. */
const char* routing_lookup(const RoutingTable* t, const char* dst_ip);

/* Exibe a tabela de roteamento */
void routing_print(const RoutingTable* t);

#endif /* ROUTING_H */
