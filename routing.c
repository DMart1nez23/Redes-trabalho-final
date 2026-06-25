#include "routing.h"
#include <stdio.h>
#include <string.h>
#include <arpa/inet.h>

/* Converte "a.b.c.d" para inteiro de 32 bits (host byte order) */
static unsigned int ip_to_uint(const char* ip) {
    struct in_addr addr;
    if (inet_pton(AF_INET, ip, &addr) != 1)
        return 0;
    return ntohl(addr.s_addr);
}

void routing_init(RoutingTable* t) {
    t->count = 0;
}

int routing_add(RoutingTable* t, const char* network, int prefix,
                const char* next_hop) {
    if (t->count >= MAX_ROUTES) {
        printf("[ROUTE] Tabela de roteamento cheia\n");
        return 0;
    }
    if (prefix < 0 || prefix > 32) {
        printf("[ROUTE] Prefixo invalido: %d\n", prefix);
        return 0;
    }
    strncpy(t->entries[t->count].network,  network,  ROUTE_IP_LEN - 1);
    t->entries[t->count].network[ROUTE_IP_LEN - 1] = '\0';
    t->entries[t->count].prefix = prefix;
    strncpy(t->entries[t->count].next_hop, next_hop, ROUTE_IP_LEN - 1);
    t->entries[t->count].next_hop[ROUTE_IP_LEN - 1] = '\0';
    t->count++;
    printf("[ROUTE] Rota adicionada: %s/%d -> %s\n", network, prefix, next_hop);
    return 1;
}

/* Longest Prefix Match: usa a mascara de cada rota (e nao texto)
 * e escolhe sempre a rota mais especifica (maior prefixo). */
const char* routing_lookup(const RoutingTable* t, const char* dst_ip) {
    int best_prefix = -1;            /* garante o maior prefixo */
    const char* best_next_hop = NULL;
    unsigned int dst = ip_to_uint(dst_ip);

    for (int i = 0; i < t->count; i++) {
        int p = t->entries[i].prefix;
        /* mascara a partir do prefixo (prefixo 0 = rota default) */
        unsigned int mask = (p == 0) ? 0u : (0xFFFFFFFFu << (32 - p));
        unsigned int net  = ip_to_uint(t->entries[i].network);

        if ((dst & mask) == (net & mask) && p > best_prefix) {
            best_prefix   = p;
            best_next_hop = t->entries[i].next_hop;
        }
    }
    return best_next_hop;
}

void routing_print(const RoutingTable* t) {
    printf("\n========== TABELA DE ROTEAMENTO ==========\n");
    printf("%-16s %-8s %-16s\n", "REDE", "PREFIXO", "PROX. SALTO");
    printf("------------------------------------------\n");
    for (int i = 0; i < t->count; i++)
        printf("%-16s /%-7d %-16s\n",
               t->entries[i].network, t->entries[i].prefix,
               t->entries[i].next_hop);
    printf("==========================================\n\n");
}
