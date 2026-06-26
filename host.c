#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <unistd.h>
#include "packet.h"
#include "arp.h"
#include <pthread.h>

#define PORT 8080

typedef struct { char ip[IP_LEN]; char mac[MAC_LEN]; } ListenerArgs;

void* listener_thread(void* arg) {
    ListenerArgs* a = (ListenerArgs*)arg;
    arp_listener(a->ip, a->mac);
    return NULL;
}

void run_receiver() {
    int sockfd;
    struct sockaddr_in server_addr, client_addr;
    Packet pkt;
    socklen_t addr_len = sizeof(client_addr);

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    bind(sockfd, (const struct sockaddr *)&server_addr, sizeof(server_addr));
    printf("Receptor escutando na porta %d...\n", PORT);

    while(1) {
        recvfrom(sockfd, &pkt, sizeof(Packet), 0, (struct sockaddr *) &client_addr, &addr_len);
        printf("\n--- Pacote Recebido ---\n");
        printf("De: %s\nPara: %s\nTTL: %d\nData: %s\n", pkt.src_ip, pkt.dst_ip, pkt.ttl, pkt.data);
    }
}

void run_sender(const char* router_ip, const char* target_ip, int ttl) {
    int sockfd;
    struct sockaddr_in router_addr;
    Packet pkt;

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    router_addr.sin_family = AF_INET;
    router_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, router_ip, &router_addr.sin_addr);

    // Criar um pacote
    strcpy(pkt.src_ip, "10.0.0.2");
    strcpy(pkt.dst_ip, target_ip);
    pkt.ttl = ttl;
    strcpy(pkt.data, "Olá do Emisor!");

    printf("Enviando pacote para o roteador (%s) com destino a %s...\n", router_ip, target_ip);
    sendto(sockfd, &pkt, sizeof(Packet), 0, (const struct sockaddr *) &router_addr, sizeof(router_addr));
    close(sockfd);
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);

    if (argc > 1 && strcmp(argv[1], "receber") == 0) {
        // Apenas o receiver responde ARP (anuncia seu proprio IP/MAC).
        // O emissor NAO deve se declarar dono de 10.0.0.4.
        pthread_t tid;
        ListenerArgs args;
        strncpy(args.ip,  "10.0.0.4",          IP_LEN  - 1);
        strncpy(args.mac, "AA:00:00:00:00:04", MAC_LEN - 1);
        pthread_create(&tid, NULL, listener_thread, &args);

        run_receiver();
    } else if ((argc == 4 || argc == 5) && strcmp(argv[1], "enviar") == 0) {
        int ttl = (argc == 5) ? atoi(argv[4]) : 5;   // TTL opcional (default 5)
        run_sender(argv[2], argv[3], ttl);
    } else {
        printf("Modo de uso: %s receber | enviar <ip_roteador> <ip_destino> [ttl]\n", argv[0]);
    }
    return 0;
}
