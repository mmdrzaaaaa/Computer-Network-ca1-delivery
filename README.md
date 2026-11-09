# Computer Networks (Fall 1405-1406) - Assignment 1 (CA1)
## UT-Chat: Socket Programming (UDP Pinger, TCP Chat Server, FTP Server)

**Instructor**: Dr. Naser Yazdani  
**Designers**: Sadegh Abedi, Mohammadmehdi Eghlimi

---

## 1. Project Overview

This repository contains the complete implementation of Computer Networks Computer Assignment 1 (CA1) for the University of Tehran. The project implements network socket programming in standard C++17 from the ground up without using any high-level protocol frameworks, adhering strictly to POSIX / Linux standards (compatible with GCC/G++ in Linux/WSL and MinGW-w64).

The assignment consists of three primary parts:
1. **Part 1: UDP Pinger (`ping-server` & `ping-client`)**
   - Measures Round-Trip Time (RTT) and packet loss percentage over UDP.
   - Simulates network unreliability with configurable packet loss probability and PRNG seeds.
   - Ignores late/out-of-order replies and handles per-packet timeouts.
2. **Part 2: TCP Chat Server & Client (`chat-server` & `chat-client`)**
   - High-performance multi-threaded IRC-inspired TCP chat system.
   - UTF-8 streaming with line framing (`\n` / `\r\n`) and max 1024-byte line enforcement.
   - User registration, room creation and management, room broadcasting, private messaging (`PRIVMSG`), and atomic multi-line queries (`LIST`, `WHO`).
   - Resilient against abrupt disconnections and compatible with standard tools like `nc`.
3. **Part 3: FTP Server & Client with MODE B (`ftp-server` & `ftp-client`)**
   - Out-of-band dual connection architecture (Control TCP connection + Passive Data TCP connection).
   - Strict adherence to RFC-inspired state transitions and specified error verification priority.
   - Block transfer mode (**MODE B**) utilizing 3-byte headers (1-byte descriptor + 2-byte big-endian length) with chunking up to 1024 bytes and EOF marking (`0x40`).
   - Atomic file uploads (`STOR`) ensuring filesystem integrity upon failure.

---

## 2. Directory Structure

```
CA1/
├── common/
│   ├── net_compat.h              # Cross-platform socket abstraction (POSIX Linux & Windows Winsock)
│   ├── utils.h                   # Helper prototypes: CLI argument parsing & string/protocol validators
│   └── utils.cpp                 # Implementations of CLI argument parsing and validators
├── udp_pinger/
│   ├── PingServer.h / .cpp       # Modular UDP Pinger Server class
│   ├── ping_server_main.cpp      # Concise entry-point for ping-server
│   ├── PingClient.h / .cpp       # Modular UDP Pinger Client class
│   └── ping_client_main.cpp      # Concise entry-point for ping-client
├── tcp_chat/
│   ├── ChatConstants.h           # Protocol definitions, limits, and status constants
│   ├── ClientSession.h / .cpp    # Client session model, thread-safe sending
│   ├── Room.h / .cpp             # Chat room state & atomic sequential message counters
│   ├── ChatServer.h / .cpp       # Multi-threaded TCP Chat Server & command dispatcher
│   ├── chat_server_main.cpp      # Concise entry-point for chat-server
│   ├── ChatClient.h / .cpp       # Non-blocking concurrent reader & writer Chat Client
│   └── chat_client_main.cpp      # Concise entry-point for chat-client
├── ftp/
│   ├── FtpConstants.h            # FTP status codes, descriptors, and replies
│   ├── ModeBHandler.h / .cpp     # Dedicated MODE B block stream encoder & decoder
│   ├── FtpSession.h / .cpp       # FTP client connection state & passive listener lifecycle
│   ├── FtpServer.h / .cpp        # FTP Server command processor with atomic STOR
│   ├── ftp_server_main.cpp       # Concise entry-point for ftp-server
│   ├── FtpClient.h / .cpp        # Interactive FTP Client with automatic PASV handling
│   └── ftp_client_main.cpp       # Concise entry-point for ftp-client
├── Makefile                      # Standard GNU Makefile for Linux / WSL
├── build.sh                      # Linux / WSL build script
├── build.bat                     # Windows MinGW build script
├── run.sh                        # Convenience runner script
└── README.md                     # Comprehensive architecture and usage guide
```

