/*
Name : J.Dinesh
Description : TFTP(Trivial File Transfer Protocol))
*/

/*tftp_server.c*/

#include "tftp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>


void handle_client(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, char *buffer, int len); //function Declartion for handling the client 

int main() {
    int sockfd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];


    // Create UDP socket
    if( (sockfd= socket(AF_INET, SOCK_DGRAM, 0)) < 0)
    {
        printf("\033[31mError : Could not create Socket.\033[0m\n\n");
        return 1;
    }
    
    /* Initialize server address structure */
    memset(&server_addr, 0, sizeof(server_addr));

    // Set up server address
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    // Bind socket
    if(bind(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("Bind failed");
        close(sockfd);
        return 1;
    }

    // Set socket timeout option 
    //TODO Use setsockopt() to set timeout option
    struct timeval tv;

    tv.tv_sec = TIMEOUT_SEC; //seconds
    tv.tv_usec = 0; // microseconds

    if(setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0)
    {
        perror("Setsockopt");
    }


    printf("TFTP Server listening on port %d...\n", PORT);

    // Main loop to handle incoming requests
    while (1) {
        int n = recvfrom(sockfd, buffer, sizeof(buffer), 0, (struct sockaddr *)&client_addr, &client_len);
        if (n < 0) 
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                continue;   // silent timeout
            perror("Receive failed or timeout occurred");
            continue;
        }

        /*handle RRQ / WRQ Request*/
        handle_client(sockfd, client_addr, client_len, buffer, n);
    }

    close(sockfd);
    return 0;
}


void handle_client(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, char *buffer, int len)
{
    uint16_t opcode;
    char *ptr;
    char filename[256];
    char mode_str[16];
    int mode;

    /* extract opcode (first 2 bytes)*/
    opcode = ntohs(*(uint16_t *)buffer);

    
    
/* HANDLE SERVER SHUTDOWN */
    if (opcode == SHUTDOWN)
    {
        printf("\033[31m\nShutdown request received from client\033[0m\n\n");
        close(sockfd);
        exit(0);
    }

    /* we only handle RRQ and WRQ here */
    if (opcode != RRQ && opcode != WRQ)
        return;

    ptr = buffer + 2; // move pointer after opcode

    
    strcpy(filename, ptr); //extract filename
    filename[sizeof(filename) - 1] = '\0';

    /* move pointer past filename and '\0' */
    ptr += strlen(filename) + 1;


    strcpy(mode_str, ptr); // extract mode
    mode_str[sizeof(mode_str) - 1] = '\0';

    /*  determine transfer mode */
    if (strcmp(mode_str, "normal") == 0)
        mode = MODE_NORMAL;
    else if (strcmp(mode_str, "octet") == 0)
        mode = MODE_OCTET;
    else if (strcmp(mode_str, "netascii") == 0)
        mode = MODE_NETASCII;
    else
    {

        printf("\033[31mError : Invalid Mode Received.\033[0m\n");
        return;
    }

    /* handle WRITE REQUEST (PUT) */
    if (opcode == WRQ)
    {
        tftp_packet ack;

        printf("WRQ received for file: %s\n", filename);

        /* send ACK block 0 (mandatory for WRQ) */
        memset(&ack, 0, sizeof(ack));
        ack.opcode = htons(ACK);
        ack.body.ack_packet.block_number = htons(0);

        sendto(sockfd, &ack, 4, 0, (struct sockaddr *)&client_addr, client_len);

        /* receive file data from client */
        receive_file(sockfd, client_addr, client_len, filename, mode);
    }
    /*handle READ REQUEST (GET)*/
    else if (opcode == RRQ)
    {
        printf("RRQ received for file: %s\n", filename);

        /*send file data to client */
        send_file(sockfd, client_addr, client_len, filename, mode);
    }
}
