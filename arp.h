// no arp.h — adiciona estas declarações:

// cache ARP global — uma única instância para o processo inteiro
typedef struct {
    char ip[IP_LEN];
    char mac[MAC_LEN];
    int  valid;
} ARPCacheEntry;

#define ARP_CACHE_SIZE 16

typedef struct {
    ARPCacheEntry entries[ARP_CACHE_SIZE];
    int           count;
} ARPCache;

// sendto que passa pelo ARP antes de enviar
// mesmos parâmetros do sendto original + ip/mac próprios + broadcast
int arp_sendto(
    int         sockfd,
    void*       buf,
    size_t      len,
    const char* my_ip,
    const char* my_mac,
    const char* target_ip,
    const char* broadcast_ip,
    ARPCache*   cache
);

// imprime o estado atual do cache ARP
void arp_cache_print(const ARPCache* cache);