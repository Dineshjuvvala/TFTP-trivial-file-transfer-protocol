# TFTP File Transfer: Interview Preparation

## Project summary

This project contains a UDP file-transfer client and server written in C. The client offers a prompt with `connect`, `put`, `get`, and `exit` commands. The server binds to UDP port 6969 and handles read requests (RRQ) and write requests (WRQ). File data is sent in blocks of up to 512 bytes. DATA blocks carry a block number and are acknowledged by the receiving side.

The code resembles TFTP's opcode and packet flow, but it is a simplified custom implementation. It uses one server UDP socket for requests and transfers, custom mode names, and a custom shutdown opcode. It should not be described as a fully interoperable standards-compliant TFTP implementation.

## Architecture

```text
Client program                                      Server program
client/tftp_client.c                                server/tftp_server.c
  prompt and command parsing                         UDP bind and request loop
  connect/get/put/exit                                 handle_client()
       │                                                   │
       ├── client/tftp_client.h                             ├── server/tftp.h
       ├── client/tftp.h                                    └── server/tftp.c
       └── client/tftp.c  <──── UDP packets ────>           send_file()/receive_file()
```

There are two separately compiled executables. The client and server each compile their own `tftp.c` and `tftp.h`; these duplicate protocol definitions and transfer routines. The client-specific API and state are declared in `client/tftp_client.h`.

## Source files

### `client/tftp_client.c`

Provides `main`, `process_command`, `connect_to_server`, `put_file`, `get_file`, `disconnect`, `send_request`, and `receive_request`.

- `main` initializes `tftp_client_t`, displays `tftp>`, reads a line, removes its newline, and dispatches it.
- `process_command` extracts a command and its remaining argument. It handles `connect`, `put`, `get`, and `exit`.
- `connect_to_server` creates a UDP socket, installs a five-second receive timeout, parses an IPv4 address with `inet_pton`, and records the server address. It does not send a handshake; “connect” is local socket/address setup, not a UDP `connect()` call.
- `put_file` checks that the local source file opens, prompts for a mode, sends a WRQ, waits for ACK block 0, then calls `send_file`.
- `get_file` prompts for a mode, sends an RRQ, then calls `receive_file` to save the incoming file.
- `disconnect` closes the socket when its descriptor is greater than zero.
- `send_request` serializes opcode, filename, and mode into a NUL-separated request buffer and sends it with `sendto`.
- `receive_request` can inspect the first response for a request, but the active `put_file` and `get_file` paths perform their own receive logic instead.

### `client/tftp_client.h`

Defines `tftp_client_t`: UDP socket descriptor, server `sockaddr_in`, address length, and text IPv4 address. It declares the client operations and request helper functions.

### `client/tftp.h`

Defines protocol constants and a `tftp_packet` union. Important values are port 6969, buffer size 516 bytes (four-byte DATA header plus up to 512 data bytes), timeout five seconds, modes Normal/Octet/Netascii, opcodes RRQ=1, WRQ=2, DATA=3, ACK=4, ERROR=5, and custom SHUTDOWN=99.

The packet structure is used as a convenient in-memory representation. Actual request packets are serialized separately. DATA packets are transmitted as a four-byte header plus payload; the ACK code on the receive path sends `sizeof(ack)`, which is larger than the four-byte wire ACK.

### `client/tftp.c`

Implements shared transfer operations on the client side:

- `send_file` reads a local file and sends DATA blocks to the server. It waits for ACKs, verifies opcode and block number, retries on timeout or invalid ACK, and seeks back by the current payload length before retrying. The final block is shorter than 512 bytes; an exact multiple of 512 requires a zero-length final DATA packet.
- `receive_file` creates or truncates the local destination, receives DATA, writes its payload, sends an ACK, and stops when payload length is under 512 bytes. Netascii mode converts CRLF pairs back to newline.

### `server/tftp_server.c`

`main` creates a UDP socket, binds it to `INADDR_ANY:6969`, sets a five-second receive timeout, and waits in a loop for datagrams. Receive timeouts are ignored and the loop continues. Other receive errors are printed. Each packet is passed to `handle_client`.

