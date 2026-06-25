# Como rodar os experimentos

Topologia (docker-compose): sender `10.0.0.2`, router `10.0.0.3`, receiver `10.0.0.4`,
rede `10.0.0.0/24`. Tabela de roteamento do router:

```
10.0.0.4/32 -> 10.0.0.4   (rota especifica do receiver)
10.0.0.0/24 -> 10.0.0.4   (rede local)
```

Subir tudo:

```bash
docker compose up --build
```

Para enviar pacotes manualmente (em outro terminal):

```bash
docker compose exec sender ./host enviar <ip_roteador> <ip_destino> [ttl]
```

## 1. TTL — quando o pacote e descartado
```bash
docker compose exec sender ./host enviar 10.0.0.3 10.0.0.4 5   # 5->4: encaminhado, receiver recebe
docker compose exec sender ./host enviar 10.0.0.3 10.0.0.4 1   # 1->0: DESCARTADO no router
```
O TTL impede que pacotes circulem para sempre; cai 1 a cada salto e ao chegar a 0 e descartado.

## 2. Destino sem rota
```bash
docker compose exec sender ./host enviar 10.0.0.3 192.168.0.1 5
```
Nao ha rota para `192.168.0.0` -> router imprime "rota nao encontrada" e descarta.
Em rede real o roteador responderia ICMP *Destination Unreachable*.

## 3. Remover/expirar entrada ARP
Pare o receiver para que ele deixe de responder ao ARP (equivale a host offline / entrada removida):
```bash
docker compose stop receiver
docker compose exec sender ./host enviar 10.0.0.3 10.0.0.4 5
```
A rota e encontrada, mas o ARP REQUEST nao recebe REPLY -> TIMEOUT -> pacote descartado.
Paralelo real: sem o MAC do proximo salto, o quadro nao pode ser montado e o pacote nao sai.

## 4. Inserir rotas diferentes (qual e escolhida?)
As rotas `10.0.0.4/32` e `10.0.0.0/24` cobrem o mesmo destino `10.0.0.4`.
Vence o **Longest Prefix Match**: a `/32` (mais especifica). Um destino como `10.0.0.7`
casa apenas com a `/24`. Para testar outras rotas, edite `routing_add(...)` em `router.c`
e recompile.
Limitacoes: tabela em vetor com busca linear, sem metricas/custos, sem ARP dinamico
fora do cache, sem ICMP e sem fragmentacao.