---

## 3. Architecture & Design Details

### 3.1 Network Abstraction Layer (`common/net_compat.h`)
To allow seamless development, testing, and deployment across standard Linux/WSL environments as well as Windows environments:
- Standard POSIX socket APIs (`sys/socket.h`, `poll.h`, `netinet/in.h`, `unistd.h`) are used on Linux.
- Winsock2 APIs are wrapped transparently under `_WIN32` without impacting standard POSIX compilation.
- Handles `SIGPIPE` ignorance (`signal(SIGPIPE, SIG_IGN)`) to prevent server termination upon unexpected client resets.
- Provides unified `net_poll` abstractions.

### 3.2 Part 1: UDP Pinger
- **Server (`ping-server`)**:
  - Listens on `0.0.0.0:P`.
  - Parses datagrams strictly conforming to `PING <seq> <token>`.
  - Non-conforming datagrams (syntax errors, non-ASCII, extra spaces, out-of-range seq) immediately return `ERR BAD_REQUEST\n` **without** applying packet loss.
  - Valid PING requests generate a uniform random variable; packets with $r < \text{loss}$ are dropped silently, while others reply with `PONG <seq> <token>\n`.
- **Client (`ping-client`)**:
  - Sends sequential requests `seq = 1 ... N` with high-resolution monotonic timestamps (`std::chrono::steady_clock`).
  - Implements an active wait loop with `poll`: if a late reply from a previous `seq` or an unexpected message arrives, it is discarded, and the client continues waiting until the timeout expires.
  - Calculates RTT with microsecond precision formatted to 3 decimal places.
  - Summarizes statistics (`sent`, `received`, `loss%`, `rtt min/avg/max`).

### 3.3 Part 2: TCP Chat Server & Client
- **Concurrency & Thread Safety**:
  - Thread-per-client model for concurrent socket servicing.
  - Global shared state (client sessions, active nicknames, rooms, and room members) is protected via `std::mutex`.
  - Per-client `send_mutex` guarantees that multi-line atomic responses (`LIST`, `WHO`) are never fragmented or interleaved with asynchronous event broadcasts (`EVENT JOIN`, `EVENT LEAVE`, `FROM`, `PRIV`).
- **Framing & Buffer Management**:
  - Accumulates incoming stream bytes across arbitrary `recv()` boundaries.
  - Enforces max line length of 1024 bytes (excluding trailing newline). If exceeded, emits `ERR 413 LINE_TOO_LONG\n`, flushes remainder of oversized line, and keeps socket alive.
  - Strips carriage returns (`\r`) to ensure transparent interoperation with netcat (`nc`) and telnet.
- **Strict Error Precedence**:
  1. `413 LINE_TOO_LONG`
  2. `400 UNKNOWN_COMMAND`
  3. `401 NOT_REGISTERED`
  4. `400 BAD_SYNTAX`
  5. Semantic checks (`403 NOT_IN_ROOM`, `404 NO_SUCH_NICK`, `404 NO_SUCH_ROOM`, `409 NICK_IN_USE`, `409 ALREADY_REGISTERED`, `409 ALREADY_IN_ROOM`).
- **Room Message Sequencing**:
  - Every room maintains an atomic, strictly increasing 64-bit integer counter starting at 1.

### 3.4 Part 3: FTP Server & Client (MODE B)
- **Dual Connection Model**:
  - Control socket handles text commands and numeric status replies.
  - `PASV` opens an OS-assigned ephemeral port (`bind(0)`) and formats RFC-compliant `227 Entering Passive Mode (h1,h2,h3,h4,p1,p2)`.
  - Tolerates client data socket connections initiated either before or after issuing `RETR`/`STOR`/`LIST`.
