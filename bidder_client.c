#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define LEN 100
#define MSG_LEN 512

/*
 * bidder_client.c
 * Auction house client using select() to simultaneously handle
 * user keyboard input and incoming server messages without blocking.
 */

int main(int argc, char *argv[]){
    if(argc < 3){
        fprintf(stderr, "Usage: %s <IP address> <port>\n", argv[0]);
        exit(1);
    }
    
    //Step 1: socket
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if(sockfd < 0){
        perror("client: sockfd");
        exit(1);
    }

    //Step 2: Fill the addr
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));
    inet_pton(AF_INET, argv[1], &addr.sin_addr);

    //Step 3: connect
    int is_connect = connect(sockfd, (struct sockaddr *)&addr, sizeof(addr));
    if(is_connect < 0){
        perror("client: connect");
        exit(1);
    }

    //Name of this client
    char name[LEN] = {0};
    int name_registered = 0;

    printf("Enter your username: ");
    fflush(stdout);
    scanf("%99s", name);

    int c;
    while((c = getchar()) && c != '\n' && c != EOF){};

    if(!name_registered) {
        char to_send[MSG_LEN] = {0};
        snprintf(to_send, sizeof(to_send), "%s %s\n", "NAME", name);
        name_registered = 1;
        int len = send(sockfd, to_send, strlen(to_send), 0);
        if(len < 0){
            perror("client: name sent");
            exit(1);
        }
    }

    //NEW ADDITION
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(0, &fds);
    FD_SET(sockfd, &fds);
    int nfds = sockfd + 1;

    //message buffer
    char message[MSG_LEN] = {0};

    //while loop
    while(1){
        fd_set readfds = fds;
        int nsuccess = select(nfds, &readfds, NULL, NULL, NULL);
        if(nsuccess < 0){
            perror("client: select");
            exit(1);
        }

        if(FD_ISSET(0, &readfds)){
            char buffer[LEN] = {0};
            //if the buffer doesnot contain '\n' at the end append it please
            fgets(buffer, LEN - 2, stdin);
            char to_send[LEN] = {0};
            if(!strncmp(buffer, "QUIT", 4)){
                printf("This client has quit\n");
                close(sockfd);
                exit(0);
            }
            else {
             snprintf(to_send, sizeof(to_send), "%s", buffer);
             //printf("to_send -> %s", to_send);
             send(sockfd, to_send, strlen(to_send), 0);
            }
        }

        if(FD_ISSET(sockfd, &readfds)){
                char temp[LEN] = {0};
                int is_recv = recv(sockfd, temp, sizeof(temp) - 1, 0);

                if(is_recv > 0){
                    temp[is_recv] = '\0';
                    // LEN - strlen(message)
                    strncat(message, temp, MSG_LEN - strlen(message) - 1);

                    char *pos;
                    while((pos = strchr(message, '\n')) != NULL){
                        *pos = '\0';
                        if(!strncmp(message, "[SERVER] Auction has ended. Goodbye!", 36) ||
                           !strncmp(message, "QUIT", 4)){
                            printf("%s\n", message);
                            close(sockfd);
                            exit(0);
                        }
                        printf("%s\n", message);
                        memmove(message, pos + 1, strlen(pos + 1) + 1);
                    }
                }
                else if(is_recv == 0){
                    printf("Server disconnected\n");
                    FD_CLR(sockfd, &fds);
                    close(sockfd);
                    exit(0);
                }
                else{
                    perror("recv");
                }
        }
    }
}