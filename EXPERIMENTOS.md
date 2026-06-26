# Como rodar os experimentos

Topologia (docker-compose): sender `10.0.0.2`, router `10.0.0.3`, receiver `10.0.0.4`,
rede `10.0.0.0/24`. Tabela de roteamento do router:

```
10.0.0.4/32 -> 10.0.0.4   (rota especifica do receiver)
10.0.0.0/24 -> 10.0.0.4   (rede local)
```

O cache ARP do router expira cada entrada após `ARP_CACHE_TTL` segundos
(padrão 30, definido em `arp.h`). Só o receiver responde ARP por `10.0.0.4`.

Subir tudo:

```bash
docker compose up --build
```

Enviar pacotes manualmente (em outro terminal):

```bash
docker compose exec sender ./host enviar <ip_roteador> <ip_destino> [ttl]
```

Para ver só o router: `docker compose logs -f router`.

## 1. TTL — quando o pacote e descartado
```bash
docker compose exec sender ./host enviar 10.0.0.3 10.0.0.4 5   # 5->4: encaminhado, receiver recebe
docker compose exec sender ./host enviar 10.0.0.3 10.0.0.4 1   # 1->0: DESCARTADO no router
```
O TTL impede pacotes circulando para sempre; cai 1 a cada salto e ao chegar a 0 e descartado.
A saida do descarte aparece no log do **router**, nao no sender (envio UDP nao tem retorno).

## 2. Destino sem rota
```bash
docker compose exec sender ./host enviar 10.0.0.3 192.168.0.1 5
```
Nao ha rota para `192.168.0.0` -> router imprime "rota nao encontrada" e descarta.
Em rede real o roteador responderia ICMP *Destination Unreachable*.

## 3. Remover/expirar entrada ARP
O objetivo e o router NAO ter o MAC de `10.0.0.4` no cache na hora do envio.

**Método A — deixar a entrada expirar (mais fiel ao enunciado):**
```bash
docker compose exec sender ./host enviar 10.0.0.3 10.0.0.4 5   # router aprende o MAC de .4
docker compose stop receiver                                   # receiver sai do ar
# aguarde > 30s (ARP_CACHE_TTL) para a entrada expirar
docker compose exec sender ./host enviar 10.0.0.3 10.0.0.4 5
```
No 2º envio o router mostra: `Entrada de 10.0.0.4 expirou e foi removida do cache`
-> `Cache miss` -> `REQUEST: quem tem 10.0.0.4?` -> `TIMEOUT` -> `pacote descartado`.

**Método B — começar com o cache vazio (rápido):**
```bash
docker compose down && docker compose up --build   # cache do router zera
docker compose stop receiver                        # pare ANTES de qualquer envio para .4
docker compose exec sender ./host enviar 10.0.0.3 10.0.0.4 5
```
Resultado: `Cache miss` -> `REQUEST` -> `TIMEOUT` -> `pacote descartado`.

Paralelo real: sem o MAC do próximo salto o quadro não é montado; o pacote não sai.
Entradas ARP reais também expiram (timeout de minutos) — por isso a entrada e "removida".
Para religar: `docker compose start receiver`.

> Observação: se você parar o receiver mas a entrada de `10.0.0.4` ainda estiver no
> cache (não expirou), o router dá **Cache hit** e "encaminha" para um MAC que não
> existe mais — um *blackhole* silencioso. É o comportamento real de uma entrada ARP
> velha; por isso o Método A/B garante que o cache não tenha a entrada.

## 4. Inserir rotas diferentes (qual e escolhida?)
As rotas `10.0.0.4/32` e `10.0.0.0/24` cobrem o mesmo destino `10.0.0.4`.
Vence o **Longest Prefix Match**: a `/32` (mais especifica). Um destino como `10.0.0.7`
casa apenas com a `/24`. Para testar outras rotas, edite `routing_add(...)` em `router.c`
e recompile.
Limitacoes: tabela em vetor com busca linear, sem metricas/custos, sem ICMP
e sem fragmentacao.

## Encerrar
```bash
docker compose down
```
