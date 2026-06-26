#ifndef ARP_H
#define ARP_H

#include <arpa/inet.h>
#include <time.h>

#define ARP_PORT      5555
#define ARP_REQUEST   1
#define ARP_REPLY     2
#define MAC_LEN       18
#define IP_LEN        16
#define ARP_CACHE_TTL 30   /* segundos ate uma entrada do cache expirar */

typedef struct {
    int  type;
    char sender_ip[IP_LEN];
    char sender_mac[MAC_LEN];
    char target_ip[IP_LEN];
} ARPMessage;

typedef struct {
    char   ip[IP_LEN];
    char   mac[MAC_LEN];
    int    valid;
    time_t expires_at;   /* instante em que a entrada deixa de valer */
} ARPCacheEntry;

#define ARP_CACHE_SIZE 16

typedef struct {
    ARPCacheEntry entries[ARP_CACHE_SIZE];
    int           count;
} ARPCache;

int  arp_resolve(const char* my_ip, const char* my_mac,
                 const char* target_ip, char* mac_out,
                 const char* broadcast_ip);

void arp_listener(const char* my_ip, const char* my_mac);

int  arp_sendto(int sockfd, void* buf, size_t len,
                const char* my_ip, const char* my_mac,
                const char* target_ip, const char* broadcast_ip,
                ARPCache* cache);

void arp_cache_print(const ARPCache* cache);

#endif
