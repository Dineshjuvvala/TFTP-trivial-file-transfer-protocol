/*
Name : J.Dinesh
Description : TFTP(Trivial File Transfer Protocol))
*/

/*tftp_client.c*/
#include "tftp.h"
#include "tftp_client.h"


/*
Basic Commands : 
                1.)connect 127.0.0.1
                2.)get <filename>
                3.)put <filename>
                4.) mode options
                    -> Normal(512 bytes)   
                    -> Octect(byte-by-bytes)
                    -> Netascii(\r\n 512bytes)
*/


int main() 
{
    char command[256]; //Command String declaration
    tftp_client_t client; 

    memset(&client, 0, sizeof(client));  // Initialize client structure

    // Main loop for command-line interface
    while (1) {
        printf("\033[33mtftp> \033[0m"); //command
        fgets(command, sizeof(command), stdin); // read the input from the user

        // Remove newline character
        command[strcspn(command, "\n")] = 0;

        process_command(&client, command); //Function call for processing the command
    }

    return 0; //successful execution
}

void process_command(tftp_client_t *client, char *command) 
{
    //Based on the command we call the function
    //if cmd is connect 
    // ->get the IP address from the user and validate IP address
    // ->connect ot the server
    //if cmd is put 
    // -> get the file name 
    // ->
    
    char cmd[32]; //String for Command
    char arg[126]; // String to extract filename

    //intialize buffers
    memset(cmd, 0, sizeof(cmd));
    memset(arg, 0, sizeof(arg));

    int i = 0, j = 0; //Variable declaration

    //Extract command(connect, put, get)
    while(command[i] != ' ' && command[i] != '\0') 
    {    
        cmd[i] = command[i];
        i++;
    }
    cmd[i] = '\0'; //Null treminate

    if(command[i] == ' ') //skip spaces
        i++;
    
    //Extract filename or IP address
    while(command[i] != '\0')
    {
        arg[j++] = command[i++];
    }
    arg[j] = '\0'; //Null treminate

    /*connect command*/
    if(strcmp(cmd, "connect") == 0)
    {
        // check if the IP is present or not
        if(strlen(arg) == 0)
        {
            printf("\033[31m\nError : \033[0m\n");
            printf("Usage : connect <server_ip>\n");
            return;
        }
        connect_to_server(client, arg, PORT); // function call for connecting to server

    }
    /*PUT command*/
    else if(strcmp(cmd, "put") == 0)
    {
        //Check if the file name is present or not
        if(strlen(arg) == 0)
        {
            printf("\033[31m\nError : \033[0m\n");
            printf("Usage : put <filename>\n");
            return;
        }    
        put_file(client, arg);
    }
    /*Get Command*/
    else if(strcmp(cmd, "get") == 0)
    {
        //Check if the file name is present or not
        if(strlen(arg) == 0)
        {
            printf("\033[31m\nError : \033[0m\n");
            printf("Usage : get <filename>\n");
            return;
        }    
        get_file(client, arg);
    }
    /*Exit Command*/
    else if(strcmp(cmd, "exit") == 0)
    {   
        uint16_t op;

        /* send shutdown request to server */
        op = htons(SHUTDOWN);

        sendto(client->sockfd, &op, sizeof(op), 0, (struct sockaddr *)&client->server_addr, client->server_len);

        /* close client */
        disconnect(client);
        exit(0);
    }
}

