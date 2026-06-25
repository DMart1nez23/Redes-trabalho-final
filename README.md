# Mini-Roteador em C

Simulador de encaminhamento de pacotes (forwarding), decisão de rotas e
resolução de endereços (ARP). O sistema é distribuído em 3 processos que rodam
em containers Docker numa mesma rede `10.0.0.0/24`:

```
  sender (10.0.0.2)  ──►  router (10.0.0.3)  ──►  receiver (10.0.0.4)
```

O `sender` cria um pacote e envia ao `router`. O `router` verifica o TTL,
consulta a tabela de roteamento para decidir o próximo salto, resolve o MAC
desse salto via ARP e encaminha o pacote ao `receiver`, que o exibe.

## Estrutura dos arquivos

| Arquivo              | Etapa | Função |
|----------------------|-------|--------|
| `packet.h`           | 1 | Struct `Packet` (IP origem, IP destino, TTL, dados) |
| `routing.h` / `routing.c` | 2 e 3 | Tabela de roteamento + busca por Longest Prefix Match |
| `router.c`           | 3 e 5 | Recebe pacote, checa TTL, busca rota, resolve ARP e encaminha |
| `arp.h` / `arp.c`    | 4 | Tabela/cache ARP, ARP request/reply por broadcast |
| `host.c`             | 5 | Programa do host: modo `enviar` (sender) e modo `receber` (receiver) |
| `docker-compose.yml` | — | Sobe os 3 containers na rede `10.0.0.0/24` |
| `EXPERIMENTOS.md`    | — | Passo a passo dos 4 experimentos obrigatórios |

## Pré-requisitos

- Docker e Docker Compose instalados.
- (Opcional, para compilar fora do Docker) `gcc` e `pthread`.

## Como rodar (passo a passo)

1. Abra um terminal na pasta do projeto.

2. Suba os três containers (compila e executa tudo):

   ```bash
   docker compose up --build
   ```

   O `router` mostra a tabela de roteamento e fica escutando; o `receiver`
   fica aguardando pacotes; o `sender` envia um pacote de teste para
   `10.0.0.4` automaticamente alguns segundos depois.

3. Para enviar pacotes manualmente, em **outro terminal**:

   ```bash
   docker compose exec sender ./host enviar <ip_roteador> <ip_destino> [ttl]
   # exemplo:
   docker compose exec sender ./host enviar 10.0.0.3 10.0.0.4 5
   ```

   O argumento `ttl` é opcional (padrão 5).

4. Para encerrar:

   ```bash
   docker compose down
   ```

### Compilar sem Docker (opcional)

```bash
gcc router.c arp.c routing.c -o router -lpthread
gcc host.c   arp.c           -o host   -lpthread
```

Obs.: o `router` usa a interface `eth0` (existe dentro do Docker). Fora do
Docker ele compila, mas a leitura da interface pode falhar.

## Estratégia da solução

A ideia central foi **separar as três responsabilidades de um roteador** em
módulos independentes e fazer o pacote percorrer um pipeline claro dentro do
`router.c`:

1. **Estrutura do pacote (`packet.h`).** Um `Packet` simples carrega IP de
   origem, IP de destino, TTL e dados. Ele trafega "cru" por UDP entre os
   processos — o UDP aqui é só o "meio físico" que transporta o pacote de um
   nó ao outro.

2. **Tabela de roteamento (`routing.c`).** Guardamos rotas como
   `(rede, prefixo, próximo salto)`. A busca usa **Longest Prefix Match**:
   convertemos os IPs para inteiros de 32 bits, aplicamos a máscara derivada
   do prefixo e, entre todas as rotas que casam, escolhemos a de **maior
   prefixo** (a mais específica) — exatamente o critério de um roteador real.
   Se nenhuma rota casa, retornamos "sem rota" e o pacote é descartado.

3. **Resolução ARP (`arp.c`).** Antes de encaminhar, o roteador precisa do
   MAC do próximo salto. Primeiro consulta o **cache ARP**; em caso de *miss*,
   envia um **ARP request em broadcast** e espera o **ARP reply**. Cada host
   roda uma thread `arp_listener` que responde quando o IP perguntado é o seu.
   Se ninguém responde (timeout), o pacote é descartado por falta de MAC.

4. **Pipeline no `router.c`.** Para cada pacote recebido:
   `decrementa TTL → (TTL≤0? descarta) → busca rota → (sem rota? descarta) →
   resolve ARP → (sem MAC? descarta) → encaminha`. Cada falha possível tem uma
   mensagem clara, o que facilita demonstrar os experimentos.

Decisões de projeto: comunicação por UDP (sem garantia de entrega, como IP
real), tabelas em vetores de tamanho fixo (busca linear, suficiente para a
escala do trabalho) e Docker para dar a cada nó um IP e MAC reais, tornando o
ARP por broadcast genuíno em vez de simulado.

## Limitações conhecidas

- Encaminhamento por UDP, sem confiabilidade nem ordenação (coerente com IP).
- Tabela de roteamento em vetor com busca linear; sem métricas/custos de rota.
- Sem ICMP (não há *Destination Unreachable* nem *Time Exceeded* reais).
- Sem fragmentação nem checksum; um único roteador no caminho.
- Rotas configuradas no código (`routing_add` no `router.c`).

Os experimentos obrigatórios estão detalhados em `EXPERIMENTOS.md`.