`handle_client` reads the opcode, accepts the custom shutdown opcode, ignores non-RRQ/WRQ packets, extracts a filename and mode, and dispatches WRQ to `receive_file` or RRQ to `send_file`. For WRQ it first sends ACK block zero.

### `server/tftp.h` and `server/tftp.c`

The server header repeats the protocol constants, packet structure, and transfer function declarations. `server/tftp.c` implements the same `send_file` and `receive_file` algorithms as the client-side transfer source, but uses server-oriented comments and behavior. The server's receive loop does not handle a timeout as a normal end-of-transfer in `receive_file`; a receive timeout is reported as an error before it closes the file.

## Protocol and transfer flow

### Download (`get`, RRQ)

1. The client validates that its socket appears initialized, asks for a mode, and sends RRQ with filename and mode.
2. The server decodes the RRQ and calls `send_file` for the requested file.
3. The sender reads up to 512 bytes, constructs DATA with the next block number, and sends four header bytes plus payload.
4. The receiver writes the data and sends ACK for that block.
5. The sender checks the ACK opcode and block number. On timeout or mismatch it rewinds the input file by the payload length and retransmits.
6. A DATA payload shorter than 512 bytes marks the last block.

### Upload (`put`, WRQ)

1. The client checks its local file and sends WRQ with filename and selected mode.
2. The server opens/truncates the requested filename and sends ACK block zero.
3. The client validates ACK block zero and calls `send_file`.
4. The server receives DATA blocks, writes payload bytes, and returns an ACK carrying the DATA block number.
5. The sender stops after a payload shorter than 512 bytes.

### Transfer modes

- **Normal:** reads file data in chunks of up to 512 bytes.
- **Octet:** reads one byte at a time into each block, while preserving the same 512-byte block limit. Its transfer result is effectively byte-preserving like Normal.
- **Netascii:** the sender inserts `\r` before each `\n` where space permits; the receiver converts `\r\n` back to `\n`.

## Important functions and logic

### Packet fields and byte order

The opcode and block number are converted with `htons` before sending and `ntohs` after receiving. Request packets contain two-byte opcode, NUL-terminated filename, then NUL-terminated mode. DATA is sent as two-byte opcode, two-byte block number, and payload.

The implementation sends the `tftp_packet` structure directly for ACKs in `receive_file`. The actual datagram uses `sizeof(ack)` rather than exactly four bytes, so it sends extra zeroed structure bytes. TFTP peers generally expect a four-byte ACK packet.

### Block termination

Each DATA block carries at most 512 bytes. A shorter block indicates end-of-file. If the file length is an exact multiple of 512, the loop reads a full final block and then sends a zero-byte DATA packet, which acts as the final marker.

### UDP timeouts and retries

The client and server set `SO_RCVTIMEO` to five seconds on their sockets. The `send_file` routine treats `EAGAIN`/`EWOULDBLOCK` on ACK wait as a retry and seeks backward in the file. The server main loop silently continues after request receive timeouts. Client `receive_file` treats a receive timeout as a normal break; server `receive_file` reports it as a receive error.

## Data structures and operating-system concepts

- **UDP datagram sockets:** `socket(AF_INET, SOCK_DGRAM, 0)`, `bind`, `sendto`, and `recvfrom` provide connectionless packet transfer.
- **IPv4 address setup:** `sockaddr_in`, `htons`, and `inet_pton` configure addresses and network byte order.
- **File descriptors:** `open`, `read`, `write`, `lseek`, and `close` handle local files.
- **Request/packet representation:** an opcode followed by a union containing request, data, ACK, or error fields.
- **Stop-and-wait transfer:** one DATA block is sent, then its ACK is awaited before the next block is sent.
- **Timeout/retry:** socket receive timeouts bound how long a call waits; sender retries the same block by rewinding the file.

## Build and run

From the repository root:

```sh
gcc -Wall -Wextra projects/TFTP_Pro/client/tftp_client.c \
  projects/TFTP_Pro/client/tftp.c -o tftp_client
gcc -Wall -Wextra projects/TFTP_Pro/server/tftp_server.c \
  projects/TFTP_Pro/server/tftp.c -o tftp_server
```

