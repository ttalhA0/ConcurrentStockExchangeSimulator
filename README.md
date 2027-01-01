# Concurrent Stock Exchange Simulator

A single-threaded, event-driven stock exchange simulator implemented in C11 using POSIX TCP/UDP sockets and `select()` I/O multiplexing. Originally developed as the term project for **System Programming Course**.

## Overview

The system simulates a live stock exchange with one central server and three distinct client roles:

- **`ServerTrd`** *(TCP + UDP)* — Single-threaded exchange server managing concurrent client connections, per-trader portfolios, dynamic stock pricing, structured logging, and UDP price broadcasts inside a single `select()` loop (no threads, no `sleep()`).
- **`trader`** *(TCP)* — Interactive client that submits `BUY` and `SELL` orders and queries its server-maintained portfolio.
- **`analyst`** *(TCP)* — Interactive read-only client that queries individual stock prices, full market snapshots, and connected clients.
- **`ticker`** *(UDP)* — Passive broadcast listener that prints real-time `PRICE_UPDATE` messages without registering with the server.

## Key Features

- **Single-Threaded I/O Multiplexing:** Handles up to 10 concurrent TCP clients and timed UDP broadcasts within a single `select()` loop by dynamically recalculating the remaining timeout before each call.
- **Dual-Protocol Networking (TCP + UDP):** Reliable line-based TCP messaging for traders/analysts alongside connectionless UDP broadcast (`SO_BROADCAST` to `255.255.255.255`) for ticker clients.
- **Partial Read/Write Safety:** Uses per-client line buffers (`line_buf[512]`) to reassemble fragmented TCP streams and a `send_all()` write loop to handle partial socket writes.
- **Dynamic Price Updates & Fixed-Point Precision:** Prices are stored internally in cents (`long long`) to eliminate floating-point drift. Every `BUY` increases the price by `qty * 0.01`, every `SELL` decreases it by `qty * 0.01` (floored at `0.01`), and every successful trade triggers an immediate UDP broadcast in addition to the 5-second periodic broadcast.
- **Per-Client State & Role Enforcement:** Tracks each client's socket descriptor, username (unique across all roles), role (`TRADER`/`ANALYST`), line buffer, and portfolio. Cleans up resources immediately on `QUIT` or unexpected hangup (`kill -9`).
- **Graceful Signal Handling:** `ServerTrd` catches `SIGINT` (`Ctrl+C`) using an async-signal-safe `volatile sig_atomic_t` flag, notifies all connected TCP clients with `SERVER SHUTDOWN`, closes all descriptors, and exits cleanly. TCP clients send `QUIT` on `EOF` (`Ctrl+D`); `ticker` exits cleanly on `SIGINT`.
- **Dual Structured Logging:** Server events are written simultaneously to `stdout` and the specified log file using consistent `[SERVER] KEYWORD ...` formatting.

## Project Structure

```text
.
├── Makefile                         # Builds all 4 binaries (-Wall -Wextra -std=c11)
├── ServerTrd.c                      # Main TCP/UDP multiplexed exchange server
├── trader.c                         # Trader TCP client
├── analyst.c                        # Analyst TCP client (read-only)
├── ticker.c                         # Ticker UDP broadcast receiver
├── communication.c / .h             # Reliable send_all(), TCP responses, UDP broadcast
├── log.c / .h                       # Simultaneous stdout + file server logging
├── utility.c / .h                   # CLI argument parsing, stocks file & command parsers
├── types.h                          # Core structs (client_t, stock_t, portfolio_t) & constants
├── error/
│   ├── my_error.c                   # Centralized error reporting & termination
│   └── my_error.h
├── memory_manager/
│   ├── memory_manager.c             # Tracked allocator with atexit(global_cleanup)
│   └── memory_manager.h
└── stocks.txt                       # Sample market data (30 stocks with initial prices)
```

## Build

Requires `gcc` (with C11 & POSIX support) and `make` on Linux.

```bash
make        # Compiles ServerTrd, trader, analyst, and ticker
make clean  # Removes compiled binaries and object files
```

## Usage

### 1. Start the Server

```bash
./ServerTrd -p <tcp_port> -u <udp_port> -s <stocks.txt> -l <logfile>
```

| Flag | Parameter | Description |
| --- | --- | --- |
| `-p` | `<tcp_port>` | TCP port for trader and analyst connections (`>= 1024`) |
| `-u` | `<udp_port>` | UDP port for ticker broadcasts (`>= 1024`) |
| `-s` | `<stocks.txt>` | Path to the initial stock list file |
| `-l` | `<logfile>` | Path to the server log output file |

