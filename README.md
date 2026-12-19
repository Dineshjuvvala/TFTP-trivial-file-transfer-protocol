# TFTP File Transfer

A C implementation of a UDP-based file transfer client and server. The client provides a command prompt for connecting to a server and uploading or downloading files. The server handles read and write requests on a custom port.

## Objective

Demonstrate client-server communication over UDP, TFTP-style request/data/acknowledgment packets, and block-based file transfer.

## Features

- Client commands: `connect <server_ip>`, `put <filename>`, `get <filename>`, and `exit`
- Server handles read requests (RRQ) and write requests (WRQ)
- 512-byte data blocks with block numbers and acknowledgments
- Three selectable modes: Normal, Octet, and Netascii
- Five-second socket receive timeout
- Custom server shutdown request sent by the client on exit

## Technologies

- C
- UDP sockets and POSIX file I/O
- IPv4 sockets

## Requirements

- Linux or a compatible POSIX environment
- GCC or another C compiler
- Client and server reachable over UDP port `6969`
- Files used for upload must exist in the client process's working directory; downloaded and uploaded files use the respective process's working directory

## Architecture

The project contains two programs. `client/tftp_client.c` provides the interactive command interface and request setup. `client/tftp.c` implements file send/receive logic. `server/tftp_server.c` listens for requests and dispatches them. `server/tftp.c` implements the same transfer routines on the server side. Each side has a `tftp.h` defining packet constants and transfer function declarations; the client also has `tftp_client.h` for its state and client API.

## Working Principle

The client sends a request containing an opcode, filename, and mode to the server. For a download, the server sends DATA blocks and waits for matching ACKs. For an upload, the server first acknowledges block zero, then receives DATA and acknowledges each block. A transfer ends when the DATA payload is shorter than 512 bytes. Netascii mode converts newline characters to and from CRLF during file transfer.

## Folder Structure

```text
projects/TFTP_Pro/
├── client/
│   ├── tftp_client.c  # Interactive client and request setup
│   ├── tftp_client.h  # Client state and function declarations
│   ├── tftp.c         # Client-side file transfer routines
│   └── tftp.h         # Client protocol constants and packet structure
└── server/
    ├── tftp_server.c  # UDP listener and request dispatch
    ├── tftp.c         # Server-side file transfer routines
    └── tftp.h         # Server protocol constants and packet structure
```

## Compile and Run

From the repository root, build the client and server separately:

```sh
gcc -Wall -Wextra projects/TFTP_Pro/client/tftp_client.c \
  projects/TFTP_Pro/client/tftp.c -o tftp_client
gcc -Wall -Wextra projects/TFTP_Pro/server/tftp_server.c \
  projects/TFTP_Pro/server/tftp.c -o tftp_server
```

Start the server in one terminal:

```sh
./tftp_server
```

Start the client in another terminal:

```sh
./tftp_client
```

At the client prompt, connect to the server IP, then choose a transfer command and mode:

```text
connect 127.0.0.1
get notes.txt
put notes.txt
```

The server binds to port `6969`. `exit` sends the custom shutdown opcode to the server before closing the client socket.

## Sample Output

Client session (exact paths, prompts, and transfer messages depend on the environment):

```text
tftp> connect 127.0.0.1
Client connected to server 127.0.0.1 : 6969.

tftp> get notes.txt
Select mode :
1. Normal (512 bytes)
2. Octate (byte-by-byte)
3. Netascii ( Add Carriage return(\r before \n)
Enter mode : 1
RRQ sent for file 'notes.txt'
File received successfully.
```

## Author

J. Dinesh