Run `./tftp_server` in one terminal and `./tftp_client` in another. At the client prompt, use `connect <IPv4-address>`, then `get <filename>` or `put <filename>`. Choose mode 1, 2, or 3 when prompted. The server uses UDP port 6969. The client `exit` command sends the custom SHUTDOWN opcode, which causes the server to exit; it is not only a client disconnect.

The two programs use their current working directories for files. The server uses the request filename directly when opening a path, so run it in a directory where it is appropriate to read/write those files.

## Debugging guidance

- Check both sides' `sendto`/`recvfrom` return values and print the opcode, block number, peer address, and datagram length.
- For a stalled transfer, verify the selected port, firewall/network reachability, timeout configuration, and whether ACK block numbers match the DATA block.
- Compare datagram lengths with expected wire lengths: request is opcode + filename + mode; DATA is 4 + payload; ACK should be 4 bytes.
- Test files of lengths 0, 1, 511, 512, 513, and an exact multiple of 512 to check end-of-transfer handling.
- Test Netascii with newline characters at block boundaries.
- Check file open/read/write/lseek results and ensure partial writes are handled.

## Limitations and implementation risks

- This is a learning implementation, not a complete or secure TFTP service. It does not implement robust TFTP ERROR responses or full RFC interoperability.
- The server is single-threaded and handles one transfer at a time. Its listening socket also carries transfer packets.
- `exit` sends a custom shutdown opcode to the server, so one client can terminate the server.
- `tftp_packet` is sent or received as a native C structure in several places. Structure padding, field layout, and extra bytes make this unsuitable as a portable wire format.
- The server parses filename and mode with unchecked `strcpy` and does not validate packet length before reading NUL-terminated fields. A malformed or oversized request can overflow buffers or read beyond the datagram.
- The client request builder uses `strcpy` into a 516-byte buffer without checking combined filename/mode length.
- The server writes the client-provided filename directly in its working directory. There is no path restriction, authentication, or authorization.
- Several `sendto`, `setsockopt`, `read`, `write`, and `lseek` results are not fully checked. Writes can be partial, and receive code does not validate minimum packet length before subtracting the four-byte header.
- DATA block numbers are not consistently validated by the receiver. Duplicate or out-of-order datagrams may be written more than once or acknowledged incorrectly.
- Timeout handling differs between client and server receive paths; server-side receive timeout ends the transfer with an error rather than retransmitting or retrying a block.
- Retransmission uses `lseek` on the original file and is unreliable for non-seekable inputs; Netascii expansion also means seeking back by transmitted byte count does not necessarily restore the original source position correctly.
- Client `get_file` calls `getchar()` after already consuming the mode input newline, which can consume an extra character from the next command input.
- The client can use its socket descriptor check `sockfd <= 0`, although descriptor zero can be a valid open descriptor. Invalid IP input returns without closing the newly created socket.
- No automated test suite, Makefile, or sample transfer files are included in the project folder.

## Interview questions and answers

### 1. What does TFTP stand for, and what does this project implement?

TFTP means Trivial File Transfer Protocol. This project implements a simplified UDP file-transfer client and server with request, data, acknowledgment, and error opcode definitions, though it does not provide a complete standards-compliant implementation.

### 2. Why does the project use UDP?

TFTP is designed around UDP datagrams. The program sends individual request, DATA, and ACK packets using `sendto` and receives them using `recvfrom`. Reliability is provided in the application logic through block numbers, acknowledgments, and timeouts.

### 3. How are GET and PUT mapped to TFTP requests?

`get` sends an RRQ (read request), asking the server to send the file. `put` sends a WRQ (write request), asking the server to receive a file.

### 4. How does the receiver know that a file transfer is complete?

A DATA packet with fewer than 512 payload bytes marks the last block. If the file size is exactly divisible by 512, the sender emits a final zero-payload DATA block.

### 5. What is stop-and-wait transfer?

The sender transmits one numbered DATA block and waits for an acknowledgment for that block before sending the next. This limits outstanding data to one block and simplifies ordering, but has lower throughput than a windowed protocol.

