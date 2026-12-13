/*tftp.h*/

/* Common file for server & client*/

#ifndef TFTP_H
#define TFTP_H

#include <stdint.h>
#include <arpa/inet.h>

/*TFTP uses UPD port 69 normally we are using custom port*/
#define PORT 6969
#define BUFFER_SIZE 516  // TFTP data packet size (512 bytes data + 4 bytes header) 512(data) + 2(opcode) + 2(block)
#define TIMEOUT_SEC 5    // Timeout in seconds for recv

/*Transfer Modes*/
#define MODE_NORMAL   1
#define MODE_OCTET    2
#define MODE_NETASCII 3

#define SHUTDOWN 99 //Custom opcode to terminate server

// TFTP OpCodes
typedef enum {
    RRQ = 1,  // Read Request
    WRQ = 2,  // Write Request
    DATA = 3, // Data Packet
    ACK = 4,  // Acknowledgment
    ERROR = 5 // Error Packet
} tftp_opcode;

// TFTP Packet Structure
typedef struct {
    uint16_t opcode; // Operation code (RRQ/WRQ/DATA/ACK/ERROR)
    union {
        struct {
            char filename[256];
            char mode[8];  // Typically "octet"
        } request;  // RRQ and WRQ
        struct {
            uint16_t block_number;
            char data[512];
        } data_packet; // DATA
        struct {
            uint16_t block_number;
        } ack_packet; // ACK
        struct {
            uint16_t error_code;
            char error_msg[512];
        } error_packet; // ERROR
    } body;
} tftp_packet;

void send_file(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, char *filename,int mode);// Function declaration for sending file
void receive_file(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, char *filename, int mode); // Function declaration for reveiving file


#endif // TFTP_H
