/*tftp.c*/

/* Common file for server & client */
#include "tftp_client.h"
#include "tftp.h"

/*SERVER -> CLIENT(GET)*/
void send_file(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, char *filename, int mode) 
{
    // Implement file sending logic here
    // loop
    //read the 512 bytes from the file
    // send to server send the data
    // recv the acknowledgement

    int fd;
    tftp_packet packet, ack;

    uint16_t block = 1;
    int bytes_read;

    /*Open file for reading*/
    fd = open(filename, O_RDONLY);
    if(fd < 0)
    {
        perror("Open of the file is failed");
        return;
    }

    while(1)
    {
        memset(&packet, 0, sizeof(packet));
        packet.opcode = htons(DATA);
        packet.body.data_packet.block_number = htons(block);

        bytes_read = 0;

        /*mode-1 Normal(read 512bytes)*/
        if(mode == MODE_NORMAL)
        {
            bytes_read = read(fd, packet.body.data_packet.data, 512);
        }
        /*Mode-2  OCTATE(byte-by-byte)*/
        else if(mode == MODE_OCTET)
        {
            char ch;
            while(bytes_read < 512 && read(fd, &ch, 1) == 1)
                packet.body.data_packet.data[bytes_read++] = ch;
        }
        /*Mode-3  NETASCII(add '\r) before every '\n*/
        else if(mode == MODE_NETASCII)
        {
            char ch;
            while(bytes_read < 512 && read(fd, &ch, 1) == 1)
            {
                if(ch == '\n' && bytes_read < 511)
                {
                    packet.body.data_packet.data[bytes_read++] = '\r';
                }
                packet.body.data_packet.data[bytes_read++] = ch;
            }
        }
        if(bytes_read < 0)
        {
            perror("File read error");
            break;
        }
        /*send DATA packet*/
        if(sendto(sockfd, &packet, 4 + bytes_read, 0, (struct sockaddr *)&client_addr, client_len) < 0)
        {
            perror("sendto failed");
            break;
        }

        /*wait for ack*/
        if(recvfrom(sockfd, &ack, sizeof(ack), 0, (struct sockaddr *)&client_addr, &client_len) < 0)
        {
            if(errno == EAGAIN || errno ==  EWOULDBLOCK)
            {
                printf("ACK timeoout, retransmitting block %d\n\n", block);
                lseek(fd, -bytes_read, SEEK_CUR);
                continue;
            }
            perror("recvfrom failed");
            break;
        }

        /*Verify ACK block number*/
        if(ntohs(ack.opcode) != ACK || ntohs(ack.body.ack_packet.block_number) != block)
        {
            /*resend same block*/
            printf("Invalid ACK, retransmitting block %d\n", block);
            lseek(fd, -bytes_read, SEEK_CUR);
            continue;
        }

        /*Last DATA packet*/
        if(bytes_read < 512)
            break;
            
        block++;
    }
    close(fd);

    printf("\n\033[34mFile sent successfully.\033[0m\n\n");
    
}

/*CLIENT -> SERVER(PUT)*/
void receive_file(int sockfd, struct sockaddr_in client_addr, socklen_t client_len, char *filename, int mode) 
{
    // Implement file receiving logic here

    //recv data from the client until getting the 512 bytes as data
    //senf the acknowledgement to the client
    // write the data to the file
    int fd;
    tftp_packet packet, ack;

    int data_len;

    /*Create or truncate file*/
    fd = open(filename, O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if(fd < 0)
    {
        perror("Open of the file is failed");
        return;
    }

    while(1)
    {
        /*Receive DATA packet*/
        int n = recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)&client_addr, &client_len);
        if (n < 0)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
            break;   // normal end after last packet
            perror("recvfrom failed");
            break;
        }

        if(ntohs(packet.opcode) != DATA)
        break;
    
        data_len = n - 4;
        /*Mode-3 : NETASCII reverse conversion*/
        if(mode == MODE_NETASCII)
        {
            for(int i = 0; i < data_len; i++)
            {
                /*convet'\r\n* back to '\n' */
                if(i + 1 < data_len && packet.body.data_packet.data[i] == '\r' && packet.body.data_packet.data[i+1] == '\n')
                {
                    write(fd, "\n", 1);
                    i++; /*skip '\n' */
                }
                else
                {
                    write(fd, &packet.body.data_packet.data[i], 1);
                }
            }
        }
        else
        {
            /*Normal & Octet*/
            write(fd, packet.body.data_packet.data, data_len);
        }

        /*Send ACK*/
        memset(&ack, 0, sizeof(ack));
        ack.opcode = htons(ACK);
        ack.body.ack_packet.block_number = packet.body.data_packet.block_number;

        sendto(sockfd, &ack, sizeof(ack), 0, (struct sockaddr *)&client_addr, client_len);

        /*last DATA packet*/
        if(data_len < 512)
            break;
    }
    close(fd);
    printf("\n\033[34mFile received successfully.\033[0m\n\n");
}