### 6. How is a packet block number encoded?

It is a 16-bit value converted to network byte order using `htons` before transmission and converted back with `ntohs` after receipt.

### 7. What happens when an ACK times out in `send_file`?

The code detects `EAGAIN` or `EWOULDBLOCK`, seeks backward by the number of bytes read, and loops to resend the data. This approach assumes the file is seekable and has caveats for Netascii expansion.

### 8. Why does a WRQ require an initial ACK for block zero?

The server uses ACK block zero as a response that it is ready to receive the first data block. The client checks that opcode and block number before starting to send file data.

### 9. How do Normal, Octet, and Netascii differ in this code?

Normal reads chunks using a single read call. Octet fills a block by reading individual bytes. Both preserve bytes in the current implementation. Netascii inserts carriage return before line feed on send and removes CRLF pairs on receive.

### 10. How does the client’s `connect` command work?

It creates a UDP socket, sets a receive timeout, stores the server IPv4 address and port, and prints a connected message. It does not call the socket `connect` function or exchange a network handshake.

### 11. What is the server's request loop?

The server binds a UDP socket to all local IPv4 interfaces at port 6969, waits for datagrams, and passes each to `handle_client`. RRQ calls `send_file`; WRQ sends ACK block zero and calls `receive_file`.

### 12. Why is network byte order needed?

Different machines may store multibyte integers in different byte orders. Network byte order standardizes transmission. The source uses `htons` and `ntohs` for opcodes and block numbers.

### 13. What is unsafe about transmitting a C structure directly?

A structure may contain compiler padding and host-specific layout. The receiver may see different bytes than expected, and sending the whole structure can include fields beyond the protocol packet. This code sends ACKs using `sizeof(tftp_packet)`, even though a TFTP ACK is only four bytes.

### 14. What packet validation is missing on the server?

The server does not verify that the datagram is long enough to contain opcode, filename terminator, and mode terminator before calling `strcpy` and `strlen`. It also does not bound copies to destination capacities. Malformed packets can cause out-of-bounds reads or writes.

### 15. What is a security concern with the requested filename?

The server passes the client-provided filename to `open` in its current working directory without path restrictions. A malicious path could access or overwrite files outside an intended transfer directory. Authentication and path validation are absent.

### 16. Why may duplicate DATA packets be a problem?

The receiver does not consistently verify the block number against the expected sequence. If a sender retransmits a block after a lost ACK, a receiver that already wrote it may write it again, duplicating content.

### 17. What does the timeout option do?

`SO_RCVTIMEO` limits how long a blocking receive waits. On the client sender path, a timeout can trigger a retransmission. The server's main loop continues on timeout, while the server's file receive function treats timeout as an error and stops the transfer.

### 18. Why should partial writes be handled?

`write` may write fewer bytes than requested. The current code generally assumes one call writes all requested bytes. A reliable implementation loops until all payload bytes have been written or an error occurs.

### 19. What is wrong with using transmitted byte count for Netascii retry seeking?

Netascii may add a carriage return that was not present in the source file. The number of bytes sent can therefore exceed the number of source bytes consumed. Seeking backward by sent bytes can return to the wrong source position and corrupt retransmission.

### 20. How would you improve reliability and interoperability?

Serialize each packet explicitly into byte buffers, validate datagram lengths and field terminators, check block sequence numbers, handle duplicate blocks, retry with bounded counts, send correctly sized ACKs, check partial I/O, define consistent timeout behavior, and implement protocol error packets. Restrict filenames to a configured transfer directory and use a proper shutdown mechanism.

### 21. How would you test block boundary behavior?

Transfer files with sizes 0, 1, 511, 512, 513, and 1024 bytes. Compare source and destination hashes or bytes. Those cases exercise short blocks, full blocks, and the zero-length final block required after exact multiples of 512.

### 22. Why does the project need separate client and server builds?

Each executable has its own `main` function and role-specific source. The client is built from `client/tftp_client.c` and `client/tftp.c`; the server is built from `server/tftp_server.c` and `server/tftp.c`.

## Author

J. Dinesh
