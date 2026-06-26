#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include "packet.h"


// ADIÇÃO 1
#include "arp.h"
#include "routing.h"
#include <pthread.h>

#define MY_IP  "10.0.0.3"
#define MY_MAC "AA:00:00:00:00:03"
typedef struct { char ip[IP_LEN]; char mac[MAC_LEN]; } ListenerArgs;
void* listener_thread(void* arg) {
    ListenerArgs* a = (ListenerArgs*)arg;
    arp_listener(a->ip, a->mac);
    return NULL;
}

#define PORT 8080

// Tabela de roteamento implementada em routing.c / routing.h

int get_interface_info(char* ip_out, char* mac_out, char* bcast_out) {
    struct ifreq ifr;
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, "eth0", IFNAMSIZ - 1);

    if (ioctl(sockfd, SIOCGIFADDR, &ifr) < 0) {
        close(sockfd);
        return 0;
    }
    strncpy(ip_out,
            inet_ntoa(((struct sockaddr_in*)&ifr.ifr_addr)->sin_addr),
            IP_LEN - 1);

    if (ioctl(sockfd, SIOCGIFHWADDR, &ifr) < 0) {
        close(sockfd);
        return 0;
    }
    unsigned char* mac = (unsigned char*)ifr.ifr_hwaddr.sa_data;
    snprintf(mac_out, MAC_LEN, "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    if (ioctl(sockfd, SIOCGIFBRDADDR, &ifr) < 0) {
        close(sockfd);
        return 0;
    }
    strncpy(bcast_out,
            inet_ntoa(((struct sockaddr_in*)&ifr.ifr_broadaddr)->sin_addr),
            IP_LEN - 1);

    close(sockfd);
    return 1;
}

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);
    int sockfd;
    struct sockaddr_in router_addr, next_hop_addr;
    Packet pkt;
    socklen_t addr_len = sizeof(struct sockaddr_in);

    ARPCache arp_cache;
    memset(&arp_cache, 0, sizeof(ARPCache));

    // Etapa 2: monta a tabela de roteamento
    RoutingTable routing_table;
    routing_init(&routing_table);
    routing_add(&routing_table, "10.0.0.4", 32, "10.0.0.4"); // rota especifica do receiver
    routing_add(&routing_table, "10.0.0.0", 24, "10.0.0.254"); // rede local -> gateway (proximo salto DIFERENTE da rota /32)
    routing_print(&routing_table);

    char my_ip[IP_LEN];
    char my_mac[MAC_LEN];
    char broadcast_ip[IP_LEN];

    if (!get_interface_info(my_ip, my_mac, broadcast_ip)) {
        printf("[Router] Falha ao descobrir informacoes da interface.\n");
        return 1;
    }

    printf("[Router] IP: %s | MAC: %s | Broadcast: %s\n",
        my_ip, my_mac, broadcast_ip);
    pthread_t tid;
    ListenerArgs args;
    strncpy(args.ip,  MY_IP,  IP_LEN  - 1);
    strncpy(args.mac, MY_MAC, MAC_LEN - 1);
    pthread_create(&tid, NULL, listener_thread, &args);


    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    router_addr.sin_family = AF_INET;
    router_addr.sin_addr.s_addr = INADDR_ANY;
    router_addr.sin_port = htons(PORT);

    bind(sockfd, (const struct sockaddr *)&router_addr, sizeof(router_addr));
    printf("Router online e escutando na porta %d...\n", PORT);

    while(1) {
        struct sockaddr_in client_addr;
        recvfrom(sockfd, &pkt, sizeof(Packet), 0, (struct sockaddr *) &client_addr, &addr_len);

        printf("\n[Router] Pacote recebido destinado a %s. TTL atual: %d\n", pkt.dst_ip, pkt.ttl);

        // 1. Check de TTL
        pkt.ttl--;
        if (pkt.ttl <= 0) {
            printf("[Router] Pacote descartado! TTL expirado.\n");
            continue;
        }

        // 2. Tabela de roteamento Lookup (Longest Prefix Match)
        const char* found = routing_lookup(&routing_table, pkt.dst_ip);
        if (found == NULL) {
            printf("[Router] ERRO: rota nao encontrada para %s. Pacote descartado.\n",
                   pkt.dst_ip);
            continue;
        }
        char next_hop_ip[16];
        strncpy(next_hop_ip, found, sizeof(next_hop_ip) - 1);
        next_hop_ip[sizeof(next_hop_ip) - 1] = '\0';
        printf("[Router] Rota encontrada. Proximo salto: %s\n", next_hop_ip);

        // 3. Resolucao ARP + Forwarding
        next_hop_addr.sin_family = AF_INET;
        next_hop_addr.sin_port = htons(PORT);
        inet_pton(AF_INET, next_hop_ip, &next_hop_addr.sin_addr);

        printf("[Router] Forwarding pacote para %s... Novo TTL: %d\n", next_hop_ip, pkt.ttl);
        arp_sendto(sockfd, &pkt, sizeof(Packet),
                   MY_IP, MY_MAC, next_hop_ip, broadcast_ip, &arp_cache);
    }
    return 0;
}