// This function is to initialize socket with given server IP, no packets sent to server in this function
void connect_to_server(tftp_client_t *client, char *ip, int port) 
{
    // Create UDP socket
    client->sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if(client->sockfd < 0)
    {
        printf("\033[31m\nError : \n");
        perror("Creating socket failed \033[0m\n\n");
        return;
    }

    /*bind it to the a particular IP address & port*/

    // Set socket timeout option
    struct timeval timeout;
    timeout.tv_sec = TIMEOUT_SEC; //seconds
    timeout.tv_usec = 0; // microseconds

    setsockopt(client->sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    // Set up server address
    memset(&client->server_addr, 0, sizeof(client->server_addr));

    client->server_addr.sin_family = AF_INET;
    client->server_addr.sin_port = htons(port);

    //validate IP address
    if(inet_pton(AF_INET, ip, &client->server_addr.sin_addr) != 1)
    {
        printf("\033[31m\nError : \n");
        printf("Invalid Ip address format\033[0m\n\n");
        return;
    }

    client->server_len = sizeof(client->server_addr);
    strcpy(client->server_ip, ip); //copy IP address

    //client connected to server
    printf("\033[34mClient connected to server %s : %d.\033[0m\n\n", ip, port);

}

void put_file(tftp_client_t *client, char *filename) 
{
    // Send WRQ request and send file
    int mode;
    tftp_packet ack;

    /*Check whether client is connected*/
    if(client->sockfd <= 0)
    {
        
        printf("\033[31mError : Not connected to server\033[0m\n\n");
        return;
    }
    /*check whether file exit or not*/
    int fd = open(filename, O_RDONLY);
    if(fd < 0) // if file opening fails
    {
        printf("\n\033[31mError : file not found.\033[0m\n\n");
        return;
    }
    close(fd);

    /*Ask user to select mode*/
    printf("\n\033[33mSelect mode : \n");
    printf("1. Normal (512 bytes)\n");
    printf("2. Octate (byte-by-byte)\n");
    printf("3. Netascii ( Add Carriage return(\\r before \\n)\033[0m\n");
    printf("Enter mode : ");
    //read mode from user
    scanf("%d", &mode);


    /*Validate mode*/
    if(mode != MODE_NORMAL && mode != MODE_OCTET && mode != MODE_NETASCII)
    {
        printf("\n\033[31mError : Invalid Mode selected\033[0m\n\n");
        return;
    }

    while(getchar() != '\n'); // clear stdin buffer

    /*Send WRQ request to server*/
    send_request(client->sockfd, client->server_addr, filename, WRQ, mode);

    /* wait for ACK block 0 */
    if (recvfrom(client->sockfd, &ack, sizeof(ack), 0, (struct sockaddr *)&client->server_addr, &client->server_len) < 0)
    {
        printf("\033[31mError : \033[0m");
        printf("No ACK from server\n");
        return;
    }

    //
    if (ntohs(ack.opcode) != ACK || ntohs(ack.body.ack_packet.block_number) != 0)
    {
        printf("\033[31mError : \033[0m");
        printf("Invalid ACK from server.\n");
        return;
    }

    /*Receive file data from server*/
    send_file(client->sockfd, client->server_addr, client->server_len, filename, mode);

}

void get_file(tftp_client_t *client, char *filename) 
{
    // Send RRQ and recive file 
    int mode;

    /*Check whether client is connected*/
    if(client->sockfd <= 0)
    {
        printf("\033[31mError : Not connected to server.\033[31m\n\n");
        return;
    }

  

    /*Ask user to select mode*/
    printf("\n\033[33mSelect mode : \n");
    printf("1. Normal (512 bytes)\n");
    printf("2. Octate (byte-by-byte)\n");
    printf("3. Netascii ( Add Carriage return(\\r before \\n)\033[0m\n");
    printf("Enter mode : ");
    //read mode from user
    scanf("%d", &mode);

    while(getchar() != '\n'); // clear stdin buffer

    /*Validate mode*/
    if(mode != MODE_NORMAL && mode != MODE_OCTET && mode != MODE_NETASCII)
    {
        printf("\033[31mError : ");
        printf("\nInvalid Mode selected.\033[0m\n\n");
        return;
    }

    getchar(); //remove the newline

    /*Send RRQ request to server*/
    send_request(client->sockfd, client->server_addr, filename, RRQ, mode);

    /*Receive file data from server*/
    receive_file(client->sockfd, client->server_addr, client->server_len, filename, mode);

}

void disconnect(tftp_client_t *client) {
    // close fd
    if(client->sockfd > 0)
    {
        close(client->sockfd);
        client->sockfd = -1;
        printf("\n\033[31mDisconnect from server.\033[0m\n\n");
    }
   
}


void send_request(int sockfd, struct sockaddr_in server_addr, char *filename, int opcode, int mode)
{
    char buffer[BUFFER_SIZE];
    int pos = 0;
    uint16_t op;

    /* opcode */
    op = htons(opcode);
    memcpy(buffer + pos, &op, 2);
    pos += 2;

    /* filename */
    strcpy(buffer + pos, filename);
    pos += strlen(filename) + 1;

    /* mode */
    if (mode == MODE_NORMAL)
        strcpy(buffer + pos, "normal");
    else if (mode == MODE_OCTET)
        strcpy(buffer + pos, "octet");
    else if (mode == MODE_NETASCII)
        strcpy(buffer + pos, "netascii");

    pos += strlen(buffer + pos) + 1;

    sendto(sockfd, buffer, pos, 0, (struct sockaddr *)&server_addr, sizeof(server_addr));

    printf("\n\033[34m%s sent for file '%s'\033[0m\n\n", (opcode == RRQ) ? "RRQ" : "WRQ", filename);
}


void receive_request(int sockfd,struct sockaddr_in server_addr, char *filename, int opcode, int mode)
{
    tftp_packet packet;

    socklen_t addr_len = sizeof(server_addr);

    if(recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)&server_addr, &addr_len ) < 0)
    {
        perror("recv failed");
        return;
    }

    if(ntohs(packet.opcode) == ERROR)
    {
        printf("Server Error : %s\n", packet.body.error_packet.error_msg);
        return;
    }

    /*If PUT request expect ACK block 0 */
    if(opcode == WRQ)
    {
        if(ntohs(packet.opcode) == ACK && ntohs(packet.body.ack_packet.block_number) == 0)
        {
            printf("\nACK received from server, starting file transfer.\n\n");
        }
        else
        {
            printf("\033[31mError : ");
            printf("\nUnexpected response for WQR.\033[0m\n\n");
        }
    }

    /*If GET request, expect first DATA packet*/
    else if(opcode == RRQ)
    {
        if(ntohs(packet.opcode) == DATA)
        {
            printf("\nFirst DATA packet received from server\n\n");
        }
        else
        {
            printf("\033[31mError : ");
            printf("\nUnexpected Response for RRQ\033[0m\n\n");
        }
    }

}
