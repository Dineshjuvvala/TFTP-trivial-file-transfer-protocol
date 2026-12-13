
#ifndef TFTP_CLIENT_H
#define TFTP_CLIENT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/time.h> 
#include <fcntl.h>
#include <errno.h> 



typedef struct {
    int sockfd;
    struct sockaddr_in server_addr;
    socklen_t server_len;
    char server_ip[INET_ADDRSTRLEN];
} tftp_client_t;

// Function prototypes
void connect_to_server(tftp_client_t *client, char *ip, int port); // Function declaration for connecting to server
void put_file(tftp_client_t *client, char *filename); // Function declaration to put file 
void get_file(tftp_client_t *client, char *filename);// Function declaration to get file
void disconnect(tftp_client_t *client); // Function declaration to dis-connect from server
void process_command(tftp_client_t *client, char *command); // Function declaration for processing the command


void send_request(int sockfd, struct sockaddr_in server_addr, char *filename, int opcode, int mode); // Function declaration for sending request to server
void receive_request(int sockfd, struct sockaddr_in server_addr, char *filename, int opcode, int mode); // Function declaration for receiving request

#endif