- **MODE B Protocol Engine**:
  - 3-byte binary header:
    - Byte 0: Descriptor (`0x00` = normal chunk, `0x40` = EOF chunk).
    - Bytes 1–2: Count (2 bytes, big-endian network byte order).
  - Senders chunk data into slices up to 1024 bytes. Zero-byte files/listings are cleanly transmitted as an empty EOF block (`0x40 0x00 0x00`).
  - Receivers accept blocks of arbitrary sizes up to 65535 bytes until the `0x40` EOF block is encountered.
  - Premature disconnections or invalid descriptor flags result in code `426 CONNECTION_CLOSED`.
- **Atomic STOR**:
  - Uploaded content is streamed into a transient temporary file (`<file>.tmp.<id>`).
  - The destination file is only updated atomically upon complete receipt of the EOF block. On error or abortion, temporary data is wiped and existing target files remain untouched.
- **Command Evaluation Order**:
  Strictly evaluates: `530 NOT_LOGGED_IN` $\rightarrow$ `501 SYNTAX_ERROR_PARAMS` $\rightarrow$ `553 NAME_NOT_ALLOWED` $\rightarrow$ `503 BAD_SEQUENCE` $\rightarrow$ `425 CANT_OPEN_DATA_CONNECTION` $\rightarrow$ `550 FILE_NOT_FOUND`.

---

## 4. Compilation & Building

### 4.1 On Linux / WSL (Recommended for Evaluation)
Using GNU Make:
```bash
make clean
make
```
Alternatively, using the build script:
```bash
chmod +x build.sh
./build.sh
```

### 4.2 On Windows (MinGW-w64)
Run:
```cmd
build.bat
```

All 6 standalone executables will be generated in the root directory:
- `ping-server`
- `ping-client`
- `chat-server`
- `chat-client`
- `ftp-server`
- `ftp-client`

---

## 5. Execution & Usage Guide

### 5.1 Part 1: UDP Pinger

**Start the Server**:
```bash
./ping-server --port 9000 --loss 0.3 --seed 42
```
- `--port P`: UDP port (required).
- `--loss L`: Packet loss probability between `0.0` and `1.0` (default `0.0`).
- `--seed S`: Optional PRNG seed for reproducible test scenarios.

**Run the Client**:
```bash
./ping-client --host 127.0.0.1 --port 9000 --count 10 --timeout 1000 --interval 200
```
- `--host H`: Server IP (default `127.0.0.1`).
- `--port P`: Server port (required).
- `--count N`: Total packets to transmit (default `10`).
- `--timeout MS`: Timeout per packet in milliseconds (default `1000`).
- `--interval MS`: Sleep duration between successive pings in milliseconds (default `0`).

---

### 5.2 Part 2: TCP Chat Server & Client

**Start the Chat Server**:
```bash
./chat-server --port 8080
```

**Connect using the Chat Client**:
```bash
./chat-client --host 127.0.0.1 --port 8080
```

**Testing with Netcat (`nc`)**:
```bash
nc 127.0.0.1 8080
```

**Supported Commands & Protocol Flow**:
```text
NICK alice
JOIN #cn1405
MSG #cn1405 Salam dustan!
PRIVMSG bob Salam khosusi!
LIST
WHO #cn1405
PART #cn1405
PING
QUIT
```

---

### 5.3 Part 3: FTP Server & Client (MODE B)

**Start the FTP Server**:
```bash
./ftp-server --port 2121 --root ./ftp_root
```
- `--port P`: TCP control connection listening port.
- `--root DIR`: Flat root directory path for stored files.

**Connect using the FTP Client**:
```bash
./ftp-client --host 127.0.0.1 --port 2121
```