Example:

```bash
./ServerTrd -p 8080 -u 8081 -s stocks.txt -l server.log
```

### 2. Start Clients (in separate terminals)

```bash
# Trader client (TCP)
./trader 127.0.0.1 8080 alice

# Analyst client (TCP)
./analyst 127.0.0.1 8080 carol

# Ticker listener (UDP)
./ticker 8081
```

## Protocol Reference

All TCP messages are newline-terminated (`\n`) with a maximum length of 512 bytes. Upon connecting, `trader` and `analyst` automatically send `JOIN TRADER <username>` or `JOIN ANALYST <username>`.

### Trader Commands

| Command | Description | Server Response |
| --- | --- | --- |
| `BUY <symbol> <qty>` | Buy `qty` shares; increases price by `qty * 0.01` | `OK BUY <symbol> <qty> <price>` or `ERR UNKNOWN_SYMBOL` |
| `SELL <symbol> <qty>` | Sell `qty` shares; decreases price by `qty * 0.01` (min `0.01`) | `OK SELL <symbol> <qty> <price>` or `ERR INSUFFICIENT_SHARES` / `ERR UNKNOWN_SYMBOL` |
| `PORTFOLIO` | View current share holdings | `OK PORTFOLIO <symbol>:<qty>,...` or `OK PORTFOLIO EMPTY` |
| `QUIT` (or `Ctrl+D`) | Disconnect cleanly | `OK QUIT` |

### Analyst Commands

| Command | Description | Server Response |
| --- | --- | --- |
| `PRICE <symbol>` | Query the current price of a stock | `OK PRICE <symbol> <price>` or `ERR UNKNOWN_SYMBOL` |
| `REPORT` | Retrieve all stocks and current prices | `OK REPORT <symbol>:<price>,...` |
| `LIST` | List all currently connected usernames | `OK LIST <u1>,<u2>,...` |
| `QUIT` (or `Ctrl+D`) | Disconnect cleanly | `OK QUIT` |

### Common Error & Control Messages

- `ERR JOIN name_taken` — Username is already active (shared across traders and analysts).
- `ERR NOT_JOINED` — Command received before registration.
- `ERR UNAUTHORIZED` — Command is not permitted for the client's role (e.g., analyst sending `BUY`/`SELL`).
- `ERR UNKNOWN <command>` — Unrecognized command.
- `ERR TOOLONG` — Incoming line exceeds 512 bytes.
- `SERVER SHUTDOWN` — Sent to all TCP clients when the server receives `SIGINT`.

### UDP Broadcast Format

Broadcast every 5 seconds and immediately after each successful `BUY`/`SELL`:

```text
PRICE_UPDATE AAPL:151.00 GOOGL:2800.00 MSFT:380.00 ...
```

## Example Session

**Server (`stdout` & `server.log`):**
```text
[SERVER] SERVER_START tcp_port=8080 udp_port=8081 stocks=30
[SERVER] CLIENT_CONNECTED fd=6 ip=127.0.0.1
[SERVER] JOIN username=alice type=TRADER fd=6
[SERVER] BUY trader=alice symbol=AAPL qty=100 old_price=150.00 new_price=151.00
[SERVER] PRICE_BROADCAST trigger=TRADE
[SERVER] CLIENT_DISCONNECTED username=alice reason=QUIT
[SERVER] SHUTDOWN signal=SIGINT
[SERVER] CLEANUP_DONE clients=0
```

**Trader (`alice`):**
```text
[TRADER alice] CONNECTED server=127.0.0.1:8080
[TRADER alice] RECEIVED OK JOIN alice
> BUY AAPL 100
[TRADER alice] SENT BUY AAPL 100
[TRADER alice] RECEIVED OK BUY AAPL 100 151.00
> PORTFOLIO
[TRADER alice] SENT PORTFOLIO
[TRADER alice] RECEIVED OK PORTFOLIO AAPL:100
```

**Ticker:**
```text
[TICKER] LISTENING udp_port=8081
[TICKER] RECEIVED PRICE_UPDATE AAPL:151.00 GOOGL:2800.00 MSFT:380.00 ...
```

## Input File Format (`stocks.txt`)

Each line defines one stock as `<symbol> <initial_price>` (uppercase alphanumeric symbol up to 8 characters, positive price with 2 decimal places). Malformed lines are skipped.

```text
AAPL 150.00
GOOGL 2800.00
MSFT 380.00
```

## License

This project is licensed under the [MIT License](LICENSE).
