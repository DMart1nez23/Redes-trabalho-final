#include "arp.h"
#include <stdio.h>
#include <string.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/time.h>

static int _cache_lookup(ARPCache* cache, const char* ip, char* mac_out) {
    int i;
    for (i = 0; i < ARP_CACHE_SIZE; i++) {
        if (cache->entries[i].valid &&
            strcmp(cache->entries[i].ip, ip) == 0) {
            /* Entrada expirou? Entao e "removida" do cache (como em redes reais)
               e o ARP precisa ser resolvido novamente. */
            if (time(NULL) >= cache->entries[i].expires_at) {
                cache->entries[i].valid = 0;
                cache->count--;
                printf("[ARP] Entrada de %s expirou e foi removida do cache\n", ip);
                return 0;
            }
            strncpy(mac_out, cache->entries[i].mac, MAC_LEN - 1);
            mac_out[MAC_LEN - 1] = '\0';
            return 1;
        }
    }
    return 0;
}

static void _cache_insert(ARPCache* cache, const char* ip, const char* mac) {
    int i;
    for (i = 0; i < ARP_CACHE_SIZE; i++) {
        if (!cache->entries[i].valid) {
            strncpy(cache->entries[i].ip,  ip,  IP_LEN  - 1);
            strncpy(cache->entries[i].mac, mac, MAC_LEN - 1);
            cache->entries[i].ip[IP_LEN   - 1] = '\0';
            cache->entries[i].mac[MAC_LEN - 1] = '\0';
            cache->entries[i].valid = 1;
            cache->entries[i].expires_at = time(NULL) + ARP_CACHE_TTL;
            cache->count++;
            printf("[ARP] Entrada %s -> %s adicionada ao cache (expira em %ds)\n",
                   ip, mac, ARP_CACHE_TTL);
            return;
        }
    }
    printf("[ARP] Cache cheio!\n");
}

int arp_resolve(const char* my_ip, const char* my_mac,
                const char* target_ip, char* mac_out,
                const char* broadcast_ip) {
    int sockfd, opt = 1;
    struct sockaddr_in dest_addr, sender_addr;
    socklen_t addr_len = sizeof(sender_addr);
    ARPMessage msg, reply;

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    setsockopt(sockfd, SOL_SOCKET, SO_BROADCAST, &opt, sizeof(opt));
    setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&msg, 0, sizeof(msg));
    msg.type = ARP_REQUEST;
    strncpy(msg.sender_ip,  my_ip,     IP_LEN  - 1);
    strncpy(msg.sender_mac, my_mac,    MAC_LEN - 1);
    strncpy(msg.target_ip,  target_ip, IP_LEN  - 1);

    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family      = AF_INET;
    dest_addr.sin_port        = htons(ARP_PORT);
    dest_addr.sin_addr.s_addr = inet_addr(broadcast_ip);
    sendto(sockfd, &msg, sizeof(msg), 0,
           (struct sockaddr*)&dest_addr, sizeof(dest_addr));

    printf("[ARP] REQUEST: quem tem %s?\n", target_ip);

    struct timeval timeout;
    timeout.tv_sec  = 2;
    timeout.tv_usec = 0;
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    int received = recvfrom(sockfd, &reply, sizeof(reply), 0,
                            (struct sockaddr*)&sender_addr, &addr_len);
    close(sockfd);

    if (received > 0 &&
        reply.type == ARP_REPLY &&
        strcmp(reply.sender_ip, target_ip) == 0) {
        strncpy(mac_out, reply.sender_mac, MAC_LEN - 1);
        mac_out[MAC_LEN - 1] = '\0';
        printf("[ARP] REPLY: %s → %s\n", target_ip, mac_out);
        return 1;
    }

    printf("[ARP] TIMEOUT: ninguém respondeu por %s\n", target_ip);
    return 0;
}