**Interactive Client Commands**:
```text
USER testuser
PASS secret
MODE B
LIST
STOR notes.txt
RETR notes.txt
QUIT
```
*(Note: When using the provided `ftp-client`, issuing `LIST`, `RETR <file>`, or `STOR <file>` automatically negotiates `PASV`, establishes the secondary data socket, transfers data using MODE B blocks, and reports status cleanly).*

---

## 6. Standards & Error Codes Summary

### Chat Server Error Codes:
| Code | Token | Description |
|---|---|---|
| `400` | `UNKNOWN_COMMAND` | Command verb unrecognized |
| `400` | `BAD_SYNTAX` | Malformed parameters, room without `#`, empty text |
| `401` | `NOT_REGISTERED` | Command issued prior to `NICK` registration |
| `403` | `NOT_IN_ROOM` | Cannot send `MSG` or `PART` without room membership |
| `404` | `NO_SUCH_NICK` | Target nickname does not exist for `PRIVMSG` |
| `404` | `NO_SUCH_ROOM` | Room does not exist for `WHO` |
| `409` | `NICK_IN_USE` | Nickname already claimed by another active connection |
| `409` | `ALREADY_REGISTERED` | Multiple `NICK` attempts on same connection |
| `409` | `ALREADY_IN_ROOM` | Duplicate `JOIN` to already joined room |
| `413` | `LINE_TOO_LONG` | Line exceeds 1024 bytes (excluding newline) |

### FTP Server Error Codes:
| Code | Token | Description |
|---|---|---|
| `500` | `UNKNOWN_COMMAND` | Command not recognized |
| `501` | `SYNTAX_ERROR_PARAMS` | Missing command parameter |
| `503` | `BAD_SEQUENCE` | Wrong command order (`PASS` before `USER`, transfer without `MODE B`) |
| `504` | `COMMAND_NOT_IMPLEMENTED` | Specified mode other than `B` |
| `530` | `NOT_LOGGED_IN` | Attempting actions prior to authentication |
| `550` | `FILE_NOT_FOUND` | Requested file missing on server |
| `553` | `NAME_NOT_ALLOWED` | Invalid filename (spaces, slashes, paths, length > 64) |
| `425` | `CANT_OPEN_DATA_CONNECTION` | Transfer issued without preceding fresh `PASV` |
| `426` | `CONNECTION_CLOSED` | Premature disconnect, socket break, or invalid block descriptor |

---

## 7. Submission Preparation

As specified in the assignment rules, submissions should only contain source files, scripts, and documentation (no binary executables):
```bash
make clean
```
Compress the root contents into `CA1_<SID1>_<SID2>.zip` for upload.

---

## 8. Tools & AI Disclosure, References & Authors

### 8.1 Group Members
- **Member 1**: [Mohammad Reza Pirhadi] - Student ID: [810102423]
- **Member 2**: [Parsa Bukani] - Student ID: [810102501]

### 8.2 Tools & AI Assistance Disclosure
In accordance with course regulations regarding the transparent use of AI tools:
- **AI Assistant Used**: Antigravity (Google DeepMind) was utilized during development as an interactive pair-programming and debugging assistant for architectural design, socket API portability, and verifying protocol edge-case coverage against the assignment specification.
- **Responsibility**: Both team members have thoroughly reviewed, understood, and tested every line of code across all modules, and are fully prepared to explain and defend the architecture, implementation choices, and concurrency semantics during the in-person oral defense.

### 8.3 References & Standards
1. **Beej's Guide to Network Programming** (Using Internet Sockets) by Brian "Beej Jorgensen" Hall.
2. **RFC 959**: File Transfer Protocol (FTP) — Specifications for Dual Connections, Passive Mode (PASV), and Block Transfer Mode (MODE B).
3. **RFC 1459**: Internet Relay Chat Protocol (IRC) — Framing, channels/rooms, and asynchronous notification patterns.
4. **RFC 768**: User Datagram Protocol (UDP).
5. **RFC 793**: Transmission Control Protocol (TCP).
6. **Computer Networking: A Top-Down Approach** (7th/8th Edition) by James F. Kurose and Keith W. Ross.