void arp_listener(const char* my_ip, const char* my_mac) {
    int sockfd, opt = 1;
    struct sockaddr_in listen_addr, requester_addr;
    socklen_t addr_len = sizeof(requester_addr);
    ARPMessage msg, reply;

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&listen_addr, 0, sizeof(listen_addr));
    listen_addr.sin_family      = AF_INET;
    listen_addr.sin_port        = htons(ARP_PORT);
    listen_addr.sin_addr.s_addr = INADDR_ANY;
    bind(sockfd, (struct sockaddr*)&listen_addr, sizeof(listen_addr));

    printf("[ARP] Listener ativo: %s\n", my_ip);

    while (1) {
        recvfrom(sockfd, &msg, sizeof(msg), 0,
                 (struct sockaddr*)&requester_addr, &addr_len);

        if (msg.type != ARP_REQUEST) continue;
        if (strcmp(msg.target_ip, my_ip) != 0) continue;

        memset(&reply, 0, sizeof(reply));
        reply.type = ARP_REPLY;
        strncpy(reply.sender_ip,  my_ip,        IP_LEN  - 1);
        strncpy(reply.sender_mac, my_mac,        MAC_LEN - 1);
        strncpy(reply.target_ip,  msg.sender_ip, IP_LEN  - 1);

        sendto(sockfd, &reply, sizeof(reply), 0,
               (struct sockaddr*)&requester_addr, sizeof(requester_addr));

        printf("[ARP] resposta: %s -> %s\n", my_ip, my_mac);
    }
}

// ─── SENDTO COM ARP ──────────────────────────────────────────────────────────
int arp_sendto(
    int         sockfd,
    void*       buf,
    size_t      len,
    const char* my_ip,
    const char* my_mac,
    const char* target_ip,
    const char* broadcast_ip,
    ARPCache*   cache
) {
    char mac_out[MAC_LEN];

    if (_cache_lookup(cache, target_ip, mac_out)) {
        printf("[ARP] Cache hit: %s → %s\n", target_ip, mac_out);
    } else {
        printf("[ARP] Cache miss para %s → fazendo broadcast...\n", target_ip);
        if (!arp_resolve(my_ip, my_mac, target_ip, mac_out, broadcast_ip)) {
            printf("[ARP] Falha ao resolver %s → pacote descartado\n", target_ip);
            return -1;
        }
        _cache_insert(cache, target_ip, mac_out);
    }

    arp_cache_print(cache);

    struct sockaddr_in dest_addr;
    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family      = AF_INET;
    dest_addr.sin_port        = htons(8080);
    dest_addr.sin_addr.s_addr = inet_addr(target_ip);

    printf("[ARP] Enviando via sendto: src=%s dst=%s mac=%s\n",
           my_ip, target_ip, mac_out);

    return sendto(sockfd, buf, len, 0,
                  (struct sockaddr*)&dest_addr, sizeof(dest_addr));
}

void arp_cache_print(const ARPCache* cache) {
    char buf[1024];
    int  pos = 0;
    int  i, teve = 0;

    pos += snprintf(buf + pos, sizeof(buf) - pos,
        "\n┌─────────────────────────────────────────┐\n"
          "│                Cache ARP                │\n"
          "├──────────────────┼──────────────────────┤\n"
          "│        IP        │         MAC          │\n"
          "├──────────────────┼──────────────────────┤\n");

    for (i = 0; i < ARP_CACHE_SIZE; i++) {
        if (cache->entries[i].valid) {
            pos += snprintf(buf + pos, sizeof(buf) - pos,
                "│ %-16s │ %-20s │\n",
                cache->entries[i].ip,
                cache->entries[i].mac);
            teve = 1;
        }
    }

    if (!teve)
        pos += snprintf(buf + pos, sizeof(buf) - pos,
            "│      (vazia)                          │\n");

    pos += snprintf(buf + pos, sizeof(buf) - pos,
        "└──────────────────┴──────────────────────┘\n"
        "  Total: %d\n\n", cache->count);

    fputs(buf, stdout);
}
